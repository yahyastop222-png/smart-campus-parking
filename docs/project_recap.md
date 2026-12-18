# Project recap

The whole project on one page, as it stands on 18 December 2026: what the system does, how it is
built, every value and decision, how it is tested, how to run it, and what is left for the team. Each
section links to the document that has the details.

## 1. The project in one paragraph

Smart Campus Parking is the Phase 3 prototype of the parking and permit system designed in Phases 1
and 2. Campus members register cars and buy digital permits, gates decide who may enter, drivers pick
a parking bay on a live map, visitors get one-time QR passes and pay on the way out, security officers
check parked cars and issue tickets, members pay or appeal, and administrators and finance officers
manage prices, capacities, appeals, cash and refunds. It is written in C++17 with an MVC architecture,
keeps its data in one SQLite file and is used through web pages served by the program itself.

## 2. Status

| | |
|---|---|
| Build | Visual Studio 2022 (MSVC), GCC and Clang; zero warnings |
| Automated tests | 97 of 97 pass (8 acceptance, 25 model, 52 service, 12 rule audit) |
| Manual tests | 29 cases, all passing in a scripted browser run on Windows (18 December 2026); results in [manual_testing.md](manual_testing.md) |
| Continuous build | GitHub Actions builds and tests every push on Windows and Ubuntu |
| Repository | https://github.com/yahyastop222-png/smart-campus-parking (public since 18 December 2026) |
| Study material | [discussion_guide.md](discussion_guide.md) and 10 slides in [study_deck.pdf](study_deck.pdf) |

## 3. How to run it

| You want to | Do this |
|---|---|
| Start it on the computer where it was built | Double-click a numbered file in the project folder (README, "Start it with a double-click") |
| Show the use cases step by step | `2 - Start with clean demo data.bat` (one account per role) |
| Show reports, logs and appeals with history | `3 - Start with full demo data.bat` (two weeks of activity) |
| Open it on a phone | `4 - Start for phones on the same Wi-Fi.bat`, then type the address it prints |
| Wipe the data between two demonstrations | `5 - Reset the website.bat` (stops the program, deletes the data, starts again) |
| Read the pages in Arabic | The language button at the bottom of the menu |
| Run it on a laptop without Visual Studio | Copy the program, the `web` folder, the five start files and the three runtime DLLs into one folder |
| Build it | Developer PowerShell for VS 2022: `cmake -S . -B build`, then `cmake --build build --config Release` |
| Run the tests | `ctest --test-dir build -C Release --output-on-failure` |

Every demo account uses the password `Parking@2026`. The accounts are listed in the README; the full
demo adds eight more people, each showing a different situation.

## 4. What the system does, by role

| Who | What they can do | Phase 2 |
|---|---|---|
| Campus member (student, faculty, staff) | Register up to 3 cars with a document and remove them again (a permit that covers only that car ends with it); find where a car is; request, pay for and renew permits (gateway or cash); link a second car; see the QR code; hold the nearest spot or click a free bay; pay or appeal tickets; see payments and notifications | UC-01, UC-02, UC-04, US-01 to US-06 |
| Visitor (no account) | Request a one-time pass, hold a bay in the visitor lot, enter and leave with the QR code, pay by the minute at the exit (free within 15 minutes or when a faculty/staff host sponsors) | UC-05, UC-06, AT-05 |
| Gate (simulated) | Read the plate, fall back to the QR code, open or refuse, refuse a car that is already inside, show the way to the held bay, alert Security, keep working offline from a stored list | UC-03, AT-01, AT-02, AT-08, NFR3 |
| Security officer | Check a parked car, issue a ticket with photos, see alerts, open a barrier by hand (naming a plate corrects a missed exit) | UC-07, AT-07 |
| Parking admin | Change prices and fines, change lot capacity, approve or reject held permit requests, decide appeals, see reports, access logs and the audit trail | UC-08, US-12 |
| Finance officer | Confirm or cancel cash payments, issue full or partial refunds | UC-09 |

Cameras, barriers and the payment provider are simulated behind interfaces; the **Cameras, clock and
devices** page stands in for them during a demo.

## 5. How it is built

