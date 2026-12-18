# Demonstration script (about ten minutes)

A walk through the system in the order that tells the story best. Parts 1 to 6 were run in this
order, in a browser, on a freshly reset database, and every step gave the result described.

## Before the demo

1. Start the program with `--reset` (or double-click `2 - Start with clean demo data.bat`) so the
   demo data is clean, and open `http://localhost:8080`. Parts 1 to 6 need the clean data; the full
   demo data (`3 - Start with full demo data.bat`) is for Part 7.
2. Open **three browser tabs**:
   - Tab A: the welcome page opens first; choose **Sign in** (you will switch accounts here).
   - Tab B: **Gate**.
   - Tab C: **Cameras, clock and devices** (the simulator).
3. Keep one small image and one small PDF on the desktop for the uploads.
4. Have Visual Studio open on `src/models/ParkingPass.h` and `src/services/GateAccessService.cpp` for
   the code questions.

Password for every account: `Parking@2026`. The sign-in page has buttons that fill in each account.

If something goes wrong mid-demo, double-click `5 - Reset the website.bat` (it stops the program,
deletes the data and starts it again), or stop the program and start it with `--reset`; it takes five
seconds.

## Part 1. A member registers a car and buys a permit (2 minutes)

*Shows: accounts, vehicle registration, permits, payment without card data. UC-01, UC-02, AT-03.*

| Step | Do | Say |
|---|---|---|
| 1 | Tab A: sign in as `sara@campus.edu`. | "Sara is a student with no car registered. Each role lands on its own home page; that is `User::homePath()`, a virtual function." |
| 2 | **Vehicles**: plate `XYZ 987`, a model and colour. Choose **Register vehicle** without a document. | "The system refuses: UC-01 exception 4c, missing document." |
| 3 | Add the PDF and register again. | "Now it is saved. The plate format and duplicates were checked by `VehicleService`." |
| 4 | **Permits**: Student zone, Monthly, **Request permit**. | "The request was validated automatically, so it goes straight to payment: EGP 800." |
| 5 | Choose **Provider declines**. | "This panel stands in for the payment provider's own page. A decline leaves the permit unpaid; UC-02 5a." |
| 6 | Choose **Provider approves**. | "The permit is now Active and has a QR code as backup for the gate. Notice we never typed a card number: the program only receives a token. That is NFR4." |

## Part 2. The gate (2 minutes)

*Shows: automatic entry, QR fallback, one stay per car, denial with a reason. UC-03, AT-01, AT-02, NFR1.*

| Step | Do | Say |
|---|---|---|
| 1 | Tab B: Gate 1, Entering, plate `XYZ987`, **Send vehicle to the gate**. | "The camera reads the plate, the system finds the vehicle and a valid permit, and opens the barrier. Decision time is shown: a few milliseconds against a limit of two seconds." |
| 2 | Same plate, direction Exiting, send. | "Exit closes the parking session and frees the spot." |
| 3 | Entering again, tick **The plate is covered in mud...**, send. | "The plate cannot be read, so the gate asks for the QR code. AT-02." |
| 4 | Copy the code from Sara's permit page (Tab A), paste under *A QR code is scanned*, **Scan code**. | "Access granted by QR code." |
| 5 | Gate 1, Entering, plate `XYZ987` again, send. | "Denied: the car is already inside. It came in a moment ago and has not left, so a second entry would count one car twice. If an exit camera really missed a car, a Security Officer corrects the record with a manual override that names the plate." |
| 6 | Same plate, direction Exiting, send. | "Now it has left." |
| 7 | Gate 2 (Staff Lot B), Entering, plate `XYZ987`, send. | "Denied, with the reason shown to the driver: a Student permit is not valid in the Staff zone. The attempt is logged. UC-03 3c." |

## Part 3. Security officer: check and ticket (2 minutes)

*Shows: violation processing, fines, notifications. UC-07, AT-07, AT-08.*

| Step | Do | Say |
|---|---|---|
| 1 | Tab A: sign out, sign in as `officer@campus.edu`. | "The officer is on patrol." |
| 2 | **Patrol**: plate `ABC 1234`, Staff Lot B, **Check vehicle**. | "This car belongs to Omar, who has a Student permit, but it is parked in the staff lot. The check goes through every pass for the plate using one polymorphic call, `validatePass`." |
| 3 | Rule *Parked in the wrong zone*, a note, attach the image, **Issue ticket**. | "Fine EGP 150, taken from the rulebook by `FinePolicy`. The owner is notified." |
| 4 | Tab B: Gate 1, Entering, `ABC1234`, send. | "He is still let in, because the fine is not overdue, but look: a repeat-violator alert went to Security. AT-08. If he ignores the fine for 14 days his permit is suspended and the gate will refuse him." |
| 5 | Tab A: the alert is on the officer's Patrol page under *Alerts*. | |

## Part 4. The owner appeals, the admin decides (1 minute)

*Shows: ticket life cycle. UC-04, STD-3.*

| Step | Do | Say |
|---|---|---|
| 1 | Sign in as `student@campus.edu`. **Permits**, **Request permit**. | "With an unpaid ticket he cannot buy or renew a permit. UC-02 4b." |
| 2 | **Tickets**, open ticket #1 (the photo is there), write a reason, **Submit appeal**. | "Status: Under appeal. The due date is paused." |
| 3 | Sign in as `admin@campus.edu`. **Appeals**, **Accept and waive the fine**. | "Status: Waived. We added Under appeal and Waived to the Phase 2 state diagram, because UC-04 needed them." |

