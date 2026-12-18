# Design decisions

The Phase 2 diagrams were drawn by different people at different times, and in a few places they
disagree with each other or leave a number undefined. Code cannot be ambiguous, so each case had to
be settled. This file records what was chosen and why, so the choice can be defended in the
discussion.

## Part 1. Contradictions between Phase 2 artifacts

### D1. A vehicle with an unpaid ticket arrives at the gate

| | |
|---|---|
| The conflict | AT-08, UC-03 (flow 3b) and SD-1 say: let the vehicle in and alert security. AD-2 and STD-1 ("Violation Flagged" leads to Suspended, "Block Gate Access") say: block it. |
| Decision | Both, at different times. An unpaid ticket **always** raises a security alert at the gate and blocks buying or renewing a permit (UC-02 flow 4b). The permit becomes **Suspended**, and the gate then denies entry, only when the fine is **overdue** (14 days). Paying the fine reinstates the permit at once. |
| Why | Blocking a driver at the barrier for a ticket written an hour ago would cause queues and arguments at the gate; never blocking would make fines optional. The two diagrams describe two stages of the same story. |
| In the code | `GateAccessService::handleVehicle` (alert), `PermitService::refreshStatusesFor` (suspend when `Violation::isOverdue`), `PermitService::onPaymentCompleted` and `ViolationService::onPaymentCompleted` (reinstate) |
| Tests | `AT08_RepeatViolatorWarningAtGateEntry`, `STD1_OverdueFineSuspendsAndPayingItReinstates`, `UC02_4b_UnpaidFineBlocksPurchaseUntilItIsPaid` |

### D2. Who approves a permit request

| | |
|---|---|
| The conflict | SD-2 and the use case diagram show a Parking Admin decision. UC-02, AD-1 and AT-03 show the system validating automatically. |
| Decision | Automatic validation is the normal path: a valid request goes straight to **Pending Payment**. A request the system cannot clear on its own (a member asking for a zone outside their category, for example a student asking for the Staff zone) is **held** in Pending Validation for a Parking Admin to approve or reject with a reason. |
| Why | AT-03 requires the permit to become active right after payment with no human step. The admin decision in SD-2 still has a real job: the exceptions. |
| In the code | `PermitService::requestPermit`, `DigitalPermit::approve`, `holdForReview`, `reject`, `PermitService::approveHeldRequest`, `rejectHeldRequest` |
| Tests | `AT03_VehicleRegistrationAndPermitPurchase`, `UC02_RequestOutsideTheMembersZoneIsHeldForTheAdmin`, `UC02_AdminCanRejectAHeldRequestWithAReason` |

### D3. Cash payments and NFR4

| | |
|---|---|
| The conflict | AD-1 shows a cash branch and a "verify credit card" step. NFR4 says all transactions must be handled by external payment services and not by campus servers. |
| Decision | Card data never touches this program: the gateway stand-in receives only a token, and the database has no card column. **Cash is allowed for members only**, as a documented exception: the member reserves a cash payment, the item stays unpaid, and it is settled when a Finance Officer confirms the money was received. Visitors at the exit barrier can pay through the gateway only. |
| Why | The purpose of NFR4 is that the campus never holds card details, and cash has none. The team asked for cash (AD-1 shows it) and many students pay campus fees in cash. An unattended exit barrier cannot take cash, so the visitor flow stays gateway-only. |
| In the code | `PaymentProcessor`, `GatewayPaymentProcessor`, `CashPaymentProcessor`, `PaymentService::confirmCashPayment`, `cancelCashPayment`; the Cash desk page of the Finance Officer |
| Tests | `CashPaymentActivatesThePermitOnlyAfterFinanceConfirms`, `UC02_5a_DeclinedPaymentLeavesThePermitUnpaid` |
| To say in the discussion | "NFR4 is about not storing or processing card data, and we never do. Cash is a second `PaymentProcessor`; adding it did not change `PaymentService`, which is the Open/Closed Principle at work." |

### D4. Ticket states missing from STD-3

| | |
|---|---|
| The conflict | STD-3 has Detected, Dismissed, Unpaid and Paid. UC-04 and SD-6 let the owner appeal and the admin accept or reject. |
| Decision | Two states were added: **Under Appeal** (the due date is paused) and **Waived** (appeal accepted, nothing owed). A rejected appeal returns the ticket to Unpaid. |
| In the code | `ViolationStatus`, `Violation::submitAppeal`, `acceptAppeal`, `rejectAppeal`, the `Appeal` class |
| Tests | `FollowsStd3IncludingAppeals`, `UC04_AcceptedAppealWaivesTheFineAndRejectedAppealRestoresIt` |