**MVC.** Model: `src/models/` (the Section 11 classes), `src/services/` (one service per Phase 1
subsystem) and `src/repositories/` (storage; SQL only in `sqlite/`). View: `src/views/` and
`web/static/`. Controller: `src/controllers/`, 12 thin controllers derived from `BaseController`.
The model is compiled into its own library, `scp_core`, and the tests link only that library: the proof
that the model does not depend on the web pages.

**The four OOP principles**, one example each:

| Principle | Where |
|---|---|
| Encapsulation | `DigitalPermit` has no `setStatus`; the status changes only through `approve`, `suspend`, `expire` and the like, each checking the state diagram (STD-1) |
| Inheritance | `User` -> `CampusMember`, `SecurityOfficer`, `ParkingAdmin`, `FinanceOfficer`; `ParkingPass` -> `DigitalPermit`, `VisitorPass` |
| Polymorphism | `pass.validatePass(context)` in `GateAccessService`: a permit and a visitor pass answer in their own way |
| Abstraction | Device interfaces in `src/services/Ports.h`; repository interfaces in `src/repositories/Repositories.h` |

**SOLID** is applied throughout (one example per principle in [discussion_guide.md](discussion_guide.md),
section 4), and every change from the Phase 2 class diagram is listed with its reason in
[design_changes.md](design_changes.md). Patterns used: Repository, Strategy, Decorator, Observer,
Adapter, dependency injection, guarded state, value object, Post/Redirect/Get.

Numbers: about 16,600 lines of program code and 2,100 lines of tests; 12 controllers, 11 service
classes, 15 repository interfaces, 20 database tables, 4 user roles plus visitors.

## 6. Every value, and why they fit together

All of these were decided or confirmed by the team. Limits are in `src/config/AppConfig.h`; prices and
fines are data the Parking Admin can change on **Fees and fines**.

| Value | Setting |
|---|---|
| Permit prices (every zone) | Weekly **EGP 250**, monthly **EGP 800**, annual **EGP 4,000** |
| Visitor parking | EGP 10 per hour, charged by the minute; first 15 minutes free; pass valid 24 hours if unused |
| Fines | No permit 200, wrong zone 150, expired pass 100, accessible-space misuse 500 (EGP) |
| Repeat offenders | +25% on the fine per earlier confirmed ticket, at most +100% |
| Fine due | 14 days; then the owner's permits are suspended until it is paid |
| Appeal window | 7 days from the ticket |
| Spot hold | 10 minutes, one hold per car |
| Cars per account | 3 |
| Permits sold per zone | Up to 200% of the zone's spaces |
| Access logs | Kept 30 days unless linked to a ticket |
| Demo campus | Student Lot A 12 spaces, Staff Lot B 8, Visitor Lot C 6, Accessible Lot D 4 |

Checks made in the review of 18 December 2026:

- **Each longer permit is the better deal.** A month of weekly permits costs about EGP 1,070 (more
  than one monthly permit, EGP 800); a year of monthly permits costs EGP 9,600 (more than the annual
  permit, EGP 4,000). Two tests keep it that way:
  `UC02_AMonthOfWeeklyPermitsCostsMoreThanAMonthlyPermit` and
  `UC02_AnnualPermitCostsLessThanTwelveMonthlyPermits`.
- **Skipping the permit does not pay.** The EGP 200 fine is lower than a monthly permit, but a car
  without a permit is refused at the gate, and unpaid fines block buying a permit and then suspend it.
- **Appeals fit the deadline.** The appeal window (7 days) closes before the fine is due (14 days), and
  an appeal pauses the due date.

## 7. Decisions that settled the Phase 2 diagrams

Where Phase 2 documents disagreed, the team chose (details in [design_decisions.md](design_decisions.md)):

| | Decision |
|---|---|
| D1 Unpaid ticket at the gate | Always alert Security; suspend the permit (gate refuses) only once the fine is overdue |
| D2 Who approves permits | The system, automatically; requests outside the member's zone are held for the Parking Admin |
| D3 Cash and NFR4 | Cash allowed for members, confirmed by Finance; no card data anywhere; visitors pay by gateway only |
| D4 Ticket states | Two added to STD-3: Under Appeal and Waived |
| D5 Booleans vs states | Status enums that follow STD-1, STD-2 and STD-3 |
| D6 Sequence-diagram lifelines | GIVIAS, UPAM, PST, VPGen and VLog became the service classes; PID became the repositories |
| D7 Reserved spots | A driver can hold a spot (nearest or chosen); a camera can also see a car arrive without a hold |

