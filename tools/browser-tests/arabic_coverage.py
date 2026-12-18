"""Lists the text of the running program that the Arabic dictionary (web/static/i18n-ar.js) does not cover.

Start the program first (any data; the full demo data shows the most text), then, from the project root:
  python tools/browser-tests/arabic_coverage.py http://localhost:8080
It signs in as each demo role (and stays signed out once), opens every page it can reach by links with
the translator's report switched on, and prints each sentence that would stay in English, with its data
replaced by "#" exactly as the key must be written in the dictionary. Names, typed notes and car models
are expected in the list: text that people typed is not translated. It only reads pages; it changes no data.
"""
import sys
from urllib.parse import urljoin, urlparse
from playwright.sync_api import sync_playwright

BASE = (sys.argv[1] if len(sys.argv) > 1 else "http://localhost:8080").rstrip("/")
PASSWORD = "Parking@2026"
ROLES = [None, "student@campus.edu", "sara@campus.edu", "faculty@campus.edu", "officer@campus.edu",
         "admin@campus.edu", "finance@campus.edu"]
MAX_PAGES = 120

missing = {}


def crawl(page, start_paths, where):
    seen, queue = set(), list(start_paths)
    while queue and len(seen) < MAX_PAGES:
        path = queue.pop(0)
        if path in seen:
            continue
        seen.add(path)
        try:
            page.goto(BASE + path)
            page.wait_for_load_state("networkidle")
        except Exception as error:  # a download or a redirect loop: skip it
            print("skip", path, error, file=sys.stderr)
            continue
        for item in page.evaluate("() => window.scpI18n ? scpI18n.missing() : []"):
            missing.setdefault(item, f"{where} {path}")
        # open any <details> and re-check
        page.evaluate("() => { document.querySelectorAll('details').forEach(d => d.open = true); "
                      "if (window.scpI18n) scpI18n.apply(document.body); }")
        for item in page.evaluate("() => window.scpI18n ? scpI18n.missing() : []"):
            missing.setdefault(item, f"{where} {path}")
        for href in page.eval_on_selector_all("a[href]", "els => els.map(e => e.getAttribute('href'))"):
            url = urlparse(urljoin(BASE + path, href))
            if url.netloc != urlparse(BASE).netloc:
                continue
            target = url.path + ("?" + url.query if url.query else "")
            if target.endswith(".csv") or target.startswith("/uploads") or target.startswith("/static"):
                continue
            if target not in seen:
                queue.append(target)


def main():
    with sync_playwright() as p:
        browser = p.chromium.launch()
        for role in ROLES:
            context = browser.new_context(viewport={"width": 1366, "height": 860}, reduced_motion="reduce")
            context.add_init_script("try { localStorage.setItem('scp-i18n-debug', '1'); } catch (e) {}")
            page = context.new_page()
            if role:
                page.goto(BASE + "/login")
                page.fill("#email", role)
                page.fill("#password", PASSWORD)
                page.click("form[action='/login'] button")
                page.wait_for_load_state("networkidle")
                crawl(page, [urlparse(page.url).path, "/parking", "/visitor", "/gate", "/simulator",
                             "/notifications", "/profile"], role)
            else:
                crawl(page, ["/", "/login", "/visitor", "/gate", "/simulator", "/parking", "/nope"], "signed-out")
            context.close()
        browser.close()
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    for template in sorted(missing):
        print(template)
    print(len(missing), "templates", file=sys.stderr)


if __name__ == "__main__":
    main()
