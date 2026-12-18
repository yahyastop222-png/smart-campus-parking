# Design changes from Phase 2 to Phase 3

Phase 3 asked for a "refined design, taking the SOLID principles into account". This file lists
every change made to the Phase 2 class diagram (Section 11), where the changed part now lives in the
code, and the reason. The refined diagram itself is in
[refined_class_diagram.md](refined_class_diagram.md).

Nothing was removed without a replacement: every attribute and operation of the Phase 2 diagram
appears in the "Where each Phase 2 operation went" table at the end.

## Summary

| | Phase 2 | Phase 3 |
|---|---|---|
| Domain classes | 14 | 14 kept (one renamed) + `FinanceOfficer`, `Appeal`, `Refund`, `ViolationRule`, `Tariff`/`FeeSchedule`, `Notification`, `AuditLog`, `Money` |
| Where the use-case logic lives | Methods on `User` subclasses and on entities | Service classes, one per Phase 1 subsystem |
| Storage | Not shown | One repository interface per stored class, SQLite behind it |
| Devices and outside systems | Methods on `GateController` and `Payment` | Small interfaces with simulated implementations |
| Fixed sets of values | `String` | `enum class` |
| Money | `double` | `Money` (whole piasters) |
| State | `isActive`, `isOccupied` booleans | Status enums that follow STD-1, STD-2, STD-3 |

## 1. Single Responsibility Principle

*A class should have one reason to change.*

In Phase 2 the user subclasses carried whole use cases (`CampusMember.purchasePermit`,
`SecurityOfficer.issueViolation`, `ParkingAdmin.updateHourlyRate`), so a `CampusMember` would have
had to know about payments, lot capacity, fines and storage. The entities also did work that belongs
to other parts of the system (`Payment.processGatewayPayment` talked to the bank,
`Violation.calculateFine` knew the price list).

| Change | Now in | Reason |
|---|---|---|
| Use-case methods moved off the `User` subclasses into services | `src/services/` | A user object now only describes a person and their role. Each service changes for one reason: its own use case. |
| `User.login` and `logout` moved out | `AuthService::login`, `AuthController`, `SessionManager` in `src/http/HttpServer.h` | Checking a password and remembering who is signed in are not things a person "does to themselves"; they need the user store and the hasher. |
| `Payment.processGatewayPayment` and `issueRefund` moved out | `PaymentService::pay`, `PaymentService::refund` | A `Payment` is a record of what happened. Talking to the provider is a separate job with its own failure cases. `Payment` keeps the rules about itself (`complete`, `fail`, `refundableAmount`, `applyRefund`). |
| `Violation.calculateFine` moved out | `FinePolicy::fineFor` | The fine depends on the rulebook and on earlier offences, neither of which a single ticket knows. |
| `VisitorPass.calculateDurationFee` moved out | `FeeStrategy::calculate` | The pass records entry and exit; how time becomes money is a pricing decision. |
| `GateController` split into a data class and device interfaces | `Gate` (model), `PlateRecognizer`, `Barrier` (`src/services/Ports.h`), `GateAccessService` | One class was a database row, a camera, a QR scanner and a motor at once. |
| Storage separated from the classes | `src/repositories/` | Classes do not know they are stored in SQLite. |
| HTML separated from everything | `src/views/` | MVC: how a page looks changes for different reasons than a parking rule. |

## 2. Open/Closed Principle

*Open for extension, closed for modification: new behaviour should be a new class, not an edit.*

| Change | Now in | What can be added without editing existing code |
|---|---|---|
| Fee calculation became a family | `FeeStrategy` with `ProRataHourlyFee`, `GracePeriodFee`, `HostSponsoredFee` (`src/services/FeeStrategy.h`) | A new charging rule (for example a daily maximum) is a new class. `GracePeriodFee` wraps another strategy, so rules can be combined. |
| Fines became a policy | `FinePolicy` with `RulebookFinePolicy` and `RepeatOffenderFinePolicy` (`src/services/FinePolicy.h`) | A new adjustment (for example a student discount) is a new wrapper. Fine amounts themselves are data the admin edits. |
| Payment methods became processors | `PaymentProcessor` with `GatewayPaymentProcessor`, `CashPaymentProcessor` (`src/services/PaymentService.h`) | Adding cash did not change `PaymentService::pay`; a new method (for example a campus wallet) is a new processor. |
| "What happens after a payment" became listeners | `PaymentListener`, implemented by `PermitService`, `VisitorPassService`, `ViolationService` | A new kind of payable item registers its own listener. `PaymentService` is not edited. |
| Prices have effective dates | `Tariff`, `FeeSchedule` (`src/models/FeeSchedule.h`) | A special-event rate is a new row with a start and end time, not a code change (UC-08). |

## 3. Liskov Substitution Principle

*Anything that works with the parent type must work with every child.*

