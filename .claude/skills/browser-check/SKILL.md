---
name: browser-check
description: Run the Playwright end-to-end checks (demo script and/or the 29 manual test cases) against a fresh build and summarise the results.
disable-model-invocation: true
---

Run the browser checks described in `tools/browser-tests/README.md`.

1. Make sure the program is built (use the build-and-test skill if not) and that Playwright is
   installed (`python -m playwright --version`; if missing, ask before installing it).
2. Warn the user that these checks use `--reset`, which deletes the data in `data/`, and wait for a
   yes unless they already said so.
3. Argument `demo` (default): start the program with `--reset` on port 8087 in the background, run
   `python tools/browser-tests/demo_check.py http://127.0.0.1:8087`, then stop the program.
   Argument `manual`: run `python tools/browser-tests/manual_tests.py --exe <path to the built program>`.
   Argument `all`: both.
4. Report OK/FAIL counts and every FAIL line with a short explanation of the likely cause (a changed
   label, a real bug, or a timing issue).
5. After a `manual` run, ask whether to regenerate `docs/manual_testing.md` with
   `make_manual_doc.py` (pass today's date and the build description).

Argument: $ARGUMENTS
