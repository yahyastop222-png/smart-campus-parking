# Manual testing

Twenty-nine manual test cases: one for each Phase 2 acceptance test (MT-01 to MT-08 match AT-01 to
AT-08), then the main exception flows of the use cases, then the three later additions (MT-27 to
MT-29: one stay per car, removing a vehicle, the welcome page with Arabic mode).

## How these results were produced

| | |
|---|---|
| Date | 18 December 2026 |
| Build | Windows, Visual Studio 2022, Release |
| Browser | Chromium (Playwright), driven by a script that clicks through each case in order on a freshly reset database |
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
|---|---|---|
| [MT-01](#mt-01) | AT-01, FR1, US-05, NFR1 | Pass |
| [MT-02](#mt-02) | AT-02, UC-03 flow 1a/3a | Pass |
| [MT-03](#mt-03) | AT-03, UC-01, UC-02, US-01, US-02 | Pass |
| [MT-04](#mt-04) | AT-04, FR3 | Pass |
| [MT-05](#mt-05) | AT-05, UC-05, UC-06, US-07, US-08 | Pass |
| [MT-06](#mt-06) | AT-06, FR5, US-03, NFR1 | Pass |
| [MT-07](#mt-07) | AT-07, UC-07, US-09, US-10 | Pass |
| [MT-08](#mt-08) | AT-08, UC-03 flow 3b | Pass |
| [MT-09](#mt-09) | UC-01 flows 4a and 4b | Pass |
| [MT-10](#mt-10) | UC-01 flow 4c | Pass |
| [MT-11](#mt-11) | UC-02 flow 5a | Pass |
| [MT-12](#mt-12) | UC-02 flow 4b | Pass |
| [MT-13](#mt-13) | UC-03 flow 3c | Pass |
| [MT-14](#mt-14) | UC-03 flow 3d, NFR3 | Pass |
| [MT-15](#mt-15) | UC-03 flow 5a | Pass |
| [MT-16](#mt-16) | UC-04 flow 3a, SD-6 | Pass |
| [MT-17](#mt-17) | UC-05 flow 3a | Pass |
| [MT-18](#mt-18) | UC-06 flow 6a | Pass |
| [MT-19](#mt-19) | UC-06 flow 5a (grace period) | Pass |
| [MT-20](#mt-20) | UC-08 flow 5a, US-11 | Pass |
| [MT-21](#mt-21) | UC-08 flow 5b | Pass |
| [MT-22](#mt-22) | UC-09 main and flow 3a | Pass |
| [MT-23](#mt-23) | NFR4 (access control) | Pass |
| [MT-24](#mt-24) | Design decision D3 (cash) | Pass |
| [MT-25](#mt-25) | US-12 | Pass |
| [MT-26](#mt-26) | Phase 1 constraint: 30-day purge | Pass |
| [MT-27](#mt-27) | UC-03 (one open stay per car), design_changes.md section 9 | Pass |
| [MT-28](#mt-28) | UC-01 (remove a vehicle), design_changes.md section 9 | Pass |
| [MT-29](#mt-29) | Welcome page and Arabic mode (presentation only) | Pass |

Automated counterpart: 97 GoogleTest tests, all passing (output at the end of this file).

## MT-01

| | |
|---|---|
| Checks | AT-01, FR1, US-05, NFR1 |
| Preconditions | Fresh demo data. Nobody needs to be signed in. |
| Steps | 1. Open **Gate**.<br>2. Under *A vehicle reaches the gate* choose Gate 1 (Student Lot A), direction Entering, plate `ABC1234`.<br>3. Choose **Send vehicle to the gate**. |
| Expected result | Display shows "Access granted", the owner's name and a suggested spot; the barrier arm lifts; the decision time is under 2,000 ms; an entry appears in *Latest gate events*. |
| Actual result | Access granted / ABC 1234 / Omar Hassan (Student) / Student Lot A: drive to row 1, bay 1 (spot A-01). / Gate 1 (Student Lot A), Licence plate (LPR). Decided in 5 ms (limit 2,000 ms). |
| Result | **Pass** |
| Evidence | [gate-access-granted.png](screenshots/gate-access-granted.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-02

| | |
|---|---|
| Checks | AT-02, UC-03 flow 1a/3a |
| Preconditions | ABC1234 is outside (send it through Gate 1 with direction Exiting first if needed). Copy the QR code text from the student's permit page. |
| Steps | 1. Open **Gate**, Gate 1, Entering, plate `ABC1234`, tick **The plate is covered in mud or hidden by rain...**, send.<br>2. Paste the code under *A QR code is scanned* and choose **Scan code**. |
| Expected result | First: "Scan your QR code" and the barrier stays closed. After the scan: "Access granted", validation method "QR code". |
| Actual result | Scan your QR code / The licence plate could not be read. Scan your backup QR code. / Gate 1 (Student Lot A), Licence plate (LPR). Decided in 0 ms (limit 2,000 ms).<br>then: Access granted / ABC 1234 / Omar Hassan (Student) / Student Lot A: drive to row 1, bay 1 (spot A-01). / Gate 1 (Student Lot A), QR code. Decided in 5 ms (limit 2,000 ms). |
| Result | **Pass** |
| Evidence | [gate-qr-fallback.png](screenshots/gate-qr-fallback.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-03

| | |
|---|---|
| Checks | AT-03, UC-01, UC-02, US-01, US-02 |
| Preconditions | Signed in as `sara@campus.edu` (no vehicle yet). Any small PDF or image to upload. |
| Steps | 1. **Vehicles**: plate `XYZ 987`, model, colour, choose the document, **Register vehicle**.<br>2. **Permits**: keep Student zone and Monthly, **Request permit**.<br>3. On the payment page choose **Provider approves**. |
| Expected result | Vehicle saved as verified. Payment page shows EGP 800.00. After approval the permit is Active and shows a QR code. No card number was asked for anywhere. |
| Actual result | Vehicle XYZ987 is registered and verified.<br>then: page 'Pay EGP 800.00'<br>then: Payment of EGP 800.00 approved. Reference GW-46DDDDD963.<br>then: status: Active; QR code shown: True |
| Result | **Pass** |
| Evidence | [permit-with-qr.png](screenshots/permit-with-qr.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-04

| | |
|---|---|
| Checks | AT-04, FR3 |
| Preconditions | Continue as Sara after MT-03. |
| Steps | 1. **My profile**: change the phone number to `01000000001`, **Save contact details**.<br>2. Stop the program (Ctrl+C) and start it again.<br>3. Sign in as Sara again; open **My profile**, **Vehicles** and **Permits**. |
| Expected result | "Contact details saved." After the restart the new phone number, the vehicles and the active permit are all still there. |
| Actual result | Contact details saved.<br>after restart: phone field = 01000000001; vehicles = ['XYZ 111', 'XYZ 987', 'XYZ 222']; permit status = ['Active'] |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-05

| | |
|---|---|
| Checks | AT-05, UC-05, UC-06, US-07, US-08 |
| Preconditions | Clock at real time. Visitor rate EGP 10 per hour. |
| Steps | 1. From the sign-in page open **Visitor pass**. Name, contact, plate `VIS 100`, **Get my pass**.<br>2. Choose **Try it at the simulated gate**, then **Scan code** (entry).<br>3. Open **Cameras, clock and devices** and choose **+2 hours**.<br>4. Go back to the pass page, choose **Leave through the simulated gate**, **Scan code**.<br>5. Choose **Provider approves**.<br>6. Scan the same code again with direction Entering. |
| Expected result | Entry granted. After 2 hours the exit display shows a fee of EGP 20.00 and the barrier stays closed until payment. After approval: "Exit granted". The pass cannot be used again. |
| Actual result | entry: Access granted / VIS 100 / Nour El-Din (Visitor) / Visitor Lot C: drive to row 1, bay 1 (spot C-01). / Gate 3 (Visitor Lot C), QR code. Decided in 6 ms (limit 2,000 ms).<br>then: quote: If you left now you would pay EGP 20.00 (2 h 00 min at EGP 10.00 per hour).<br>then: exit scan: Parking fee due / VIS 100 / Nour El-Din (Visitor) / Parking fee due: EGP 20.00 (2 h 00 min at EGP 10.00 per hour). / Gate 3 (Visitor Lot C), QR code. Decided in 0 ms (limit 2,000 ms).<br>then: after approval: Exit granted / VIS 100 / Nour El-Din (Visitor) / Gate 3 (Visitor Lot C), QR code. Decided in 8 ms (limit 2,000 ms).<br>then: reuse: Access denied / VIS 100 / Nour El-Din (Visitor) / This one-time pass has already been used. Request a new pass or contact Campus Security. / Gate 3 (Visitor Lot C), QR code. Decided in 1 ms (limit 2,000 ms). |
| Result | **Pass** |
| Evidence | [visitor-fee-due.png](screenshots/visitor-fee-due.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-06

| | |
|---|---|
| Checks | AT-06, FR5, US-03, NFR1 |
| Preconditions | **Parking map** open in one tab, **Cameras, clock and devices** in another. |
| Steps | 1. In the simulator, under *Parking cameras*, select the free bay B-03 in Staff Lot B.<br>2. Look at the Parking map tab (it refreshes by itself every 2 seconds). |
| Expected result | Staff Lot B drops from 8 to 7 free; the message shows the update time, under 3,000 ms; the map shows B-03 occupied without reloading the page. |
| Actual result | Camera: a car arrived. Staff Lot B now has 7 free (updated in 2 ms). |
| Result | **Pass** |
| Evidence | [parking-map.png](screenshots/parking-map.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-07

| | |
|---|---|
| Checks | AT-07, UC-07, US-09, US-10 |
| Preconditions | Signed in as `officer@campus.edu`. A small image file to use as the photo. |
| Steps | 1. **Patrol**: plate `ABC 1234`, lot Staff Lot B, **Check vehicle**.<br>2. Choose rule *Parked in the wrong zone*, write a note, attach the photo, **Issue ticket**.<br>3. Sign in as `student@campus.edu` and open **Notifications**. |
| Expected result | The check says the vehicle has no valid permit for that lot and lists the passes found for the plate. Ticket issued with a fine of EGP 150.00. The owner has a "New parking ticket" message. |
| Actual result | check: Invalid: no valid permit or pass for Staff Lot B<br>then: Ticket #1 issued for ABC1234. Fine: EGP 150.00.<br>then: owner's inbox: ['2026-12-18 18:54\tNew New parking ticket'] |
| Result | **Pass** |
| Evidence | [patrol-check.png](screenshots/patrol-check.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-08

| | |
|---|---|
| Checks | AT-08, UC-03 flow 3b |
| Preconditions | After MT-07 (ABC1234 has an unpaid ticket that is not overdue). |
| Steps | 1. Open **Gate**, Gate 1: send `ABC1234` with direction Exiting, then again with direction Entering.<br>2. Sign in as the officer and look at *Alerts* on the **Patrol** page. |
| Expected result | Entry is granted (the fine is not overdue). The gate screen lists a repeat-violator alert and the officer's Alerts panel shows it with the ticket details. |
| Actual result | Access granted / ABC 1234 / Omar Hassan (Student) / Student Lot A: drive to row 1, bay 1 (spot A-01). / Gate 1 (Student Lot A), Licence plate (LPR). Decided in 7 ms (limit 2,000 ms).<br>then: alerts on the gate screen: ['Repeat violator at Gate 1 (Student Lot A): Omar Hassan (Student) arrived in vehicle ABC1234 with 1 open ticket(s): #1 Parked in the wrong zone (EGP 150.00, Unpaid, plate ABC1234)']<br>then: officer's alert list: Repeat violator at Gate 1 (Student Lot A) Omar Hassan (Student) arrived in vehicle ABC1234 with 1 open ticket(s): #1 Parked in the wrong zone (EGP 150.00, Unpaid, plate ABC1234) 2026-12-18 18:54 |
| Result | **Pass** |
| Evidence | [gate-repeat-violator-alert.png](screenshots/gate-repeat-violator-alert.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-09

| | |
|---|---|
| Checks | UC-01 flows 4a and 4b |
| Preconditions | Signed in as Sara. |
| Steps | 1. Register plate `ABC1234` (already Omar's).<br>2. Register plate `12`.<br>3. Register valid plates until the account has 3, then try a fourth. |
| Expected result | Each attempt is refused with a message that says why; no vehicle is added. |
| Actual result | Plate ABC1234 is already registered to another account. Contact the Parking Admin.<br>Licence plate must be 2-3 letters followed by 3-4 digits, for example ABC1234.<br>You can register at most 3 vehicles per account. |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-10

| | |
|---|---|
| Checks | UC-01 flow 4c |
| Preconditions | Signed in as Sara. |
| Steps | 1. Fill in plate, model and colour but do not choose a document. **Register vehicle**. |
| Expected result | Refused; the user is asked to upload the document. |
| Actual result | Upload the vehicle registration document before saving. |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-11

| | |
|---|---|
| Checks | UC-02 flow 5a |
| Preconditions | Sara has a permit request waiting for payment (step 2 of MT-03). |
| Steps | 1. On the payment page choose **Provider declines**. |
| Expected result | A message says the payment was not completed; the page stays on the payment step so she can retry; the permit is not activated. |
| Actual result | Payment was not completed: The card was declined by the issuing bank.<br>then: still on the page 'Pay EGP 800.00' |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-12

| | |
|---|---|
| Checks | UC-02 flow 4b |
| Preconditions | After MT-07: the student has an unpaid ticket. |
| Steps | 1. Sign in as `student@campus.edu`, **Permits**, **Request permit**. |
| Expected result | Refused until the ticket is settled. |
| Actual result | You have 1 unpaid ticket(s). Settle them under Tickets before buying or renewing a permit. |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-13

| | |
|---|---|
| Checks | UC-03 flow 3c |
| Preconditions | Fresh demo data; ABC1234 is outside. |
| Steps | 1. **Gate**: send `ABC1234` (Student permit) to Gate 2 (Staff Lot B).<br>2. Send the unregistered plate `QQQ111` to Gate 1. |
| Expected result | "Access denied" with the reason; barrier stays closed; both attempts appear in the access log as denied. |
| Actual result | Access denied / ABC 1234 / Omar Hassan (Student) / A Student-zone permit is not valid in the Staff zone. / Gate 2 (Staff Lot B), Licence plate (LPR). Decided in 2 ms (limit 2,000 ms).<br>Access denied / QQQ 111 / Vehicle QQQ111 is not registered. / Gate 1 (Student Lot A), Licence plate (LPR). Decided in 2 ms (limit 2,000 ms). |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-14

| | |
|---|---|
| Checks | UC-03 flow 3d, NFR3 |
| Preconditions | ABC1234 is outside. |
| Steps | 1. In the simulator, under *Gates*, choose **Cut the link** for Gate 1.<br>2. **Gate**: send `ABC1234` to Gate 1, then `NOP999`.<br>3. Restore the link. |
| Expected result | The registered plate is admitted from the gate's stored list and the display says so. The unknown plate is denied. |
| Actual result | registered plate: Access granted / ABC 1234 / Offline mode: validated against the gate's backup list. / Gate 1 (Student Lot A), Offline allow-list. Decided in 2 ms (limit 2,000 ms). Gate offline.<br>then: unknown plate: Access denied / NOP 999 / The campus server is unreachable and vehicle NOP999 is not on this gate's backup list. / Gate 1 (Student Lot A), Offline allow-list. Decided in 1 ms (limit 2,000 ms). Gate offline. |
| Result | **Pass** |
| Evidence | [gate-offline.png](screenshots/gate-offline.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-15

| | |
|---|---|
| Checks | UC-03 flow 5a |
| Preconditions | ABC1234 is outside. |
| Steps | 1. In the simulator choose **Break** for Gate 1's barrier.<br>2. **Gate**: send `ABC1234` to Gate 1.<br>3. Sign in as the officer; under *Manual gate override* choose Gate 1, give a reason, **Open gate by hand**.<br>4. Repair the barrier in the simulator. |
| Expected result | The decision is "granted" but the display reports that the barrier did not respond and Security was alerted. The officer's override is accepted and recorded in the audit trail. |
| Actual result | Access granted / ABC 1234 / Omar Hassan (Student) / Student Lot A: drive to row 1, bay 1 (spot A-01). / The barrier did not respond. Security has been alerted for a manual override. / Gate 1 (Student Lot A), Licence plate (LPR). Decided in 7 ms (limit 2,000 ms).<br>then: override: Gate 1 (Student Lot A) was opened by hand. The override is in the audit trail. |
| Result | **Pass** |
| Evidence | [gate-barrier-fault.png](screenshots/gate-barrier-fault.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-16

| | |
|---|---|
| Checks | UC-04 flow 3a, SD-6 |
| Preconditions | After MT-07: ticket #1 is Unpaid. |
| Steps | 1. As the student open **Tickets**, ticket #1, write a reason, **Submit appeal**.<br>2. As `admin@campus.edu` open **Appeals**, write a note, **Accept and waive the fine**.<br>3. As the student open the ticket again. |
| Expected result | Status becomes Under appeal, then Waived; nothing is owed. |
| Actual result | Appeal submitted. A Parking Admin will review it; the due date is paused. (status: Under appeal)<br>then: admin: Appeal accepted. The fine was waived.<br>then: ticket status for the owner: Waived |
| Result | **Pass** |
| Evidence | [ticket-detail.png](screenshots/ticket-detail.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-17

| | |
|---|---|
| Checks | UC-05 flow 3a |
| Preconditions | None. |
| Steps | 1. **Visitor pass**: enter a name and contact but plate `12`. **Get my pass**. |
| Expected result | Refused with the plate format rule; what was typed stays in the form. |
| Actual result | Licence plate must be 2-3 letters followed by 3-4 digits, for example ABC1234. |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-18

| | |
|---|---|
| Checks | UC-06 flow 6a |
| Preconditions | During MT-05, at the exit when the fee is shown. |
| Steps | 1. Choose **Provider declines**. |
| Expected result | "Exit denied", barrier stays closed, and the visitor may scan again to retry. |
| Actual result | Exit denied / VIS 100 / Nour El-Din (Visitor) / Payment was not completed: The card was declined by the issuing bank. Retry with another payment method or call Security for assistance. / Gate 3 (Visitor Lot C), QR code. Decided in 6 ms (limit 2,000 ms). |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-19

| | |
|---|---|
| Checks | UC-06 flow 5a (grace period) |
| Preconditions | Clock at real time. |
| Steps | 1. Get a visitor pass for plate `VIS 200` and scan it in at Gate 3.<br>2. Scan it out straight away. |
| Expected result | "Exit granted" with no fee and no payment step (inside the 15-minute grace period). |
| Actual result | Exit granted / VIS 200 / Karim Adel (Visitor) / Gate 3 (Visitor Lot C), QR code. Decided in 7 ms (limit 2,000 ms). |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-20

| | |
|---|---|
| Checks | UC-08 flow 5a, US-11 |
| Preconditions | Signed in as `admin@campus.edu`. |
| Steps | 1. **Fees and fines**: under *Set a new price* enter `-5`, **Save price**.<br>2. Enter `25` with the label `Graduation day`, **Save price**. |
| Expected result | The negative amount is refused and nothing changes. The valid price is saved with its start time and appears in the price history and the audit trail. |
| Actual result | '-5' is not a valid amount. Use a non-negative number such as 150 or 12.50.<br>then: valid input: Price saved: EGP 25.00 from 2026-12-18 18:55. |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-21

| | |
|---|---|
| Checks | UC-08 flow 5b |
| Preconditions | Straight after MT-15: ABC1234 has just entered through Gate 1, so one spot in Student Lot A is in use. Signed in as the admin. |
| Steps | 1. **Lots and capacity**: set Student Lot A to `0`, **Save capacity**.<br>2. **Gate**: send another permitted car (`XYZ987`) to Gate 1.<br>3. Set the capacity back to 12. |
| Expected result | The change is saved with a warning; the car already inside is not removed; the next arrival is refused because the lot is full. |
| Actual result | The new capacity (0) is below the 1 vehicle(s) currently in Student Lot A. No new entries are allowed until occupancy drops below the new capacity.<br>then: next arrival at that lot: Access denied / XYZ 987 / Sara Mahmoud (Student) / Student Lot A is full. / Gate 1 (Student Lot A), Licence plate (LPR). Decided in 2 ms (limit 2,000 ms). |
| Result | **Pass** |
| Evidence | [admin-lots.png](screenshots/admin-lots.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-22

| | |
|---|---|
| Checks | UC-09 main and flow 3a |
| Preconditions | Payment PAY-1 exists (EGP 800.00). Signed in as `finance@campus.edu`. |
| Steps | 1. **Payments and refunds**: on PAY-1 enter amount `100` and a reason, **Refund**.<br>2. On the same payment try to refund `5000`. |
| Expected result | The partial refund is issued with a reference and the payment becomes Partially refunded. The excessive refund is refused and states the refundable amount. |
| Actual result | Refund of EGP 100.00 issued. Reference RF-75C8750CA8.<br>then: excessive: Refund of EGP 5,000.00 exceeds the refundable amount of EGP 700.00. |
| Result | **Pass** |
| Evidence | [finance-payments.png](screenshots/finance-payments.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-23

| | |
|---|---|
| Checks | NFR4 (access control) |
| Preconditions | Signed in as the Finance Officer. |
| Steps | 1. Type the address `/admin` by hand.<br>2. Sign out, then type the address `/member`. |
| Expected result | A "Not allowed" page (HTTP 403) for the wrong role; a signed-out visitor is sent to the sign-in page. |
| Actual result | finance officer opens /admin: HTTP 403, 'Not allowed'<br>then: signed out, /member leads to /login |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-24

| | |
|---|---|
| Checks | Design decision D3 (cash) |
| Preconditions | Signed in as `faculty@campus.edu` (vehicle STF2020, no permit). |
| Steps | 1. **Permits**: Staff zone, Annual, **Request permit**.<br>2. On the payment page choose **I will pay in cash**.<br>3. As `finance@campus.edu`, on **Cash desk**, choose **Cash received**.<br>4. As the faculty member open **Permits**. |
| Expected result | Price EGP 4,000.00. After reserving cash the permit is still Pending payment. After the Finance Officer confirms, it is Active. |
| Actual result | 'Pay EGP 4,000.00'<br>then: Cash payment PAY-6 reserved. Hand EGP 4,000.00 to a Finance Officer to complete it. (permit: Pending payment)<br>then: finance: Cash received for PAY-6. Annual permit, Staff zone is now settled.<br>then: permit now: Active |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-25

| | |
|---|---|
| Checks | US-12 |
| Preconditions | Signed in as the admin, after some of the cases above. |
| Steps | 1. Open **Reports**.<br>2. Choose **Download CSV**. |
| Expected result | Totals for entries, denials, busiest hour and revenue, with a chart by hour. The download is a CSV file. |
| Actual result | page: Reports Busy parking times, revenue and enforcement for a period. From to Show report Download CSV 10 entries granted 6 entries denied 18:00 busiest hour EGP 5,520.00 net revenue Gate entries by hour of day 0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20  ...<br>then: CSV: HTTP 200, text/csv; charset=utf-8, first line 'Smart Campus Parking report' |
| Result | **Pass** |
| Evidence | [admin-reports.png](screenshots/admin-reports.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-26

| | |
|---|---|
| Checks | Phase 1 constraint: 30-day purge |
| Preconditions | After the cases above; one access-log row is linked to ticket #1. Signed in as the admin in one tab. |
| Steps | 1. Note the number of rows on **Access logs**.<br>2. In the simulator choose **+31 days**.<br>3. Open **Access logs** again.<br>4. Choose **Back to real time**. |
| Expected result | All old rows are removed except the one linked to a ticket. |
| Actual result | log rows before: 17<br>then: The system time is now 2027-01-18 18:55. Housekeeping ran: 16 old access-log entries removed, 1 spot holds released, 0 unused visitor passes expired.<br>then: log rows after: 1 |
| Result | **Pass** |
| Evidence | [ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-27

| | |
|---|---|
| Checks | UC-03 (one open stay per car), design_changes.md section 9 |
| Preconditions | ABC1234 is inside: it entered through Gate 1 and has not left (as after MT-21). |
| Steps | 1. **Gate**: send `ABC1234` to Gate 1 again with direction Entering.<br>2. Sign in as `officer@campus.edu`. Under *Manual gate override* choose Gate 1, give a reason and type the plate `ABC1234`, **Open gate by hand**.<br>3. **Gate**: send `ABC1234` to Gate 1 with direction Entering once more. |
| Expected result | The second entry is refused: the display says the car is already inside and names the gate and time of its entry. The override with the plate closes the open entry record and is audited. After that the car can enter normally. |
| Actual result | second entry: Access denied / ABC 1234 / Omar Hassan (Student) / Vehicle ABC1234 is already inside: it entered through Gate 1 (Student Lot A) on 2026-12-18 18:54 and has not left. It must exit before it can enter again. If the car is not on campus, a Security Officer can correct the record with a manual override. / Gate 1 (Student Lot A), Licence plate (LPR). Decided in 2 ms (limit 2,000 ms).<br>then: override: Gate 1 (Student Lot A) was opened by hand for ABC1234; its open entry record is closed. The override is in the audit trail.<br>then: entry after the correction: Access granted / ABC 1234 / Omar Hassan (Student) / Student Lot A: drive to row 1, bay 1 (spot A-01). / Gate 1 (Student Lot A), Licence plate (LPR). Decided in 4 ms (limit 2,000 ms). |
| Result | **Pass** |
| Evidence | [gate-already-inside.png](screenshots/gate-already-inside.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-28

| | |
|---|---|
| Checks | UC-01 (remove a vehicle), design_changes.md section 9 |
| Preconditions | After MT-27: ABC1234 (Omar) is inside. Sara has XYZ111 with no permit and XYZ987 as the only car on her monthly permit. |
| Steps | 1. As `student@campus.edu` open **Vehicles** and look at the **Remove** button of ABC1234.<br>2. As `sara@campus.edu` open **Vehicles**, choose **Remove** for `XYZ111` and confirm.<br>3. Choose **Remove** for `XYZ987`; read the question and confirm.<br>4. Open **Permits**. |
| Expected result | A car that is inside the campus cannot be removed. A car with no permit is simply removed. Removing the only car of a permit asks first, then removes the car and ends the permit; tickets stay on the account. |
| Actual result | car inside the campus: Remove is switched off: True (Drive this car out through a gate first, then remove it.)<br>then: car without a permit: Vehicle XYZ111 was removed.<br>then: only car on a permit: Vehicle XYZ987 was removed. Its permit covered only this car, so the permit was ended. Fines on the car stay on your account.<br>then: permit status: Expired |
| Result | **Pass** |
| Evidence | [vehicle-removed.png](screenshots/vehicle-removed.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## MT-29

| | |
|---|---|
| Checks | Welcome page and Arabic mode (presentation only) |
| Preconditions | Signed out. |
| Steps | 1. Open the address `/` (the welcome page).<br>2. Choose the language button (it shows the name of the other language).<br>3. Open **Sign in**.<br>4. Choose the language button again. |
| Expected result | The welcome page shows the four lots with live numbers. In Arabic mode the pages are written in Arabic and laid out right to left; data such as plates, dates and amounts is unchanged. The second press returns to English. |
| Actual result | HTTP 200, heading 'The gate knows your car before you stop.', lots shown live: 4<br>then: after the language button: direction rtl, heading 'البوابة تعرف سيارتك قبل أن تتوقف.'; sign-in page heading 'تسجيل الدخول'<br>then: after pressing it again: direction ltr, heading 'Sign in' |
| Result | **Pass** |
| Evidence | [welcome-arabic.png](screenshots/welcome-arabic.png)<br>[ ] Team screenshot: |
| Repeated by the team on Windows | [ ] Pass  [ ] Fail  Tester: ________  Date: ________ |

## Automated test output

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
