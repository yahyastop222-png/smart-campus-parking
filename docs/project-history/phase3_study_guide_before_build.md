# Smart Campus Parking & Permit Management System: Phase 3 Study Guide

Team: Mohamed Ahmed Fathi Qassem, Yahya Saleh Ibrahim Mohamed, Moaz Mostafa Mohamed Ahmed, Mohammed Waleed Mohammed

This guide is built from your Phase 1 PDF, your Phase 2 PDF and the ten draw.io sources. Nothing has been coded yet. It covers three things, in the order you asked for them:

1. What Phase 3 needs (sections 1 to 3)
2. How to make it better (sections 4 to 11)
3. How to use the build prompt, plus discussion questions to rehearse (sections 12 to 14)

Where this guide proposes a design, it is a proposal for Phase 3, not something that already exists in your documents.

---

## 1. The project in one minute

A campus parking system with six subsystems, defined in Phase 1 section 7:

| Code | Name | What it does |
|---|---|---|
| FR1 GIVIAS | Gate Interaction & Vehicle Identification | Reads the plate (LPR) and car colour/model (AI), decides allow or deny |
| FR2 UPAM | User Permit & Account Management | Vehicle registration, permit purchase and renewal, appeals |
| FR3 PID | Profile Information Database | Users, vehicles, permits, violations, access logs |
| FR4 VPGen | Visitor Pass Generation | One-time QR pass, entry and exit, pay for time parked |
| FR5 PST | Parking Space Tracking | Live occupancy per lot, nearest free spot |
| FR6 VLog | Violation Logging & Ticket Management | Officer scans a parked car, issues a ticket with photos |

Non-functional rules you will be asked about:

- NFR1: gate opens within 2.0 s of detection; occupancy updates within 3.0 s
- NFR2: Android and iOS app
- NFR3: 95% uptime, with an offline fallback (the gate keeps a backup allow-list)
- NFR4: encryption, and card details never touch campus servers
- Constraints: on-campus hosting only, QR fallback when the plate is unreadable, access logs purged after 30 days unless linked to a violation

---

## 2. What Phase 3 asks for

| # | Requirement | Points | What a grader looks for |
|---|---|---|---|
| 1 | Object-oriented architecture using MVC, built on the Section 11 class diagram | 20 | Three visible layers; the diagram's classes exist in code; all four OOP principles can be pointed to in a specific file |
| 2 | Core feature execution | 15 | Accounts, permits, space status, violations and fines work end to end when run |
| 3 | Data management | 5 | Data survives a restart (objects, JSON/CSV or SQLite) |
| 4 | Manual testing | not stated | A written record of test cases with steps, expected and actual results |
| 5 | Automated testing (bonus) | +10 | At least 3 of the Section 10 acceptance tests run and pass in pytest/unittest or JUnit |
| 6 | Code quality and readability | 10 | Naming, structure, comments, no duplication, a README that explains how to run it |

That is 50 stated points plus 10 bonus. Two further requirements sit in the opening paragraph and are easy to miss:

- A **refined design** of the system, which must take **SOLID** into account. This means a new version of the class diagram, with the changes explained.
- The prototype must be **based on Phase 1 and Phase 2**. Code that contradicts your own use cases or acceptance tests will be questioned.

Deliverables: Phase 1 PDF, Phase 2 PDF with diagram source files, and Phase 3 source code in a GitHub repository.

---

## 3. What you already have

| Artifact | Count | Use in Phase 3 |
|---|---|---|
| User stories (US-01 to US-12) | 12 | Decide which features are "core" |
| Functional requirements | 6 | Become the service layer, one service per subsystem |
| Non-functional requirements | 4 | Become rules and tests (2 s gate, no card data, purge, offline) |
| Use case tables (UC-01 to UC-09) | 9 | The step-by-step logic, including the exception flows |
| Acceptance tests (AT-01 to AT-08) | 8 | The automated tests for the bonus, and the manual test script |
| Class diagram | 14 classes | The model layer |
| Sequence diagrams (SD-1 to SD-6) | 6 | Who calls whom, so the controller and service call order |
| Activity diagrams (AD-1 to AD-4) | 4 | Branching logic inside services |
| State diagrams (permit, spot, ticket) | 3 | Status enums and allowed transitions |

The 14 classes: `User` (abstract), `CampusMember`, `SecurityOfficer`, `ParkingAdmin`, `ParkingPass` (abstract), `DigitalPermit`, `VisitorPass`, `Vehicle`, `ParkingLot`, `ParkingSpot`, `GateController`, `AccessLog`, `Violation`, `Payment`.

---

## 4. Gaps and contradictions to fix in the refined design

