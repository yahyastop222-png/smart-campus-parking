# Phase 3 Build Prompt: Smart Campus Parking & Permit Management System

How to use: fill in the four choices in section 0, start a new conversation, attach the Phase 1 PDF, the Phase 2 PDF and all ten `.drawio` source files, then paste everything below the line.

---

You are building Phase 3 of a university software engineering course project for a team of four students. Phases 1 and 2 (requirements and design) are attached. Phase 3 is a working code prototype that proves the design is feasible. It will be graded against a rubric and then defended by the students in an oral discussion, so two things matter equally: the code must score well, and the students must be able to explain every part of it. Prefer clear, conventional code over clever code.

Read all attached files completely before doing anything else. The Phase 2 PDF shows the diagrams only as pictures, so take diagram content from the `.drawio` sources.

## 0. Choices made by the team

- Language and test framework: **[Python 3.11+ with pytest]** (alternative: Java 17 with JUnit 5 and Maven)
- Interface (the View): **[console application with a menu per role]** (alternative: simple web or desktop GUI)
- Storage: **[SQLite, single local file]** (alternative: JSON files)
- Repository name: **[smart-campus-parking]**
- Third-party dependencies: only the test framework and a formatter/linter, unless a choice above requires more

## 1. The assignment, verbatim

> Phase 3: Design, Code Prototype Implementation and Testing. To prove the feasibility of your system provide a refined design of the system. The refined design should take into account SOLID design principles. Your team must implement a working code prototype based on your Phase 1 and Phase 2, and refined design models.
>
> 1. Object-Oriented Architecture (Use MVC): (20 pts). Implement the core class structure designed in your Class Diagram (Section 11), correctly demonstrating Object-Oriented principles (Encapsulation, Inheritance, Polymorphism, and Abstraction).
> 2. Core Feature Execution: (15 pts). Implement the core business logic corresponding to your main functional requirements (e.g., user account operations, permit processing, space allocation/status checks, and violation/fine processing).
> 3. Data Management: (5 pts). Data persistence may be handled using object structures, local JSON/CSV files, or a lightweight database (e.g., SQLite).
> 4. Manual Testing
> 5. Automated Testing (Bonus): (+10 pts). Write unit tests (using standard frameworks like unittest/pytest for Python, or JUnit for Java) to automatically execute and pass at least 3 core acceptance test cases defined in Section 10.
> 6. Code Quality and Readability (10 pts)
>
> Deliverables: Phase 3: Source code (+ project Repo of Github)

Spend effort in proportion to the points. Architecture and OOP carry the most, then core features, then code quality.

## 2. System summary (the attachments are the source of truth)

A campus parking system with six subsystems from Phase 1:

- FR1 GIVIAS: gate plate reading (LPR) and car colour/model recognition, allow or deny
- FR2 UPAM: accounts, vehicle registration, permit purchase and renewal, appeals
- FR3 PID: the database of users, vehicles, permits, violations and access logs
- FR4 VPGen: one-time visitor QR pass, entry and exit, fee by time parked
- FR5 PST: live lot occupancy and nearest free spot
- FR6 VLog: officer scans a parked car and issues a ticket with photos and notes

Rules from the NFRs and constraints: gate decision within 2.0 s; occupancy update within 3.0 s; offline gate fallback using a locally stored allow-list; QR fallback when the plate is unreadable; card details never stored or handled by campus servers; access logs purged after 30 days unless linked to a violation.

Phase 2 class diagram (14 classes): `User` (abstract), `CampusMember`, `SecurityOfficer`, `ParkingAdmin`, `ParkingPass` (abstract), `DigitalPermit`, `VisitorPass`, `Vehicle`, `ParkingLot`, `ParkingSpot`, `GateController`, `AccessLog`, `Violation`, `Payment`.

Phase 2 also contains use case tables UC-01 to UC-09, acceptance tests AT-01 to AT-08, sequence diagrams SD-1 to SD-6, activity diagrams AD-1 to AD-4, and state diagrams for permit, spot and ticket.

## 3. Refined design: what to change from Phase 2 and why

Keep every Phase 2 class recognisable by name, so a grader can match code to the diagram. Apply the refinements below, and record each one in a "what changed and why" table that names the SOLID principle or the contradiction it resolves.

### 3.1 Resolve these contradictions between the Phase 2 artifacts

Use the default unless the team says otherwise in their reply to your design checkpoint.

1. Unpaid violation at the gate. AT-08, UC-03 flow 3b and SD-1 say alert security; AD-2 and STD-1 say block. Default: an unpaid ticket always raises a security alert at the gate and blocks permit purchase or renewal (UC-02 flow 4b). The permit moves to Suspended, and the gate denies entry, only when the fine is overdue past a configurable number of days. Paying the fine restores Active.
2. Permit approval. SD-2 and the use case diagram show a Parking Admin decision; UC-02, AD-1 and AT-03 show automatic validation. Default: automatic validation moves the request to Pending Payment; requests the system cannot clear are held for admin approve or reject.
3. Payment method. AD-1 shows cash and "verify credit card"; NFR4 forbids campus servers from handling cards. Default: all payments go through the payment gateway interface. No cash branch.
4. Ticket states. STD-3 lacks the states that UC-04 and SD-6 need. Add Under Appeal and Waived.
5. Booleans versus state diagrams. Replace `isActive` on the pass and `isOccupied` on the spot with status enums that match STD-1 and STD-2, and reject illegal transitions.
6. The sequence diagram lifelines (GIVIAS, UPAM, PID, PST, VPGen, VLog) are not in the class diagram. Make them the service layer, with PID as the repositories.

