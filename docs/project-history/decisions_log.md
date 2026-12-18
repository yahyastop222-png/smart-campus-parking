# Project history and decisions log

How Phase 3 was produced, in order, with every choice the team made. The design reasoning behind each
choice is in [../design_decisions.md](../design_decisions.md); this file records *who decided what and
when*, so that work can continue in another tool (Claude Code) without losing context.

All work up to 17 December 2026 was done with Claude in the Claude app.

## 1. Study of Phases 1 and 2 (before any code)

The team uploaded the Phase 1 requirements PDF, the Phase 2 design PDF and the ten `.drawio` sources
(now in [../course-material/](../course-material/)) and asked for:

- a brief of what Phase 3 requires and how to do it well;
- a detailed prompt to build it: [phase3_build_prompt.md](phase3_build_prompt.md);
- study notes for the discussion: [phase3_study_guide_before_build.md](phase3_study_guide_before_build.md).

Both documents were written before the build and before the team chose C++. They suggest Python or
Java; where they differ from the finished project, the project's own documents win
(`docs/discussion_guide.md` replaces the study guide).

## 2. Choices made by the team before the build

| Question | Team's answer |
|---|---|
| Programming language | **C++** (C++17 was used) |
| Interface | **Web pages in a browser** |
| Storage | **SQLite database file** |
| Build machine | **Windows, Visual Studio 2022** |
| A vehicle with an unpaid ticket at the gate | **Alert Security always; block only when the fine is overdue** |
| Permit approval | **Automatic, with a Parking Admin for held cases** |
| Cash payments | **Also allow cash** (members reserve, a Finance Officer confirms; visitor exit stays gateway-only) |
| Currency and prices | **EGP; annual permit EGP 4,000** |
| Other default values (weekly 100, monthly 300, visitor 10/h per minute, grace 15 min, 3 vehicles, fines 200/150/100/500, fine due 14 days, appeal 7 days, spot hold 10 min) | **Accepted** |
| Cash flow as described | **OK** |

Interpretation note: "annually 4k EGP" was read as the annual plan costing EGP 4,000, with weekly and
monthly kept at the proposed 100 and 300.

Values added during the build that the team had **not yet confirmed** at this point (both confirmed
on 18 December 2026, see section 7):

- Repeat-offender surcharge: +25% per earlier confirmed ticket, capped at +100% (SD-5 mentions it
  without numbers). Set `repeatOffenderSurchargePercent` to 0 in `src/config/AppConfig.h` to disable.
- Permits sold per zone: up to 200% of the zone's spaces (`permitAllocationPercent`).

## 3. Build (17 December 2026)

Order of work: project skeleton and vendored libraries; models (Section 11 refined); SQLite
repositories; services; simulated devices and composition root; automated tests; web interface
(controllers, views, styles); documentation; packaging.

Design refinements are listed in [../design_changes.md](../design_changes.md) (by SOLID principle) and
contradictions between Phase 2 diagrams in [../design_decisions.md](../design_decisions.md).

## 4. Verification done before hand-over

| Check | Result |
|---|---|
| Build with GCC 13.3 (`-Wall -Wextra -Wpedantic -Wconversion -Wshadow`) | No warnings |
| Build with Clang 18, warnings as errors | Passes |
| Cross-compile for Windows (zig/MinGW, not MSVC) | Compiles and links; could not be run |
| Automated tests (GoogleTest) | 70 of 70 pass, including AT01 to AT08 |
| Header-include check (`tools/check_includes.py`) | No problems |
| 26 manual test cases in Chrome on a fresh database (`tools/browser-tests/manual_tests.py`) | All as expected; results in `docs/manual_testing.md` |
| Demo script Parts 1 to 6 in Chrome (`tools/browser-tests/demo_check.py`) | All steps OK, no HTTP errors, no script errors |
| Clean copy unzipped and built from the README instructions | Builds, 70/70 tests pass |
| Visual Studio 2022 / MSVC | **Not done yet**; first step for the team |

Small fixes made during verification: wording "vehicle(s)" in the capacity warning; refunds the
gateway rejects are now audited and alert the finance office (UC-09 6a); a test for UC-01 4c (missing
document); the housekeeping message now says what it removed; duplicated QR-length constant moved to
`common/Token.h`.

## 5. Hand-over to Claude Code (18 December 2026)

Added for working in Claude Code:

- `CLAUDE.md`: the briefing Claude Code reads at the start of every session.
- `.claude/skills/`: `/build-and-test`, `/check-docs`, `/browser-check`, `/discussion-prep`.
- `.claude/settings.json`: allows the build and test commands to run without a prompt each time.
- `docs/course-material/`: Phase 1 and 2 documents and diagram sources.
- `docs/project-history/`: this log, the original build prompt and study guide.
- `tools/`: the include checker and the browser test scripts with their fixtures and last results.

## 6. Next steps for the team

1. ~~Build in Visual Studio 2022 and run `scp_tests`.~~ Done on 18 December 2026: no warnings,
   70/70 tests pass.