These were found by comparing your documents against each other. Fixing them is the most valuable improvement available, because each one is a likely discussion question. Being able to say "we noticed this in Phase 2 and resolved it this way" is a strong answer.

### 4.1 Contradictions between documents

| # | Issue | Where | Proposed resolution |
|---|---|---|---|
| 1 | Does an unpaid violation block the gate, or only warn security? | AT-08, UC-03 flow 3b and SD-1 say warn security. AD-2 says "Check Violation History → Denied". STD-1 says "Violation Flagged → Suspended: Block Gate Access". | One rule: an unpaid ticket always alerts security and blocks permit purchase/renewal (UC-02 flow 4b). The permit becomes Suspended, and the gate denies entry, only when the fine is overdue past a configurable number of days. This satisfies all four artifacts. |
| 2 | Is a permit approved by an admin or automatically? | SD-2 and the use case diagram ("Approve permits") show a Parking Admin decision. UC-02, AD-1 and AT-03 show automatic validation. | Automatic validation by default. Requests the system cannot clear (for example member category does not match the zone) are held for admin approve/reject. |
| 3 | Cash and card verification | AD-1 has a "Cash" branch and "Verify Credit Card". NFR4 says all payments go through the external gateway and campus servers never handle cards. | Follow NFR4. All payments go through the gateway interface. Remove the cash branch from the refined activity diagram or note it as out of scope. |
| 4 | Ticket states are incomplete | STD-3 has Detected, Dismissed, Unpaid, Paid. UC-04 needs "Under Appeal", and SD-6 has "appeal accepted → waive fine". | Add `UNDER_APPEAL` and `WAIVED`, with transitions Unpaid → Under Appeal → Waived or back to Unpaid. |
| 5 | State diagrams are richer than the class attributes | STD-1 has six permit states but the class has `isActive : boolean`. STD-2 has four spot states but the class has `isOccupied : boolean`. | Replace the booleans with `PermitStatus` and `SpotStatus` enums and guard every transition. |
| 6 | Sequence diagram lifelines are not classes | SD-1 to SD-6 use GIVIAS, UPAM, PID, PST, VPGen, VLog. None are in the class diagram. | They become the service layer (and PID becomes the repositories). This is the natural bridge to MVC. |

### 4.2 Things missing from the class diagram

| Missing | Evidence it is needed | Proposal |
|---|---|---|
| `FinanceOfficer` | Actor in the use case diagram and UC-09 | Fourth subclass of `User` |
| Permit to vehicle link | US-06 "link a second car to my permit"; only a `linkToVehicle()` method exists, no association | `DigitalPermit` holds a list of vehicles |
| `Appeal` | UC-04, SD-6; currently just `appealReason : String` on `Violation` | Small class: reason, evidence, decision, reviewer |
| Refund | UC-09 | `Refund` record linked to `Payment`, supports partial refunds |
| Fine rulebook | AD-4 "Determine Fine From Rulebook", UC-07 step 5 | `ViolationRule` data plus a `FinePolicy` |
| Tariffs | UC-08 "fees and capacities with effective dates"; `hourlyRate` is duplicated on `ParkingLot` and `VisitorPass` | One `FeeSchedule` source of truth |
| Notification | UC-07 step 6, SD-5 `notifyTicket` | `Notifier` interface with an in-app implementation |
| Audit entry | UC-08 "logs the admin ID and timestamp" | `AuditLog` record |

### 4.3 Smaller modelling points

- Strings used for fixed sets (`status`, `zoneType`, `memberCategory`, `permitPlan`, `paymentType`, `validationMethod`) should be enums.
- Money stored as `double` causes rounding errors. Use a decimal type.
- `licenseNumber` appears on both `CampusMember` and `Vehicle`. Keep it on the member; the vehicle refers to its owner.
- `AccessLog.linkedToViolation : boolean` duplicates the association to `Violation`. Derive it.
- `CampusMember "1" → "1..*" Vehicle` says a member must own at least one vehicle, which is false on the day the account is created. Use `0..*`.
- `Payment "0..1" → "0..1" DigitalPermit` does not allow renewals. A permit can have many payments.
- **Naming clash:** the class `GateController` is a hardware device in your domain, not an MVC controller. Rename the device to `Gate` (or name the MVC class `GateAccessController`) and be ready to explain the difference.

---

## 5. MVC applied to this system

