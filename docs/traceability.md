# Traceability

Each requirement from Phase 1 and each use case from Phase 2, followed through to the code that
implements it and the automated test that checks it. Test names are exactly as they appear in the
test output (`scp_tests --gtest_list_tests`).

- Acceptance tests are in `tests/acceptance/AcceptanceTests.cpp` (suite `AcceptanceTest`).
- Other tests are in `tests/unit/ServiceTests.cpp` (suite `ServiceTest`) and
  `tests/unit/ModelTests.cpp` (one suite per class).
- "MT-xx" refers to a case in [manual_testing.md](manual_testing.md).

## Functional requirements

| Requirement | Use cases | Main classes and methods | Automated tests | Manual |
|---|---|---|---|---|
| **FR1 GIVIAS**: gate plate reading, vehicle recognition, allow or deny | UC-03 | `GateAccessService::handleVehicle`, `handleQrScan`, `manualOverride`; `PlateRecognizer`, `Barrier`; `Gate`; `AccessLog`; `GateAccessController` | `AT01_AutomaticGateEntryForRegisteredVehicle`, `AT02_UnreadablePlateFallsBackToQrCode`, `UC03_3c_DeniesUnknownVehiclesWrongZoneAndFullLots`, `UC03_ExitClosesTheSessionAndFreesTheSpot`, `UC03_3d_OfflineGateUsesItsBackupAllowList`, `UC03_5a_BarrierFaultAlertsSecurityAndOfficerCanOverride`, `FR1_FeatureMismatchAlertsSecurity`, `UC03_ACarAlreadyInsideCannotEnterAgainUntilItLeaves`, `UC03_5a_OverrideForANamedCarCorrectsAMissedExit` | MT-01, 02, 13, 14, 15, 27 |
| **FR2 UPAM**: accounts, vehicles, permits, appeals | UC-01, UC-02, UC-04 | `AuthService`, `VehicleService::registerVehicle`, `PermitService::requestPermit`, `requestRenewal`, `linkVehicle`; `DigitalPermit`; `PaymentService::pay` | `AT03_VehicleRegistrationAndPermitPurchase`, `LoginReturnsTheRightSubclassAndRejectsBadCredentials`, all `UC01_...` and `UC02_...` tests, `STD1_...` tests | MT-03, 09, 10, 11, 12, 24, 28 |
| **FR3 PID**: database of users, vehicles, permits, violations, logs | all | `src/repositories/Repositories.h` (15 interfaces), `src/repositories/sqlite/` | `AT04_ProfileDatabaseStorageAndUpdates`, `DataSurvivesClosingAndReopeningTheDatabaseFile` | MT-04 |
| **FR4 VPGen**: one-time visitor QR pass, fee by time parked | UC-05, UC-06 | `VisitorPassService::requestPass`, `recordEntry`, `quoteExit`, `completeExit`, `holdChosenSpot`, `holdNearestSpot`; `VisitorPass`; `FeeStrategy` family | `AT05_VisitorPassGenerationAndExitFee`, `UC05_3b_NoPassWhenVisitorParkingIsFull`, `UC05_VisitorChoosesASpotInTheVisitorLotWhileThePassIsValid`, `UC06_5a_ExitWithinGracePeriodOrWithSponsorIsFree`, `UC06_6a_DeclinedExitPaymentKeepsTheBarrierClosedAndAllowsRetry`, `StudentsCannotSponsorVisitors`, `VisitorPassTest.*`, `FeeStrategyTest.*` | MT-05, 17, 18, 19 |
| **FR5 PST**: live occupancy, nearest free spot or a spot the driver chooses | AD-3, SD-4 | `ParkingSpaceService::availability`, `reserveNearestSpot`, `reserveChosenSpot`, `vehicleArrived`, `vehicleDeparted`; `ParkingLot`, `ParkingSpot` | `AT06_RealTimeParkingSpaceTracking`, `ParkingSpotTest.FollowsStd2`, `ParkingLotTest.*`, `MaintenanceReleasesExpiredReservationsAndExpiresUnusedPasses`, `UC03_DriverChoosesAFreeSpotAndKeepsOneHoldPerCar` | MT-06 |
| **FR6 VLog**: officer checks a parked car, issues a ticket with photos | UC-07, UC-04 | `ViolationService::checkParkedVehicle`, `issueTicket`, `submitAppeal`, `decideAppeal`; `Violation`, `Appeal`, `ViolationRule`, `FinePolicy` | `AT07_SecurityPatrolCheckAndViolationLogging`, `AT08_RepeatViolatorWarningAtGateEntry`, `UC07_...` tests, `SD5_SecondOffenceCarriesTheRepeatSurcharge`, `UC04_AcceptedAppealWaivesTheFineAndRejectedAppealRestoresIt`, `ViolationTest.*`, `FinePolicyTest.*` | MT-07, 08, 16 |