2. ~~Create the GitHub repository and push.~~ Done; the first Actions run passed on Windows and
   Ubuntu.
3. ~~Decide on the two unconfirmed values in section 2.~~ Both confirmed on 18 December 2026.
4. Repeat the manual test cases on Windows and add your own screenshots to `docs/manual_testing.md`.
   The scripted Windows run was done on 18 December 2026; each member still repeats their own cases
   by hand (split in `docs/discussion_guide.md` section 12).
5. Each member studies their area from `docs/discussion_guide.md` section 12 and rehearses
   `docs/demo_script.md`. Owners agreed on 18 December 2026.

## 7. Additions after hand-over (18 December 2026)

Asked for by the team after the first GitHub push; each one was built with Claude Code, tested and
reviewed before it was committed.

| Addition | What the team decided | Where |
|---|---|---|
| Page animations | Visual only: no rule changes; switched off when the computer asks for reduced motion | `web/static/style.css`, `web/static/app.js` |
| Drivers choose their bay | Members **and** visitors can click a free bay on the map or keep using "Hold the nearest spot" (both kept). Choosing another bay **moves** the hold: one hold per car. Members choose only in the zones of their running permits, visitors only in the visitor lot. | `ParkingSpaceService::reserveChosenSpot`, `VisitorPassService::holdChosenSpot`, `ParkingLot::spotToHold`; design_decisions.md Part 3 |
| Full demo data | Two demo versions: clean (`--reset`) and full (`--full-demo`, two weeks of activity played through the real services, so every page has something to show) | `src/app/ShowcaseDataSeeder.cpp`; README "Full demo data" |
| Start files | Four numbered files at the top of the project folder start the program with a double-click (keep the data, clean demo, full demo, phones on the same Wi-Fi) | `1 - ...bat` to `4 - ...bat`; README "Start it with a double-click" |
| Phones | `--lan` lets a phone on the same Wi-Fi open the pages; without it the program accepts connections from this computer only | `src/main.cpp` |

Tests after these additions: 74 of 74 pass (new: `ParkingLotTest.DriverCanChooseOnlyAFreeSpotUnderCapacity`,
`UC03_DriverChoosesAFreeSpotAndKeepsOneHoldPerCar`,
`UC05_VisitorChoosesASpotInTheVisitorLotWhileThePassIsValid`,
`ShowcaseDataTest.FullDemoRunsThroughTheRulesAndCoversEveryState`).

### Monthly permit price (18 December 2026)

The team noticed that 12 monthly permits (12 x EGP 300 = 3,600) cost less than the annual permit
(EGP 4,000), so nobody would buy the annual one. A two-year plan was considered and dropped. Decision:
**monthly EGP 800**; annual stays EGP 4,000 and weekly EGP 100. A year of monthly permits now costs
EGP 9,600. Changed in `DemoDataSeeder.cpp`; new test
`UC02_AnnualPermitCostsLessThanTwelveMonthlyPermits`; manual cases MT-03, MT-11 and MT-22 repeated
with the new price. Tests: 75 of 75 pass. Existing data keeps the old price until the program is
started with clean or full demo data (or the Parking Admin changes it on **Fees and fines**).

### Whole-project review (18 December 2026)

A review of every value and rule for whether they make sense together led to these team decisions:

| Item | Decision |
|---|---|
| Weekly permit price | Raised from EGP 100 to **EGP 250**: at 100, a month of weekly permits (about EGP 430) cost less than the new monthly permit. Now about EGP 1,070, so each longer plan is the better deal. New test `UC02_AMonthOfWeeklyPermitsCostsMoreThanAMonthlyPermit`. |
| Repeat-offender surcharge (+25% per earlier ticket, at most +100%) | **Confirmed** |
| Permits sold per zone (up to 200% of spaces) | **Confirmed** |
| README wording | The spot-hold row now uses the button's name, "Hold the nearest spot" |
| MT-25 revenue figure | Kept as recorded on 17 December, with a note that it predates both price changes |
| Project recap | Added `docs/project_recap.md` for the team |

Checked and left as they are: a EGP 200 "no permit" fine is lower than a monthly permit, but a car
without a permit is refused at the gate, so skipping the permit is not a cheaper way in; the appeal
window (7 days) closes before a fine is due (14 days). Tests: 76 of 76 pass.

### Owners, public repository and a Windows test run (18 December 2026)

