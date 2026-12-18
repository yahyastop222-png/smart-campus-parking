"""Runs the 29 manual test cases of docs/manual_testing.md in a real browser and records what the
pages actually showed.

WARNING: it starts the program with --reset, which deletes the data in the project's data/ folder.

Usage (from the project root, after building):
  python tools/browser-tests/manual_tests.py --exe build/smart_campus_parking            (Linux/macOS)
  python tools/browser-tests/manual_tests.py --exe build\\Release\\smart_campus_parking.exe  (Windows)
Writes results/manual_results.json and results/screenshots/. Then run make_manual_doc.py.
"""
import argparse, json, os, subprocess, sys, time
from playwright.sync_api import sync_playwright

sys.stdout.reconfigure(encoding="utf-8", errors="replace")   # MT-29 prints an Arabic heading
HERE = os.path.dirname(os.path.abspath(__file__))
ap = argparse.ArgumentParser()
ap.add_argument("--exe", required=True, help="path to the built smart_campus_parking program")
ap.add_argument("--port", type=int, default=8086)
ap.add_argument("--browser", default="chromium", help="chromium (Playwright's own) or chrome (installed Google Chrome)")
args = ap.parse_args()
PORT = args.port; BASE = f"http://127.0.0.1:{PORT}"
OUT = os.path.join(HERE, "results", "screenshots") + os.sep
S = os.path.join(HERE, "fixtures") + os.sep
EXE = os.path.abspath(args.exe)
os.makedirs(OUT, exist_ok=True)
actual={}; errors=[]
server=None
def start(reset):
    global server
    args=[EXE,"--port",str(PORT)]+(["--reset"] if reset else [])
    server=subprocess.Popen(args,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); time.sleep(1.5)
def stop():
    server.terminate(); server.wait(timeout=10)