### 3.2 Add what the class diagram is missing

`FinanceOfficer` (actor in UC-09), the permit-to-vehicle association (US-06), `Appeal`, `Refund`, a fine rulebook (`ViolationRule` with a `FinePolicy`), a single `FeeSchedule` for tariffs and capacities with effective dates (UC-08), a `Notifier` with an in-app inbox, and an `AuditLog` for admin changes.

### 3.3 SOLID refinements

- Single responsibility: entities hold state and protect their own invariants. Move `Payment.processGatewayPayment` to a `PaymentService`, `Violation.calculateFine` to a `FinePolicy`, `User.login` to an `AuthService`, and the use-case methods on the user subclasses (`registerVehicle`, `purchasePermit`, `issueViolation`, `updateHourlyRate` and similar) to services. A user subclass may keep a thin method that delegates, where that helps the code match the diagram.
- Open/closed: fees through a `FeeStrategy` family (hourly, grace period, special-event rate, host-sponsored); fines from rulebook data; credential checks at the gate (plate, QR, offline allow-list) as separate validators.
- Liskov: `DigitalPermit` and `VisitorPass` honour one `validate` contract on `ParkingPass` and return a result object with a reason. No subclass raises where the parent promised a result.
- Interface segregation: split the device responsibilities of `GateController` into `PlateRecognizer`, `QRScanner`, `Barrier` and an allow-list cache. One repository interface per entity. A `Payable` interface implemented by `DigitalPermit`, `VisitorPass` and `Violation`.
- Dependency inversion: services receive repositories, `PaymentGateway`, `Notifier` and `Clock` through their constructors. One composition-root module wires real storage and simulated devices. Tests wire fakes.

### 3.4 Smaller corrections

Enums for every fixed set of strings (status, zone type, member category, permit plan, payment type, validation method). A decimal type for money. `licenseNumber` kept on the member only. `AccessLog.linkedToViolation` derived from the association. Multiplicities: a member has 0..* vehicles; a permit has 0..* payments. Rename the device class `GateController` to `Gate` so it is not confused with an MVC controller, and note the rename in the change table.

Use a pattern only where it removes a real problem. Do not add layers, base classes or configuration that nothing uses.

## 4. Architecture

MVC with a visible folder for each layer:

- `models/`: entities, enums, value objects
- `services/`: one per subsystem (gate access, accounts and permits, visitor passes, space tracking, violations, payments, auth, reports)
- `repositories/`: interfaces and the storage implementation
- `controllers/`: thin; translate a user action into service calls and choose a view
- `views/`: input and output only; no rules
- `infrastructure/` or `adapters/`: simulated plate recognizer, QR scanner, barrier, payment gateway, notifier, system clock
- `tests/`, `docs/`, plus a seed script and a single entry point

Rules: no printing or input in models or services; no business rules in views or controllers; no storage calls outside repositories; every acceptance test must be runnable with no view.

The four OOP principles must each be easy to point to: abstract `User` and `ParkingPass` and the interfaces (abstraction); private state changed only through guarded methods (encapsulation); the two hierarchies (inheritance); `ParkingPass.validate` and `Payable` used through the parent type with no type checks (polymorphism).

## 5. Features, in priority order

Implement the main success scenario and the listed exception flows of each use case.

1. Accounts: login and logout by role, salted password hashing, profile update. Register vehicle with plate format check, duplicate check and a per-account vehicle cap (UC-01).
2. Permits: zone and plan selection, eligibility by member category, unpaid-fine hold, lot capacity check, payment, activation, renewal, linking additional vehicles, backup QR code, expiry, the full STD-1 life cycle (UC-02).
3. Gate access: entry and exit by plate, QR fallback for unreadable plates, repeat-violator security alert across all vehicles under the same owner, lot-full and invalid-permit denial with a reason, offline mode using the synced allow-list, access log on every attempt (UC-03).
4. Visitors: request a pass without an account, one-time QR, entry, exit with fee from exact duration, grace period and host-sponsored zero fee, pass invalidated after exit, exit denied on payment failure (UC-05, UC-06).
5. Space tracking: live free counts per lot and zone, nearest free spot, reserve, occupy, release, out of service, the full STD-2 life cycle (AD-3).
6. Violations: scan a parked vehicle and show permit status, issue a ticket with rule, notes and photo references, fine from the rulebook, owner notification, unregistered plates logged against the plate (UC-07). View tickets, pay, appeal, admin review, waive (UC-04).
7. Administration: update fees and lot capacities with validation, effective dates and an audit entry, including the "capacity below current occupancy" case (UC-08).
8. Data rules: 30-day purge of access logs not linked to a violation.
9. Lower priority, after everything above works: refunds including partial refunds (UC-09) and a simple usage and revenue report (US-12).