| Item | Decision or result |
|---|---|
| Area owners | Accounts, vehicles, permits, payments: Mohammed Waleed Mohammed. Gate, visitors, parking spaces: Mohamed Ahmed Fathi Qassem. Violations, admin, finance, reports: Moaz Mostafa Mohamed Ahmed. Database, tests, build: Yahya Saleh Ibrahim Mohamed. Each owner also repeats the manual cases of their area. Written into `docs/discussion_guide.md` section 12, `docs/github_setup.md` section 8, the recap and the "Who should know what" slide. |
| Repository | Made public, so the examiner can open it without an invitation. Yahya invites the other three as collaborators. |
| Browser tests on Windows | Python and Playwright installed. All 26 manual cases and all demo-script steps passed against the Visual Studio build. `docs/manual_testing.md` was regenerated from this run; the screenshots that showed old prices (permit, payments, reports) were replaced. |
| Browser test fix | The report figures count up from zero as an animation, and the script had read one mid-count. The scripts now ask the browser for reduced motion, which the pages already honour, so they read final values. |
| Portable copy | Now also carries the recap, the study slides (PDF), the discussion guide and the demo script in a `docs` folder. |

### One stay per car, vehicle removal, rule audit, welcome page and Arabic (18 December 2026)

Asked for after a second project with the same requirements had been extended and reviewed: bring
what was fixed and added there into this project, keep this project's look, and be more ambitious
with the design. Built with Claude Code and, at Yahya's request, committed and pushed the same day
together with the items in the next section.

| Item | Decision or result | Where |
|---|---|---|
| The same car entering twice | Refused while its entry record is open, by plate and by QR code. A Security Officer corrects a missed exit with a manual override that names the plate. An offline gate still admits a listed plate and keeps one open entry. | `GateAccessService`; MT-27 |
| Removing a vehicle | **Team's choice:** remove the car and end a permit that covers only that car (no automatic refund; the Finance Officer can refund). A car that is inside cannot be removed. | `VehicleService::removeVehicle`, `PermitService::releaseVehicle`, `DigitalPermit::endEarly`; MT-28 |
| Rule audit | The twelve weaknesses found in the other project were checked here: nine not possible, three fixed (visitor pass in the past, any text as the plate of a ticket, two accounts with one university ID). One test each. | `tests/unit/RuleAuditTests.cpp`; design_changes.md section 9 |
| Welcome page | Shown at `/` to someone who is not signed in. Own design in this project's style (asphalt, lane line, parking-sign blue, number plates), not a copy of the other project's page. | `src/views/LandingViews.cpp`, `web/static/landing.css`, `landing.js` |
| Way to the bay | "Guide me to my bay" on the gate screen and "Find my car" under Vehicles. | `views::bayGuide`, `findCarPage`, `ParkingSpaceService::spotHeldFor` |
| Animations | More detailed gate scene and page motion; all of it is switched off by "reduce motion". | `web/static/style.css`, `app.js` |
| Arabic | **Team's choice:** yes. A language button on every page; done in the browser only, so no rule and no test depends on the language. | `web/static/i18n.js`, `i18n-ar.js` |
| Resetting | **Team's choice:** a double-click file only, no button in the website. | `5 - Reset the website.bat` |
| Database | A unique index on the university ID was added. It is created when the program starts; a database that already holds two accounts with the same ID must be reset once (`5 - Reset the website.bat` or `--reset`). The demo data has no such accounts. | `Schema.cpp` |

Checks on Windows (Visual Studio 2022 Build Tools, Release): zero warnings; 97 of 97 tests pass (76
before; 9 new service tests, 12 audit tests); the include check passes; all 29 manual cases and every
demo-script step pass in the scripted browser run, which was done on a separate copy of the program so
the team's stored data was not touched. `docs/manual_testing.md` and the screenshots in
`docs/screenshots/` were regenerated from that run. Arabic coverage was checked by opening every page
reachable from the menus for each demo role and by running the 29 manual cases with the translator's
report switched on; what is left in English is text that people typed (names, notes, car models).

### Shorter study slides, team tables in the README, portable copy (18 December 2026)

Asked for by Yahya after the additions above.

| Item | Decision or result | Where |
|---|---|---|
| Study slides | Cut from 24 slides to 10, to be as short as possible and still easy to explain: the pitch and the numbers, what is graded and our answer, MVC, OOP, SOLID, the four core features, data and testing, what is new, ten practice questions, the demo route with the owners. The slides are now an HTML page in the project's style; a script prints the PDF and stops if a slide is too full. | `docs/study_deck.html`, `tools/make_study_deck.py`, `docs/study_deck.pdf` |
| README | A team table (name and ID, as on the Phase 1 and Phase 2 cover pages), under it the assigned work of each member (area, what it covers, main code, manual cases), and a screenshot gallery with the new pages. | `README.md`, `docs/screenshots/` |
| Portable copy | Rebuilt with the current program, the fifth start file, the welcome page and Arabic files, and the current documents. It is a zip outside the repository. | `SmartCampusParking-portable.zip` |
| GCC | Built with GCC 15 on Windows (MSYS2) as a stand-in for the Linux build: one warning in a test (a loop that copied a string), fixed; zero warnings and 97 of 97 tests after that. | `tests/unit/RuleAuditTests.cpp` |

Not done: the two class-diagram images in `docs/diagrams/` (`domain_model.png`,
`services_and_interfaces.png`) were not redrawn; the `.mmd` text beside them and
`refined_class_diagram.md` are current.
