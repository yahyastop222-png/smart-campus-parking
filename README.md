# Smart Campus Parking & Permit Management System

Phase 3 (implementation) of the Fundamentals of Software Engineering project.

A working prototype of the campus parking system designed in Phases 1 and 2. Campus members register
vehicles and buy permits, gates decide who may enter, visitors get one-time QR passes and pay on the
way out, security officers check parked cars and issue tickets, and administrators set prices,
capacities and review appeals. It is written in C++17 with an MVC architecture, stores its data in a
SQLite file and is used through web pages in a browser.

![The welcome page shown to someone who is not signed in](docs/screenshots/welcome.png)

**The whole project on one page:** [docs/project_recap.md](docs/project_recap.md)

**Preparing for the discussion?** Read the ten study slides: [docs/study_deck.pdf](docs/study_deck.pdf).

## Team

| Name | ID |
|---|---|
| Mohamed Ahmed Fathi Qassem | 20256073 |
| Yahya Saleh Ibrahim Mohamed | 20255109 |
| Moaz Mostafa Mohamed Ahmed | 20236097 |
| Mohammed Waleed Mohammed | 20255108 |

### Assigned work

Each member owns one area: its code, its manual test cases and the questions about it in the
discussion. Everyone can explain MVC, the four OOP principles and SOLID.

| Member | Area | What it covers | Main code | Manual cases |
|---|---|---|---|---|
| Mohammed Waleed Mohammed | Accounts, vehicles, permits, payments | Sign-in and roles, registering and removing a vehicle, buying and renewing a permit, gateway and cash payments, refunds | `AuthService`, `VehicleService`, `PermitService`, `PaymentService`, `DigitalPermit`, `Payment`, `MemberControllers.cpp`, `PaymentController.cpp` | MT-03, 09, 10, 11, 12, 24, 28 |
| Mohamed Ahmed Fathi Qassem | Gate, visitors, parking spaces | Entry and exit decisions, QR fallback, offline gate, one stay per car, visitor passes and fees, live map, holding a bay, the way to the bay | `GateAccessService`, `VisitorPassService`, `ParkingSpaceService`, `FeeStrategy`, `ParkingLot`, `ParkingSpot`, `GateControllers.cpp` | MT-01, 02, 05, 06, 13, 14, 15, 17, 18, 19, 27 |
| Moaz Mostafa Mohamed Ahmed | Violations, admin, finance, reports | Patrol checks, tickets and fines, appeals, prices and capacities, cash desk, reports, audit trail | `ViolationService`, `FinePolicy`, `AdminService`, `ReportService`, `Violation`, `Appeal`, `StaffControllers.cpp`, `ViolationController.cpp` | MT-07, 08, 16, 20, 21, 22, 25 |
| Yahya Saleh Ibrahim Mohamed | Database, tests, build | SQLite storage, the 97 automated tests, CMake and the GitHub build, demo data, welcome page and Arabic mode | `src/repositories/`, `Schema.cpp`, `tests/`, `CMakeLists.txt`, `Application.cpp`, `ShowcaseDataSeeder.cpp`, `.github/workflows/build.yml` | MT-04, 23, 26, 29 |

The 29 manual cases are in [docs/manual_testing.md](docs/manual_testing.md); how the work is shared
on GitHub is in [docs/github_setup.md](docs/github_setup.md).

## Contents

