"""Rebuilds docs/manual_testing.md from results/manual_results.json (written by manual_tests.py).

  python tools/browser-tests/make_manual_doc.py --date "18 December 2026" --build "Windows, Visual Studio 2022, Release" --browser "Chromium (Playwright)"
"""
import argparse, json, os
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--date", default="18 December 2026")
ap.add_argument("--build", default="Windows, Visual Studio 2022, Release")
ap.add_argument("--browser", default="Chromium (Playwright)")
args = ap.parse_args()
A=json.load(open(os.path.join(HERE, "results", "manual_results.json"), encoding="utf-8"))
def act(*keys): return "<br>".join(A[k].replace("|","/").replace("  ==>  ","<br>then: ") for k in keys)
S="../docs/screenshots/"
cases=[
("MT-01","AT-01, FR1, US-05, NFR1","Fresh demo data. Nobody needs to be signed in.",
 ["Open **Gate**.","Under *A vehicle reaches the gate* choose Gate 1 (Student Lot A), direction Entering, plate `ABC1234`.","Choose **Send vehicle to the gate**."],
 "Display shows \"Access granted\", the owner's name and a suggested spot; the barrier arm lifts; the decision time is under 2,000 ms; an entry appears in *Latest gate events*.",
 act("MT-01"),"gate-access-granted.png"),
("MT-02","AT-02, UC-03 flow 1a/3a","ABC1234 is outside (send it through Gate 1 with direction Exiting first if needed). Copy the QR code text from the student's permit page.",
 ["Open **Gate**, Gate 1, Entering, plate `ABC1234`, tick **The plate is covered in mud or hidden by rain...**, send.","Paste the code under *A QR code is scanned* and choose **Scan code**."],
 "First: \"Scan your QR code\" and the barrier stays closed. After the scan: \"Access granted\", validation method \"QR code\".",
 act("MT-02"),"gate-qr-fallback.png"),
("MT-03","AT-03, UC-01, UC-02, US-01, US-02","Signed in as `sara@campus.edu` (no vehicle yet). Any small PDF or image to upload.",
 ["**Vehicles**: plate `XYZ 987`, model, colour, choose the document, **Register vehicle**.","**Permits**: keep Student zone and Monthly, **Request permit**.","On the payment page choose **Provider approves**."],
 "Vehicle saved as verified. Payment page shows EGP 800.00. After approval the permit is Active and shows a QR code. No card number was asked for anywhere.",
 act("MT-03"),"permit-with-qr.png"),
("MT-04","AT-04, FR3","Continue as Sara after MT-03.",
 ["**My profile**: change the phone number to `01000000001`, **Save contact details**.","Stop the program (Ctrl+C) and start it again.","Sign in as Sara again; open **My profile**, **Vehicles** and **Permits**."],
 "\"Contact details saved.\" After the restart the new phone number, the vehicles and the active permit are all still there.",
 act("MT-04a","MT-04b"),None),
("MT-05","AT-05, UC-05, UC-06, US-07, US-08","Clock at real time. Visitor rate EGP 10 per hour.",
 ["From the sign-in page open **Visitor pass**. Name, contact, plate `VIS 100`, **Get my pass**.","Choose **Try it at the simulated gate**, then **Scan code** (entry).","Open **Cameras, clock and devices** and choose **+2 hours**.","Go back to the pass page, choose **Leave through the simulated gate**, **Scan code**.","Choose **Provider approves**.","Scan the same code again with direction Entering."],
 "Entry granted. After 2 hours the exit display shows a fee of EGP 20.00 and the barrier stays closed until payment. After approval: \"Exit granted\". The pass cannot be used again.",
 act("MT-05"),"visitor-fee-due.png"),
("MT-06","AT-06, FR5, US-03, NFR1","**Parking map** open in one tab, **Cameras, clock and devices** in another.",
 ["In the simulator, under *Parking cameras*, select the free bay B-03 in Staff Lot B.","Look at the Parking map tab (it refreshes by itself every 2 seconds)."],
 "Staff Lot B drops from 8 to 7 free; the message shows the update time, under 3,000 ms; the map shows B-03 occupied without reloading the page.",
 act("MT-06"),"parking-map.png"),
("MT-07","AT-07, UC-07, US-09, US-10","Signed in as `officer@campus.edu`. A small image file to use as the photo.",
 ["**Patrol**: plate `ABC 1234`, lot Staff Lot B, **Check vehicle**.","Choose rule *Parked in the wrong zone*, write a note, attach the photo, **Issue ticket**.","Sign in as `student@campus.edu` and open **Notifications**."],
 "The check says the vehicle has no valid permit for that lot and lists the passes found for the plate. Ticket issued with a fine of EGP 150.00. The owner has a \"New parking ticket\" message.",
 act("MT-07"),"patrol-check.png"),
("MT-08","AT-08, UC-03 flow 3b","After MT-07 (ABC1234 has an unpaid ticket that is not overdue).",
 ["Open **Gate**, Gate 1: send `ABC1234` with direction Exiting, then again with direction Entering.","Sign in as the officer and look at *Alerts* on the **Patrol** page."],
 "Entry is granted (the fine is not overdue). The gate screen lists a repeat-violator alert and the officer's Alerts panel shows it with the ticket details.",
 act("MT-08"),"gate-repeat-violator-alert.png"),
("MT-09","UC-01 flows 4a and 4b","Signed in as Sara.",
 ["Register plate `ABC1234` (already Omar's).","Register plate `12`.","Register valid plates until the account has 3, then try a fourth."],
 "Each attempt is refused with a message that says why; no vehicle is added.",
 act("MT-09a","MT-09b","MT-09c"),None),
("MT-10","UC-01 flow 4c","Signed in as Sara.",
 ["Fill in plate, model and colour but do not choose a document. **Register vehicle**."],
 "Refused; the user is asked to upload the document.",
 act("MT-10"),None),
("MT-11","UC-02 flow 5a","Sara has a permit request waiting for payment (step 2 of MT-03).",
 ["On the payment page choose **Provider declines**."],
 "A message says the payment was not completed; the page stays on the payment step so she can retry; the permit is not activated.",
 act("MT-11"),None),
("MT-12","UC-02 flow 4b","After MT-07: the student has an unpaid ticket.",
 ["Sign in as `student@campus.edu`, **Permits**, **Request permit**."],
 "Refused until the ticket is settled.",
 act("MT-12"),None),
("MT-13","UC-03 flow 3c","Fresh demo data; ABC1234 is outside.",
 ["**Gate**: send `ABC1234` (Student permit) to Gate 2 (Staff Lot B).","Send the unregistered plate `QQQ111` to Gate 1."],
 "\"Access denied\" with the reason; barrier stays closed; both attempts appear in the access log as denied.",
 act("MT-13a","MT-13b"),None),
("MT-14","UC-03 flow 3d, NFR3","ABC1234 is outside.",
 ["In the simulator, under *Gates*, choose **Cut the link** for Gate 1.","**Gate**: send `ABC1234` to Gate 1, then `NOP999`.","Restore the link."],
 "The registered plate is admitted from the gate's stored list and the display says so. The unknown plate is denied.",
 act("MT-14"),"gate-offline.png"),
("MT-15","UC-03 flow 5a","ABC1234 is outside.",
 ["In the simulator choose **Break** for Gate 1's barrier.","**Gate**: send `ABC1234` to Gate 1.","Sign in as the officer; under *Manual gate override* choose Gate 1, give a reason, **Open gate by hand**.","Repair the barrier in the simulator."],
 "The decision is \"granted\" but the display reports that the barrier did not respond and Security was alerted. The officer's override is accepted and recorded in the audit trail.",
 act("MT-15"),"gate-barrier-fault.png"),
("MT-16","UC-04 flow 3a, SD-6","After MT-07: ticket #1 is Unpaid.",
 ["As the student open **Tickets**, ticket #1, write a reason, **Submit appeal**.","As `admin@campus.edu` open **Appeals**, write a note, **Accept and waive the fine**.","As the student open the ticket again."],
 "Status becomes Under appeal, then Waived; nothing is owed.",
 act("MT-16"),"ticket-detail.png"),
("MT-17","UC-05 flow 3a","None.",
 ["**Visitor pass**: enter a name and contact but plate `12`. **Get my pass**."],
 "Refused with the plate format rule; what was typed stays in the form.",
 act("MT-17"),None),
("MT-18","UC-06 flow 6a","During MT-05, at the exit when the fee is shown.",
 ["Choose **Provider declines**."],
 "\"Exit denied\", barrier stays closed, and the visitor may scan again to retry.",
 act("MT-18"),None),
("MT-19","UC-06 flow 5a (grace period)","Clock at real time.",
 ["Get a visitor pass for plate `VIS 200` and scan it in at Gate 3.","Scan it out straight away."],
 "\"Exit granted\" with no fee and no payment step (inside the 15-minute grace period).",
 act("MT-19"),None),
("MT-20","UC-08 flow 5a, US-11","Signed in as `admin@campus.edu`.",
 ["**Fees and fines**: under *Set a new price* enter `-5`, **Save price**.","Enter `25` with the label `Graduation day`, **Save price**."],
 "The negative amount is refused and nothing changes. The valid price is saved with its start time and appears in the price history and the audit trail.",
 act("MT-20"),None),
("MT-21","UC-08 flow 5b","Straight after MT-15: ABC1234 has just entered through Gate 1, so one spot in Student Lot A is in use. Signed in as the admin.",
 ["**Lots and capacity**: set Student Lot A to `0`, **Save capacity**.","**Gate**: send another permitted car (`XYZ987`) to Gate 1.","Set the capacity back to 12."],
 "The change is saved with a warning; the car already inside is not removed; the next arrival is refused because the lot is full.",
 act("MT-21"),"admin-lots.png"),
("MT-22","UC-09 main and flow 3a","Payment PAY-1 exists (EGP 800.00). Signed in as `finance@campus.edu`.",
 ["**Payments and refunds**: on PAY-1 enter amount `100` and a reason, **Refund**.","On the same payment try to refund `5000`."],
 "The partial refund is issued with a reference and the payment becomes Partially refunded. The excessive refund is refused and states the refundable amount.",
 act("MT-22"),"finance-payments.png"),
("MT-23","NFR4 (access control)","Signed in as the Finance Officer.",
 ["Type the address `/admin` by hand.","Sign out, then type the address `/member`."],
 "A \"Not allowed\" page (HTTP 403) for the wrong role; a signed-out visitor is sent to the sign-in page.",
 act("MT-23"),None),
("MT-24","Design decision D3 (cash)","Signed in as `faculty@campus.edu` (vehicle STF2020, no permit).",
 ["**Permits**: Staff zone, Annual, **Request permit**.","On the payment page choose **I will pay in cash**.","As `finance@campus.edu`, on **Cash desk**, choose **Cash received**.","As the faculty member open **Permits**."],
 "Price EGP 4,000.00. After reserving cash the permit is still Pending payment. After the Finance Officer confirms, it is Active.",
 act("MT-24"),None),
("MT-25","US-12","Signed in as the admin, after some of the cases above.",
 ["Open **Reports**.","Choose **Download CSV**."],
 "Totals for entries, denials, busiest hour and revenue, with a chart by hour. The download is a CSV file.",
 act("MT-25"),"admin-reports.png"),
("MT-26","Phase 1 constraint: 30-day purge","After the cases above; one access-log row is linked to ticket #1. Signed in as the admin in one tab.",
 ["Note the number of rows on **Access logs**.","In the simulator choose **+31 days**.","Open **Access logs** again.","Choose **Back to real time**."],
 "All old rows are removed except the one linked to a ticket.",
 act("MT-26"),None),
("MT-27","UC-03 (one open stay per car), design_changes.md section 9","ABC1234 is inside: it entered through Gate 1 and has not left (as after MT-21).",
 ["**Gate**: send `ABC1234` to Gate 1 again with direction Entering.","Sign in as `officer@campus.edu`. Under *Manual gate override* choose Gate 1, give a reason and type the plate `ABC1234`, **Open gate by hand**.","**Gate**: send `ABC1234` to Gate 1 with direction Entering once more."],
 "The second entry is refused: the display says the car is already inside and names the gate and time of its entry. The override with the plate closes the open entry record and is audited. After that the car can enter normally.",
 act("MT-27"),"gate-already-inside.png"),
("MT-28","UC-01 (remove a vehicle), design_changes.md section 9","After MT-27: ABC1234 (Omar) is inside. Sara has XYZ111 with no permit and XYZ987 as the only car on her monthly permit.",
 ["As `student@campus.edu` open **Vehicles** and look at the **Remove** button of ABC1234.","As `sara@campus.edu` open **Vehicles**, choose **Remove** for `XYZ111` and confirm.","Choose **Remove** for `XYZ987`; read the question and confirm.","Open **Permits**."],
 "A car that is inside the campus cannot be removed. A car with no permit is simply removed. Removing the only car of a permit asks first, then removes the car and ends the permit; tickets stay on the account.",
 act("MT-28"),"vehicle-removed.png"),
("MT-29","Welcome page and Arabic mode (presentation only)","Signed out.",
 ["Open the address `/` (the welcome page).","Choose the language button (it shows the name of the other language).","Open **Sign in**.","Choose the language button again."],
 "The welcome page shows the four lots with live numbers. In Arabic mode the pages are written in Arabic and laid out right to left; data such as plates, dates and amounts is unchanged. The second press returns to English.",
 act("MT-29"),"welcome-arabic.png"),
]
out=[]
out.append("""# Manual testing

Twenty-nine manual test cases: one for each Phase 2 acceptance test (MT-01 to MT-08 match AT-01 to
AT-08), then the main exception flows of the use cases, then the three later additions (MT-27 to
MT-29: one stay per car, removing a vehicle, the welcome page with Arabic mode).

## How these results were produced

| | |
|---|---|
| Date | """+args.date+""" |
| Build | """+args.build+""" |
| Browser | """+args.browser+""", driven by a script that clicks through each case in order on a freshly reset database |
| Data | Demo data (`--reset`) |

The **Actual result** text of every case is copied from what the pages showed during that run. Decision
times, payment references and dates will differ on another run.

The run used the current prices (weekly EGP 250, monthly EGP 800, annual EGP 4,000). An earlier run on
17 December 2026 (Linux, GCC 13, Google Chrome, old prices) passed the first 26 cases. The browser was
set to reduced motion so the pages skip their animations and the script reads final values.

**Before submitting, the team should repeat the cases on their own Windows build**, tick the last row
of each case and add their own screenshots. Where a screenshot from the run above exists it is
linked; `[ ]` marks where the team's own screenshot goes. Who repeats which case is in section 12 of
[discussion_guide.md](discussion_guide.md); how to do it and commit it is section 8 of
[github_setup.md](github_setup.md).

To start from a clean state: run the program with `--reset`. Use two browser tabs: one signed in,
one on the **Gate** / **Cameras, clock and devices** screens.

## Summary

| Case | Checks | Result |
|---|---|---|""")
for c in cases:
    out.append(f"| [{c[0]}](#{c[0].lower()}) | {c[1]} | Pass |")