### Simulated boundaries

Cameras, the AI model, the barrier, the payment gateway, SMS/email and the campus login system are outside a prototype. Put each behind an interface and provide a simulated implementation: plate entered as text with a "readable" flag and colour/model fields; a fake gateway that returns a reference or a decline and never receives card data from campus code; a barrier that records open and closed; camera arrival and departure events entered from a simulator screen; an in-app notification inbox; an offline-mode switch. List all of these in the README under "Simulated in this prototype".

### Values Phase 1 and 2 did not define

Put these in one configuration module with sensible defaults, and list them in the design checkpoint so the team can correct them: hourly visitor rate, grace period, permit prices per plan and zone, vehicle cap per account, fine amount per rule, overdue period before suspension, appeal window, reservation hold time, currency.

## 6. Data management

Storage as chosen in section 0, reached only through repositories. Data must survive a restart. Provide a seed script that creates one demo user per role, lots and spots for the Student, Staff, Visitor and Accessible zones, tariffs and fine rules, and a reset command. No card-related columns or fields anywhere. Do not commit the database file.

## 7. Testing

Manual: `docs/manual_testing.md` with one row per case (ID, linked requirement, preconditions, steps, expected, actual, pass/fail, evidence). Cover AT-01 to AT-08 and the main exception flows. Fill in "actual" from real runs of the finished program and paste the real console output. Leave a clearly marked placeholder wherever the students must add their own screenshot.

Automated: implement all eight acceptance tests from Section 10, named after their IDs (for example `test_at05_visitor_pass_exit_fee`), each with a comment quoting the acceptance criteria it checks. Use a fake clock for the 2-hour stay and the 30-day purge. For AT-01 and AT-06, assert the software decision and update time against the 2.0 s and 3.0 s limits and state in a comment that hardware latency is not covered. Add focused unit tests for state transitions, fee strategies and the fine policy. Run the full suite and show the real output. Do not report a test as passing unless you ran it.

## 8. Code quality

Names that match the class diagram. Type annotations. Short docstrings that cite the use case or requirement they implement. Small single-purpose functions. Custom exceptions with clear messages. No duplicated logic, dead code or unexplained numbers. Formatter and linter configured and clean. A student who has read the class diagram should be able to open any file and follow it.

## 9. Deliverables

1. The complete repository: source, tests, seed script, dependency file, `.gitignore`, and a GitHub Actions workflow that runs the tests.
2. `README.md`: what the system is, setup, run and test commands, demo accounts, folder map, what is simulated, known limits.
3. `docs/refined_class_diagram.mmd`: the refined class diagram as Mermaid source that imports into draw.io, plus `docs/design_changes.md` with the "what changed and why" table.
4. `docs/design_decisions.md`: the contradictions from section 3.1 and how each was resolved.
5. `docs/traceability.md`: requirement → use case → class and method → test.
6. `docs/manual_testing.md` and `docs/demo_script.md` (a ten-minute walkthrough with one scenario per role, using the seeded accounts).
7. `docs/discussion_guide.md`: a study guide for the oral discussion that refers to the real file, class and method names in the finished code. It should cover MVC, each of the four OOP principles, each SOLID principle, each design pattern used, data management, testing, and around twenty likely questions with short answers.
8. Step-by-step instructions for creating the GitHub repository and pushing the code, written for students, including a suggestion for dividing the commits among the four members. If a repository is connected to this session, push to a new branch instead and say so.

## 10. How to work

1. First reply: do not write code yet. Give (a) the refined class diagram, (b) the change table, (c) the folder structure, (d) the contradictions and undefined values with the defaults you will use, and (e) anything in the attachments that conflicts with this prompt. Then wait for the team's confirmation.
2. After confirmation, build in this order: models and enums, repositories and seed, services, simulated adapters, automated tests, controllers and views, documentation. Run the tests after each stage and fix failures before moving on.
3. Before finishing, run the program from a clean checkout following only the README, run the full test suite and the linter, and walk through the demo script yourself.
4. Final reply: the repository files, the real test output, a short list of anything not completed or only partly working, and the next steps for the students.

If the attachments and this prompt disagree, say so at the checkpoint rather than choosing silently. If something cannot be finished, say exactly what is missing; do not leave stubs that look complete.

## 11. Done means

- The program starts from a clean checkout with the README commands and every feature in section 5, items 1 to 8, works through the interface
- Data persists across restarts
- All eight acceptance tests and the unit tests pass, and the output shown is from a real run
- Each of the four OOP principles and five SOLID principles has a named example in `docs/discussion_guide.md` that points to real code
- No business logic in views or controllers, no storage access outside repositories, no card data anywhere
- The linter is clean and the README is accurate
