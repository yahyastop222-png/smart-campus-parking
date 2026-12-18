#include "app/Application.h"

#include <memory>

#include "services/FinePolicy.h"

namespace scp {

namespace {

/// The fine rule in force: the rulebook amount plus a surcharge for repeat offenders (SD-5).
std::unique_ptr<FinePolicy> makeFinePolicy(const AppConfig& config) {
    return std::make_unique<RepeatOffenderFinePolicy>(std::make_unique<RulebookFinePolicy>(),
                                                      config.repeatOffenderSurchargePercent,
                                                      config.repeatOffenderSurchargeCapPercent);
}

}  // namespace

Application::Application(const std::string& databasePath, const ExternalSystems& external, const AppConfig& config)
    : config_(config),
      external_(external),
      database_(databasePath),
      users_(database_),
      vehicles_(database_),
      permits_(database_),
      visitorPasses_(database_),
      lots_(database_),
      gates_(database_),
      accessLogs_(database_),
      violations_(database_),
      appeals_(database_),
      payments_(database_),
      rules_(database_),
      tariffs_(database_),
      notifications_(database_),
      auditLogs_(database_),
      settings_(database_),
      notificationService_(notifications_, external_.clock),
      auditService_(auditLogs_, external_.clock),
      allowListService_(gates_, lots_, permits_),
      auth_(users_, external_.passwordHasher),
      parkingService_(lots_, external_.clock, config_),
      paymentService_(payments_, external_.paymentGateway, notificationService_, auditService_, external_.clock),
      permitService_(permits_, vehicles_, users_, violations_, tariffs_, parkingService_, paymentService_,
                     notificationService_, allowListService_, auditService_, external_.clock, config_),
      vehicleService_(vehicles_, users_, accessLogs_, permitService_, external_.clock, config_),
      visitorPassService_(visitorPasses_, users_, tariffs_, parkingService_, paymentService_, notificationService_,
                          external_.clock, config_),
      violationService_(violations_, appeals_, rules_, vehicles_, permits_, visitorPasses_, users_, accessLogs_, lots_,
                        makeFinePolicy(config_), notificationService_, auditService_, external_.clock, config_),
      gateService_(gates_, lots_, vehicles_, permits_, users_, accessLogs_, permitService_, visitorPassService_,
                   violationService_, parkingService_, external_.plateRecognizer, external_.barrier,
                   notificationService_, auditService_, external_.clock, config_),
      adminService_(tariffs_, rules_, lots_, parkingService_, auditService_, external_.clock),
      reportService_(accessLogs_, payments_, violations_, permits_, parkingService_),
      maintenanceService_(accessLogs_, permitService_, visitorPassService_, parkingService_, external_.clock, config_) {
    // No repository or service touches the database in its constructor, so creating
    // the tables here, before the first real use, is early enough.
    createSchema(database_);

    // The two ways of paying (Strategy). Adding a third is one more line here.
    paymentService_.addProcessor(std::make_unique<GatewayPaymentProcessor>(external_.paymentGateway));
    paymentService_.addProcessor(std::make_unique<CashPaymentProcessor>());

    // Who reacts when a payment completes (Observer). ViolationService is first
    // so that a ticket is already marked Paid when PermitService checks whether
    // a suspended permit can be reinstated.
    paymentService_.addListener(violationService_);
    paymentService_.addListener(visitorPassService_);
    paymentService_.addListener(permitService_);
}

}  // namespace scp