| Layer | Responsibility | In this project |
|---|---|---|
| Model | State and business rules. Knows nothing about screens. | Entities from the class diagram, enums, the services (one per FR subsystem), repositories |
| View | Shows output and collects input. No rules. | Role-based screens: member, visitor, security officer, admin, finance officer, gate simulator |
| Controller | Receives a user action, calls the model, picks the view. Thin. | `AuthController`, `VehicleController`, `PermitController`, `GateAccessController`, `VisitorPassController`, `ParkingController`, `ViolationController`, `AdminController`, `FinanceController` |

Mapping from your sequence diagram lifelines:

| Lifeline in SD-1 to SD-6 | Becomes |
|---|---|
| Mobile App, Security App | View + Controller |
| GIVIAS, UPAM, VPGen, PST, VLog | Services in the model layer |
| PID | Repositories (one per entity) over SQLite or JSON |
| Gate Controller, Payment Gateway, Parking Cameras | Interfaces with simulated implementations |

The test of a correct MVC split: you could swap the console view for a web view without touching a model file, and you can run every acceptance test with no view at all.

---

## 6. The four OOP principles, with your classes

| Principle | Meaning | Where to point in this project |
|---|---|---|
| Abstraction | Expose what something does, hide how | `User` and `ParkingPass` are abstract and cannot be instantiated. `PaymentGateway` and `PlateRecognizer` are interfaces; the service does not know whether the real or the fake one is behind them. |
| Encapsulation | Keep state private; change it only through methods that protect the rules | The `#` and `-` markers in your diagram. A spot changes through `reserve()`, `occupy()`, `release()`, never by setting a field. A paid ticket refuses to be paid again. `passwordHash` is never exposed. |
| Inheritance | Share common state and behaviour through a parent | `User` → `CampusMember`, `SecurityOfficer`, `ParkingAdmin`, `FinanceOfficer`. `ParkingPass` → `DigitalPermit`, `VisitorPass`. |
| Polymorphism | One call, different behaviour depending on the actual type | The gate calls `pass.validate(now)` on a `ParkingPass` reference. A `DigitalPermit` checks status, expiry and zone. A `VisitorPass` checks that it is unused and inside its visit window. The gate code has no `if type == ...`. |

A second polymorphism example worth having: `Payable`. A permit, a visitor pass and a ticket can all be paid, so `PaymentService.pay(payable)` works for all three. This replaces the three separate "settles" arrows in your diagram.

---

## 7. SOLID, with one concrete refinement each

| Principle | In one line | Problem in the Phase 2 diagram | Refinement |
|---|---|---|---|
| **S**ingle Responsibility | A class has one reason to change | `Payment.processGatewayPayment()` makes a data record talk to an external service. `Violation.calculateFine()` puts the price list inside the ticket. `User.login()` puts authentication inside the user. | `Payment` only records a payment. `PaymentService` talks to the gateway. `FinePolicy` owns prices. `AuthService` owns login. |
| **O**pen/Closed | Add behaviour by adding code, not editing existing code | Fee and fine logic are fixed inside methods. A special-event rate would mean editing `VisitorPass`. | `FeeStrategy` (hourly, grace period, event rate, host-sponsored) and a data-driven fine rulebook. A new rate is a new class or a new row. |
| **L**iskov Substitution | A subclass must work anywhere its parent is expected | Risk: `VisitorPass` is one-time use, so a careless base method could behave unexpectedly for it. | Every `ParkingPass` honours the same `validate()` contract and returns a result object. No subclass throws where the parent promised a result. |
| **I**nterface Segregation | Many small interfaces beat one large one | `GateController` mixes camera reading, AI feature detection, QR scanning, barrier control and whitelist sync. | `PlateRecognizer`, `QRScanner`, `Barrier`, `AllowListCache` as separate interfaces. One repository interface per entity. |
| **D**ependency Inversion | Depend on abstractions, not concrete classes | Services would call SQLite, the gateway and the clock directly. | Services receive `PaymentGateway`, `Notifier`, `Clock` and repositories through their constructors. One "composition root" file wires the real or fake versions. |

Why `Clock` matters: with an injected clock, a test can "park for 2 hours" (AT-05) or "wait 31 days" (the purge rule) instantly and get the same result every run.

Design patterns you can name if asked: Repository, Strategy (fees, fines), State (permit, spot, ticket), Observer (ticket issued → notify owner and security), Adapter (payment gateway, LPR camera), Dependency Injection. Use them where they remove a real problem; a pattern with no purpose loses marks on readability.

---

## 8. Core features to implement

Grouped the way requirement 2 lists them.

