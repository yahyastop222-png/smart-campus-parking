---
name: build-and-test
description: Configure, build and run every automated test of the Smart Campus Parking project, then report the result in plain words. Use after any code change.
---

Build the project and run all tests.

1. Detect the platform. On Windows use the Visual Studio generator commands from CLAUDE.md
   (`cmake --build build --config Release`, `ctest --test-dir build -C Release --output-on-failure`);
   elsewhere use the single-config commands.
2. Configure if `build/` does not exist or a `.cpp` file was added or removed since the last configure.
3. Build. If there are compiler errors or warnings in `src/` or `tests/` (ignore `third_party/`),
   show the first few with file and line, explain the cause in one or two plain sentences each, and
   propose a portable fix (it must build with MSVC, GCC and Clang). Ask before applying it unless the
   fix is a one-line obvious correction.
4. Run `ctest`. Report: number of tests passed out of the total, and for each failure the test name,
   the Phase 2 item it checks (from its name, e.g. AT05, UC06) and the failing assertion.
5. Run `python tools/check_includes.py` (or `python3`) and report any problems.
6. Finish with one line: everything green, or what still needs attention.

$ARGUMENTS