## Non-functional requirements and constraints

| Requirement | How it is met in the prototype | Where | Tests |
|---|---|---|---|
| **NFR1**: gate decision within 2.0 s; occupancy update within 3.0 s | Each decision and each camera event is timed and the time is shown on screen. Typical value on a laptop: a few milliseconds. Hardware and network delay are outside a prototype. | `GateDecision::elapsedMs`, `OccupancyUpdate::elapsedMs`, limits in `AppConfig` | `AT01_...` and `AT06_...` assert the limits |
| **NFR2**: Android and iOS apps | One responsive web interface that works in a phone browser. Native apps were out of scope. | `web/static/style.css` | Manual: narrow-window check (screenshot `mobile.png`) |
| **NFR3**: offline alternative at the gate | Each gate stores an allow-list of plates with running permits, re-synced whenever permits change, and uses it when its link is down. | `Gate::syncOfflineAllowList`, `AllowListService`, `GateAccessService` | `UC03_3d_OfflineGateUsesItsBackupAllowList`; MT-14 |
| **NFR4**: security; payments only through external services | No card data exists anywhere in the program or database: the gateway receives a token. Passwords are salted hashes. Every page checks the signed-in role. Not done: encryption of the database file and HTTPS (see Known limits in the README). Cash for members is a documented exception (design_decisions.md, D3). | `PaymentGateway`, `GatewayPaymentProcessor`, `Sha256PasswordHasher`, `BaseController::requireRole`, `Schema.cpp` | `AT04_...` (the stored hash is not the password), `AT03_...` (no table has a card column), `UC09_...` (a refund sends only the original reference); MT-23 |
| **Constraint**: access logs purged after 30 days unless linked to a violation | Housekeeping deletes old log rows that have no ticket attached. | `AccessLog::isEligibleForPurge`, `MaintenanceService::purgeOldAccessLogs` | `AccessLogTest.PurgeRuleKeepsLogsLinkedToViolations`; MT-26 |

## User stories

| Story | Covered by |
|---|---|
| US-01 Register car | UC-01, `VehicleService::registerVehicle`, `AT03_...`, MT-03 |
| US-02 Buy permit | UC-02, `PermitService::requestPermit`, `AT03_...`, MT-03 |
| US-03 Find open spots | `ParkingSpaceService::availability`, `reserveNearestSpot`, `reserveChosenSpot`, the Parking map page (click a free bay), `AT06_...`, MT-06 |
| US-04 Pay or appeal tickets | UC-04, `ViolationService::submitAppeal`, `PaymentService::pay`, `UC04_...`, MT-16 |
| US-05 Automatic entry | UC-03, `GateAccessService::handleVehicle`, `AT01_...`, MT-01 |
| US-06 Add second car | `PermitService::linkVehicle`, `DigitalPermit::linkVehicle`, `DigitalPermitTest.LinksASecondVehicleAndKeepsAtLeastOne` |
| US-07 Get visitor pass | UC-05, `VisitorPassService::requestPass`, `AT05_...`, MT-05 |
| US-08 Pay on exit | UC-06, `VisitorPassService::quoteExit`, `completeExit`, `AT05_...`, MT-05 |
| US-09 Check cars with phone | UC-07, `ViolationService::checkParkedVehicle`, `AT07_...`, MT-07 |
| US-10 Issue digital tickets | UC-07, `ViolationService::issueTicket`, `AT07_...`, MT-07 |
| US-11 Change rules and prices | UC-08, `AdminService::addTariff`, `updateFineRule`, `updateLotCapacity`, `UC08_...`, MT-20, MT-21 |
| US-12 View reports | `ReportService::generate`, `toCsv`, `US12_ReportCountsEntriesRevenueAndTickets`, MT-25 |