| Rubric wording | Features | Source |
|---|---|---|
| User account operations | Login and logout by role, password hashing, update profile, register vehicle with validation (format, duplicate, vehicle cap) | UC-01, AT-03 |
| Permit processing | Choose zone and plan, eligibility check, unpaid-fine hold, pay through gateway, activate, renew, link a second car, backup QR, expiry | UC-02, STD-1, US-06 |
| Space allocation and status | Live counts per lot, nearest free spot, reserve, occupy, release, lot full, capacity change by admin | UC-08, AD-3, STD-2, AT-06 |
| Violation and fine processing | Scan parked car, issue ticket with rule, notes and photos, fine from rulebook, notify owner, view, pay, appeal, admin review, waive | UC-04, UC-07, SD-5, SD-6, AT-07 |
| Gate access (ties everything together) | Plate entry, QR fallback, visitor pass entry and exit with fee, offline allow-list, repeat-violator alert, access log, 30-day purge | UC-03, UC-06, AT-01, AT-02, AT-05, AT-08 |
| Lower priority | Refunds, reports | UC-09, US-12 |

### What is simulated, and what to say about it

A prototype cannot include cameras or a bank. Say this plainly; it is expected.

| Real thing | In the prototype | Why this is still valid |
|---|---|---|
| LPR camera and AI model | A `PlateRecognizer` interface; the simulated one takes a typed plate and a "readable" flag | The decision logic after recognition is real and tested |
| Payment gateway | A `PaymentGateway` interface; the fake returns a reference or a decline | Proves NFR4: only the gateway reference is stored, never card data |
| Barrier | Prints "barrier raised" and records it | The allow/deny decision is the system's job |
| Parking cameras | Arrival and departure events entered from a simulator screen | Occupancy logic is real |
| SMS/email | In-app notification inbox | The trigger and content are real |
| Server outage | An "offline mode" switch | Exercises the allow-list fallback of NFR3 |

On the 2-second rule: the test measures the time from "plate received" to "decision made" in software. It does not prove real hardware latency, and you should say so.

---

## 9. Data management

- SQLite is the recommended choice: a single file, no server, built into Python and well supported in Java, and it shows real relationships between tables. JSON files also satisfy the rubric and are simpler to inspect.
- All storage sits behind repository interfaces, so the rest of the code does not know which one is in use. This is also your dependency inversion example.
- A seed script creates demo users (one per role), lots, spots, tariffs and fine rules, so a demo starts from a known state.
- Rules that live in the data layer: passwords stored as salted hashes, no card fields anywhere in the schema, a purge job that deletes access logs older than 30 days unless they are linked to a violation.

---

## 10. Testing

### Manual testing

A table in the repository (`docs/manual_testing.md`), one row per case: ID, linked requirement, preconditions, steps, expected result, actual result, pass/fail, and a screenshot or console capture. Cover each AT-01 to AT-08 plus the exception flows from the use case tables (duplicate plate, payment declined, expired or reused visitor pass, lot full, appeal rejected).

### Automated testing (bonus)

The bonus needs three. All eight can be automated because the hardware is behind interfaces.

| Test | What the automated version asserts |
|---|---|
| AT-01 Automatic gate entry | Active permit + registered plate → allow, access log written, decision time under 2.0 s |
| AT-02 QR fallback | Unreadable plate → system asks for QR → valid QR → allow and log |
| AT-03 Register and buy permit | Vehicle saved, payment approved by fake gateway, permit Active, no card data in the database |
| AT-04 Database storage and updates | Profile shows the new vehicle, entry log and violation; an unlinked log is purged after 30 days and a linked one is kept |
| AT-05 Visitor pass and exit fee | QR issued, entry recorded, clock advanced 2 hours, fee equals 2 × hourly rate, second use rejected |
| AT-06 Space tracking | Arrival lowers the free count by 1, departure raises it by 1 |
| AT-07 Patrol check and ticket | Car without a permit shows Invalid; ticket saved with fine, photo and notes; owner notified |
| AT-08 Repeat violator warning | Owner has an unpaid ticket on car A; car B at the gate triggers a security alert |

Also worth a few unit tests each: state transitions (illegal ones are rejected), fee strategies, fine policy.

---

## 11. Code quality checklist

- Folder structure mirrors MVC: `models/`, `views/`, `controllers/`, `services/`, `repositories/`, `tests/`, `docs/`
- Names match the class diagram, so a grader can find `DigitalPermit` in seconds
- Small functions, one job each; no logic in views; no printing in models
- Type hints and short docstrings that reference the use case (for example "UC-02 step 4")
- Enums instead of strings; constants in one config file, no numbers scattered through the code
- Custom exceptions with clear messages (`DuplicatePlateError`, `PaymentDeclinedError`)
- A formatter and linter run before every commit
- A `README.md` with setup, run and test commands, the demo accounts, and the list of what is simulated
- `.gitignore`, a dependency file, no database file or secrets committed
- Commit history from all four members with meaningful messages

