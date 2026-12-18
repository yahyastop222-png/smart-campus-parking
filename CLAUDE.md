# CLAUDE.md

Briefing for Claude Code. Read this first in every session on this project.

## What this is

Phase 3 (implementation) of a university "Fundamentals of Software Engineering" team project:
**Smart Campus Parking & Permit Management System**. Team of four: Mohamed Ahmed Fathi Qassem,
Yahya Saleh Ibrahim Mohamed, Moaz Mostafa Mohamed Ahmed, Mohammed Waleed Mohammed.

The program is finished and working. Work from here is usually: fixing Visual Studio build problems,
small features or polish, keeping the documents in step with the code, and helping the team prepare
for the oral discussion.

- Requirements (Phase 1) and design (Phase 2): `docs/course-material/` (two PDFs and the ten
  `.drawio` diagram sources). These are the source of truth for behaviour.
- How the project got here and every decision the team made: `docs/project-history/decisions_log.md`.

### Phase 3 grading sheet (what everything is judged against)

| Item | Points |
|---|---|
| MVC object-oriented architecture implementing the Section 11 class diagram, showing Encapsulation, Inheritance, Polymorphism, Abstraction | 20 |
| Core features: user accounts, permits, space allocation and status, violation and fine processing | 15 |
| Data management (objects / JSON / CSV / SQLite) | 5 |
| Manual testing | required |
| Automated tests: at least 3 Section 10 acceptance tests with a standard framework | +10 bonus |
| Code quality and readability | 10 |

The refined design must take SOLID into account. Deliverables: source code and a GitHub repository.

## Stack

- C++17, CMake 3.20+. Team builds on **Windows with Visual Studio 2022** (MSVC). The code was
  developed and tested with GCC 13 and Clang 18 on Linux. First MSVC build done on
  2026-12-18 (VS 2022 Build Tools 17.14, MSVC 19.44): zero warnings at `/W4`, 70/70 tests pass (76/76 after later additions). If a
  Visual Studio error appears later, fix it portably (it must still build with GCC/Clang) and keep
  `/W4` clean.
- Web interface served by the program itself (cpp-httplib), pages built by C++ view functions.
- SQLite database file `data/parking.db` (created at first run; never committed).
- GoogleTest for automated tests.
- All libraries are vendored in `third_party/` and must not be edited. See `third_party/README.md`.

## Commands

Linux / macOS / Git Bash:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release     # configure (re-run after adding a .cpp file)
cmake --build build --parallel                     # build
ctest --test-dir build --output-on-failure         # all 76 tests
./build/scp_tests --gtest_filter=AcceptanceTest.*  # the 8 acceptance tests only
./build/smart_campus_parking --reset               # run with fresh demo data, http://localhost:8080
```

Windows (Developer PowerShell for VS 2022):

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
build\Release\smart_campus_parking.exe --reset
```

Program options: `--port N`, `--reset` (deletes `data/` contents and reloads demo data), `--full-demo`
(same, plus two weeks of activity from `ShowcaseDataSeeder`), `--lan` (listen on the network for phones).
The numbered `1 - ... .bat` to `4 - ... .bat` files in the project root start the built program with these.
Demo password for every account: `Parking@2026` (accounts listed in `README.md`).

Other checks:

- `python tools/check_includes.py`: every file includes the standard headers it uses (MSVC is
  stricter than GCC about this).
- `clang-format -i` with the project's `.clang-format` (Google-based, 4 spaces, 120 columns).
- Browser end-to-end checks (Playwright): see `tools/browser-tests/README.md`.
- CI: `.github/workflows/build.yml` builds and tests on `windows-latest` (MSVC) and Ubuntu.

## Project skills

Typed as slash commands (files in `.claude/skills/`):

- `/build-and-test`: configure, build, run all tests and the include check, explain any failure.
- `/check-docs [focus]`: compare the documents with the code and list differences.
- `/browser-check [demo|manual|all]`: run the Playwright end-to-end checks.
- `/discussion-prep [area]`: examiner-style practice for the oral discussion.

## Architecture (MVC)

```
src/models/        Section 11 classes (Model). No I/O, no HTML, no SQL.
src/services/      One service per Phase 1 subsystem: the use cases (Model). Ports.h = device interfaces.
src/repositories/  Repositories.h = 15 interfaces; sqlite/ = the only code with SQL.
src/controllers/   12 controllers derived from BaseController (Controller). Thin.
src/views/         Functions returning HTML (View). No rules.
src/http/          Wrapper over cpp-httplib (Router, sessions, error pages).
src/adapters/      Simulated camera/barrier/payment gateway, clocks, password hasher, file storage.
src/app/           Application = composition root (creates and wires everything); DemoDataSeeder,
                   ShowcaseDataSeeder (full demo data).
src/config/        AppConfig: every adjustable number.
src/common/        Helpers: time, strings, SHA-256, tokens, typed errors.
web/static/        style.css, app.js, fonts, favicon.
tests/             acceptance/ (AT01..AT08), unit/ (ModelTests, ServiceTests), support/TestSystem.h.
```

CMake builds `scp_core` (models, services, repositories, adapters, app, common, config) separately
from `scp_web` (http, controllers, views). Tests link only `scp_core`: that is the proof that the
model does not depend on the web layer. Keep it that way.

