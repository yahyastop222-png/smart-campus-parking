"""Prints docs/study_deck.html to docs/study_deck.pdf (one slide per page, 1440 x 810).

  python tools/make_study_deck.py                 (from the project root)
  python tools/make_study_deck.py --preview DIR   (also saves one PNG per slide in DIR)

Needs Playwright with Chromium (the same setup as tools/browser-tests). It stops with an error if the
text of a slide is taller than its page, so a slide can never be printed with its last lines cut off.
"""
import argparse, os, pathlib, sys
from playwright.sync_api import sync_playwright

ROOT = pathlib.Path(__file__).resolve().parent.parent
SOURCE = ROOT / "docs" / "study_deck.html"
TARGET = ROOT / "docs" / "study_deck.pdf"

parser = argparse.ArgumentParser()
parser.add_argument("--preview", help="folder for one PNG per slide")
args = parser.parse_args()

with sync_playwright() as p:
    browser = p.chromium.launch()
    page = browser.new_page(viewport={"width": 1440, "height": 810})
    page.goto(SOURCE.as_uri())
    page.evaluate("document.fonts.ready")
    page.emulate_media(media="print")
    # A slide is too full when its content is taller than the page, or reaches into the footer line.
    too_full = page.evaluate("""() => Array.from(document.querySelectorAll('.slide')).map((slide, index) => {
        const box = slide.getBoundingClientRect();
        const foot = slide.querySelector('.foot, .team');
        const limit = foot ? foot.getBoundingClientRect().top : box.bottom;
        let lowest = 0;
        slide.querySelectorAll(':scope > *:not(.foot):not(.team):not(.sign)').forEach(part => {
            lowest = Math.max(lowest, part.getBoundingClientRect().bottom);
        });
        return { slide: index + 1, over: Math.round(lowest - limit) };
    }).filter(result => result.over > -6)""")
    slides = page.locator(".slide").count()
    if args.preview:
        os.makedirs(args.preview, exist_ok=True)
        for index in range(slides):
            page.locator(".slide").nth(index).screenshot(path=os.path.join(args.preview, f"slide{index + 1:02d}.png"))
    if too_full:
        for result in too_full:
            print(f"Slide {result['slide']} is too full: its text ends {result['over'] + 6} px too low. Shorten it.")
        browser.close()
        sys.exit(1)
    page.pdf(path=str(TARGET), width="1440px", height="810px", print_background=True,
             margin={"top": "0", "right": "0", "bottom": "0", "left": "0"})
    browser.close()
print(f"{slides} slides printed to {TARGET.relative_to(ROOT)}")