---

## 12. How to go beyond the minimum, in order of value

1. Resolve the contradictions in section 4 and document each decision in `docs/design_decisions.md`.
2. Deliver the refined class diagram as an editable source (Mermaid that imports into draw.io), with a "what changed and why" table keyed to SOLID.
3. Automate all eight acceptance tests, not three.
4. Add a traceability matrix: requirement → use case → class and method → test.
5. Provide a scripted demo (`docs/demo_script.md`) that walks through one scenario per role in under ten minutes.
6. Add a GitHub Actions workflow that runs the tests on every push, with a status badge on the README.
7. Keep the scope honest: a short "simulated and out of scope" section is better than a half-working extra feature.

What not to do: add a web framework, authentication library or message queue to look impressive. Every extra dependency is something that can fail in the demo and something you must explain.

---

## 13. Discussion questions to rehearse

**Why MVC?** It separates what the system knows (model) from how it is shown (view) and how input is routed (controller). We can test all rules without a screen and change the screen without touching the rules.

**Where is the business logic?** In the model layer: entities guard their own state, services run the use cases. Controllers only translate a request into a service call.

**Is `GateController` an MVC controller?** No. In Phase 2 it is the physical gate device. We renamed it to avoid confusion; the MVC controller for gate requests is a separate class.

**Show polymorphism in your code.** The gate validates a `ParkingPass` without knowing whether it is a `DigitalPermit` or a `VisitorPass`. Same for `PaymentService.pay(payable)`.

**What did you change from the Phase 2 class diagram, and why?** Use the table in section 7 and the list in section 4.2. Lead with: fine calculation moved out of `Violation`, gateway call moved out of `Payment`, booleans replaced by state enums, `FinanceOfficer` and `Appeal` added.

**Give one example for each SOLID letter.** Section 7.

**Why is `ParkingLot`–`ParkingSpot` a composition?** A spot cannot exist without its lot; deleting the lot deletes its spots. A vehicle and its owner is a plain association because each exists independently.

**How do you keep card data off campus servers?** The payment page belongs to the gateway. We send an amount and receive a reference. Our `Payment` table has a `gatewayRefId` column and no card columns. A test checks this.

**What happens if the server is down?** The gate checks its local allow-list, which is synced whenever permits change. Visitors and QR codes cannot be validated offline, which is a known limit.

**How do you implement the 30-day purge?** Each access log can answer "am I eligible for purge at this date?". A purge job deletes eligible logs. Logs linked to a violation are never eligible.

**How can a prototype meet the 2-second requirement?** It cannot prove hardware timing. It measures software decision time and shows the logic does not block on anything slow. Real validation needs the actual cameras.

**Why SQLite (or JSON)?** Lightweight, no server, fits "on-campus only" for a prototype. Repositories hide the choice, so moving to a full database changes one layer.

**Difference between a unit test and an acceptance test?** A unit test checks one class in isolation. An acceptance test checks a full user-visible scenario from Section 10 against the stated criteria.

**How does the 2-hour visitor test run instantly?** The service asks an injected `Clock` for the time. The test uses a fake clock and moves it forward.

**What would change for production?** Real LPR and gateway adapters behind the same interfaces, a server database, encryption at rest, a mobile front end, real notifications. The model layer stays.

**What did each member do?** Decide this now and make the commit history agree with it.

---

## 14. Using the build prompt

The prompt is in `Phase3_Build_Prompt.md`. To use it:

1. Fill in the four choices at the top (language, interface, storage, repository name). Defaults are given.
2. Start a new conversation, attach the Phase 1 PDF, the Phase 2 PDF and all ten `.drawio` files, and paste the prompt.
3. The first reply will be the refined design and the list of decisions from section 4, for the team to confirm. The build starts after you confirm.
4. After the build you will receive the repository as files, the test results, and an updated version of this guide that refers to the actual file and class names in the code.

### Decisions the team should settle before building

| Decision | Default in the prompt | Change it if |
|---|---|---|
| Language | Python 3.11+ with pytest | Your course was taught in Java (your class diagram uses Java-style types) |
| Interface | Console menus per role | The instructor expects a GUI or web page |
| Storage | SQLite | You prefer JSON files you can open and read |
| Unpaid violation at the gate | Alert security; block only when the fine is overdue | Your instructor's feedback on Phase 2 said otherwise |
| Permit approval | Automatic, with admin review for held requests | You want every permit approved by an admin, as SD-2 shows |
| Fee values, grace period, vehicle cap, appeal window | Configurable placeholders | You have real campus values |