start(True)
try:
  with sync_playwright() as p:
    b=p.chromium.launch(channel=None if args.browser=="chromium" else args.browser, headless=True)
    # Reduced motion: the pages skip their animations (count-ups, fades), so the script reads and
    # photographs final values, not numbers halfway through counting up.
    ctx=b.new_context(viewport={"width":1360,"height":900}, reduced_motion="reduce")
    page=ctx.new_page()
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("dialog", lambda d: d.accept())   # the "Remove vehicle ...?" question: answer OK
    def shot(name): page.screenshot(path=OUT+name+".png", full_page=True)
    def flash():
        f=page.locator(".flash"); return " / ".join(f.all_inner_texts()).strip() if f.count() else "(no message)"
    def display():
        return " | ".join(x.strip() for x in page.locator(".display").inner_text().split("\n") if x.strip())
    def login(email):
        page.goto(BASE+"/login"); page.fill("#email", email); page.fill("#password","Parking@2026"); page.click("form.stack button.btn"); page.wait_for_load_state()
    def logout():
        page.click("text=Sign out"); page.wait_for_load_state()
    def gate_vehicle(gate_label, plate, direction="ENTRY", unreadable=False, color=None):
        page.goto(BASE+"/gate"); page.select_option("#gate1", gate_label); page.select_option("#dir1", direction); page.fill("#plate", plate)
        if color: page.fill("#color", color)
        if unreadable: page.check("input[name=unreadable]")
        page.click("text=Send vehicle to the gate"); page.wait_for_load_state(); page.wait_for_timeout(300)
        return display()
    def run(test_id, fn):
        try: actual[test_id]=fn()
        except Exception as e:
            actual[test_id]="SCRIPT ERROR: "+str(e).split("\n")[0][:200]
            page.goto(BASE+"/login")
            if page.locator("text=Sign out").count(): logout()

    G1="1"; G2="2"; G3="3"   # gate ids (the option values)
    # MT-01
    def mt01():
        d=gate_vehicle(G1,"ABC1234"); shot("mt01_gate_entry"); return d
    # MT-13 denials. They run first, while ABC1234 is still outside: a car that is recorded as
    # inside is refused at every entry gate with "already inside" (MT-27), whatever its permit.
    run("MT-13a", lambda: gate_vehicle(G2,"ABC1234"))
    run("MT-13b", lambda: gate_vehicle(G1,"QQQ111"))
    run("MT-01", mt01)
    run("MT-01-exit", lambda: gate_vehicle(G1,"ABC1234","EXIT"))
    # MT-02
    def mt02():
        login("student@campus.edu"); page.goto(BASE+"/member/permits"); page.click("main a[href^='/member/permits/'] >> nth=0"); page.wait_for_load_state()
        qr=page.locator(".qr code").first.inner_text(); logout()
        first=gate_vehicle(G1,"ABC1234",unreadable=True); shot("mt02_qr_required")
        page.fill("#qr", qr); page.click("text=Scan code"); page.wait_for_load_state(); page.wait_for_timeout(300); shot("mt02_qr_granted")
        return first+"  ==>  "+display()
    run("MT-02", mt02)
    # Sara
    login("sara@campus.edu")
    def reg(plate, doc=True):
        page.goto(BASE+"/member/vehicles"); page.fill("#plate",plate); page.fill("#model","Kia Rio"); page.fill("#color","White")
        if doc: page.set_input_files("#document", S+"registration.pdf")
        page.click("form[action='/member/vehicles'] button.btn"); page.wait_for_load_state(); return flash()
    run("MT-10", lambda: reg("XYZ987", doc=False))
    run("MT-09a", lambda: reg("ABC1234"))
    run("MT-09b", lambda: reg("12"))
    def mt03():
        a=reg("XYZ987"); shot("mt03_vehicle")
        page.goto(BASE+"/member/permits"); page.click("text=Request permit"); page.wait_for_load_state()
        head=page.inner_text("h1")
        page.click("text=Provider declines"); page.wait_for_load_state(); actual["MT-11"]=flash()+"  ==>  still on the page '"+page.inner_text("h1")+"'"
        page.click("text=Provider approves"); page.wait_for_load_state(); c=flash(); shot("mt03_permit_active")
        chips=", ".join(page.locator(".chip").all_inner_texts()[:3])
        return f"{a}  ==>  page '{head}'  ==>  {c}  ==>  status: {chips}; QR code shown: {page.locator('.qr svg').count()==1}"
    run("MT-03", mt03)
    def mt10b():
        r=[reg("XYZ111"), reg("XYZ222"), reg("XYZ333")]; return r[-1]
    run("MT-09c", mt10b)
    def mt04a():
        page.goto(BASE+"/profile"); page.fill("#phone","01000000001"); page.click("text=Save contact details"); page.wait_for_load_state(); return flash()
    run("MT-04a", mt04a)
    logout()
    stop(); start(False)
    def mt04b():
        login("sara@campus.edu"); page.goto(BASE+"/profile"); phone=page.input_value("#phone")
        page.goto(BASE+"/member/vehicles"); plates=[t for t in page.locator(".plate").all_inner_texts()]
        page.goto(BASE+"/member/permits"); chips=page.locator(".chip").all_inner_texts()[:1]; logout()
        return f"after restart: phone field = {phone}; vehicles = {plates}; permit status = {chips}"
    run("MT-04b", mt04b)
    # Visitor
    def mt17():
        page.goto(BASE+"/visitor"); page.fill("#name","Nour El-Din"); page.fill("#contact","nour@example.com"); page.fill("#plate","12"); page.click("text=Get my pass"); page.wait_for_load_state(); return flash()
    run("MT-17", mt17)
    def mt05():
        page.fill("#plate","VIS 100"); page.click("text=Get my pass"); page.wait_for_load_state(); shot("mt05_pass")
        token=page.locator(".qr code").inner_text(); url=page.url
        page.click("text=Try it at the simulated gate"); page.wait_for_load_state(); page.click("text=Scan code"); page.wait_for_load_state(); page.wait_for_timeout(300); e=display()
        page.goto(BASE+"/simulator"); page.click("text=+2 hours"); page.wait_for_load_state()
        page.goto(url); quote=page.locator(".note").first.inner_text()
        page.click("text=Leave through the simulated gate"); page.wait_for_load_state(); page.click("text=Scan code"); page.wait_for_load_state(); due=display(); shot("mt05_fee_due")
        page.click("text=Provider declines"); page.wait_for_load_state(); actual["MT-18"]=display()
        page.click("text=Scan code"); page.wait_for_load_state(); page.click("text=Provider approves"); page.wait_for_load_state(); page.wait_for_timeout(300); x=display(); shot("mt05_exit")
        page.select_option("#dir2","ENTRY"); page.fill("#qr", token); page.click("text=Scan code"); page.wait_for_load_state(); reuse=display()
        page.goto(BASE+"/simulator"); page.click("text=Back to real time"); page.wait_for_load_state()
        return f"entry: {e}  ==>  quote: {quote}  ==>  exit scan: {due}  ==>  after approval: {x}  ==>  reuse: {reuse}"
    run("MT-05", mt05)
    def mt19():
        page.goto(BASE+"/visitor"); page.fill("#name","Karim Adel"); page.fill("#contact","01000000002"); page.fill("#plate","VIS 200"); page.click("text=Get my pass"); page.wait_for_load_state()
        page.click("text=Try it at the simulated gate"); page.wait_for_load_state(); page.click("text=Scan code"); page.wait_for_load_state()
        page.goto(BASE+"/simulator"); page.click("text=+15 minutes"); page.wait_for_load_state()
        page.goto(BASE+"/gate"); page.select_option("#gate2", label=G3); page.select_option("#dir2","EXIT")
        return None
    def mt19full():
        page.goto(BASE+"/visitor"); page.fill("#name","Karim Adel"); page.fill("#contact","01000000002"); page.fill("#plate","VIS 200"); page.click("text=Get my pass"); page.wait_for_load_state()
        url=page.url
        page.click("text=Try it at the simulated gate"); page.wait_for_load_state(); page.click("text=Scan code"); page.wait_for_load_state()
        page.goto(url); page.click("text=Leave through the simulated gate"); page.wait_for_load_state(); page.click("text=Scan code"); page.wait_for_load_state(); page.wait_for_timeout(300)
        return display()
    run("MT-19", mt19full)
    # MT-06
    def mt06():
        page.goto(BASE+"/simulator"); page.click("button[aria-label='B-03: car arrives']"); page.wait_for_load_state(); a=flash(); shot("mt06_camera")
        page.goto(BASE+"/parking"); return a
    run("MT-06", mt06)
    # MT-07 officer
    def mt07():
        login("officer@campus.edu"); page.fill("input[name=plate]","ABC 1234"); page.select_option("select[name=lot]", label="Staff Lot B"); page.click("text=Check vehicle"); page.wait_for_load_state()
        verdict=page.locator(".verdict").inner_text().replace("\n"," ")
        page.select_option("#rule","WRONG_ZONE"); page.fill("#notes","Student permit holder parked in a staff bay."); page.set_input_files("#photo", S+"evidence.png"); shot("mt07_check")
        page.click("text=Issue ticket >> nth=-1"); page.wait_for_load_state(); f=flash(); shot("mt07_ticket"); logout()
        login("student@campus.edu"); page.goto(BASE+"/notifications"); note=page.locator("main").inner_text().split("\n"); note=[n for n in note if "icket" in n][:1]; logout()
        return f"check: {verdict}  ==>  {f}  ==>  owner's inbox: {note}"
    run("MT-07", mt07)
    def mt08():
        gate_vehicle(G1,"ABC1234","EXIT"); d=gate_vehicle(G1,"ABC1234"); alerts=page.locator(".alert-list li").all_inner_texts(); shot("mt08_alert")
        login("officer@campus.edu"); page.goto(BASE+"/security"); first=" ".join(page.locator("[data-refresh-url='/security/alerts']").inner_text().split())[:230]; logout()
        return f"{d}  ==>  alerts on the gate screen: {alerts}  ==>  officer's alert list: {first}"
    run("MT-08", mt08)
    def mt12():
        login("student@campus.edu"); page.goto(BASE+"/member/permits"); page.click("text=Request permit"); page.wait_for_load_state(); return flash()
    run("MT-12", mt12)
    def mt16():
        page.goto(BASE+"/member/tickets/1"); page.fill("#reason","The student lot was full and a guard directed me there."); page.click("text=Submit appeal"); page.wait_for_load_state(); a=flash()
        st1=", ".join(page.locator(".chip").all_inner_texts()[:1]); logout()
        login("admin@campus.edu"); page.goto(BASE+"/admin/appeals"); page.fill("textarea[name=note]","Confirmed with the duty officer."); page.click("text=Accept and waive the fine"); page.wait_for_load_state(); c=flash(); logout()
        login("student@campus.edu"); page.goto(BASE+"/member/tickets/1"); st2=", ".join(page.locator(".chip").all_inner_texts()[:1]); logout()
        return f"{a} (status: {st1})  ==>  admin: {c}  ==>  ticket status for the owner: {st2}"
    run("MT-16", mt16)
    # MT-14 offline
    def mt14():
        page.goto(BASE+"/simulator"); page.click("form[action='/simulator/gates'] >> nth=0 >> button"); page.wait_for_load_state()
        gate_vehicle(G1,"ABC1234","EXIT")
        a=gate_vehicle(G1,"ABC1234"); shot("mt14_offline"); bad=gate_vehicle(G1,"NOP999")
        page.goto(BASE+"/simulator"); page.click("form[action='/simulator/gates'] >> nth=0 >> button"); page.wait_for_load_state()
        return f"registered plate: {a}  ==>  unknown plate: {bad}"
    run("MT-14", mt14)
    def mt15():
        gate_vehicle(G1,"ABC1234","EXIT")
        page.goto(BASE+"/simulator"); page.click("form[action='/simulator/barrier'] >> nth=0 >> button"); page.wait_for_load_state()
        d=gate_vehicle(G1,"ABC1234"); shot("mt15_fault")
        login("officer@campus.edu"); page.select_option("#gate", G1); page.fill("#reason","Barrier motor fault"); page.click("text=Open gate by hand"); page.wait_for_load_state(); f=flash(); logout()
        page.goto(BASE+"/simulator"); page.click("form[action='/simulator/barrier'] >> nth=0 >> button"); page.wait_for_load_state()
        return f"{d}  ==>  override: {f}"
    run("MT-15", mt15)
    def mt24():
        login("faculty@campus.edu"); page.goto(BASE+"/member/permits"); page.check("input[name=zone][value=STAFF]"); page.select_option("#plan","ANNUAL"); page.click("text=Request permit"); page.wait_for_load_state()
        h=page.inner_text("h1"); page.click("text=I will pay in cash"); page.wait_for_load_state(); a=flash(); st=", ".join(page.locator(".chip").all_inner_texts()[:1]); logout()
        login("finance@campus.edu"); page.click("text=Cash received"); page.wait_for_load_state(); c=flash(); logout()
        login("faculty@campus.edu"); page.goto(BASE+"/member/permits"); st2=", ".join(page.locator(".chip").all_inner_texts()[:1]); logout()
        return f"'{h}'  ==>  {a} (permit: {st})  ==>  finance: {c}  ==>  permit now: {st2}"
    run("MT-24", mt24)
    def mt22():
        login("finance@campus.edu"); page.goto(BASE+"/finance/payments")
        def refund(amount, reason):
            row=page.locator("tr", has_text="PAY-1").first; row.locator("input[name=amount]").fill(amount); row.locator("input[name=reason]").fill(reason); row.locator("button").click(); page.wait_for_load_state(); return flash()
        a=refund("100","Billing overcharge"); shot("mt22_refund"); bad=refund("5000","Too much")
        return f"{a}  ==>  excessive: {bad}"
    run("MT-22", mt22)
    def mt23():
        r=page.goto(BASE+"/admin"); a=f"finance officer opens /admin: HTTP {r.status}, '{page.inner_text('h1')}'"; logout()
        page.goto(BASE+"/member"); return a+f"  ==>  signed out, /member leads to {page.url.replace(BASE,'')}"
    run("MT-23", mt23)
    def mt20():
        login("admin@campus.edu"); page.goto(BASE+"/admin/fees"); page.fill("#amount","-5"); page.click("text=Save price"); page.wait_for_load_state(); a=flash()
        page.fill("#amount","25"); page.fill("#label","Graduation day"); page.click("text=Save price"); page.wait_for_load_state(); return f"{a}  ==>  valid input: {flash()}"
    run("MT-20", mt20)
    def mt21():
        page.goto(BASE+"/admin/lots"); page.fill("#cap1","0"); page.click("#cap1 ~ button"); page.wait_for_load_state(); a=flash(); shot("mt21_capacity")
        logout(); d=gate_vehicle(G1,"XYZ987"); login("admin@campus.edu")
        page.goto(BASE+"/admin/lots"); page.fill("#cap1","12"); page.click("#cap1 ~ button"); page.wait_for_load_state()
        return f"{a}  ==>  next arrival at that lot: {d}"
    run("MT-21", mt21)
    # MT-27 one car cannot enter twice without leaving; Security can correct a missed exit
    def mt27():
        logout(); first=gate_vehicle(G1,"ABC1234"); shot("mt27_already_inside")
        login("officer@campus.edu"); page.select_option("#gate", G1); page.fill("#reason","The exit camera missed the car"); page.fill("#override-plate","ABC1234")
        page.click("text=Open gate by hand"); page.wait_for_load_state(); f=flash(); logout()
        return f"second entry: {first}  ==>  override: {f}  ==>  entry after the correction: {gate_vehicle(G1,'ABC1234')}"
    run("MT-27", mt27)
    # MT-28 removing a vehicle
    def mt28():
        def remove(plate):
            page.goto(BASE+"/member/vehicles"); page.click(f"form[action='/member/vehicles/{plate}/remove'] button"); page.wait_for_load_state(); return flash()
        login("student@campus.edu"); page.goto(BASE+"/member/vehicles")
        blocked=page.locator("td.actions button[disabled]").first; inside=f"Remove is switched off: {blocked.is_disabled()} ({blocked.get_attribute('title')})"; logout()
        login("sara@campus.edu"); a=remove("XYZ111"); b=remove("XYZ987"); shot("mt28_vehicle_removed")
        page.goto(BASE+"/member/permits"); chips=", ".join(page.locator(".chip").all_inner_texts()[:1]); logout()
        login("admin@campus.edu")
        return f"car inside the campus: {inside}  ==>  car without a permit: {a}  ==>  only car on a permit: {b}  ==>  permit status: {chips}"
    run("MT-28", mt28)
    def mt25():
        page.goto(BASE+"/admin/reports"); shot("mt25_reports"); nums=" ".join(page.locator("main").inner_text().split())[:260]
        r=ctx.request.get(BASE+"/admin/reports.csv"); return f"page: {nums} ...  ==>  CSV: HTTP {r.status}, {r.headers.get('content-type')}, first line '{r.text().splitlines()[0]}'"
    run("MT-25", mt25)
    def mt26():
        page.goto(BASE+"/admin/logs"); before=page.locator("tbody tr").count(); logout()
        page.goto(BASE+"/simulator"); page.click("text=+31 days"); page.wait_for_load_state(); f=flash()
        login("admin@campus.edu"); page.goto(BASE+"/admin/logs"); after=page.locator("tbody tr").count(); logout()
        page.goto(BASE+"/simulator"); page.click("text=Back to real time"); page.wait_for_load_state()
        return f"log rows before: {before}  ==>  {f}  ==>  log rows after: {after}"
    run("MT-26", mt26)
    # MT-29 welcome page and Arabic mode (signed out)
    def mt29():
        r=page.goto(BASE+"/"); words=lambda s: " ".join(page.inner_text(s).split())
        en=f"HTTP {r.status}, heading '{words('h1')}', lots shown live: {page.locator('.l-lot').count()}"
        page.click("[data-lang-toggle] >> nth=0"); page.wait_for_load_state(); page.wait_for_timeout(300)
        ar=f"direction {page.get_attribute('html','dir')}, heading '{words('h1')}'"; shot("mt29_welcome_arabic")
        page.goto(BASE+"/login"); login_ar=words("h1")
        page.click("[data-lang-toggle] >> nth=0"); page.wait_for_load_state(); page.wait_for_timeout(300)
        return f"{en}  ==>  after the language button: {ar}; sign-in page heading '{login_ar}'  ==>  after pressing it again: direction {page.get_attribute('html','dir') or 'ltr'}, heading '{words('h1')}'"
    run("MT-29", mt29)
    b.close()
finally:
    stop()
for k in sorted(actual): print(k, "::", actual[k]); print()
print("JS errors:", errors)
json.dump(actual, open(os.path.join(HERE, "results", "manual_results.json"), "w"), indent=1)
sys.exit(1 if any("SCRIPT ERROR" in v for v in actual.values()) else 0)