## Use cases, flow by flow

| Use case and flow | Code | Test |
|---|---|---|
| **UC-01** main: register a vehicle | `VehicleService::registerVehicle`, `Vehicle::registerNew` | `AT03_...` |
| UC-01 4a invalid or duplicate plate | `isValidPlateFormat`, `DuplicatePlateError` | `UC01_RejectsDuplicatePlatesAndEnforcesTheVehicleLimit`, `VehicleTest.RegistrationRulesAndFeatureMatch`; MT-09 |
| UC-01 4b vehicle limit | `VehicleLimitExceededError`, `AppConfig::maxVehiclesPerAccount` | `UC01_RejectsDuplicatePlatesAndEnforcesTheVehicleLimit`; MT-09 |
| UC-01 4c missing document | `ValidationError` in `registerVehicle`; `LocalFileStorage` checks type and size | `UC01_4c_RegistrationNeedsTheVehicleDocument`; MT-10 |
| UC-01 remove a vehicle (added in Phase 3) | `VehicleService::removeVehicle` (returns `VehicleRemoval`), `PermitService::permitsEndedByRemoving`, `releaseVehicle`, `DigitalPermit::endEarly`, `PaymentService::withdrawPendingCash` | `UC01_RemovingAVehicleEndsThePermitThatCoveredOnlyThatVehicle`, `UC01_RemovingAVehicleKeepsAPermitThatStillCoversAnotherCar`, `UC01_AVehicleRecordedInsideTheCampusCannotBeRemoved`, `UC01_RemovingAVehicleWithdrawsItsUnpaidPermitAndTheCashRequest`; MT-28 |
| **UC-02** main: buy or renew a permit | `PermitService::requestPermit`, `requestRenewal`, `PaymentService::pay`, `PermitService::onPaymentCompleted` | `AT03_...`, `UC02_RenewalExtendsTheExpiryDate` |
| UC-02 4a zone at capacity | `CapacityError` with the alternatives from `offersFor` | `UC02_4a_ZoneAtCapacityOffersAlternatives` |
| UC-02 4b unpaid violation hold | `UnpaidViolationHoldError` | `UC02_4b_UnpaidFineBlocksPurchaseUntilItIsPaid`; MT-12 |
| UC-02 5a payment declined | `PaymentDeclinedError`; the permit stays Pending Payment | `UC02_5a_DeclinedPaymentLeavesThePermitUnpaid`; MT-11 |
| **UC-03** main: entry and exit by plate | `GateAccessService::handleVehicle` | `AT01_...`, `UC03_ExitClosesTheSessionAndFreesTheSpot` |
| UC-03 1a/3a unreadable plate, QR fallback | `GateOutcome::QrRequired`, `handleQrScan` | `AT02_...`; MT-02 |
| UC-03 3b open violation alert | `Notifier::notifyRole(SecurityOfficer, ...)` | `AT08_...`; MT-08 |
| UC-03 3c invalid permit or lot full | `GateOutcome::Denied` with a reason; denied attempt logged | `UC03_3c_DeniesUnknownVehiclesWrongZoneAndFullLots`; MT-13 |
| UC-03 3d offline fallback | `Gate::isOnAllowList` | `UC03_3d_OfflineGateUsesItsBackupAllowList`; MT-14 |
| UC-03 5a gate hardware fault | `Barrier::open` returns false; alert; `manualOverride` | `UC03_5a_BarrierFaultAlertsSecurityAndOfficerCanOverride`; MT-15 |
| UC-03 one stay per car (added in Phase 3) | `GateAccessService::openSessionOf`, `alreadyInsideReason`; entry denied while an entry record is open | `UC03_ACarAlreadyInsideCannotEnterAgainUntilItLeaves`, `UC03_1a_QrEntryIsRefusedOnceEveryCarOnThePermitIsInside`, `UC06_AVisitorCarStillInsideCannotEnterOnASecondPass`, `UC03_3d_OfflineGateCannotSeeTheRecordSoItKeepsOneOpenEntry`; MT-27 |
| UC-03 5a override that corrects a missed exit | `GateAccessService::manualOverride(gateId, officer, reason, plateNumber)` | `UC03_5a_OverrideForANamedCarCorrectsAMissedExit`; MT-27 |
| UC-03 step 5 guide the driver to the spot | `GateDecision::spot`, `ParkingSpaceService::spotHeldFor`, `ParkingLot::directionsTo`, `spotsPerRow`; drawn by `views::bayGuide` | `FindMyCarKnowsTheBayHeldAtTheGate`, `AT01_...` |
| **UC-04** main: view and pay a fine | `ViolationService::ticketsOf`, `PaymentService::pay`, `ViolationService::onPaymentCompleted` | `STD1_OverdueFineSuspendsAndPayingItReinstates` |
| UC-04 2a history only | Tickets page lists paid and waived tickets with no pay button | Manual |
| UC-04 3a dispute (appeal) | `ViolationService::submitAppeal`, `decideAppeal` | `UC04_AcceptedAppealWaivesTheFineAndRejectedAppealRestoresIt`, `ViolationTest.AppealWindowAndDismissal`; MT-16 |
| UC-04 5a payment declined | `PaymentDeclinedError`; ticket stays Unpaid | `UC02_5a_...` exercises the same `PaymentService::pay` path |
| **UC-05** main: request a visitor pass | `VisitorPassService::requestPass` | `AT05_...` |
| UC-05 3a invalid or missing information | `VisitorPass::createRequest` validation | `VisitorPassTest.ValidatesRequestFieldsAndZone`, `Audit09_AVisitorPassNeedsARealContactAValidPlateAndAVisitThatIsNotInThePast`; MT-17 |
| UC-05 3b visitor lots full | `CapacityError` | `UC05_3b_NoPassWhenVisitorParkingIsFull` |
| **UC-06** main: enter and exit with a pass | `GateAccessService::handleQrScan`, `VisitorPassService::recordEntry`, `quoteExit`, `completeExit` | `AT05_...` |
| UC-06 2a expired, used or invalid code | `VisitorPass::validatePass` | `VisitorPassTest.IsOneTimeUse`, `AT05_...`; MT-05 |
| UC-06 5a grace period or host-sponsored | `GracePeriodFee`, `HostSponsoredFee`, `VisitorPassService::sponsor` | `UC06_5a_ExitWithinGracePeriodOrWithSponsorIsFree`, `FeeStrategyTest.*`; MT-19 |
| UC-06 6a payment declined at exit | `GateOutcome::Denied`; pass stays Inside; retry allowed | `UC06_6a_DeclinedExitPaymentKeepsTheBarrierClosedAndAllowsRetry`; MT-18 |
| **UC-07** main: file a ticket | `ViolationService::checkParkedVehicle`, `issueTicket` | `AT07_...` |
| UC-07 3a vehicle has a valid permit or pass | `VehicleCheck` says valid; no ticket form is offered | `UC07_ParkedCheckTreatsPermitsAndVisitorPassesAlike` |
| UC-07 6a unregistered plate | Ticket stored against the plate; flagged at the gate | `UC07_6a_UnregisteredPlateIsTicketedAndFlaggedAtTheGate` |
| UC-07 plate on the ticket has the registered-plate format | `Violation`, `ViolationService::issueTicket`, `isValidPlateFormat` | `Audit10_ATicketNeedsAPlateInTheSameFormatAsARegisteredVehicle` |
| UC-07 6b network interruption on the phone | **Not implemented** (no separate phone app in the prototype) | None |
| **UC-08** main: update fees and capacity | `AdminService::addTariff`, `updateLotCapacity`, `updateFineRule`; `AuditService` | `UC08_NewTariffChangesTheNextFeeAndIsAudited`, `FeeScheduleTest.SpecialEventRateTakesOverAndEndsByItself` |
| UC-08 5a invalid input | `ValidationError`; nothing changes | `UC08_5a_InvalidInputIsRejectedAndNothingChanges`; MT-20 |
| UC-08 5b capacity below occupancy | `CapacityChange::warning`; entries refused until cars leave | `UC08_5b_CapacityBelowOccupancyWarnsAndBlocksEntries`, `ParkingLotTest.CapacityBelowOccupancyBlocksNewEntriesWithoutRemovingCars`; MT-21 |
| **UC-09** main: refund | `PaymentService::refund`, `Payment::applyRefund`, `Refund` | `UC09_RefundsArePartialOrFullAuditedAndNeverExcessive` |
| UC-09 3a excessive or duplicate refund | `RefundError` | Same test, `PaymentTest.RefundsNeverExceedWhatWasPaid`; MT-22 |
| UC-09 6a gateway fails the refund | Balance unchanged; audit entry and alert "Refund failed, retry needed" | Same test |

