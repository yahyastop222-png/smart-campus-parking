# Discussion guide

Study notes for the Phase 3 discussion. Each section follows one line of the grading sheet and points
to real files, so that when the examiner says "show me", you know which file to open.

A good habit for every answer: **say the idea in one sentence, then open the file that proves it.**

## Contents

1. [The project in one minute](#1-the-project-in-one-minute)
2. [MVC architecture](#2-mvc-architecture-20-points-with-oop)
3. [The four OOP principles](#3-the-four-oop-principles)
4. [The five SOLID principles](#4-the-five-solid-principles)
5. [Design patterns used](#5-design-patterns-used)
6. [Core features](#6-core-features-15-points)
7. [Data management](#7-data-management-5-points)
8. [Testing](#8-testing)
9. [Code quality](#9-code-quality-10-points)
10. [What is simulated, and why that is acceptable](#10-what-is-simulated-and-why-that-is-acceptable)
11. [Likely questions and short answers](#11-likely-questions-and-short-answers)
12. [Who should know what](#12-who-should-know-what)

## 1. The project in one minute

"It is a working prototype of our Smart Campus Parking system. It is written in C++17 with an MVC
architecture. The model is our Phase 2 class diagram refined with SOLID; data is stored in a SQLite
database file; the interface is a set of web pages served by the program itself, so it runs in any
browser. Cameras, barriers and the payment provider are simulated behind interfaces. All eight
acceptance tests from Phase 2 are automated with GoogleTest, and there are 97 automated tests in
total."

Numbers worth remembering: about 16,600 lines of program code (C++, style sheets and scripts) and
2,100 lines of tests, 97 tests, 12
controllers, 11 service classes, 15 repository interfaces, 4 user roles, 20 database tables.

## 2. MVC architecture (20 points, with OOP)

**The idea.** MVC splits a program into three parts so that each can change without breaking the
others:

| Part | Its job | In this project |
|---|---|---|
| **Model** | The data and the rules | `src/models/` (classes), `src/services/` (use cases), `src/repositories/` (storage) |
| **View** | What the user sees | `src/views/`: functions that take plain data and return HTML |
| **Controller** | Receives the user's action, asks the model, picks a view | `src/controllers/`: 12 classes derived from `BaseController` |

**One request, start to finish** (a student asks for a permit):

1. The browser sends `POST /member/permits`.
2. `HttpServer` (`src/http/`) hands it to the `Router`, which finds the handler registered by
   `PermitController::registerRoutes`.
3. The controller calls `requireRole(context, UserRole::CampusMember)`, reads the form fields and
   calls **one** model method: `app_.permits().requestPermit(...)`.
4. `PermitService` applies the rules (eligibility, unpaid-fine hold, capacity), creates a
   `DigitalPermit` and saves it through `PermitRepository`.
5. The controller redirects to the payment page; there a view function builds the HTML.

**How to prove the separation is real:**

- The automated tests run every use case with **no controller, no view and no web server**
  (`tests/support/TestSystem.h` builds only the model). If rules lived in controllers, that would be
  impossible.
- `CMakeLists.txt` builds the model as its own library, `scp_core`, and the web part as `scp_web`.
  The test program links only `scp_core`.
- Search `src/views/` and `src/controllers/` for SQL or for fine amounts: there are none.

**If asked "why are services part of the Model?"** In MVC the model is not just data classes; it is
everything that would still be true if the user interface were replaced. Our services are the Phase 2
subsystems (GIVIAS, UPAM, PST, VPGen, VLog) and they would be identical behind a mobile app.

**If asked "why no framework?"** So that the whole MVC is visible in our own code. The only web
library is cpp-httplib, used in one file (`src/http/HttpServer.cpp`).

## 3. The four OOP principles

### Encapsulation

*Data is private and can only be changed through methods that keep it valid.*

- Open `src/models/DigitalPermit.h`: every field is private (`status_`, `amountDue_`, ...). There is
  no `setStatus`. The status changes only through `approve`, `reject`, `suspend`, `reinstate`,
  `expire`, and each one first calls `requireStatus(...)`, which throws
  `InvalidStateTransitionError` if the state diagram does not allow the move.
- `ParkingSpot`: `reserve`, `occupy`, `release` guard STD-2 the same way.
- `Money` (`src/models/Money.h`) hides that amounts are stored as whole piasters.
- Test that proves it: `DigitalPermitTest.RefusesTransitionsTheStateDiagramDoesNotAllow`.

### Inheritance

*A class takes over the data and behaviour of a more general class.*

- `User` is the parent of `CampusMember`, `SecurityOfficer`, `ParkingAdmin`, `FinanceOfficer`. The
  shared part (name, e-mail, phone, password hash, `updateProfile`) is written once in `User`.
- `ParkingPass` is the parent of `DigitalPermit` and `VisitorPass` (id, QR code, issue and expiry
  date, `isExpired`).
- `BaseController` is the parent of the 12 controllers (`requireUser`, `requireRole`, `page`,
  `attempt`).

### Polymorphism

*The same call does different things depending on the real type of the object, and the caller does
not need to know which type it has.*

The three best examples, in the order to show them:

1. **`ParkingPass::validatePass`**. `GateAccessService.cpp` contains
   `return pass.validatePass(context);` and `ViolationService::checkParkedVehicle` loops over a
   `std::vector<std::unique_ptr<ParkingPass>>`. A `DigitalPermit` checks status, zone, plate and
   dates; a `VisitorPass` checks one-time use. The callers contain no `if (type == ...)`.
   Test: `UC07_ParkedCheckTreatsPermitsAndVisitorPassesAlike`.
2. **`Payable`**. `PaymentService::pay(const Payable& item, ...)` works for a permit, a visitor pass
   and a ticket. It asks `item.amountDue()` and never asks what the item is.
3. **`User::role()`, `roleTitle()`, `homePath()`, `profileFacts()`**. After login the program sends
   each user to `user.homePath()`; the profile page prints `user.profileFacts()`. Test:
   `UserTest.EachSubclassAnswersTheAbstractQuestionsItsOwnWay`.

Also polymorphic: `FeeStrategy::calculate`, `FinePolicy::fineFor`, `PaymentProcessor::process`,
`BaseController::registerRoutes`, every repository and every device interface.

### Abstraction

*Show what something does and hide how.*

- **Abstract classes:** `User` and `ParkingPass` have pure virtual functions (`= 0`), so they cannot
  be created on their own. There is no such thing as "just a user".
- **Interfaces:** `src/services/Ports.h` has `Clock`, `PaymentGateway`, `PlateRecognizer`,
  `Barrier`, `Notifier`, `PasswordHasher`, `AllowListSynchronizer`, `FileStorage`.
  `GateAccessService` knows it can call `barrier.open(gateId)`; it does not know whether a motor or
  a simulation answers.
- **Repositories:** `PermitRepository` says *what* can be stored and found; `SqlitePermitRepository`
  says *how*.

## 4. The five SOLID principles

The full list of changes is in [design_changes.md](design_changes.md). The shortest convincing
example of each:

| Principle | One sentence | Show this |
|---|---|---|
| **S** Single Responsibility | One class, one reason to change. | Phase 2 had `Violation.calculateFine()`. Now `Violation` only holds the ticket and its states; the amount comes from `FinePolicy` (`src/services/FinePolicy.h`). Changing fine rules no longer touches `Violation`. |
| **O** Open/Closed | Add behaviour by adding a class, not by editing one. | Cash was added as `CashPaymentProcessor`. `PaymentService::pay` was not edited: it looks up the processor for the chosen method. |
| **L** Liskov Substitution | A child must be usable wherever the parent is expected. | `validatePass` returns a `PassCheckResult` for both passes and neither throws, so the gate treats them the same. |
| **I** Interface Segregation | Small, focused interfaces. | Phase 2 `GateController` had camera, QR, barrier and allow-list methods in one class. Now `PlateRecognizer` and `Barrier` are separate, and there is one repository interface per stored class instead of one big database class. |
| **D** Dependency Inversion | Rules depend on interfaces; details plug in from outside. | Constructor of `GateAccessService` (`src/services/GateAccessService.h`): it receives repositories, `PlateRecognizer`, `Barrier`, `Notifier`, `Clock` as references to interfaces. `Application.cpp` plugs in the real ones; `TestSystem.h` plugs in fakes. |

**If asked "where did you violate SOLID?"** (a fair question; have an honest answer):
`GateAccessService` is the largest service because entering a gate touches permits, visitor passes,
violations and spots. We kept it as one class because it matches one use case (UC-03) and one
sequence diagram (SD-1), and splitting it further would have scattered a single flow over several
files. Also, services use each other directly (the gate calls `ParkingSpaceService`) rather than
through interfaces; we only put interfaces where something really has two implementations (real and
simulated, or real and test fake).

## 5. Design patterns used

Only patterns that solve a problem we really had:

| Pattern | Where | Problem it solves |
|---|---|---|
| **Repository** | `src/repositories/` | Rules do not know about SQL. The tests use the same repositories with an in-memory database. |
| **Strategy** | `FeeStrategy`, `PaymentProcessor`, `FinePolicy` | Several interchangeable ways to do one job (charge, pay, fine). |
| **Decorator** | `GracePeriodFee` wraps another `FeeStrategy`; `RepeatOffenderFinePolicy` wraps another `FinePolicy` | Add a rule on top of an existing one without changing it. |
| **Observer** | `PaymentListener` | `PaymentService` announces "this payment completed"; permit, visitor and violation services each react. The payment code does not know them. |
| **Adapter** | `HttpServer` around cpp-httplib; `Database`/`Statement` around the SQLite C functions; the simulated devices | The rest of the code sees our own small interface, not the library's. |
| **Dependency Injection / Composition Root** | `Application` | One place creates and connects every object. |
| **State (as guarded enums)** | `DigitalPermit`, `ParkingSpot`, `Violation` | Each class refuses moves that its state diagram does not have. |
| **Value Object** | `Money` | An amount with no identity; cannot be created from an invalid number. |
| **Post/Redirect/Get** | every form in the controllers (`done(...)`) | Refreshing the page after a form never repeats the action (no double payment). |

## 6. Core features (15 points)

The grading sheet names four: accounts, permits, space allocation and status, violations and fines.

| Feature | What to show | Service | Phase 2 |
|---|---|---|---|
| **Managing user accounts** | Sign in as each role (each lands on a different page); edit profile; change password; register a vehicle with a document; remove a vehicle (a permit that covers only that car ends with it) | `AuthService`, `VehicleService` | UC-01, AT-04 |
| **Permits** | Request, pay (gateway or cash), QR code, renew, link a second car; expiry; suspension when a fine is overdue | `PermitService`, `PaymentService` | UC-02, STD-1, AT-03 |
| **Space allocation and status** | Live free counts; click a free bay or "Hold the nearest spot"; a camera event changes the map within seconds; out of service; "Guide me to my bay" at the gate and "Find my car" under Vehicles | `ParkingSpaceService` | STD-2, AD-3, AT-06 |
| **Violations and fines** | Officer checks a plate, issues a ticket with a photo; fine from the rulebook; owner pays or appeals; admin decides | `ViolationService`, `FinePolicy` | UC-07, UC-04, STD-3, AT-07, AT-08 |

Beyond the four: gate entry and exit with QR and offline fallback (UC-03), one stay per car (a car
that is inside cannot enter again until it leaves), visitor passes with fee by time (UC-05, UC-06),
prices and capacity (UC-08), refunds (UC-09), reports (US-12), notifications, audit trail, 30-day log
purge, a welcome page for people who are not signed in, and an Arabic mode.

## 7. Data management (5 points)

- **Where:** a SQLite database file, `data/parking.db`, created on first run. Uploaded documents and
  photos go to `data/uploads/`.
- **How:** only through the repository classes in `src/repositories/sqlite/`. The table definitions
  are in `Schema.cpp` (20 tables).
- **Why SQLite and not JSON/CSV:** real tables with keys, transactions (a lot and its spots are saved
  together or not at all), and queries such as "open tickets for this plate" without loading
  everything into memory. It is still a single file with no server to install.
- **Objects and rows:** a repository reads a row into a small record struct and builds the object
  from it (for example `DigitalPermitRecord` to `DigitalPermit`); saving goes the other way. The
  model classes themselves contain no SQL.
- **Safety:** every query uses bound parameters (`Statement::bindText` and friends), never text glued
  into SQL, so a plate such as `'; DROP TABLE` is just a strange plate. Passwords are salted hashes.
  No table has a card column (checked by `AT03_...`).
- **Proof that data persists:** test `DataSurvivesClosingAndReopeningTheDatabaseFile`, and manual
  case MT-04 (restart the program).

## 8. Testing

**Manual testing** (required): 29 cases in [manual_testing.md](manual_testing.md), one per acceptance
test plus the main exception flows and the later additions, each with steps, expected and actual
result.

**Automated testing** (bonus, +10): the sheet asks for at least 3 acceptance tests with a standard
framework. We automated **all 8** with **GoogleTest**, the standard C++ framework, plus 89 more.

| File | Count | Purpose |
|---|---|---|
| `tests/acceptance/AcceptanceTests.cpp` | 8 | AT-01 to AT-08, each with the acceptance criteria quoted in a comment |
| `tests/unit/ModelTests.cpp` | 25 | One class at a time: state diagrams, money, validation, password hashing |
| `tests/unit/ServiceTests.cpp` | 52 | Fee strategies, fine policy, and the use-case exception flows through the services, including one stay per car and removing a vehicle |
| `tests/unit/RuleAuditTests.cpp` | 12 | One test for each weakness found in a review of a similar system (list in design_changes.md, section 9) |

**How a test is built** (open `tests/support/TestSystem.h`):

- a **real** model and services, exactly as in the program;
- an **in-memory** SQLite database, so every test starts empty and leaves nothing behind;
- a **`FakeClock`**, so "two hours later" or "31 days later" is one line and takes no time;
- a **`FakePaymentGateway`** that approves one token and declines another, and remembers what it was
  asked, so a test can check that only an amount and a token were sent.

This is the Dependency Inversion Principle paying off: because services depend on interfaces, the
tests can replace the clock and the bank.

**If asked "is that a unit test or an acceptance test?"** An acceptance test checks a whole user
scenario against the customer's criteria (for example AT-05: get a pass, enter, wait two hours, pay
EGP 20, exit, pass no longer works). A unit test checks one class in isolation (for example
`ParkingSpotTest.FollowsStd2`).

**If asked about NFR1 timing:** AT-01 and AT-06 assert that the *software* decision takes less than
2.0 s and 3.0 s. They cannot measure a real camera or barrier; we say so in the test comments.

## 9. Code quality (10 points)

What to point at:

- **Names say what things are:** `requestPermit`, `findClosestEmptySpot`, `isEligibleForPurge`,
  `UnpaidViolationHoldError`. No abbreviations.
- **One formatting style** everywhere, enforced by `.clang-format`.
- **No magic numbers:** every limit is a named field of `AppConfig` (`src/config/AppConfig.h`).
- **Errors are typed:** `src/common/Errors.h` defines one exception per kind of failure, and the
  message is written for the user ("You can register at most 3 vehicles per account.").
- **Comments explain why,** and link the code to Phase 2: for example `// UC-09 3a` next to the line
  that implements that flow.
- **No warnings** with GCC (`-Wall -Wextra -Wpedantic -Wconversion -Wshadow`) or Clang.
- **Small files with one job:** one header per model class; views split by area.
- **Continuous integration:** `.github/workflows/build.yml` builds and tests on Windows and Linux at
  every push.

## 10. What is simulated, and why that is acceptable

A course prototype cannot include number-plate cameras, barrier motors or a bank contract. What
matters for software engineering is that the **boundary is designed properly**: each outside system
is an interface (`Ports.h`), the simulated version is one small class (`src/adapters/`), and a real
one could replace it without changing a single rule. The full table is in the README under
"Simulated in this prototype".

## 11. Likely questions and short answers

**Q1. Why C++?**
The team knows it best, and it shows OOP features explicitly: `virtual`, `= 0`, `override`,
`private`, constructors that enforce validity.

**Q2. Where exactly is the class diagram implemented?**
`src/models/`. One header per class, same names as Section 11, except `GateController`, which is
`Gate`.

**Q3. Why did you rename `GateController`?**
In MVC, "controller" means the class that handles user input. Our MVC controller for the gate screen
is `GateAccessController`; the gate device record is `Gate`.

**Q4. Why do services exist if the class diagram did not have them?**
The sequence diagrams did: their lifelines are GIVIAS, UPAM, PID, PST, VPGen, VLog. Those are our
services and repositories. Putting use cases on `CampusMember` would break Single Responsibility.

**Q5. Show me polymorphism in one line.**
`src/services/GateAccessService.cpp`: `return pass.validatePass(context);`

**Q6. What happens when the same plate has both a permit and a visitor pass?**
`ViolationService::checkParkedVehicle` collects every `ParkingPass` for the plate and asks each to
validate; the vehicle is fine if any one is valid.

**Q7. How do you stop an invalid state, such as activating a rejected permit?**
The model methods check the current state and throw `InvalidStateTransitionError`. There are no
public setters for status.

**Q8. How are payments secure?**
The program never sees a card. `PaymentGateway::charge` takes an amount and a token; the database has
no card column; a test fails if one is ever added. NFR4.

**Q9. Then why is there cash?**
It is a second `PaymentProcessor`, added for members because AD-1 shows a cash branch. It does not
weaken NFR4 because cash involves no card data. The item stays unpaid until a Finance Officer
confirms. Visitors at the exit can only use the gateway.

**Q10. What happens when the server is down?**
Each `Gate` keeps a list of plates with running permits. When its link is down it admits only plates
on that list, and never blocks an exit. NFR3, test `UC03_3d_...`.

**Q11. A ticketed driver arrives at the gate. Blocked or not?**
Not at first: security is alerted (AT-08). If the fine becomes overdue (14 days) the permit is
suspended and the gate denies entry until it is paid (STD-1). Phase 2 had both behaviours in
different diagrams; we made them two stages. See design_decisions.md, D1.

**Q12. How is the visitor fee calculated?**
`VisitorPassService::quoteExit` picks a `FeeStrategy`: free if a faculty or staff host sponsored the
pass; otherwise free within the 15-minute grace period, and after that the exact minutes at the
hourly rate in force. Two hours at EGP 10 is EGP 20.

**Q13. How does the admin change a price without breaking old payments?**
Prices are `Tariff` rows with a start time (and optional end). A new price is a new row; old
payments keep the amount they were charged. A special-event rate ends by itself.

**Q14. What if two people use it at once?**
The prototype handles one request at a time (a single lock in `HttpServer`), so two actions can never
interleave. A production system would use database transactions per request instead.

**Q15. How would you add a new role, for example a Dean?**
Add a class derived from `User` implementing the four pure virtual functions, a value in `UserRole`,
a row in the menu table in `Layout.cpp`, and a controller for its pages. Nothing existing changes
except the factory that builds users from database rows.

**Q16. How would you add a new payment method?**
Write a class derived from `PaymentProcessor` and register it in `Application.cpp`.

**Q17. How would you replace SQLite with MySQL?**
Write new classes implementing the 15 repository interfaces and create those in `Application`
instead. Models, services, controllers and views do not change.

**Q18. How would you connect a real camera?**
Write a class implementing `PlateRecognizer::recognize` that calls the camera vendor's software, and
pass it in `main.cpp` instead of `SimulatedPlateRecognizer`.

**Q19. What does the QR code contain?**
A prefix (`DP-` for a permit, `VP-` for a visitor pass) followed by 20 random hexadecimal characters.
It holds no personal data; it is only a key that the server looks up.

**Q20. What is not finished?**
Encryption of the database file and HTTPS; native phone apps (we have a responsive web page); the
offline ticket queue on the officer's phone (UC-07 6b). All listed in the README under Known limits.

**Q21. What was the hardest part?**
Reconciling the Phase 2 diagrams that disagreed with each other (seven cases, in
design_decisions.md). Writing code forced us to choose.

**Q22. How did you divide the work?**
Answer truthfully from your own commit history; see section 12 for the areas.

**Q23. What stops the same car from entering twice?**
`GateAccessService` looks for an entry record of that plate with no exit time
(`openSessionOf`). If there is one, entry is denied and the display says through which gate and when
the car came in. This holds for the plate, the permit QR code and a visitor QR code. Exits are never
blocked. If an exit camera really missed a car, a Security Officer opens the gate by hand and names
the plate; that closes the record and is written to the audit trail. It is a business rule, so it is
in the service, not in the gate page.

**Q24. What happens to a permit when its vehicle is removed?**
`VehicleService::removeVehicle` asks `PermitService` to release the car. A permit that still covers
another car just loses the link. A permit that covered only this car is ended
(`DigitalPermit::endEarly`), because a permit never exists without a vehicle; an unpaid request and
its cash reservation are withdrawn. A car that is inside the campus cannot be removed. The page asks
first and says which permit will end; the answer comes from the same service call
(`permitsEndedByRemoving`), so the question and the result cannot disagree.

**Q25. How does the Arabic mode work? Does it break MVC?**
No. The server writes every page in English, exactly as before. In the browser,
`web/static/i18n.js` takes the data out of each sentence (plates, dates, amounts, codes), looks the
remaining sentence up in a dictionary (`i18n-ar.js`), puts the data back and turns the page right to
left. The model, the services, the C++ views and the tests know nothing about it, so a translation
can never change a rule or a number. What it cannot translate (a name, a typed note, a sentence
missing from the dictionary) stays as it was.

**Q26. What is the welcome page, and where do its numbers come from?**
A page for someone who is not signed in. `AuthController::home` reads the free spaces from
`ParkingSpaceService`, the prices from `AdminService` and the fines from `ViolationService`, and
gives them to `views::landingPage`. It is one more view over the same model; a signed-in user is
still sent to the home page of their role.

**Q27. Why is there no reset button in the website?**
Anyone who can open the pages could press it, and in `--lan` mode that is everyone on the Wi-Fi.
Resetting is done on the computer that runs the program: `5 - Reset the website.bat` stops the
program, deletes the data and starts it again.

**Q28. What was the "rule audit"?**
Twelve rule mistakes were found in another implementation of the same requirements. We checked each
against our code: nine could not happen here because of the design (for example, occupancy comes from
the bay cameras, so an exit for a car that never entered frees nothing), three were real gaps and
were fixed (a visitor pass for a time in the past, any text accepted as the plate on a ticket, two
accounts with one university ID). All twelve have a test in `RuleAuditTests.cpp`.

## 12. Who should know what

Everyone should be able to answer sections 1 to 4. Beyond that, the depth is split so that any
follow-up question has an owner (agreed by the team on 18 December 2026):

| Area | Owner | Files to know well | Manual cases to repeat |
|---|---|---|---|
| Accounts, vehicles, permits, payments | Mohammed Waleed Mohammed | `AuthService`, `VehicleService`, `PermitService`, `PaymentService`, `DigitalPermit`, `Payment`, `MemberControllers.cpp`, `PaymentController.cpp` | MT-03, MT-09, MT-10, MT-11, MT-12, MT-24, MT-28 |
| Gate, visitors, parking spaces | Mohamed Ahmed Fathi Qassem | `GateAccessService`, `VisitorPassService`, `ParkingSpaceService`, `FeeStrategy`, `ParkingLot`, `ParkingSpot`, `GateControllers.cpp` | MT-01, MT-02, MT-05, MT-06, MT-13, MT-14, MT-15, MT-17, MT-18, MT-19, MT-27 |
| Violations, admin, finance, reports | Moaz Mostafa Mohamed Ahmed | `ViolationService`, `FinePolicy`, `AdminService`, `ReportService`, `Violation`, `Appeal`, `StaffControllers.cpp`, `ViolationController.cpp` | MT-07, MT-08, MT-16, MT-20, MT-21, MT-22, MT-25 |
| Database, tests, build | Yahya Saleh Ibrahim Mohamed | `src/repositories/`, `Schema.cpp`, `tests/`, `CMakeLists.txt`, `Application.cpp`, `ShowcaseDataSeeder.cpp`, `.github/workflows/build.yml` | MT-04, MT-23, MT-26, MT-29, plus the 97 automated tests |

The gate cases are short (one or two clicks each), which is why that list is the longest. MT-27 to
MT-29 were added after the team agreed the split and were placed by area; move them if the team
prefers. Some cases
need an earlier one first (the *Preconditions* row of each case in
[manual_testing.md](manual_testing.md) says which); start from `--reset` and do those steps too.
How to set this up on GitHub: section 8 of [github_setup.md](github_setup.md).
