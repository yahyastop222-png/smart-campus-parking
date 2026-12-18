# Refined class diagram

This is the Phase 2 class diagram (Section 11) after the refinements made for Phase 3. Every class of
the original diagram is still here under the same name, with one exception: the device class
`GateController` is now called `Gate`, because in an MVC program "controller" means something else.
What changed and why is listed in [design_changes.md](design_changes.md).

The design is drawn as three diagrams, because one diagram with every class is too crowded to read:

1. [Domain model](#1-domain-model): the classes of the Phase 2 diagram and the ones added to it
2. [Services and interfaces](#2-services-and-interfaces): the use cases and what they depend on
3. [MVC layers](#3-mvc-layers): how a request travels from the browser to the database and back

GitHub draws the diagrams below from the text. The same diagrams are in the `diagrams/` folder as
images (`.png`) and as text (`.mmd`). To edit one in draw.io, choose **Arrange > Insert > Advanced >
Mermaid** and paste the contents of the `.mmd` file.

Notation: `-` private, `+` public, `#` protected, *italic* = abstract (pure virtual), underlined =
static. A hollow triangle is inheritance; a dashed triangle is "implements the interface"; a filled
diamond is composition (the part cannot exist without the whole).

## 1. Domain model

Files: `src/models/`

```mermaid
classDiagram
    direction TB

    class User {
        <<abstract>>
        -UserProfile profile
        +role()* UserRole
        +roleTitle()* string
        +homePath()* string
        +profileFacts()* list
        +updateProfile(name, email, phone)
        +setPassword(hash, salt)
    }
    class CampusMember {
        -string memberId
        -MemberCategory category
        -string licenseNumber
        -string department
        +homeZone() ZoneType
        +canSponsorVisitors() bool
    }
    class SecurityOfficer {
        -string badgeNumber
        -ZoneType assignedZone
    }
    class ParkingAdmin {
        -string adminId
        -string roleLevel
    }
    class FinanceOfficer {
        -string employeeId
    }
    User <|-- CampusMember
    User <|-- SecurityOfficer
    User <|-- ParkingAdmin
    User <|-- FinanceOfficer

    class Payable {
        <<interface>>
        +payableType() PayableType
        +payableId() Id
        +amountDue() Money
        +payableDescription() string
        +payerUserId() Id
        +markPaid(paidAt)
    }
    class ParkingPass {
        <<abstract>>
        -Id id
        -string qrCodeData
        -TimePoint issueDate
        -TimePoint expiryDate
        +isExpired(now) bool
        +validatePass(context)* PassCheckResult
        +zone()* ZoneType
        +passTitle()* string
        +statusLabel()* string
    }
    class DigitalPermit {
        -PermitStatus status
        -PermitPlan plan
        -ZoneType zone
        -Money amountDue
        -bool feePaid
        -list~string~ vehiclePlates
        +approve()
        +holdForReview(reason)
        +reject(reason)
        +suspend(reason)
        +reinstate()
        +expire()
        +endEarly(reason, now)
        +requestRenewal(plan, price)
        +linkVehicle(plate)
        +unlinkVehicle(plate)
        +covers(plate) bool
    }
    class VisitorPass {
        -VisitorPassStatus status
        -string visitorName
        -string visitorPlate
        -TimePoint entryTime
        -TimePoint exitTime
        -Money calculatedFee
        -bool hostSponsored
        +sponsorBy(host)
        +recordEntry(time)
        +recordExit(time, fee)
        +close()
        +markExpired()
    }
    Payable <|.. ParkingPass
    ParkingPass <|-- DigitalPermit
    ParkingPass <|-- VisitorPass
    Payable <|.. Violation

    class Vehicle {
        -string plateNumber
        -string model
        -string color
        -bool verified
        -string documentRef
        +registerNew(owner, plate, model, color)$ Vehicle
        +matchesFeatures(color, model) bool
    }
    class ParkingLot {
        -string code
        -string name
        -ZoneType zone
        -int totalCapacity
        +availableSpotsCount() int
        +findClosestEmptySpot() ParkingSpot
        +spotsPerRow() int
        +spotToHold(spotId) ParkingSpot
        +changeCapacity(newCapacity)
        +directionsTo(spot) string
    }
    class ParkingSpot {
        -string spotCode
        -SpotStatus status
        -string heldForPlate
        -TimePoint reservedUntil
        +reserve(plate, until)
        +occupy(plate)
        +release()
        +takeOutOfService()
        +returnToService()
    }
    class Gate {
        -string name
        -bool online
        -list~string~ offlineAllowList
        +syncOfflineAllowList(plates)
        +isOnAllowList(plate) bool
    }
    class AccessLog {
        -string plateNumber
        -GateDirection direction
        -TimePoint entryTimestamp
        -TimePoint exitTimestamp
        -ValidationMethod validationMethod
        -bool granted
        +isOpenSession() bool
        +recordExit(time)
        +isEligibleForPurge(now, days) bool
    }
    class Violation {
        -ViolationStatus status
        -string plateNumber
        -string ruleCode
        -Money fineAmount
        -string description
        -list~string~ evidencePhotos
        +confirm()
        +dismiss()
        +canBeAppealed(now) bool
        +submitAppeal()
        +acceptAppeal()
        +rejectAppeal()
        +isOverdue(now) bool
    }
    class Appeal {
        -AppealStatus status
        -string reason
        +decide(accepted, note)
    }
    class Payment {
        -Money amount
        -PaymentMethod method
        -PaymentStatus status
        -string gatewayRefId
        -Money refundedAmount
        +complete(reference)
        +fail(reason)
        +refundableAmount() Money
        +applyRefund(amount)
        +generateReceipt() string
    }
    class Refund {
        +Money amount
        +string reason
    }
    class ViolationRule {
        +string code
        +string title
        +Money fine
    }
    class FeeSchedule {
        +visitorHourlyRate(time) Money
        +permitPrice(zone, plan, time) Money
    }
    class Tariff {
        +TariffKind kind
        +Money amount
        +TimePoint effectiveFrom
        +TimePoint effectiveTo
    }
    class Money {
        <<value object>>
        -int64 piasters
        +format() string
    }

    CampusMember "1" --> "0..3" Vehicle : owns
    CampusMember "1" --> "0..*" DigitalPermit : holds
    CampusMember "0..1" --> "0..*" VisitorPass : sponsors
    DigitalPermit "0..*" --> "1..*" Vehicle : covers
    ParkingLot "1" *-- "1..*" ParkingSpot : contains
    ParkingLot "1" --> "1..*" Gate : entered through
    Gate "1" --> "0..*" AccessLog : records
    AccessLog "0..*" --> "0..1" Violation : linked to
    Vehicle "0..1" --> "0..*" Violation : receives
    SecurityOfficer "1" --> "0..*" Violation : issues
    Violation "1" --> "0..1" Appeal : appealed by
    Violation "0..*" --> "1" ViolationRule : breaks
    Payment "0..*" --> "1" Payable : settles
    Payment "1" --> "0..*" Refund : refunded by
    FeeSchedule "1" *-- "0..*" Tariff : built from
```

Things to notice:

- Two inheritance trees, as in Phase 2: `User` with four roles, and `ParkingPass` with the permit and
  the visitor pass. `FinanceOfficer` is new (UC-09 needed the actor).
- `Payable` is the one new interface on the domain side. A permit, a visitor pass and a ticket can
  all be paid, so `PaymentService` accepts a `Payable` and never asks which kind it has.
- `status` fields replaced the booleans `isActive` and `isOccupied`. Each status can only be changed
  through the methods shown (`approve`, `suspend`, `occupy`, `release`...), and those methods refuse
  a change the state diagrams do not allow.
- `ParkingLot` owns its `ParkingSpot`s (composition): spots are created and saved with their lot.
- Fields are private. The diagram lists the important ones; each class also has read-only getters.

## 2. Services and interfaces

Files: `src/services/`

The lifelines of the Phase 2 sequence diagrams became the service classes:

| Phase 1 subsystem | Service class |
|---|---|
| FR1 GIVIAS (gate) | `GateAccessService` |
| FR2 UPAM (accounts and permits) | `AuthService`, `VehicleService`, `PermitService` |
| FR3 PID (database) | the repository interfaces in `src/repositories/Repositories.h` |
| FR4 VPGen (visitor passes) | `VisitorPassService` |
| FR5 PST (space tracking) | `ParkingSpaceService` |
| FR6 VLog (violations) | `ViolationService` |
| Payments (external gateway) | `PaymentService` |

```mermaid
classDiagram
    direction LR

    class GateAccessService {
        +handleVehicle(gate, direction, frame) GateDecision
        +handleQrScan(gate, direction, code, token) GateDecision
        +manualOverride(gate, officer, reason, plate) GateDecision
        +openSessionOf(plate) AccessLog
        +setGateOnline(gate, online)
    }
    class PermitService {
        +offersFor(member) list
        +requestPermit(member, zone, plan, plates) DigitalPermit
        +requestRenewal(member, permit, plan) DigitalPermit
        +approveHeldRequest(permit, admin)
        +rejectHeldRequest(permit, admin, reason)
        +linkVehicle(member, permit, plate)
        +permitsEndedByRemoving(member, plate) list
        +releaseVehicle(member, plate) list
        +onPaymentCompleted(payment)
    }
    class VisitorPassService {
        +requestPass(form) VisitorPass
        +sponsor(pass, host)
        +recordEntry(pass, gate)
        +quoteExit(pass) ExitQuote
        +completeExit(pass)
        +holdChosenSpot(pass, lot, spot) SpotAssignment
    }
    class ParkingSpaceService {
        +availability() list
        +reserveNearestSpot(zone, plate) ParkingSpot
        +reserveChosenSpot(lot, spot, plate) SpotAssignment
        +spotHeldFor(plate) SpotAssignment
        +vehicleArrived(lot, plate) OccupancyUpdate
        +vehicleDeparted(lot, plate) OccupancyUpdate
        +releaseExpiredReservations()
    }
    class ViolationService {
        +checkParkedVehicle(plate, lot) VehicleCheck
        +issueTicket(officer, plate, lot, rule, notes, photos) Violation
        +submitAppeal(member, ticket, reason)
        +decideAppeal(admin, appeal, accepted, note)
        +onPaymentCompleted(payment)
    }
    class PaymentService {
        +pay(payable, method, token) Payment
        +confirmCashPayment(payment, officer)
        +refund(payment, amount, reason, officer) Refund
        +withdrawPendingCash(payable, reason)
        +addListener(listener)
    }
    class VehicleService {
        +registerVehicle(owner, plate, model, color, document) Vehicle
        +removeVehicle(owner, plate) VehicleRemoval
        +requireOwnedVehicle(owner, plate) Vehicle
    }
    class AuthService {
        +login(email, password) User
        +changePassword(user, current, next)
    }
    class AdminService {
        +addTariff(admin, tariff)
        +updateLotCapacity(admin, lot, capacity) CapacityChange
        +updateFineRule(admin, code, amount)
    }
    class ReportService {
        +generate(from, to) SystemReport
        +toCsv(report) string
    }
    class MaintenanceService {
        +runAll()
        +purgeOldAccessLogs() int
    }

    class FeeStrategy {
        <<interface>>
        +calculate(parked, hourlyRate) Money
        +describe(parked, hourlyRate) string
    }
    class ProRataHourlyFee
    class GracePeriodFee
    class HostSponsoredFee
    FeeStrategy <|.. ProRataHourlyFee
    FeeStrategy <|.. GracePeriodFee
    FeeStrategy <|.. HostSponsoredFee
    GracePeriodFee o-- FeeStrategy : wraps

    class FinePolicy {
        <<interface>>
        +fineFor(rule, priorOffences) Money
    }
    class RulebookFinePolicy
    class RepeatOffenderFinePolicy
    FinePolicy <|.. RulebookFinePolicy
    FinePolicy <|.. RepeatOffenderFinePolicy
    RepeatOffenderFinePolicy o-- FinePolicy : wraps

    class PaymentProcessor {
        <<interface>>
        +method() PaymentMethod
        +process(request) ProcessorOutcome
    }
    class GatewayPaymentProcessor
    class CashPaymentProcessor
    PaymentProcessor <|.. GatewayPaymentProcessor
    PaymentProcessor <|.. CashPaymentProcessor

    class PaymentListener {
        <<interface>>
        +onPaymentCompleted(payment)
    }
    PaymentListener <|.. PermitService
    PaymentListener <|.. VisitorPassService
    PaymentListener <|.. ViolationService

    class Clock {
        <<interface>>
        +now() TimePoint
    }
    class PaymentGateway {
        <<interface>>
        +charge(amount, token, description) GatewayResult
        +refund(reference, amount) GatewayResult
    }
    class PlateRecognizer {
        <<interface>>
        +recognize(frame) PlateReading
    }
    class Barrier {
        <<interface>>
        +open(gateId) bool
    }
    class Notifier {
        <<interface>>
        +notifyUser(user, title, body, link)
        +notifyRole(role, title, body, link)
    }
    class PasswordHasher {
        <<interface>>
        +hash(password, salt) string
    }
    class AllowListSynchronizer {
        <<interface>>
        +syncAllowLists()
    }

    GateAccessService ..> PlateRecognizer
    GateAccessService ..> Barrier
    GateAccessService ..> Notifier
    GateAccessService ..> Clock
    GateAccessService ..> ParkingSpaceService
    GateAccessService ..> VisitorPassService
    GatewayPaymentProcessor ..> PaymentGateway
    PaymentService ..> PaymentProcessor
    PaymentService ..> PaymentListener
    VisitorPassService ..> FeeStrategy
    ViolationService ..> FinePolicy
    ViolationService ..> Notifier
    PermitService ..> AllowListSynchronizer
    AuthService ..> PasswordHasher
```

Things to notice:

- Every arrow from a service to a device or an outside system ends on an interface, and so does every
  link to storage. The real class is chosen in one place (`src/app/Application.cpp` and
  `src/main.cpp`); the tests choose fakes. A service may use another service directly (the gate asks
  the space tracker for a spot), because both are rules of the same layer.
- `FeeStrategy` and `FinePolicy` are small families: a new way to charge or to fine is a new class,
  not an edit to `VisitorPassService` or `ViolationService`.
- `PaymentService` does not know about permits or tickets. When a payment completes it tells its
  `PaymentListener`s, and each service reacts for its own kind of item (activate the permit, open the
  exit barrier, close the ticket).
- For space, the repository interfaces are not drawn. There is one per stored class
  (`UserRepository`, `VehicleRepository`, `PermitRepository`, `VisitorPassRepository`,
  `ParkingLotRepository`, `GateRepository`, `AccessLogRepository`, `ViolationRepository`,
  `AppealRepository`, `PaymentRepository`, `ViolationRuleRepository`, `TariffRepository`,
  `NotificationRepository`, `AuditLogRepository`, `SettingsRepository`), and each service receives
  only the ones it uses.

## 3. MVC layers

Files: `src/controllers/`, `src/views/`, `src/http/`, `src/app/`, `src/repositories/`, `src/adapters/`

```mermaid
classDiagram
    direction TB

    class Router {
        +get(path, handler)
        +post(path, handler)
    }
    class HttpServer {
        +listen(host, port)
    }
    class BaseController {
        <<abstract>>
        +registerRoutes(router)*
        #requireUser(context) User
        #requireRole(context, role) User
        #page(context, title, path, body) Response
        #attempt(context, backTo, action) Response
    }
    class AuthController
    class MemberController
    class VehicleController
    class PermitController
    class PaymentController
    class ViolationController
    class ParkingController
    class VisitorPassController
    class GateAccessController
    class SimulatorController
    class AdminController
    class FinanceController
    BaseController <|-- AuthController
    BaseController <|-- MemberController
    BaseController <|-- VehicleController
    BaseController <|-- PermitController
    BaseController <|-- PaymentController
    BaseController <|-- ViolationController
    BaseController <|-- ParkingController
    BaseController <|-- VisitorPassController
    BaseController <|-- GateAccessController
    BaseController <|-- SimulatorController
    BaseController <|-- AdminController
    BaseController <|-- FinanceController

    class Views {
        <<functions>>
        +loginPage(model) string
        +gatePage(model) string
        +permitsPage(model) string
        +renderPage(chrome, body) string
    }
    class Application {
        <<composition root>>
        +gate() GateAccessService
        +permits() PermitService
        +payments() PaymentService
        +violations() ViolationService
    }
    class Services {
        <<layer>>
    }
    class Models {
        <<layer>>
    }
    class PermitRepository {
        <<interface>>
        +add(permit)
        +update(permit)
        +findById(id) DigitalPermit
        +findByOwner(owner) list
    }
    class SqlitePermitRepository
    class Database {
        +prepare(sql) Statement
    }
    class SimulatedDevices {
        <<adapters>>
        SimulatedPlateRecognizer
        SimulatedBarrier
        SimulatedPaymentGateway
        SystemClock
    }

    HttpServer --> Router : dispatches through
    Router --> BaseController : calls handler of
    BaseController --> Application : asks for a service
    BaseController ..> Views : chooses a page
    Application *-- Services : creates and connects
    Application *-- SqlitePermitRepository
    Application o-- SimulatedDevices : receives
    Services --> Models : apply rules through
    Services ..> PermitRepository : depend on the interface
    PermitRepository <|.. SqlitePermitRepository
    SqlitePermitRepository --> Database
```

Things to notice:

- **Model** = models + services + repositories. It can run with no web server at all, which is
  exactly how the automated tests run it.
- **View** = functions in `src/views/` that take plain data and return HTML text. They decide how
  things look and nothing else.
- **Controller** = the twelve classes derived from `BaseController`. Each handler checks who is
  signed in, calls one service method and picks a view.
- `PermitRepository` and `SqlitePermitRepository` stand for all fifteen repository pairs.
- `Application` is the composition root: the only class that knows every concrete class.
