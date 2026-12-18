#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "config/AppConfig.h"
#include "models/VisitorPass.h"
#include "repositories/Repositories.h"
#include "services/FeeStrategy.h"
#include "services/ParkingSpaceService.h"
#include "services/PaymentService.h"
#include "services/Ports.h"

namespace scp {

/// What a visitor fills in on the public portal (UC-05 step 2).
struct VisitorPassRequest {
    std::string visitorName;
    std::string contact;  // phone number or e-mail
    std::string plateNumber;
    TimePoint visitTime{};
    std::string hostEmail;  // optional: the faculty or staff member being visited
};

/// The fee a visitor would pay if they left now (UC-06 step 5).
struct ExitQuote {
    Minutes parked{0};
    Money hourlyRate;
    Money fee;
    std::string explanation;
};

/// VPGen, Visitor Pass Generation (FR4). Implements UC-05 "Request Visitor
/// Pass" and the pass side of UC-06 "Enter / Exit Gate with Visitor Pass".
class VisitorPassService : public PaymentListener {
public:
    VisitorPassService(VisitorPassRepository& passes, UserRepository& users, TariffRepository& tariffs,
                       ParkingSpaceService& parking, PaymentService& payments, Notifier& notifier, const Clock& clock,
                       const AppConfig& config);

    /// UC-05 main scenario. Throws ValidationError (3a) or CapacityError (3b).
    VisitorPass requestPass(const VisitorPassRequest& request);

    std::optional<VisitorPass> findByQrCode(const std::string& qrCodeData) const;
    VisitorPass getPass(Id passId) const;
    std::vector<VisitorPass> hostedBy(Id hostMemberId) const;
    std::vector<VisitorPass> allPasses() const;

    /// Only faculty and staff may sponsor a visitor (UC-06 5a "sponsored by a faculty host").
    bool canSponsor(Id memberId) const;
    /// UC-06 5a: the named host covers the visitor's fee.
    VisitorPass sponsor(Id hostMemberId, Id passId);

    /// A visitor holds a spot from the pass page, like a member from the map:
    /// either the one they click or the nearest free one. Only in the Visitor
    /// zone, and only while the pass can still be used. Throws ValidationError,
    /// AuthorizationError, NotFoundError or CapacityError.
    bool canHoldSpot(const VisitorPass& pass) const;
    SpotAssignment holdChosenSpot(const VisitorPass& pass, Id lotId, Id spotId);
    /// Returns nothing when the lot is full.
    std::optional<SpotAssignment> holdNearestSpot(const VisitorPass& pass, Id lotId);

    /// UC-06 step 3: stamps the entry time and freezes the hourly rate in force.
    VisitorPass recordEntry(const VisitorPass& pass, Id lotId);

    /// UC-06 step 5, <<include>> Calculate parking fee. Does not change anything.
    ExitQuote quoteExit(const VisitorPass& pass) const;

    /// UC-06 steps 5-7: records the exit, collects the fee through the gateway if
    /// there is one, and closes the one-time pass. Throws PaymentDeclinedError (6a);
    /// the pass then stays "on campus" and the visitor can try again.
    VisitorPass completeExit(const VisitorPass& pass, const std::string& gatewayToken);

    /// Marks passes whose visit window ended without an entry as Expired. Returns how many.
    int expireUnusedPasses();

    /// PaymentListener: a completed visitor payment closes the pass.
    void onPaymentCompleted(const Payment& payment) override;

private:
    /// Chooses the fee rule for a pass (the only place that knows which strategies exist).
    std::unique_ptr<FeeStrategy> feeStrategyFor(const VisitorPass& pass) const;
    void requireCanHoldSpotIn(const VisitorPass& pass, Id lotId) const;

    VisitorPassRepository& passes_;
    UserRepository& users_;
    TariffRepository& tariffs_;
    ParkingSpaceService& parking_;
    PaymentService& payments_;
    Notifier& notifier_;
    const Clock& clock_;
    const AppConfig& config_;
};

}  // namespace scp
