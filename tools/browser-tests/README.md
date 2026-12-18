# Browser tests

End-to-end checks that click through the real web pages in a headless browser. They complement the
GoogleTest tests in `tests/` (which test the model without any pages) and are how the results in
`docs/manual_testing.md` were produced.

| File | What it does |
|---|---|
| `manual_tests.py` | Runs the 29 manual test cases (MT-01 to MT-29) on a fresh database and saves what each page showed to `results/manual_results.json`, with screenshots in `results/screenshots/` |
| `make_manual_doc.py` | Rebuilds `docs/manual_testing.md` from `results/manual_results.json` |
| `demo_check.py` | Follows `docs/demo_script.md` Parts 1 to 6 against a running program and prints OK or FAIL per step |
| `arabic_coverage.py` | Opens every page reachable from the menus for each demo role against a running program and lists the sentences that have no Arabic in `web/static/i18n-ar.js` |
| `fixtures/` | The small PDF and image uploaded as a registration document and a ticket photo |
| `results/manual_results.json` | Results of the last run (18 December 2026, Windows, Visual Studio 2022 build) |

## Setup (once)

Python 3.9 or newer, then:

```bash
pip install playwright
python -m playwright install chromium
```

## Run

Build the program first (see the main README). From the project root:

```bash
# 29 manual cases. Starts and stops the program itself.
# WARNING: uses --reset, which deletes the data in data/.
python tools/browser-tests/manual_tests.py --exe build/smart_campus_parking
#   Windows: --exe build\Release\smart_campus_parking.exe

# Rewrite docs/manual_testing.md with the new results (this also clears the rows the team filled in)
python tools/browser-tests/make_manual_doc.py --date "18 December 2026" --build "Windows, Visual Studio 2022, Release"

# Demo script: start the program with --reset in another terminal first
python tools/browser-tests/demo_check.py http://localhost:8080

# Arabic dictionary: start the program in another terminal first (reads pages only)
python tools/browser-tests/arabic_coverage.py http://localhost:8080
```

Add `--browser chrome` (manual_tests.py) or a second argument `chrome` (demo_check.py) to use an
installed Google Chrome instead of Playwright's Chromium.

Both test scripts exit with code 1 if anything failed, so they can be used in CI.

The browser runs with reduced motion turned on, so the pages skip their animations (for example the
report figures counting up) and the scripts read and photograph the final values.

## When the pages change

The scripts find elements by their visible text and ids (for example "Send vehicle to the gate",
`#plate`, `.display`). If a button label or id changes in `src/views/`, update the scripts and the
step text in `make_manual_doc.py` at the same time.

If a sentence in a view or a message changes, add or change its line in `web/static/i18n-ar.js`
too, or that sentence stays in English in Arabic mode; `arabic_coverage.py` finds what was missed.
The scripts choose the language button by its attribute (`[data-lang-toggle]`), not by its text.