## Part 5. A visitor (2 minutes)

*Shows: one-time pass, fee by time, strategy pattern. UC-05, UC-06, AT-05.*

| Step | Do | Say |
|---|---|---|
| 1 | Sign out. From the sign-in page open **Visitor pass**. Name, contact, plate `VIS 100`, **Get my pass**. | "Visitors have no account. They get a one-time QR code." |
| 2 | **Try it at the simulated gate**, **Scan code**. | "Entry granted at the visitor gate." |
| 3 | Tab C: **+2 hours**. | "We cannot wait two hours, so the simulator moves the system clock. Every class gets the time from a `Clock` interface, which is also how the automated tests work." |
| 4 | Back on the pass page: **Leave through the simulated gate**, **Scan code**. | "Fee due: EGP 20, two hours at EGP 10. The barrier stays closed." |
| 5 | **Provider approves**. | "Exit granted. The fee came from a `FeeStrategy`; a stay inside the 15-minute grace period, or one sponsored by a faculty host, would be free." |
| 6 | Scan the same code again as Entering. | "Refused: the pass is one-time." |
| 7 | Tab C: **Back to real time**. | |

## Part 6. Live parking map and admin tools (1 minute)

*Shows: space status, prices, capacity, reports. AT-06, UC-08, US-12.*

| Step | Do | Say |
|---|---|---|
| 1 | Tab A: sign in as the admin, open **Parking map**. Tab C: under *Parking cameras* select a free bay in Staff Lot B. | "A camera reports a car. The count updates within the three-second limit and the map follows without a reload." |
| 2 | **Fees and fines**: try amount `-5`, then `25` with label "Graduation day". | "Invalid input changes nothing. A valid price is stored with its start time, so old payments are untouched, and the change is in the audit trail." |
| 3 | **Lots and capacity**: set Staff Lot B (where the camera just saw a car) to `0`, **Save capacity**. Then set it back to 8. | "Saved with a warning; nobody is removed, but new entries are refused until cars leave. UC-08 5b." |
| 4 | **Reports**, then **Access logs** and **Audit trail**. | "Usage, revenue, and who changed what." |

## Part 7. If there is time

| Topic | Do | Say |
|---|---|---|
| Choosing a bay (FR5) | As `student@campus.edu` open **Parking map** and click a free bay with a dashed outline in Student Lot A; then click another one. | "The driver picks where to park; the bay is held for 10 minutes. Clicking another bay moves the hold, so one car never blocks two bays. The rule is in `ParkingLot::spotToHold` and `ParkingSpaceService::reserveChosenSpot`, not in the page." |
| A busy campus | Stop the program and start **3 - Start with full demo data**. Show **Reports**, **Access logs**, **Appeals** and the parking map as the admin; sign in as `nour@campus.edu` to show a suspended permit. | "Two weeks of activity, created by calling the same services the pages call, so every number on these pages went through the real rules." |
| Offline gate (NFR3) | Tab C: **Cut the link** for Gate 1. Tab B: send `ABC1234` (granted from the backup list), then `NOP999` (denied). Restore. | "Each gate keeps a list of permitted plates for outages." |
| Barrier fault (UC-03 5a) | Tab C: **Break** Gate 1's barrier. Send a car. As the officer: *Manual gate override*. Repair. | "Security is alerted and can open the gate by hand; it is audited." |
| Cash and refunds (UC-09) | As `faculty@campus.edu` request a Staff annual permit (EGP 4,000), **I will pay in cash**. As `finance@campus.edu`: **Cash received**; then refund part of a payment under **Payments and refunds**. | "Cash is a second payment processor. Refunds are partial or full and can never exceed what was paid." |
| Role protection | As the finance officer type `/admin` in the address bar. | "Every page checks the role: 403 Not allowed." |
| Data persists | Stop and restart the program; sign in again. | "Everything is in the SQLite file." |
| Tests | Run `scp_tests` in Visual Studio. | "97 tests, including all eight acceptance tests, in about a second." |
| Welcome page | Sign out and open `http://localhost:8080`. Scroll. | "A visitor who is not signed in sees what the system does and how full each lot is right now. The numbers come from the same `ParkingSpaceService` the map uses; the page is only a view." |
| Guide me to my bay | Tab B: after an entry is granted choose **Guide me to my bay**. Or as the member: **Vehicles**, **Find my car**. | "The gate held a bay; the drawing shows the lane to it. The row and place come from the lot in the model, the drawing is a view." |
| Removing a vehicle | As a member with one car on a permit: **Vehicles**, **Remove**. | "The question says what else ends: a permit that covers only this car ends with it. A car that is inside the campus cannot be removed. The rule is in `VehicleService::removeVehicle` and `PermitService`, not in the page." |
| Arabic | Choose the language button at the bottom of the menu. | "The server still writes English. A script in the browser rewrites the text and turns the layout right to left, so the second language cannot change a rule or a number." |
| Reset between demos | Double-click `5 - Reset the website.bat`. | "It stops the server, deletes the data and starts again. There is no reset button inside the website, so a visitor cannot wipe it." |

## Closing sentence

"So: the Phase 2 class diagram is the model, refined with SOLID; the four core features all work end
to end; data is in SQLite behind repositories; and every acceptance test from Section 10 is
automated."