## Rules for changing code

1. **Business rules go in models or services, never in controllers or views.** A controller handler:
   check the role (`requireUser` / `requireRole`), read the form, call one service method, choose a
   view or redirect (`done(...)` = Post/Redirect/Get with a flash message).
2. **SQL only in `src/repositories/sqlite/`**, always with bound parameters (`Statement::bind*`).
   Schema changes go in `Schema.cpp`; remind the user to run with `--reset` afterwards.
3. **Services depend on interfaces** (repositories, `Ports.h`) received in the constructor. New
   concrete classes are created only in `Application.cpp` (and `main.cpp` for real devices).
4. **State changes go through named model methods** that check the current state and throw
   `InvalidStateTransitionError` (STD-1 permit, STD-2 spot, STD-3 ticket). No status setters.
5. **No magic numbers**: limits go in `AppConfig`; prices and fines are data (tariffs, rules).
6. **Errors**: throw the typed exceptions in `src/common/Errors.h`, with a message written for the
   end user. `BaseController::attempt` turns them into flash messages.
7. **Money** is `Money` (whole piasters, EGP), never `double`.
8. **Every behaviour change gets a test** in `tests/` (use `TestSystem` with `FakeClock` and
   `FakePaymentGateway`). All tests must pass before a commit.
9. **Comments say why** and reference Phase 2 where relevant (`// UC-09 3a`, `// AT-05`, `// SD-1`).
   Keep the existing comments that mark the OOP principles (`// POLYMORPHISM: ...`).
10. **Keep the documents true.** If a change affects behaviour, names, routes or test names, update:
    `README.md`, `docs/traceability.md`, `docs/manual_testing.md` (via
    `tools/browser-tests/make_manual_doc.py`), `docs/refined_class_diagram.md` and
    `docs/diagrams/*.mmd`, `docs/design_changes.md`, `docs/design_decisions.md`,
    `docs/discussion_guide.md`, `docs/demo_script.md`. Test counts appear in several of these.
11. Source files stay ASCII; no compiler warnings with GCC (`-Wall -Wextra -Wpedantic -Wconversion
    -Wshadow`), Clang or MSVC `/W4`.
12. UI copy: plain sentence case, says exactly what happens ("Send vehicle to the gate", not
    "Submit"); errors say what went wrong and how to fix it. Visual style: asphalt sidebar with a
    yellow dashed lane line, parking-sign blue, Barlow / Barlow Condensed, number-plate badges.
    No all-caps labels.

## Decisions already made (do not reopen without asking the user)

Full reasoning in `docs/design_decisions.md`.

- Currency EGP. Permits: weekly 250, monthly 800, annual 4,000 (same in every zone). Until 2026-12-18 weekly was
  100 and monthly 300; raised so that each longer plan is the better deal for its length.
- Visitors: EGP 10/hour charged per minute; 15-minute grace period; pass valid 24 h if unused;
  one entry and one exit; faculty/staff host sponsoring makes it free.
- Max 3 vehicles per account. Fines: NO_PERMIT 200, WRONG_ZONE 150, EXPIRED_PASS 100,
  ACCESSIBLE_MISUSE 500. Fine due after 14 days. Appeal window 7 days. Spot hold 10 minutes.
- Unpaid ticket at the gate: always alert Security and block permit purchase/renewal; the permit is
  suspended (gate denies) only once the fine is overdue. Paying reinstates.
- Permit approval: automatic; requests outside the member's own zone are held for a Parking Admin.
- Cash allowed for members (Finance Officer confirms); visitor exit is gateway-only. No card data
  anywhere (NFR4); the gateway receives a token.
- Hardware is simulated behind interfaces; `GateController` from Phase 2 is named `Gate`.
- Occupancy comes from bay-camera events; a gate entry only holds a suggested spot for 10 minutes.

## Open items

- Confirmed by the team on 2026-12-18 (no longer open): repeat-offender surcharge (+25% per prior
  confirmed ticket, max +100%, `AppConfig::repeatOffenderSurchargePercent`) and permit allocation of
  200% of zone capacity (`permitAllocationPercent`).
- Whole-project recap for the team: `docs/project_recap.md`.
- None for the build: the local MSVC build and the first GitHub Actions run (Windows + Ubuntu, run #1,
  commit d997483) both passed on 2026-12-18.
- Known limits (README): no HTTPS or database encryption, no native phone apps, no offline ticket
  queue for officers (UC-07 6b), sessions in memory, one request at a time.
- `docs/manual_testing.md` results come from a scripted Windows run (18 December 2026, Playwright,
  reduced motion); each case has a row for a team member to repeat it by hand and add screenshots.

## Working with this user

- The team wants to be **asked before any significant change** or whenever a design question is open.
  Small, obvious fixes (a typo, a compile error) can go ahead; say what changed.
- Explain in plain language: they are students preparing to defend the design orally. When a change
  touches MVC, OOP or SOLID, say in one or two sentences which principle it serves.
- Do not commit or push unless asked. Commits should be made by the team members themselves under
  their own names (the examiner reads the history; see `docs/github_setup.md`).