### D5. Booleans in the class diagram, states in the state diagrams

| | |
|---|---|
| The conflict | Section 11 has `ParkingPass.isActive` and `ParkingSpot.isOccupied`. STD-1 has six permit states and STD-2 has four spot states. |
| Decision | Status enums that match the state diagrams. Every change goes through a named method that checks the current state first. |
| In the code | `PermitStatus`, `SpotStatus`, `DigitalPermit::requireStatus`, `ParkingSpot::changeStatus` |
| Tests | `FollowsTheHappyPathOfStd1`, `RefusesTransitionsTheStateDiagramDoesNotAllow`, `FollowsStd2` |

### D6. Sequence-diagram lifelines with no class

| | |
|---|---|
| The conflict | SD-1 to SD-6 send messages to GIVIAS, UPAM, PID, PST, VPGen and VLog. None of these is a class in Section 11. |
| Decision | They became the service layer, one class per subsystem, and PID became the repositories. |
| In the code | `GateAccessService`, `PermitService` / `VehicleService` / `AuthService`, the repository interfaces, `ParkingSpaceService`, `VisitorPassService`, `ViolationService` |

### D7. Reserved spots and vehicles that just drive in

| | |
|---|---|
| The conflict | STD-2 draws Available to Reserved to Occupied. AT-06 has a camera see a car take a free space with no reservation. |
| Decision | Both paths exist. A driver can hold a spot for 10 minutes (Available to Reserved), either the nearest one ("Hold the nearest spot") or one they click on the map; a camera arrival event may also move a spot straight from Available to Occupied. |
| In the code | `ParkingSpot::reserve`, `occupy`; `ParkingSpaceService::reserveNearestSpot`, `reserveChosenSpot`, `vehicleArrived`, `releaseExpiredReservations` |
| Tests | `AT06_RealTimeParkingSpaceTracking`, `FollowsStd2`, `MaintenanceReleasesExpiredReservationsAndExpiresUnusedPasses`, `UC03_DriverChoosesAFreeSpotAndKeepsOneHoldPerCar` |

## Part 2. Values that Phase 1 and 2 left open

All of these are in `src/config/AppConfig.h` or are data the Parking Admin can edit. The team
approved them before the build; the last two were added during the build and confirmed by the team on
18 December 2026.

| Value | Chosen | Source |
|---|---|---|
| Currency | EGP | Team |
| Permit prices | Weekly EGP 250, Monthly EGP 800, Annual EGP 4,000, same in every zone | Team set the annual price. On 18 December 2026 the team raised monthly from 300 to 800 and weekly from 100 to 250, so that each longer plan is the better deal for its length: a month of weekly permits costs about EGP 1,070 (more than monthly) and a year of monthly permits EGP 9,600 (more than annual). Checked by `UC02_AMonthOfWeeklyPermitsCostsMoreThanAMonthlyPermit` and `UC02_AnnualPermitCostsLessThanTwelveMonthlyPermits`. |
| Visitor rate | EGP 10 per hour, charged by the minute | Default accepted by the team; AT-05 only fixes "fee for the exact time parked" |
| Grace period | 15 minutes | Default accepted by the team (UC-06 flow 5a mentions a grace period without a length) |
| Vehicles per account | 3 | Default accepted by the team (UC-01 mentions a limit without a number) |
| Fines | No permit 200, wrong zone 150, expired pass 100, accessible-space misuse 500 (EGP) | Defaults accepted by the team |
| Fine due / suspension | 14 days | Default accepted by the team |
| Appeal window | 7 days | Default accepted by the team |
| Spot hold | 10 minutes | Default accepted by the team |
| Access-log retention | 30 days unless linked to a violation | Phase 1 constraint |
| Visitor pass start time | Now or later; up to 15 minutes in the past is tolerated (`visitorLateRequestMinutes`) | Added on 18 December 2026 after the rule audit: a pass could be requested for a time that had already passed. The tolerance covers a form that was opened a few minutes before it was sent. |
| Repeat-offender surcharge | +25% for each earlier confirmed ticket, at most +100% | Confirmed by the team on 18 December 2026. SD-5 says the fine takes earlier violations into account but gives no number. To switch it off, set `repeatOffenderSurchargePercent = 0` in `AppConfig.h`. |
| Permits sold per zone | Up to 200% of the zone's spaces | Not in Phase 2. UC-02 flow 4a needs some limit; permit holders are never all on campus at once, so selling exactly one permit per space would leave lots half empty. Confirmed by the team on 18 December 2026. Change `permitAllocationPercent`. |

