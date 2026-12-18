"""Follows docs/demo_script.md Parts 1-6 and checks each expected outcome.

Start the program with --reset first (fresh demo data), then, from the project root:
  python tools/browser-tests/demo_check.py http://localhost:8080
Prints OK/FAIL per step and exits with 1 if any step failed.
"""
import os, sys
from playwright.sync_api import sync_playwright
BASE=sys.argv[1].rstrip("/"); S=os.path.join(os.path.dirname(os.path.abspath(__file__)), "fixtures") + os.sep
BROWSER=sys.argv[2] if len(sys.argv) > 2 else "chromium"
notes=[]; errors=[]
def check(cond,msg): notes.append(("OK   " if cond else "FAIL ")+msg)
with sync_playwright() as p:
    b=p.chromium.launch(channel=None if BROWSER=="chromium" else BROWSER, headless=True); ctx=b.new_context(viewport={"width":1360,"height":900}, reduced_motion="reduce"); page=ctx.new_page()  # final values, no count-ups
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("response", lambda r: errors.append(f"{r.status} {r.url}") if r.status>=400 else None)
    flash=lambda: " / ".join(page.locator(".flash").all_inner_texts())
    disp=lambda: " ".join(page.locator(".display").inner_text().split())
    def login(e): page.goto(BASE+"/login"); page.fill("#email",e); page.fill("#password","Parking@2026"); page.click("form.stack button.btn"); page.wait_for_load_state()
    def logout(): page.click("text=Sign out"); page.wait_for_load_state()
    def gate(g,plate,d="ENTRY",unread=False):
        page.goto(BASE+"/gate"); page.select_option("#gate1",g); page.select_option("#dir1",d); page.fill("#plate",plate)
        if unread: page.check("input[name=unreadable]")
        page.click("text=Send vehicle to the gate"); page.wait_for_load_state(); return disp()
    # Before Part 1: a signed-out visitor gets the welcome page, with the lots shown live
    r=page.goto(BASE+"/"); check(r.status==200 and page.locator(".l-lot").count()==4,"P0.1 welcome page with "+str(page.locator(".l-lot").count())+" lots")
    # Part 1
    login("sara@campus.edu"); check(page.url.endswith("/member"),"P1.1 Sara lands on her home page")
    page.goto(BASE+"/member/vehicles"); page.fill("#plate","XYZ 987"); page.fill("#model","Kia Rio"); page.fill("#color","White"); page.click("form[action='/member/vehicles'] button.btn"); page.wait_for_load_state()
    check("document" in flash(),"P1.2 "+flash())
    page.fill("#plate","XYZ 987"); page.fill("#model","Kia Rio"); page.fill("#color","White"); page.set_input_files("#document",S+"registration.pdf"); page.click("form[action='/member/vehicles'] button.btn"); page.wait_for_load_state()
    check("registered" in flash(),"P1.3 "+flash())
    page.goto(BASE+"/member/permits"); page.click("text=Request permit"); page.wait_for_load_state(); check("EGP 800.00" in page.inner_text("h1"),"P1.4 "+page.inner_text("h1"))
    page.click("text=Provider declines"); page.wait_for_load_state(); check("not completed" in flash(),"P1.5 "+flash())
    page.click("text=Provider approves"); page.wait_for_load_state(); check("approved" in flash() and page.locator(".qr svg").count()==1,"P1.6 "+flash())
    qr=page.locator(".qr code").first.inner_text(); logout()
    # Part 2
    d=gate("1","XYZ987"); check("Access granted" in d and "limit 2,000 ms" in d,"P2.1 "+d)
    d=gate("1","XYZ987","EXIT"); check("Exit granted" in d,"P2.2 "+d)
    d=gate("1","XYZ987",unread=True); check("Scan your QR code" in d,"P2.3 "+d)
    page.fill("#qr",qr); page.click("text=Scan code"); page.wait_for_load_state(); d=disp(); check("Access granted" in d and "QR code" in d,"P2.4 "+d)
    d=gate("1","XYZ987"); check("Access denied" in d and "already inside" in d,"P2.5 "+d)
    d=gate("1","XYZ987","EXIT"); check("Exit granted" in d,"P2.6 "+d)
    d=gate("2","XYZ987"); check("Access denied" in d and "Staff zone" in d,"P2.7 "+d)
    # Part 3
    login("officer@campus.edu"); page.fill("input[name=plate]","ABC 1234"); page.select_option("select[name=lot]",label="Staff Lot B"); page.click("text=Check vehicle"); page.wait_for_load_state()
    check("Invalid" in page.locator(".verdict").inner_text(),"P3.2 "+" ".join(page.locator(".verdict").inner_text().split()))
    page.select_option("#rule","WRONG_ZONE"); page.fill("#notes","Parked in a staff bay."); page.set_input_files("#photo",S+"evidence.png"); page.click("text=Issue ticket >> nth=-1"); page.wait_for_load_state()
    check("EGP 150.00" in flash(),"P3.3 "+flash()); logout()
    d=gate("1","ABC1234"); n=page.locator(".alert-list li").count(); check("Access granted" in d and n>=1,f"P3.4 {d} / alerts shown: {n}")
    login("officer@campus.edu"); a=" ".join(page.locator("[data-refresh-url='/security/alerts']").inner_text().split()); check("Repeat violator" in a,"P3.5 "+a[:120]); logout()
    # Part 4
    login("student@campus.edu"); page.goto(BASE+"/member/permits"); page.click("text=Request permit"); page.wait_for_load_state(); check("unpaid ticket" in flash(),"P4.1 "+flash())
    page.goto(BASE+"/member/tickets"); page.click("main a[href^='/member/tickets/'] >> nth=0"); page.wait_for_load_state(); check(page.locator(".thumbs img").count()==1,"P4.2 photo shown on the ticket")
    page.fill("#reason","The student lot was full."); page.click("text=Submit appeal"); page.wait_for_load_state(); check("Appeal submitted" in flash(),"P4.2 "+flash()); logout()
    login("admin@campus.edu"); page.goto(BASE+"/admin/appeals"); page.fill("textarea[name=note]","Confirmed."); page.click("text=Accept and waive the fine"); page.wait_for_load_state(); check("waived" in flash(),"P4.3 "+flash()); logout()
    # Part 5
    page.goto(BASE+"/login"); page.click("text=Visitor pass"); page.wait_for_load_state(); page.fill("#name","Nour El-Din"); page.fill("#contact","nour@example.com"); page.fill("#plate","VIS 100"); page.click("text=Get my pass"); page.wait_for_load_state()
    token=page.locator(".qr code").inner_text(); url=page.url; check(token.startswith("VP-"),"P5.1 pass code "+token[:6]+"...")
    page.click("text=Try it at the simulated gate"); page.wait_for_load_state(); page.click("text=Scan code"); page.wait_for_load_state(); check("Access granted" in disp(),"P5.2 "+disp())
    page.goto(BASE+"/simulator"); page.click("text=+2 hours"); page.wait_for_load_state(); check("system time is now" in flash(),"P5.3 "+flash())
    page.goto(url); page.click("text=Leave through the simulated gate"); page.wait_for_load_state(); page.click("text=Scan code"); page.wait_for_load_state(); check("EGP 20.00" in disp() and "Parking fee due" in disp(),"P5.4 "+disp())
    page.click("text=Provider approves"); page.wait_for_load_state(); check("Exit granted" in disp(),"P5.5 "+disp())
    page.select_option("#dir2","ENTRY"); page.fill("#qr",token); page.click("text=Scan code"); page.wait_for_load_state(); check("already been used" in disp(),"P5.6 "+disp())
    page.goto(BASE+"/simulator"); page.click("text=Back to real time"); page.wait_for_load_state()
    # Part 6
    login("admin@campus.edu"); page.goto(BASE+"/parking"); before=" ".join(page.locator("main").inner_text().split())
    p2=ctx.new_page(); p2.goto(BASE+"/simulator"); p2.click("button[aria-label='B-03: car arrives']"); p2.wait_for_load_state(); f=" / ".join(p2.locator(".flash").all_inner_texts()); check("7 free" in f,"P6.1 "+f)
    page.wait_for_timeout(2600); after=" ".join(page.locator("main").inner_text().split()); check(before!=after,"P6.1 the open parking map changed by itself (no reload)"); p2.close()
    page.goto(BASE+"/admin/fees"); page.fill("#amount","-5"); page.click("text=Save price"); page.wait_for_load_state(); check("not a valid amount" in flash(),"P6.2 "+flash())
    page.fill("#amount","25"); page.fill("#label","Graduation day"); page.click("text=Save price"); page.wait_for_load_state(); check("Price saved" in flash(),"P6.2 "+flash())
    page.goto(BASE+"/admin/lots"); page.fill("#cap2","0"); page.click("#cap2 ~ button"); page.wait_for_load_state(); check("below" in flash() and "Staff Lot B" in flash(),"P6.3 "+flash())
    page.fill("#cap2","8"); page.click("#cap2 ~ button"); page.wait_for_load_state(); check("capacity of 8" in flash(),"P6.3 "+flash())
    for path,word in [("/admin/reports","Reports"),("/admin/logs","Access logs"),("/admin/audit","Audit trail")]:
        r=page.goto(BASE+path); check(r.status==200 and word in page.inner_text("h1"),"P6.4 "+path)
    check("Graduation day" in page.inner_text("main"),"P6.4 the price change is in the audit trail")
    b.close()
print("\n".join(notes)); print("HTTP>=400 / JS errors:", errors); failed=any(n.startswith("FAIL") for n in notes)
print("FAILED" if failed else "ALL OK"); sys.exit(1 if failed else 0)