## Acceptance tests (Phase 2, Section 10)

All eight are automated, which is more than the three the bonus asks for.

| ID | Requirement | Automated test | Manual case |
|---|---|---|---|
| AT-01 | FR1 | `AcceptanceTest.AT01_AutomaticGateEntryForRegisteredVehicle` | MT-01 |
| AT-02 | FR1 | `AcceptanceTest.AT02_UnreadablePlateFallsBackToQrCode` | MT-02 |
| AT-03 | FR2 | `AcceptanceTest.AT03_VehicleRegistrationAndPermitPurchase` | MT-03 |
| AT-04 | FR3 | `AcceptanceTest.AT04_ProfileDatabaseStorageAndUpdates` | MT-04 |
| AT-05 | FR4 | `AcceptanceTest.AT05_VisitorPassGenerationAndExitFee` | MT-05 |
| AT-06 | FR5 | `AcceptanceTest.AT06_RealTimeParkingSpaceTracking` | MT-06 |
| AT-07 | FR6 | `AcceptanceTest.AT07_SecurityPatrolCheckAndViolationLogging` | MT-07 |
| AT-08 | FR6 | `AcceptanceTest.AT08_RepeatViolatorWarningAtGateEntry` | MT-08 |

## State diagrams

| Diagram | Class | Tests |
|---|---|---|
| STD-1 Parking Permit | `DigitalPermit` with `PermitStatus` | `DigitalPermitTest.FollowsTheHappyPathOfStd1`, `RefusesTransitionsTheStateDiagramDoesNotAllow`, `STD1_PermitExpiresAtItsEndDate`, `STD1_OverdueFineSuspendsAndPayingItReinstates` |
| STD-2 Parking Spot | `ParkingSpot` with `SpotStatus` | `ParkingSpotTest.FollowsStd2` |
| STD-3 Violation Ticket | `Violation` with `ViolationStatus` | `ViolationTest.FollowsStd3IncludingAppeals`, `AppealWindowAndDismissal` |

## Rule audit (18 December 2026)

Twelve rule weaknesses found in a second project with the same requirements were checked against this
code. Each has a test named `Audit01_...` to `Audit12_...` in `tests/unit/RuleAuditTests.cpp`; the
list, with what was already impossible here and what was fixed, is in section 9 of
[design_changes.md](design_changes.md).

## Pages with no rule of their own

The welcome page, "Guide me to my bay", "Find my car", the gate animation and Arabic mode only show
what the services already decide, so they have no automated test of their own. They are covered by
manual cases MT-27 to MT-29 and by the browser scripts in `tools/browser-tests/`.
