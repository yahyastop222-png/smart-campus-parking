#include "services/VisitorPassService.h"

#include <cstddef>

#include "common/Errors.h"
#include "common/StringUtil.h"
#include "common/TimeUtil.h"
#include "common/Token.h"

namespace scp {

VisitorPassService::VisitorPassService(VisitorPassRepository& passes, UserRepository& users, TariffRepository& tariffs,
                                       ParkingSpaceService& parking, PaymentService& payments, Notifier& notifier,
                                       const Clock& clock, const AppConfig& config)
    : passes_(passes),
      users_(users),
      tariffs_(tariffs),
      parking_(parking),
      payments_(payments),
      notifier_(notifier),
      clock_(clock),
      config_(config) {}

VisitorPass VisitorPassService::requestPass(const VisitorPassRequest& request) {
    const TimePoint now = clock_.now();

    // Steps 2-3 and 3a: field validation is a rule of the pass itself.
    VisitorPass pass =
        VisitorPass::createRequest(request.visitorName, request.contact, request.plateNumber, request.visitTime, now,
                                   Hours(config_.visitorPassValidityHours), Minutes(config_.visitorLateRequestMinutes),
                                   "VP-" + randomToken(kQrTokenBytes));

    // Step 3 and 3b: visitor lot capacity via PST.
    if (parking_.availableInZone(ZoneType::Visitor) == 0) {
        throw CapacityError("Visitor parking is full at the moment. Please choose a later time.");
    }

    // Optional host (class diagram: CampusMember "hosts" VisitorPass).
    std::optional<CampusMember> host;
    const std::string hostEmail = toLower(trim(request.hostEmail));
    if (!hostEmail.empty()) {
        host = users_.findMemberByEmail(hostEmail);
        if (!host.has_value()) {
            throw ValidationError("No campus member was found with the host e-mail " + hostEmail + ".");
        }
        pass.attachHost(host->id());
    }

    // Step 4: store the one-time pass.
    passes_.add(pass);

    if (host.has_value()) {
        notifier_.notifyUser(host->id(), "A visitor named you as host",
                             pass.visitorName() + " (" + pass.visitorPlate() + ") is visiting on " +
                                 formatDateTime(pass.visitTime()) +
                                 (host->canSponsorVisitors() ? ". You can sponsor their parking fee." : "."),
                             "/member/visitors");
    }
    return pass;
}

std::optional<VisitorPass> VisitorPassService::findByQrCode(const std::string& qrCodeData) const {
    return passes_.findByQrCode(trim(qrCodeData));
}

VisitorPass VisitorPassService::getPass(Id passId) const {
    std::optional<VisitorPass> pass = passes_.findById(passId);
    if (!pass.has_value()) {
        throw NotFoundError("Visitor pass #" + std::to_string(passId) + " was not found.");
    }
    return *pass;
}

std::vector<VisitorPass> VisitorPassService::hostedBy(Id hostMemberId) const {
    return passes_.findByHost(hostMemberId);
}

std::vector<VisitorPass> VisitorPassService::allPasses() const {
    return passes_.findAll();
}

bool VisitorPassService::canSponsor(Id memberId) const {
    const std::optional<CampusMember> member = users_.findMemberById(memberId);
    return member.has_value() && member->canSponsorVisitors();
}

VisitorPass VisitorPassService::sponsor(Id hostMemberId, Id passId) {
    if (!canSponsor(hostMemberId)) {
        throw AuthorizationError("Only faculty and staff members can sponsor a visitor's parking.");
    }
    VisitorPass pass = getPass(passId);
    pass.sponsorBy(hostMemberId);
    passes_.update(pass);
    return pass;
}

bool VisitorPassService::canHoldSpot(const VisitorPass& pass) const {
    return pass.canHoldSpot(clock_.now());
}

void VisitorPassService::requireCanHoldSpotIn(const VisitorPass& pass, Id lotId) const {
    if (!canHoldSpot(pass)) {
        throw ValidationError("This pass can no longer be used, so no spot can be held for it.");
    }
    if (parking_.getLot(lotId).zone() != ZoneType::Visitor) {
        throw AuthorizationError("Visitors park in the visitor lot. Choose a free spot there.");
    }
}

SpotAssignment VisitorPassService::holdChosenSpot(const VisitorPass& pass, Id lotId, Id spotId) {
    requireCanHoldSpotIn(pass, lotId);
    return parking_.reserveChosenSpot(lotId, spotId, pass.visitorPlate());
}

std::optional<SpotAssignment> VisitorPassService::holdNearestSpot(const VisitorPass& pass, Id lotId) {
    requireCanHoldSpotIn(pass, lotId);
    return parking_.reserveNearestSpot(lotId, pass.visitorPlate());
}

VisitorPass VisitorPassService::recordEntry(const VisitorPass& pass, Id lotId) {
    const TimePoint now = clock_.now();
    VisitorPass updated = pass;
    updated.recordEntry(now, FeeSchedule(tariffs_.findAll()).visitorHourlyRate(now), lotId);
    passes_.update(updated);
    return updated;
}

std::unique_ptr<FeeStrategy> VisitorPassService::feeStrategyFor(const VisitorPass& pass) const {
    if (pass.isHostSponsored()) {
        return std::make_unique<HostSponsoredFee>();
    }
    return std::make_unique<GracePeriodFee>(std::make_unique<ProRataHourlyFee>(), config_.visitorGraceMinutes);
}

ExitQuote VisitorPassService::quoteExit(const VisitorPass& pass) const {
    if (!pass.entryTime().has_value()) {
        throw ValidationError("This pass has no recorded entry.");
    }
    const std::unique_ptr<FeeStrategy> strategy = feeStrategyFor(pass);

    ExitQuote quote;
    quote.parked = minutesBetween(*pass.entryTime(), clock_.now());
    quote.hourlyRate = pass.hourlyRate();
    quote.fee = strategy->calculate(quote.parked, quote.hourlyRate);  // polymorphic call
    quote.explanation = strategy->describe(quote.parked, quote.hourlyRate);
    return quote;
}

VisitorPass VisitorPassService::completeExit(const VisitorPass& pass, const std::string& gatewayToken) {
    const ExitQuote quote = quoteExit(pass);

    VisitorPass leaving = pass;
    leaving.recordExit(clock_.now(), quote.fee);
    passes_.update(leaving);

    if (quote.fee.isZero()) {
        // 5a: nothing to pay, so the pass closes straight away.
        leaving.close();
        passes_.update(leaving);
        return leaving;
    }

    // Step 6: the exit gate is unattended, so only the gateway is accepted here.
    // A declined payment throws; the pass stays Inside and the exit can be retried (6a).
    payments_.pay(leaving, PaymentMethod::Gateway, gatewayToken);

    // onPaymentCompleted() below has closed the stored pass; return the stored state.
    return getPass(leaving.id());
}

int VisitorPassService::expireUnusedPasses() {
    int expired = 0;
    const TimePoint now = clock_.now();
    for (VisitorPass& pass : passes_.findAll()) {
        if (pass.status() == VisitorPassStatus::Issued && pass.isExpired(now)) {
            pass.markExpired();
            passes_.update(pass);
            ++expired;
        }
    }
    return expired;
}

void VisitorPassService::onPaymentCompleted(const Payment& payment) {
    if (payment.payableType() != PayableType::VisitorPass) {
        return;
    }
    VisitorPass pass = getPass(payment.payableId());
    pass.markPaid(clock_.now());  // closes the one-time pass
    passes_.update(pass);
}

}  // namespace scp