| Change | Now in | Reason |
|---|---|---|
| `validatePass()` returns a result object for both kinds of pass | `ParkingPass::validatePass(const PassCheckContext&)` returning `PassCheckResult` | Phase 2 had `validatePass() : boolean` with no inputs, so each subclass would have needed different extra information. Now both receive the same context (plate, zone, time, purpose) and both answer with valid/invalid and a reason. Neither throws. The gate and the patrol check loop over a list of `ParkingPass` without knowing which kind each one is. |
| The four user roles answer the same questions | `User::role`, `roleTitle`, `homePath`, `profileFacts` | The page layout and the profile page work with a `User` and never test the concrete class. |
| `Payable` has one contract | `Payable::amountDue`, `markPaid` | A permit, a visitor pass and a ticket can each be handed to `PaymentService::pay`. |

## 4. Interface Segregation Principle

*Many small interfaces are better than one large one; nobody should depend on methods they do not use.*

| Change | Now in | Reason |
|---|---|---|
| `GateController`'s five device methods became separate interfaces | `PlateRecognizer`, `Barrier` in `Ports.h` | `ViolationService` needs neither; `GateAccessService` needs both; a test can fake just the barrier. |
| One repository interface per stored class | `src/repositories/Repositories.h` (15 interfaces) | `VehicleService` receives the vehicle, permit and user repositories and cannot touch payments. One big "Database" interface would give every service access to everything. |
| Small single-purpose ports | `Clock`, `PasswordHasher`, `PaymentGateway`, `Notifier`, `AllowListSynchronizer`, `FileStorage` | Each has one to two methods. `PermitService` asks only for "re-sync the allow-lists", not for the whole gate service. |
| `Payable` | `src/models/Payable.h` | `PaymentService` sees six methods of a permit, not its whole interface. |

## 5. Dependency Inversion Principle

*High-level rules should depend on abstractions, not on details such as a database or a device.*

| Change | Now in | Reason |
|---|---|---|
| Services receive everything through their constructors as interfaces | every class in `src/services/` | `GateAccessService` does not contain the words SQLite, HTTP or "simulated". |
| One composition root | `Application` (`src/app/Application.cpp`) and `main.cpp` | The only place where concrete classes are created and connected. |
| Tests build the same system with fakes | `tests/support/TestSystem.h` | An in-memory database, a `FakeClock` and a `FakePaymentGateway` replace the real ones, so a "2 hours later" test runs in milliseconds and no test needs a browser. |
| Time is a dependency | `Clock` | No class calls the system clock directly, so expiry, grace period, overdue fines and the 30-day purge are all testable. |

## 6. Corrections that are not about SOLID

| Change | Now in | Reason |
|---|---|---|
| `GateController` renamed `Gate` | `src/models/Gate.h` | In MVC a "controller" handles user input. The MVC controller for the gate screen is `GateAccessController`. |
| `isActive` replaced by `PermitStatus`; `isOccupied` by `SpotStatus` | `src/models/Enums.h`, `DigitalPermit`, `ParkingSpot` | The Phase 2 state diagrams have six permit states and four spot states; a boolean can hold two. Illegal moves throw `InvalidStateTransitionError`. |
| Ticket states `UnderAppeal` and `Waived` added | `ViolationStatus`, `Violation::submitAppeal`, `acceptAppeal`, `rejectAppeal` | UC-04 and SD-6 describe appeals, but STD-3 had nowhere to put a ticket while it is being appealed or after the appeal succeeds. |
| `String` fields with fixed values became enums | `UserRole`, `MemberCategory`, `ZoneType`, `PermitPlan`, `PaymentMethod`, `PaymentStatus`, `ValidationMethod`, `GateDirection` and others | The compiler rejects a misspelt zone; a `String` would not. |
| `double` money became `Money` | `src/models/Money.h` | `double` cannot hold 0.10 exactly. `Money` stores whole piasters in a 64-bit integer. |
| `ParkingLot.availableSpots` is calculated, not stored | `ParkingLot::availableSpotsCount` | A stored counter can drift from the real spots. `updateOccupancy(delta)` is gone; the count is derived from the spots' statuses. |
| `ParkingLot.hourlyRate` moved to the price list | `Tariff`, `FeeSchedule` | UC-08 needs prices with start dates and a history; one number on the lot cannot do that. |
| `Vehicle.licenseNumber` removed | `CampusMember::licenseNumber` | A driving licence belongs to the person. Phase 2 had it in both places. |
| `AccessLog.linkedToViolation` is derived | `AccessLog::isLinkedToViolation` (true when a violation id is set) | A boolean next to a link can contradict it. |
| `Violation.appealReason` moved to its own class | `Appeal` | An appeal has its own status, reviewer, decision note and date. |
| Permit-to-vehicle link made explicit | `DigitalPermit::linkVehicle`, `unlinkVehicle`, `covers` | US-06 (second car on one permit). A permit always keeps at least one vehicle. |

## 7. Classes added

