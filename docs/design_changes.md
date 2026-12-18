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

## 9. Rules and pages added after the first build (18 December 2026)

These came from a review of a second project that implements the same Phase 1 requirements. What was
worth having was added here; every rule went into a model or a service, and every page is only a view.

### New rules

| Change | Now in | Reason | Tests |
|---|---|---|---|
| One stay per car: a car that is recorded as inside is refused at every entry gate (by plate, by permit QR code and by visitor QR code) until it leaves | `GateAccessService::openSessionOf`, `alreadyInsideReason`; `GateAccessService::handleVehicle`, `handleQrScan` | Before, the same plate could enter again and again without leaving. Each entry held another bay and made the reports count one car several times. The display now names the gate and the time of the entry that is still open. | `UC03_ACarAlreadyInsideCannotEnterAgainUntilItLeaves`, `UC03_1a_QrEntryIsRefusedOnceEveryCarOnThePermitIsInside`, `UC06_AVisitorCarStillInsideCannotEnterOnASecondPass` |
| A missed exit can be corrected: the manual override may name a plate, and then it also closes that car's open entry record | `GateAccessService::manualOverride(gateId, officer, reason, plateNumber)` | A real exit camera can miss a car. Without a correction the car would be locked out for ever. Only a Security Officer can do it and it is written to the audit trail. | `UC03_5a_OverrideForANamedCarCorrectsAMissedExit` |
| An offline gate cannot see the entry records, so it admits a listed plate as before, but still keeps only one open entry per car | `GateAccessService` offline branch | NFR3: the gate must keep working without the server. The record is kept consistent for when the link returns. | `UC03_3d_OfflineGateCannotSeeTheRecordSoItKeepsOneOpenEntry` |
| Removing a vehicle says what happens to its permits. A permit that covers only that car ends with it; a permit that still covers another car is kept; an unpaid request and its cash reservation are withdrawn; a car that is inside cannot be removed | `VehicleService::removeVehicle` (returns `VehicleRemoval`), `PermitService::permitsEndedByRemoving`, `releaseVehicle`, `DigitalPermit::endEarly`, `PaymentService::withdrawPendingCash` | A permit must always keep at least one vehicle (US-06), so the old code refused to remove the only car of a permit and the member was stuck with it. The team chose: remove the car and end the permit. Time already paid for is refunded only by the Finance Officer (UC-09). | `UC01_RemovingAVehicleEndsThePermitThatCoveredOnlyThatVehicle`, `UC01_RemovingAVehicleKeepsAPermitThatStillCoversAnotherCar`, `UC01_AVehicleRecordedInsideTheCampusCannotBeRemoved`, `UC01_RemovingAVehicleWithdrawsItsUnpaidPermitAndTheCashRequest` |
| The gate decision carries the bay it held, and a member can ask where a car is | `GateDecision::spot`, `ParkingSpaceService::spotHeldFor`, `ParkingLot::spotsPerRow` | UC-03 step 5 ("guide the driver to the spot") was only a sentence on the display. The model now gives the row and the place, and the views draw the way. | `FindMyCarKnowsTheBayHeldAtTheGate` |
| A visitor pass cannot start in the past (15 minutes of tolerance), and its contact and plate are checked | `VisitorPass::createRequest`, `AppConfig::visitorLateRequestMinutes` | Audit finding 9. | `Audit09_...` |
| A ticket needs a plate in the same format as a registered vehicle | `Violation`, `ViolationService::issueTicket`, `StringUtil` (`kPlateFormatMessage`) | Audit finding 10: any text of any length was accepted as a plate. | `Audit10_...` |
| Two accounts cannot have the same university ID | `Schema.cpp` (unique index on `users.member_id`) | Audit finding 12. The e-mail was already unique; the ID was not. | `Audit12_...` |

### The rule audit

Twelve weaknesses were found in the other project. Each was checked against this code. Nine could not
happen here because of how the model is built; three were real gaps and were closed. All twelve have a
test in `tests/unit/RuleAuditTests.cpp`, so none can come back unnoticed.