## Part 3. Smaller choices

| Topic | Choice | Reason |
|---|---|---|
| Vehicle colour or model does not match the registered one (FR1) | Entry is allowed and Security is alerted | A wrong colour reading in bad light should not strand a permit holder; a cloned plate still gets noticed. |
| Where occupancy comes from (FR5) | From the bay cameras, not from counting cars at the gate. A granted entry only **holds** a suggested spot for 10 minutes (Reserved); the spot becomes Occupied when the camera reports a car in the bay, and the hold is released if no car arrives. | This is how Phase 1 describes PST, and it keeps the map correct when a driver ignores the suggested spot. In a demo, remember to select the bay in the simulator if you want the car to stay on the map. |
| Choosing a bay (FR5, added after the build at the team's request) | Members and visitors can click a free bay on the map or ask for the nearest one. Members choose only in the zones of their running permits, visitors only in the visitor lot while the pass can be used. One hold per car: choosing another bay moves the hold. A full lot or a bay that is no longer free is refused with a message. | Drivers know where they want to park (near their building); the nearest-spot button stays for those who do not care. Moving the hold instead of stacking holds stops one car from blocking several bays. |
| Offline gate (NFR3) | Entry by the gate's stored allow-list only; QR codes cannot be checked offline; exits are never blocked | The allow-list is all the gate has without the server. Trapping cars inside during an outage is worse than letting one leave. |
| Lot capacity lowered below the number of cars inside (UC-08 flow 5b) | The change is saved with a warning; nobody is removed; new entries are refused until enough cars leave | Follows the use case text. |
| Removing a vehicle | Allowed unless the car is inside the campus. A permit that covers only that car ends with it (the member is told before confirming and again afterwards); a permit that still covers another car is kept; an unpaid request and its cash reservation are withdrawn. Tickets stay on the account. Time already paid for is not returned automatically: the Finance Officer can refund it (UC-09). | Chosen by the team on 18 December 2026. Before, removal was refused while the car was the only one on a running permit, so a member who sold the car could not take it off the account. A permit still never exists without a vehicle: it ends instead. |
| One stay per car (UC-03) | A car that is recorded as inside is refused at every entry gate, by plate or by QR code, until it leaves. A Security Officer can correct a missed exit: a manual override that names the plate closes the open entry record. An offline gate cannot see the records, so it still admits a listed plate, and keeps one open entry per car. | Added on 18 December 2026. The same car could enter repeatedly without leaving, holding a new bay and adding a new visit to the reports each time. Exits are still never blocked. |
| University ID | Unique per account, like the e-mail address | Rule audit, 18 December 2026. Enforced by the database (unique index), so no code path can get round it. |
| Second language | Arabic, done in the browser only. The server writes English; `web/static/i18n.js` rewrites the text from a dictionary and turns the layout right to left. Data (plates, dates, amounts, codes) is not translated; typed text stays as typed; a sentence that is not in the dictionary stays in English. | Keeps the model, the services, the C++ views and every test free of a second language, so translation cannot change behaviour. The cost: a new sentence in a view needs a line in the dictionary. |
| Welcome page | A signed-out visitor who opens `/` gets a welcome page with live lot numbers; a signed-in user is sent to the home page of their role as before. | A first screen that explains the system. The numbers come from the same services the other pages use. |
| Resetting the data | Only from the computer that runs the program: `5 - Reset the website.bat` or `--reset`. No reset button in the pages. | Anyone on the same Wi-Fi can open the pages in `--lan` mode; they must not be able to delete the data. |
| Visitor pass | One entry and one exit; valid for 24 hours if unused | "One-time QR code" in FR4. |
| Access log | One row per visit (the exit time is written onto the entry row) and one row per denied attempt | Matches `AccessLog.entryTimestamp` / `exitTimestamp` in Section 11. |
| Passwords | Salted SHA-256, 2,000 rounds | Never stored as text (NFR4). A production system should use a dedicated password-hashing function such as Argon2 or bcrypt; SHA-256 was used so that the project has no extra dependency. |
| Web framework | None. Views are C++ functions that return HTML | Keeps the whole MVC visible in the project's own code. |