| Class | Why it was needed |
|---|---|
| `FinanceOfficer` | Actor of UC-09 (refunds); also confirms cash payments. |
| `Appeal` | UC-04 alternative flow and SD-6. |
| `Refund` | UC-09: partial and full refunds with a reason and an audit entry. |
| `ViolationRule` | The rulebook that FR6 and UC-07 refer to: a code, a title and a fine. |
| `Tariff`, `FeeSchedule` | UC-08: prices with effective dates, including special-event rates. |
| `Notification` | "Notify the owner" (UC-07) and "alert security" (UC-03) need somewhere to arrive: an in-app inbox. |
| `AuditLog` | UC-08 and UC-09 postconditions: who changed what and when. |
| `Money` | Exact amounts in EGP. |
| `Payable` | One interface for the three things that can be paid. |
| Service classes | The lifelines of SD-1 to SD-6 (GIVIAS, UPAM, PST, VPGen, VLog), which had no class in Section 11. |
| Repository interfaces | The PID lifeline (FR3): the database, reached only through these. |

## 8. Where each Phase 2 operation went

| Phase 2 | Phase 3 |
|---|---|
| `User.login` | `AuthService::login` |
| `User.logout` | `AuthController` (ends the session) |
| `User.updateProfile` | `User::updateProfile` (validation), called by `AuthService::updateProfile` |
| `CampusMember.registerVehicle` | `VehicleService::registerVehicle`, `Vehicle::registerNew` |
| `CampusMember.purchasePermit` | `PermitService::requestPermit`, then `PaymentService::pay` |
| `CampusMember.viewAvailableSpots` | `ParkingSpaceService::availability`, `reserveNearestSpot`, `reserveChosenSpot` |
| `CampusMember.appealViolation` | `ViolationService::submitAppeal`, `Violation::submitAppeal` |
| `SecurityOfficer.scanVehiclePlate`, `verifyPermitStatus` | `ViolationService::checkParkedVehicle` |
| `SecurityOfficer.issueViolation`, `attachEvidencePhoto` | `ViolationService::issueTicket`, `Violation::addPhotoEvidence` |
| `ParkingAdmin.updateHourlyRate` | `AdminService::addTariff` |
| `ParkingAdmin.updateLotCapacity` | `AdminService::updateLotCapacity`, `ParkingLot::changeCapacity` |
| `ParkingAdmin.reviewViolationAppeal` | `ViolationService::decideAppeal` |
| `ParkingAdmin.generateSystemReport` | `ReportService::generate`, `toCsv` |
| `ParkingPass.validatePass` | `ParkingPass::validatePass(context)` |
| `ParkingPass.generateQRCode` | The code text is created with the pass (`common/Token.h`); the picture is drawn by `views::qrPanel` |
| `ParkingPass.isExpired` | `ParkingPass::isExpired` |
| `DigitalPermit.renewPermit` | `DigitalPermit::requestRenewal`, `PermitService::requestRenewal` |
| `DigitalPermit.linkToVehicle` | `DigitalPermit::linkVehicle` |
| `VisitorPass.recordEntry`, `recordExit` | Same names on `VisitorPass` |
| `VisitorPass.calculateDurationFee` | `FeeStrategy::calculate`, chosen in `VisitorPassService::quoteExit` |
| `Vehicle.updateVehicleDetails` | `Vehicle::updateVehicleDetails` |
| `Vehicle.hasActiveViolations` | `ViolationService::outstandingForPlate` |
| `ParkingLot.getAvailableSpotsCount` | `ParkingLot::availableSpotsCount` |
| `ParkingLot.updateOccupancy` | `ParkingSpot::occupy`, `release` through `ParkingSpaceService::vehicleArrived`, `vehicleDeparted` |
| `ParkingLot.findClosestEmptySpot` | `ParkingLot::findClosestEmptySpot` |
| `ParkingSpot.setOccupied` | `ParkingSpot::reserve`, `occupy`, `release`, `takeOutOfService`, `returnToService` |
| `ParkingSpot.getLocationCoordinates` | `ParkingSpot` position, `ParkingLot::directionsTo` |
| `GateController.scanLicensePlate`, `detectCarFeatures` | `PlateRecognizer::recognize` |
| `GateController.scanQRCode` | `GateAccessService::handleQrScan` |
| `GateController.openBarrier` | `Barrier::open` |
| `GateController.syncOfflineWhitelist` | `Gate::syncOfflineAllowList`, `AllowListService::syncAllowLists` |
| `AccessLog.recordExit` | `AccessLog::recordExit` |
| `AccessLog.isEligibleFor30DayPurge` | `AccessLog::isEligibleForPurge`, used by `MaintenanceService::purgeOldAccessLogs` |
| `Violation.calculateFine` | `FinePolicy::fineFor` |
| `Violation.addPhotoEvidence` | `Violation::addPhotoEvidence` |
| `Violation.submitAppeal` | `Violation::submitAppeal` plus the `Appeal` class |
| `Payment.processGatewayPayment` | `PaymentService::pay`, `GatewayPaymentProcessor::process`, `Payment::complete` / `fail` |
| `Payment.issueRefund` | `PaymentService::refund`, `Payment::applyRefund` |
| `Payment.generateReceipt` | `Payment::generateReceipt` |