| No. | Weakness | Here | Test |
|---|---|---|---|
| 1 | An exit for a plate that never entered frees a space | Not possible: occupancy comes from the bay cameras, not from gate events (D7) | `Audit01_ExitOfACarThatNeverEnteredFreesNoSpace` |
| 2 | A permit is not tied to its zone; a permit can be requested for the visitor zone | Not possible: `DigitalPermit::validatePass` checks the zone, and the visitor zone sells no permits | `Audit02_APermitIsTiedToItsZoneAndTheVisitorZoneSellsNone` |
| 3 | A visitor QR code opens any gate | Not possible: `VisitorPass::validatePass` accepts visitor gates only | `Audit03_AVisitorPassOpensOnlyAVisitorGate` |
| 4 | A waived fine still counts as an earlier offence | Not possible: only tickets that still stand are counted as earlier offences | `Audit04_AWaivedTicketIsNotCountedAsAnEarlierOffence` |
| 5 | Repeat offences are counted per car, so a second car starts clean | Not possible: they are counted per owner | `Audit05_RepeatOffencesAreCountedPerOwnerAcrossAllTheirCars` |
| 6 | Receipt numbers start again from 1 | Not possible: the receipt number is the payment id given by the database, which is never reused | `Audit06_ReceiptNumbersAreNeverRepeated` |
| 7 | The log purge can be called without a permission check | Not possible: nobody can choose what is deleted. Housekeeping (by itself, or started from the simulator) applies `AccessLog::isEligibleForPurge` and nothing else | `Audit07_HousekeepingPurgesOnlyWhatTheRetentionRuleAllows` |
| 8 | The gate's "camera online" flag is never read | Not possible: an unreadable plate never opens the barrier; the gate asks for the QR code | `Audit08_TheGateNeverGrantsEntryOnAPlateItCouldNotRead` |
| 9 | A visitor pass accepts almost any contact, plate and start time | Partly true: a start time in the past was accepted. Fixed | `Audit09_AVisitorPassNeedsARealContactAValidPlateAndAVisitThatIsNotInThePast` |
| 10 | A ticket accepts any text as the plate | True. Fixed | `Audit10_ATicketNeedsAPlateInTheSameFormatAsARegisteredVehicle` |
| 11 | An appeal rejected late gives back a fine that is already overdue | Not possible: a rejected appeal starts a full new payment period | `Audit11_AnAppealRejectedLateGivesAFullNewPaymentPeriod` |
| 12 | Two accounts can have the same university ID | True for the ID (the e-mail was already unique). Fixed with a unique index | `Audit12_TwoAccountsCannotShareOneUniversityIdOrEmail` |

### New pages (views only)

| Page | Now in | Note |
|---|---|---|
| Welcome page for someone who is not signed in: what the system does, live lot numbers, prices, fines, who it is for | `AuthController::home`, `welcomeLots`; `src/views/LandingViews.cpp`; `web/static/landing.css`, `landing.js` | The controller reads the numbers from `ParkingSpaceService`, `AdminService` and `ViolationService`; the page contains no rule. A signed-in user is still sent to the home page of their role. |
| "Guide me to my bay" on the gate screen and "Find my car" under Vehicles | `views::bayGuide`, `views::findCarPage`, `VehicleController::find` | The drawing is made from the lot and the spot of the model. |
| A livelier gate screen: the car drives up, the camera reads the plate, the arm lifts or stays down | `src/views/GateViews.cpp`, `web/static/style.css` | Presentation only. With "reduce motion" switched on in the operating system the pages show the final state without moving. |
| Arabic mode | `web/static/i18n.js`, `web/static/i18n-ar.js`, `views::languageToggle` | The server always writes English. The browser rewrites the text and turns the layout right to left, so the second language cannot change a rule, a number or a test. |
| `5 - Reset the website.bat` | project root | Stops the program, deletes the data and starts again. There is no reset button inside the website, so a visitor cannot wipe the data. |