1. [Screenshots](#screenshots)
2. [Start it with a double-click](#start-it-with-a-double-click)
3. [Run it on Windows with Visual Studio 2022](#run-it-on-windows-with-visual-studio-2022)
4. [Run it from a command line](#run-it-from-a-command-line)
5. [Demo accounts](#demo-accounts)
6. [Run the automated tests](#run-the-automated-tests)
7. [A five-minute tour](#a-five-minute-tour)
8. [How the code is organised](#how-the-code-is-organised)
9. [Simulated in this prototype](#simulated-in-this-prototype)
10. [Settings](#settings)
11. [Where the data lives](#where-the-data-lives)
12. [Documents](#documents)
13. [Known limits](#known-limits)

## Screenshots

| | |
|---|---|
| ![The gate opens for a registered vehicle](docs/screenshots/gate-access-granted-top.png) The gate recognises a registered plate and opens the barrier | ![The same car is refused a second entry](docs/screenshots/gate-already-inside-top.png) One stay per car: a car that is already inside is refused |
| ![Find my car, with the way to the bay](docs/screenshots/find-my-car.png) Find my car: the bay and the way to it | ![The parking map](docs/screenshots/parking-map.png) Live parking map: click a free bay to hold it |
| ![The vehicles page after removing a car](docs/screenshots/vehicle-removed.png) Removing a vehicle ends a permit that covered only that car | ![A ticket with its fine and appeal](docs/screenshots/ticket-detail.png) A ticket: pay it or appeal |
| ![The welcome page in Arabic](docs/screenshots/welcome-arabic-top.png) Arabic mode: the welcome page, right to left | ![The member overview in Arabic](docs/screenshots/member-overview-arabic.png) Arabic mode: the member overview |
| ![The patrol check page](docs/screenshots/patrol-check.png) A security officer checks a parked car | ![The reports page](docs/screenshots/admin-reports.png) Reports for the parking administrator |

More screenshots, one or more for each manual test case, are in
[docs/manual_testing.md](docs/manual_testing.md).

## Start it with a double-click

Once the program has been built (next section), the numbered files at the top of the project folder
start it without opening Visual Studio. Each one opens a server window and then the browser at
**http://localhost:8080**. Close the server window to stop the program.

| File | What it does |
|---|---|
| `1 - Start Smart Campus Parking.bat` | Starts with the data already stored (the first time: the clean demo data) |
| `2 - Start with clean demo data.bat` | Deletes the stored data and loads the [demo accounts](#demo-accounts) only |
| `3 - Start with full demo data.bat` | Deletes the stored data and loads the demo accounts plus two weeks of campus activity |
| `4 - Start for phones on the same Wi-Fi.bat` | Asks which data to use, then lets a phone on the same Wi-Fi open the pages; it prints the address to type on the phone |
| `5 - Reset the website.bat` | Stops the running program, deletes the stored data and starts it again with fresh demo data (it asks: clean or full). Use it between two demonstrations |

There is no reset button inside the website on purpose: someone who is only browsing the pages must
not be able to wipe the data. Resetting is done from the computer the program runs on.

The files look for the program next to themselves first, then in `build\Release`. To run the system
on a computer without Visual Studio, copy `smart_campus_parking.exe`, the `web` folder, the five
files and the three Visual C++ runtime DLLs (`msvcp140.dll`, `vcruntime140.dll`,
`vcruntime140_1.dll`) into one folder.

## Run it on Windows with Visual Studio 2022

You need Visual Studio 2022 with the **Desktop development with C++** workload (it includes CMake).
Nothing else has to be installed: every library the project uses is in `third_party/`.

1. Put the project folder somewhere with a simple path, for example `C:\dev\smart-campus-parking`.
   Avoid folders whose names contain Arabic letters or other non-English characters.
2. In Visual Studio choose **File > Open > Folder...** and pick the project folder (the one that
   contains `CMakeLists.txt`).
3. Wait until the Output window shows **CMake generation finished**.
4. In the toolbar, open the **Select Startup Item** drop-down (next to the green arrow) and choose
   **smart_campus_parking.exe**.
5. Press **Ctrl+F5**. The first build compiles SQLite and GoogleTest and takes a few minutes; later
   builds take seconds.
6. A console window appears with the address. Open **http://localhost:8080** in a browser.
7. Sign in with one of the [demo accounts](#demo-accounts).

To stop the program, press Ctrl+C in the console window or close it.

If port 8080 is already in use, start the program with `--port 8090` (in Visual Studio:
**Debug > Debug and Launch Settings for smart_campus_parking**, add `"args": ["--port", "8090"]`).

## Run it from a command line

Windows, in **Developer PowerShell for VS 2022**:

```powershell
cmake -S . -B build
cmake --build build --config Release
build\Release\smart_campus_parking.exe
```

Linux or macOS (needs CMake 3.20+ and a C++17 compiler):

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/smart_campus_parking
```

Options:

| Option | Effect |
|---|---|
| `--port N` | Listen on port N instead of 8080 |
| `--reset` | Delete all stored data and load the demo data again |
| `--full-demo` | Delete all stored data and load the demo data plus two weeks of activity ([full demo data](#full-demo-data)) |
| `--lan` | Accept connections from other devices on the same network (phones); without it only this computer can open the pages |

## Demo accounts

Every account uses the password **`Parking@2026`**. The sign-in page also has one-click buttons that
fill these in.

| Role | Email | Starts with |
|---|---|---|
| Student | `student@campus.edu` (Omar Hassan) | Vehicle ABC1234 and an active monthly Student-zone permit |
| Student | `sara@campus.edu` (Sara Mahmoud) | Nothing yet: use her to register a vehicle and buy a permit |
| Faculty | `faculty@campus.edu` (Dr. Laila Mansour) | Vehicle STF2020, no permit |
| Security Officer | `officer@campus.edu` (Youssef Nabil) | Patrol and ticket screens |
| Parking Admin | `admin@campus.edu` (Mona Farouk) | Prices, lots, appeals, reports, logs |
| Finance Officer | `finance@campus.edu` (Hany Samir) | Cash desk and refunds |

Visitors do not have accounts. They use **Visitor pass** on the sign-in page.

The demo campus has four lots, each with its own gate: Student Lot A (12 spaces), Staff Lot B (8),
Visitor Lot C (6) and Accessible Lot D (4).

### Full demo data

`--full-demo` (or `3 - Start with full demo data.bat`) loads the accounts above and then plays two
weeks of campus life through the real services, exactly as if people had clicked through the pages:
cars entering and leaving every day, permits bought, renewed, held for the admin, rejected, paid in
cash, declined and refunded, tickets issued, paid, appealed, waived and overdue, visitors with paid,
free and unused passes, a gate going offline, an officer opening a barrier by hand, and an unknown
car refused. Every page then has something to show: reports, logs, the cash desk, appeals,
notifications and a busy parking map. It adds these accounts (same password):

| Email | Who | What to look at |
|---|---|---|
| `karim@campus.edu` | Karim Adel, student | A ticket whose appeal was rejected, a partly refunded permit |
| `nour@campus.edu` | Nour Hassan, student | An overdue fine, so the permit is suspended and the gate refuses her |
| `hana@campus.edu` | Hana Youssef, student | One appeal accepted, one still waiting for the admin |
| `ali@campus.edu` | Ali Mostafa, student | A rejected request and a permit waiting for a cash payment |
| `mariam@campus.edu` | Mariam Fathy, student | A request held for the admin (Accessible zone) |
| `ahmed.samy@campus.edu` | Ahmed Samy, staff | A permit paid in cash at the finance desk |
| `khaled@campus.edu` | Dr. Khaled Ibrahim, faculty | Sponsored a visitor, so her exit was free |
| `mostafa@campus.edu` | Mostafa Tarek, staff | A ticket paid in cash, a weekly permit |

## Run the automated tests

The tests use GoogleTest and need no browser and no database file: each test builds the whole system
in memory with a fake clock and a fake payment gateway.

- **Visual Studio:** choose **scp_tests.exe** as the startup item and press Ctrl+F5, or open
  **Test > Test Explorer** and choose **Run All**.
- **Command line:** `ctest --test-dir build -C Release --output-on-failure`, or run
  `build\Release\scp_tests.exe` (Windows) / `./build/scp_tests` (Linux, macOS) directly.

There are 97 tests:

| File | What it covers |
|---|---|
| `tests/acceptance/AcceptanceTests.cpp` | The eight acceptance tests of Phase 2 Section 10, named `AT01_...` to `AT08_...`, each quoting the criteria it checks |
| `tests/unit/ModelTests.cpp` | State transitions of permits, spots and tickets (STD-1, STD-2, STD-3), money, input validation, password hashing |
| `tests/unit/ServiceTests.cpp` | Fee strategies, the fine policy, the use-case exception flows (UC-01 to UC-09), choosing a parking bay, one stay per car at the gates, removing a vehicle and what happens to its permit, that data survives closing and reopening the database, and that the full demo data goes through the rules without an error |
| `tests/unit/RuleAuditTests.cpp` | Twelve rule checks, `Audit01_...` to `Audit12_...`, one for each weakness found in a review of a similar parking system (for example: an exit for a car that never entered must not free a space; two accounts cannot share one university ID). The list is in [docs/design_changes.md](docs/design_changes.md), section 9 |

To run only the acceptance tests: `scp_tests --gtest_filter=AcceptanceTest.*`

Each push to GitHub also builds the project and runs these tests on Windows and Linux
(`.github/workflows/build.yml`); the result shows as a tick or a cross next to the commit.

## A five-minute tour

Two screens at the bottom of the menu stand in for the hardware: **Gate** (a gate's camera, QR
scanner and barrier) and **Cameras, clock and devices** (called the simulator below). They are open to
everyone, so they can sit in a second browser tab during a demo.

1. Open **http://localhost:8080**. Someone who is not signed in gets the welcome page: what the
   system does, how full each lot is right now, the prices and the fines. Choose **Sign in** and sign
   in as `student@campus.edu`. The overview shows the active permit, its QR code and the live
   free-space counts.
2. Open **Gate**, choose Gate 1, type plate `ABC1234` and choose **Send vehicle to the gate**. The
   barrier opens and the decision time is shown (AT-01). **Guide me to my bay** draws the way to the
   bay that was held. Send the car in a second time: it is refused, because it is already inside
   (one stay per car). Then send it with direction Exiting.
3. Tick **The plate is covered in mud...** and send it in again: the gate asks for the QR code. Copy
   the code from the permit page and scan it (AT-02).
4. Sign in as `officer@campus.edu`, open **Patrol**, check plate `ABC1234` in Staff Lot B. The check
   says the permit is not valid there; issue a ticket with a note and a photo (AT-07).
5. Go back to the gate, send `ABC1234` out and in again: entry is granted and Security receives a
   repeat-violator alert (AT-08).
6. From the sign-in page choose **Visitor pass**, fill in the form, then use the pass at Gate 3. In
   the simulator move the clock forward two hours and scan the pass on the way out: the fee is
   EGP 20.00 and the barrier opens only after payment (AT-05).
7. Sign in as `student@campus.edu` and open **Parking map**. Free bays in the zones of your permit
   have a dashed yellow outline: click one to hold it for 10 minutes, or choose **Hold the nearest
   spot**. Clicking another bay moves the hold. A visitor can do the same in the visitor lot from
   the pass page.
8. Open **Vehicles**. A car that is on campus shows where it is, with **Find my car**. **Remove**
   takes a car off the account; if it is the only car on a permit the question says that the permit
   ends too. A car that is inside the campus cannot be removed until it has left.
9. Choose the language button at the bottom of the menu: every page switches to Arabic, laid out
   right to left. Choose it again for English.

A longer script, with what to say at each step, is in [docs/demo_script.md](docs/demo_script.md).

## How the code is organised

```
smart-campus-parking/
  CMakeLists.txt          build description (program + tests)
  src/
    main.cpp              starts everything; the only place that builds real devices
    models/               the classes of the Phase 2 class diagram (Model)
    services/             the use cases and the interfaces they depend on (Model)
    repositories/         storage interfaces, and their SQLite versions in sqlite/ (Model)
    controllers/          one thin class per area; turns a request into a service call (Controller)
    views/                functions that build the HTML pages (View)
    http/                 small wrapper around the web server library
    adapters/             simulated camera, barrier, payment gateway; clock; password hashing
    app/                  Application (creates and connects every object) and the demo data
    config/               every adjustable number in one struct
    common/               small helpers: time, strings, SHA-256, errors
  web/static/             style sheets, scripts (with the Arabic dictionary), fonts
  tests/                  acceptance and unit tests
  docs/                   design and testing documents
    course-material/      Phase 1 and 2 documents and the .drawio diagram sources
    project-history/      how the project was built and every decision the team made
  tools/                  include checker; browser end-to-end tests (Playwright); study deck printer
  third_party/            bundled libraries (not our code)
  CLAUDE.md, .claude/     briefing, settings and skills for Claude Code
```

```mermaid
flowchart LR
    Browser -->|request| C[Controllers]
    C -->|calls| S[Services]
    S --> M[Model classes]
    S -->|interfaces| R[Repositories]
    R --> DB[(SQLite file)]
    S -->|interfaces| A[Simulated devices]
    C -->|page data| V[Views]
    V -->|HTML| Browser
```

Three rules keep the layers apart. The build checks the first one: models, services and storage are
compiled into their own library (`scp_core`), and the test program links only that library, so it
would not build if any of them used the web code.

- Models and services never produce HTML and never read a request.
- Views and controllers contain no parking rules. A controller checks who is signed in, calls one
  service and picks a page.
- Only the files in `src/repositories/sqlite/` contain SQL.

The four object-oriented principles and the five SOLID principles are each mapped to concrete
classes in [docs/discussion_guide.md](docs/discussion_guide.md).

## Simulated in this prototype

Real cameras, barriers and banks are outside a course prototype. Each one sits behind an interface in
`src/services/Ports.h`, and `src/adapters/` holds a stand-in that can be replaced without touching
the rules.

| Real thing | Interface | Stand-in |
|---|---|---|
| Plate camera and vehicle-recognition model | `PlateRecognizer` | The plate, colour and model are typed on the Gate screen; a tick box makes the plate unreadable |
| Gate barrier | `Barrier` | Records that it opened and animates on screen; a fault can be switched on in the simulator |
| Payment provider | `PaymentGateway` | A "provider page" with Approve and Decline buttons. No card number is ever typed, sent to or stored by this program (NFR4) |
| Space cameras in the lots | `ParkingSpaceService` events | Selecting a bay in the simulator reports "a car arrived" or "the car left" |
| QR scanner | text field | The code under the QR image is pasted into the Gate screen |
| SMS and email | `Notifier` | An in-app inbox (**Notifications** in the menu, with an unread count) |
| Network outage at a gate | `Gate` online flag | An online/offline switch per gate in the simulator |
| Time passing | `Clock` | The simulator can move the clock forward (15 minutes to 31 days) |
| Campus single sign-on | `AuthService` | Local accounts with salted, hashed passwords |

## Settings

All adjustable numbers are fields of `AppConfig` (`src/config/AppConfig.h`). Prices and fines are
data, not code: the Parking Admin changes them on the **Fees and fines** page.

| Setting | Value |
|---|---|
| Currency | EGP |
| Permit price, every zone | Weekly EGP 250, Monthly EGP 800, Annual EGP 4,000 |
| Visitor parking | EGP 10 per hour, charged by the minute |
| Visitor grace period | 15 minutes free; after that the whole stay is charged |
| Vehicles per account | 3 |
| Fines | No permit EGP 200, wrong zone EGP 150, expired pass EGP 100, accessible-space misuse EGP 500 |
| Repeat-offender surcharge | +25% per earlier confirmed ticket, at most +100% |
| Fine due | 14 days; after that the owner's permits are suspended until it is paid |
| Appeal window | 7 days from the ticket |
| "Hold the nearest spot" or a chosen bay | Held for 10 minutes |
| Visitor pass start time | Now or later; a time up to 15 minutes ago is still accepted |
| Stays per car | One: a car that is recorded as inside is refused at every entry gate until it leaves |
| Access-log retention | 30 days, except entries linked to a ticket |
| Permits sold per zone | Up to 200% of the zone's spaces (not every permit holder parks at once) |

## Where the data lives

The program creates `data/parking.db` (SQLite) and `data/uploads/` (registration documents and
ticket photos) inside the project folder the first time it runs. Data survives a restart. The `data`
folder is listed in `.gitignore` and is never committed.

To start again from the demo data, double-click `5 - Reset the website.bat`, or run with `--reset`,
or simply delete the `data` folder. To start again with the full demo data, run with `--full-demo`.

The database has no column for card numbers. Passwords are stored as a salted SHA-256 hash (2,000
rounds), never as text.

## Documents

| File | What it is for |
|---|---|
| [docs/refined_class_diagram.md](docs/refined_class_diagram.md) | The refined class diagram (drawn by GitHub from the text) |
| [docs/design_changes.md](docs/design_changes.md) | Every change from the Phase 2 design and the reason, by SOLID principle |
| [docs/design_decisions.md](docs/design_decisions.md) | Contradictions between the Phase 2 diagrams and how each was settled |
| [docs/traceability.md](docs/traceability.md) | Requirement to use case to class to test |
| [docs/manual_testing.md](docs/manual_testing.md) | Manual test cases with results |
| [docs/demo_script.md](docs/demo_script.md) | A ten-minute demonstration, step by step |
| [docs/discussion_guide.md](docs/discussion_guide.md) | Study notes for the discussion: MVC, OOP, SOLID, patterns, likely questions |
| [docs/project_recap.md](docs/project_recap.md) | The whole project on one page: what it does, how it is built, every value and decision, tests, what is left |
| [docs/study_deck.pdf](docs/study_deck.pdf) | Ten study slides for the discussion: what is graded and our answer, MVC, OOP, SOLID, what is new, ten practice questions, the demo route. Written in [docs/study_deck.html](docs/study_deck.html); `python tools/make_study_deck.py` prints the PDF |
| [docs/github_setup.md](docs/github_setup.md) | Putting the project on GitHub and sharing the work between four people |
| [docs/project-history/decisions_log.md](docs/project-history/decisions_log.md) | Who decided what and when, verification done, next steps |
| [docs/course-material/](docs/course-material/) | Phase 1 and Phase 2 documents and the ten diagram sources |
| [tools/browser-tests/README.md](tools/browser-tests/README.md) | Browser end-to-end checks that produced the manual test results |

## Working on it with Claude Code

The project is ready for [Claude Code](https://code.claude.com). `CLAUDE.md` tells Claude Code what
the project is, how to build and test it, the architecture rules and the decisions already made, so a
new session starts with the full context. `.claude/settings.json` lets it run the build and test
commands without asking each time, and `.claude/skills/` adds four commands: `/build-and-test`,
`/check-docs`, `/browser-check` and `/discussion-prep`.

Open a terminal in the project folder and run `claude`, or open the folder in VS Code with the
Claude Code extension. A good first request: *"Run /build-and-test and fix anything Visual Studio
reports."*

## Known limits

- It is a prototype for one computer: the server listens on `localhost` only and handles one request
  at a time. That is enough for a demo and keeps the code free of locking.
- Sign-in sessions are kept in memory, so everyone is signed out when the program restarts.
- The 2.0 s gate limit and the 3.0 s occupancy limit (NFR1) are measured for the software decision
  only. Camera, network and barrier delays do not exist here.
- NFR2 (Android and iOS apps) is met as a responsive web page that works on a phone browser, not as
  native apps.
- The database file and the connection to the browser are not encrypted. NFR4 and UC-01 ask for
  encrypted storage and traffic; a real deployment would add HTTPS and an encrypted database
  (for example SQLCipher). What the prototype does do: passwords are stored only as salted hashes
  and card details are never received or stored.
- UC-07 flow 6b (the officer's phone keeps a ticket while offline and sends it later) is not
  built, because the prototype has no separate phone app that could lose its connection.
- The server writes every page in English. Arabic mode translates the pages in the browser
  (`web/static/i18n.js` with the dictionary `web/static/i18n-ar.js`) and turns the layout right to
  left. Text that people typed (names, notes, car models) stays as typed, and a sentence that is
  missing from the dictionary stays in English. The choice is remembered by the browser, not by the
  account.
- Member cash payments are a deliberate exception to "all payments through the gateway"; the reason
  is in [docs/design_decisions.md](docs/design_decisions.md).

## Third-party code

SQLite, cpp-httplib, GoogleTest, Nayuki's QR Code generator and the Barlow typeface are bundled
unchanged. Versions and licences are listed in [third_party/README.md](third_party/README.md).