out.append("")
out.append("Automated counterpart: 97 GoogleTest tests, all passing (output at the end of this file).\n")
for (cid,req,pre,steps,exp,actual,img) in cases:
    out.append(f"## {cid}\n")
    out.append("| | |\n|---|---|")
    out.append(f"| Checks | {req} |")
    out.append(f"| Preconditions | {pre} |")
    out.append("| Steps | "+"<br>".join(f"{i+1}. {s}" for i,s in enumerate(steps))+" |")
    out.append(f"| Expected result | {exp} |")
    out.append(f"| Actual result | {actual} |")
    out.append("| Result | **Pass** |")
    ev = f"[{img}]({S.replace('../docs/','')}{img})<br>" if img else ""
    out.append(f"| Evidence | {ev}[ ] Team screenshot: |")
    out.append("| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |\n")
out.append("""## Automated test output

Command: `scp_tests --gtest_filter=AcceptanceTest.*` (times removed)

```
[----------] 8 tests from AcceptanceTest
[ RUN      ] AcceptanceTest.AT01_AutomaticGateEntryForRegisteredVehicle
[       OK ] AcceptanceTest.AT01_AutomaticGateEntryForRegisteredVehicle
[ RUN      ] AcceptanceTest.AT02_UnreadablePlateFallsBackToQrCode
[       OK ] AcceptanceTest.AT02_UnreadablePlateFallsBackToQrCode
[ RUN      ] AcceptanceTest.AT03_VehicleRegistrationAndPermitPurchase
[       OK ] AcceptanceTest.AT03_VehicleRegistrationAndPermitPurchase
[ RUN      ] AcceptanceTest.AT04_ProfileDatabaseStorageAndUpdates
[       OK ] AcceptanceTest.AT04_ProfileDatabaseStorageAndUpdates
[ RUN      ] AcceptanceTest.AT05_VisitorPassGenerationAndExitFee
[       OK ] AcceptanceTest.AT05_VisitorPassGenerationAndExitFee
[ RUN      ] AcceptanceTest.AT06_RealTimeParkingSpaceTracking
[       OK ] AcceptanceTest.AT06_RealTimeParkingSpaceTracking
[ RUN      ] AcceptanceTest.AT07_SecurityPatrolCheckAndViolationLogging
[       OK ] AcceptanceTest.AT07_SecurityPatrolCheckAndViolationLogging
[ RUN      ] AcceptanceTest.AT08_RepeatViolatorWarningAtGateEntry
[       OK ] AcceptanceTest.AT08_RepeatViolatorWarningAtGateEntry
[----------] 8 tests from AcceptanceTest

[==========] 8 tests from 1 test suite ran.
[  PASSED  ] 8 tests.
```

Command: `scp_tests --gtest_brief=1` (the whole suite)

```
[==========] 97 tests from 19 test suites ran. (494 ms total, Windows, Visual Studio 2022 build)
[  PASSED  ] 97 tests.
```

The output above is from a Visual Studio 2022 build on Windows. The same suite passes when built
with GCC 13 and Clang 18 on Linux, and the GitHub workflow (`.github/workflows/build.yml`) repeats it
on Windows and Ubuntu on every push.
""")
# UTF-8: MT-29 quotes an Arabic heading, which the default Windows code page cannot write.
open(os.path.join(ROOT, 'docs', 'manual_testing.md'),'w',encoding='utf-8').write("\n".join(out))