## 8. What changed after the first version

| Change | Why |
|---|---|
| Visual Studio build fixed and verified; project put on GitHub with automatic builds | The team builds on Windows |
| Page animations (visual only) | Livelier demo; switched off when the computer asks for reduced motion |
| Drivers click a free bay to hold it (members and visitors); "Hold the nearest spot" kept | Drivers know where they want to park |
| Full demo data (`--full-demo`) next to the clean demo (`--reset`) | Every page has something to show |
| Numbered start files; phone access (`--lan`); portable copy | Easy to start on any Windows laptop |
| Study slides: first 24, then cut to 10 (`study_deck.html`, printed to PDF by `tools/make_study_deck.py`) | Discussion preparation; ten slides can be learned in one sitting |
| Monthly EGP 300 -> 800, weekly EGP 100 -> 250 | So each longer plan is the better deal |
| Repeat-offender surcharge and 200% allocation confirmed | They were the last open values |
| Owners agreed for the four areas; repository made public | Every follow-up question has an owner; the examiner can open the code |
| One stay per car at the gates; Security can correct a missed exit | The same car could enter again and again without leaving |
| A vehicle can always be removed unless it is inside; its only-car permit ends with it | A member who sold a car could not take it off the account |
| Rule audit: 12 weaknesses checked, 3 fixed, 12 tests (`RuleAuditTests.cpp`) | Mistakes found in a similar system must not exist here |
| Welcome page; "Guide me to my bay"; "Find my car"; richer gate animation | A first screen that explains the system; UC-03 step 5 was only a sentence |
| Arabic mode (in the browser only) | Asked for by the team; done in the browser so the rules stay untouched |
| `5 - Reset the website.bat`, no reset button in the pages | A clean start between demonstrations that a visitor cannot trigger |

Every change has its tests and is recorded with its date in
[project-history/decisions_log.md](project-history/decisions_log.md).

## 9. Known limits

No HTTPS or database encryption; no native phone apps (the pages work in a phone browser); no offline
ticket queue for officers (UC-07 6b); sessions are kept in memory, so a restart signs everyone out;
one request at a time. Hardware and the bank are simulated.

## 10. Who owns which part

Agreed by the team on 18 December 2026. Everyone can answer the basics (what the system does, MVC,
OOP, SOLID); each owner also knows the files of their area in depth and repeats its manual cases.
Files per area: [discussion_guide.md](discussion_guide.md), section 12. How to set it up on GitHub:
[github_setup.md](github_setup.md), section 8.

| Area | Owner | Manual cases |
|---|---|---|
| 1. Accounts, vehicles, permits, payments | Mohammed Waleed Mohammed | MT-03, MT-09, MT-10, MT-11, MT-12, MT-24, MT-28 |
| 2. Gate, visitors, parking spaces | Mohamed Ahmed Fathi Qassem | MT-01, MT-02, MT-05, MT-06, MT-13, MT-14, MT-15, MT-17, MT-18, MT-19, MT-27 |
| 3. Violations, admin, finance, reports | Moaz Mostafa Mohamed Ahmed | MT-07, MT-08, MT-16, MT-20, MT-21, MT-22, MT-25 |
| 4. Database, tests, build | Yahya Saleh Ibrahim Mohamed | MT-04, MT-23, MT-26, MT-29, and the automated tests |

## 11. Left for the team

Done on 18 December 2026: the repository is public, the owners above are agreed and on the last
study slide, and all 29 manual cases passed in a scripted browser run on Windows (MT-27
to MT-29 were added later the same day and placed by area; the team should confirm who repeats them).

1. Yahya invites the other three as collaborators (Settings > Collaborators > Add people) and each
   accepts the e-mail. Optionally, one GitHub issue per area, assigned to its owner.
2. Each member repeats their own manual cases by hand, fills in the "Repeated by the team" row with
   their name, adds a screenshot, and commits it from their own GitHub account
   ([github_setup.md](github_setup.md), section 8).
3. Each member studies their area and rehearses [demo_script.md](demo_script.md) with
   `2 - Start with clean demo data.bat`.
