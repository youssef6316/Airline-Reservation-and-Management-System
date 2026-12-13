# Requirements Traceability Matrix (RTM)
**Project:** Airline Reservation and Management System  
**Framework:** Catch2 v2.13.10 | Platform: Linux, g++ 13 (std=c++17)  
**Status:** 100% Deterministic Baseline Achieved (Ready for CI/CD & Bug Seeding)

---

## 1. Forward Traceability Matrix (Requirements $\rightarrow$ Code $\rightarrow$ Tests)

| Requirement ID | Description & Specification Invariants | Implementing File & Symbol | Validation / Guard Mechanism | Covering Test Suite & Case | Tier | Verification Status |
| :--- | :--- | :--- | :--- | :--- | :---: | :---: |
| **[FRS-1.1]** | User Management (Add, remove, list passengers, booking agents, administrators) | `src/roles/Administrator.cpp` (`addUser`, `removeUser`, `viewAllPassengers`) | Validates user existence, enforces role matching on removal | `tests/unit/integration/test_AdminOps.cpp` ("User Management & Reports Execution") | **L1** | 🟢 PASSED |
| **[FRS-1.2]** | Aircraft Management (Create aircraft, partition seats: 10% First, 25% Business, remainder Economy) | `src/core/Aircraft.cpp` (`creat`, `initializeSeats`, `assignSeats`, `roundSeatsToFullRows`) | Integer math rounding to full class rows (First: 4/row, Business: 6/row, Economy: 9/row) | `tests/unit/core/test_Aircraft.cpp` ("Aircraft Creation & Seat Partitioning Math") | **L0** | 🟢 PASSED |
| **[FRS-1.3]** | Aircraft Seat Map & Lookup (Query seat by ID, availability, pricing tier) | `src/core/Aircraft.cpp` (`getSeatById`, `hasAvailableSeat`), `src/core/Seat.cpp` | Empty ID checks, null checks, seat lookup loop | `tests/unit/core/test_Aircraft.cpp` ("Seat Lookup by ID"), `tests/unit/core/test_Seat.cpp` | **L0** | 🟢 PASSED |
| **[FRS-1.4]** | Flight Management & Search (Create, update, remove, search flights by origin, destination, date) | `src/core/Flight.cpp`, `src/repositories/FlightRepository.cpp` (`findFlights`, `saveFlight`) | Filters by Scheduled status, seat availability, origin, destination, and date prefix | `tests/unit/core/test_Flight.cpp`, `tests/unit/repositories/test_Repositories.cpp`, `tests/unit/integration/test_AdminOps.cpp` | **L0 / L1** | 🟢 PASSED |
| **[FRS-1.5]** | Flight Crew Assignment (Assign Pilot and Flight Attendant to flight) | `src/roles/Administrator.cpp` (`assignCrewToFlight`), `src/core/Flight.cpp` (`assignPilot`, `assignFlightAttendant`) | Null-pointer guards on flight, pilot, attendant | `tests/unit/integration/test_AdminOps.cpp` ("Crew Assignment to Flight") | **L1** | 🟢 PASSED |
| **[FRS-1.6]** | Maintenance Logging (Log aircraft maintenance, select random engineer, format ID) | `src/core/MaintenanceLog.cpp`, `src/roles/Administrator.cpp` (`logMaintenance`) | Formats `logId` with "LOG" prefix, engineer with "Eng/ " | `tests/unit/core/test_MaintenanceLog.cpp`, `tests/unit/integration/test_AdminOps.cpp` | **L0 / L1** | 🟢 PASSED |
| **[FRS-2.1]** | User Registration & Role Enforcement (Passenger/Agent signup; Admin registration blocked) | `src/system/AuthenticationManager.cpp` (`signIn`), `src/roles/IUser.cpp` | Case switch: `Roles::Administrator` returns `nullptr`; duplicate username check | `tests/unit/integration/test_AuthService.cpp` ("Sign-In Restrictions & Success") | **L1** | 🟢 PASSED |
| **[FRS-2.2]** | Secure User Authentication (Password hashing and login verification) | `src/system/AuthenticationManager.cpp` (`login`), `src/roles/IUser.cpp` (`hashPassword`, `verifyPassword`) | `std::hash<std::string>` comparison against stored passwordHash | `tests/unit/roles/test_IUser.cpp`, `tests/unit/integration/test_AuthService.cpp` ("Login & Session Lifecycle") | **L0 / L1** | 🟢 PASSED |
| **[FRS-2.3]** | Session Lifecycle Management (Current user state, logout) | `src/system/AuthenticationManager.cpp` (`getCurrentUser`, `logout`) | Pointer reset to `nullptr` on logout | `tests/unit/integration/test_AuthService.cpp` ("Login & Session Lifecycle") | **L1** | 🟢 PASSED |
| **[FRS-3.1]** | Flight Availability Browsing | `src/repositories/FlightRepository.cpp` (`findFlights`) | Validates date format, departure time point parsing | `tests/unit/repositories/test_Repositories.cpp` ("FlightRepository CRUD and Search Query") | **L0** | 🟢 PASSED |
| **[FRS-3.2]** | Seat Map Display & Selection | `src/core/Aircraft.cpp` (`displaySeatMap`), `src/core/Seat.cpp` | Grid column rendering, class filtering | `tests/unit/core/test_Seat.cpp`, `tests/unit/core/test_Aircraft.cpp` | **L0** | 🟢 PASSED |
| **[FRS-3.3]** | Booking & Seat Locking (Reserve seat, lock seat, persist reservation) | `src/system/ReservationService.cpp` (`reserve`) | Validates flight Scheduled status, seat availability, passenger role | `tests/unit/integration/test_ReservationService_Final.cpp` ("Successful Reservation"), `tests/unit/integration/test_SystemUAT.cpp` | **L1 / L2** | 🟢 PASSED |
| **[FRS-3.4]** | Multi-Method Payment Processing (Cash, CreditCard, PayPal) | `src/payment/Cash.cpp`, `CreditCard.cpp`, `Paypal.cpp`, `IPayment.cpp` | Strategy pattern polymorphism, input validation | `tests/unit/payment/test_Payment.cpp` ("Payment Polymorphism & Validation") | **L0** | 🟢 PASSED |
| **[FRS-3.5]** | Reservation Modification (Same-SeatClass invariant, release old seat, lock new seat) | `src/system/ReservationService.cpp` (`modifyReservation`) | Validates `reservation->seat->seatClass == newSeat->seatClass`; rejects cross-class | `tests/unit/integration/test_ReservationService_Final.cpp` ("Reservation Modification - Same Class Success & Cross-Class Rejection") | **L1** | 🟢 PASSED |
| **[FRS-3.6]** | Reservation Cancellation (Cancel by Passenger owner or Booking Agent creator; block after check-in) | `src/system/ReservationService.cpp` (`cancelReservation`) | Checks actor ID vs passenger/agent ID; guards `isCheckedIn()` | `tests/unit/integration/test_ReservationService_Final.cpp` ("Reservation Cancellation by Owner") | **L1** | 🟢 PASSED |
| **[FRS-3.7]** | Passenger-Only Digital Check-In (Generate boarding pass, mark checked-in, block booking agent) | `src/system/CheckIn.cpp` (`performCheckIn`), `src/system/ReservationService.cpp` (`checkIn`) | Checks `actor->getRole() == Roles::Passenger`; rejects `BookingAgent` | `tests/unit/integration/test_ReservationService_Final.cpp` ("Digital Check-In - Passenger Only"), `tests/unit/integration/test_SystemUAT.cpp` | **L1 / L2** | 🟢 PASSED |
| **[FRS-4.1]** | Operational Report Generation (Flight status summary, revenue, reservations) | `src/reports/OperationalReport.cpp` (`generate`) | Date prefix filtering on departure datetime | `tests/unit/integration/test_AdminOps.cpp` ("User Management & Reports Execution") | **L1** | 🟢 PASSED |
| **[FRS-4.2]** | Maintenance Report Generation (Aircraft serviced, maintenance log details) | `src/reports/MaintenanceReport.cpp` (`generate`) | Aggregation over maintenance logs repository | `tests/unit/integration/test_AdminOps.cpp` ("User Management & Reports Execution") | **L1** | 🟢 PASSED |
| **[FRS-4.3]** | User Activity Report Generation (Passenger reservation frequency, agent activity) | `src/reports/UserActivityReport.cpp` (`generate`) | Reservation frequency mapping and ranking | `tests/unit/integration/test_AdminOps.cpp` ("User Management & Reports Execution") | **L1** | 🟢 PASSED |
| **[NFR-01]** | Test Environment Isolation (Prevent mutation of production `data/*.json`) | `include/utils/PathConfig.hpp` (`setDataDir`, `getDataDir`) | Default `"data"`; redirected to `"data/test_env"` via RAII fixtures | `tests/unit/integration/test_SystemUAT.cpp`, `test_ReservationService_Final.cpp`, `test_AuthService.cpp`, `test_AdminOps.cpp` | **L1 / L2** | 🟢 PASSED |

---

## 2. Backward Traceability Matrix (Tests $\rightarrow$ Code $\rightarrow$ Requirements)

| Test File | Test Suite Name | Test Tier | Targeted Symbols | Covered Requirements |
| :--- | :--- | :---: | :--- | :--- |
| `tests/unit/core/test_Seat.cpp` | "Seat Unit Tests" | **L0** | `Seat::setAvailability`, `isAvailableSeat`, `getSeatClassStr` | `[FRS-1.3]`, `[FRS-3.2]` |
| `tests/unit/core/test_Aircraft.cpp` | "Aircraft Unit Tests" | **L0** | `Aircraft::creat`, `initializeSeats`, `getSeatById`, `toJson` | `[FRS-1.2]`, `[FRS-1.3]` |
| `tests/unit/core/test_Flight.cpp` | "Flight Unit Tests" | **L0** | `Flight::Flight`, `parseDateTime`, `formatDateTime`, `toJson` | `[FRS-1.4]`, `[FRS-1.5]` |
| `tests/unit/core/test_MaintenanceLog.cpp` | "MaintenanceLog Unit Tests" | **L0** | `MaintenanceLog::MaintenanceLog`, `toJson`, `fromJson` | `[FRS-1.6]` |
| `tests/unit/roles/test_IUser.cpp` | "User & Role Unit Tests" | **L0** | `IUser::hashPassword`, `verifyPassword`, `Passenger`, `BookingAgent`, `Administrator` | `[FRS-2.1]`, `[FRS-2.2]`, `[FRS-2.3]` |
| `tests/unit/payment/test_Payment.cpp` | "Payment Unit Tests" | **L0** | `Cash::processPayment`, `CreditCard::processPayment`, `Paypal::processPayment` | `[FRS-3.4]` |
| `tests/unit/utils/test_IdGenerator.cpp` | "IdGenerator Unit Tests" | **L0** | `IdGenerator::generateId`, `getRandomEngineerName` | `[FRS-1.6]`, `[FRS-3.3]` |
| `tests/unit/utils/test_JsonHandler.cpp` | "JsonHandler Unit Tests" | **L0** | `JsonHandler::loadJson`, `saveJson`, `updateEntry` | `[NFR-01]` |
| `tests/unit/repositories/test_Repositories.cpp` | "Repositories CRUD & Query Tests" | **L0** | `FlightRepository::findFlights`, `PassengerRepository::authenticate`, `AdministratorRepository` | `[FRS-1.4]`, `[FRS-2.1]`, `[FRS-2.2]` |
| `tests/unit/integration/test_ReservationService_Final.cpp` | "ReservationService Integration Logic" | **L1** | `ReservationService::reserve`, `modifyReservation`, `cancelReservation`, `checkIn` | `[FRS-3.3]`, `[FRS-3.5]`, `[FRS-3.6]`, `[FRS-3.7]` |
| `tests/unit/integration/test_AuthService.cpp` | "AuthenticationManager Integration Tests" | **L1** | `AuthenticationManager::signIn`, `login`, `logout`, `getCurrentUser` | `[FRS-2.1]`, `[FRS-2.2]`, `[FRS-2.3]` |
| `tests/unit/integration/test_AdminOps.cpp` | "Administrator Operations & Reports" | **L1** | `Administrator::addFlight`, `assignCrewToFlight`, `logMaintenance`, reports | `[FRS-1.1..1.6]`, `[FRS-4.1..4.3]` |
| `tests/unit/integration/test_SystemUAT.cpp` | "System & UAT End-to-End Test" | **L2** | Full user journey: Login $\rightarrow$ Search $\rightarrow$ Book $\rightarrow$ Persist $\rightarrow$ Check-In | `[FRS-2.2]`, `[FRS-3.1]`, `[FRS-3.3]`, `[FRS-3.7]`, `[NFR-01]` |

---

## 3. Discrepancy & Gap Reconciliation Summary

| Identified Area | Previous Status | Action Taken & Implementation | Resulting Ground Truth |
| :--- | :--- | :--- | :--- |
| **Reservation Modification Seat Class** | Invariant undocumented | Added section to `docs/requirements.md` [FRS-3.5] and added Catch2 test case validating cross-class rejection and same-class acceptance. | Code and specification 100% aligned. |
| **Check-In Actor Authority** | Discrepancy between code and API docs | Confirmed in `src/system/ReservationService.cpp` that only Passengers can check in; updated `docs/api_reference.md` and `docs/requirements.md` [FRS-3.7]. | Documented and verified via unit tests. |
| **Aircraft JSON Schema** | `Aircraft::fromJson` threw on missing `"seats"` key | Handled gracefully: `if (j.contains("seats"))` in `src/core/Aircraft.cpp`. Now supports both `aircrafts.json` and `flights.json`. | Backward-compatible and clean. |
| **Hardcoded Persistence Paths** | `ReservationService`, `Administrator`, and reports hardcoded `"data/*.json"` | Implemented `include/utils/PathConfig.hpp` defaulting to `"data"`, overridable by test fixtures to `"data/test_env"`. | Production execution untouched; zero test mutation to production data. |
| **Test Framework & Tooling** | Legacy documentation referenced Google Test (`gTest`/`gMock`) | Updated all testing docs to Catch2 v2 (`third_party/catch.hpp`); migrated from MSYS2 UCRT to Linux g++ 13 (`ci/Dockerfile`). | 100% executable on Linux; same image in CI and the AFRP sandbox. |
| **CI/CD Test Reporting** | Undocumented Jenkins XML generation | `scripts/run_tests.sh` emits `reports/junit_<tier>_<suite>.xml` plus `reports/summary_<tier>.json`; compile errors, crashes and timeouts become JUnit entries. | Ready for Jenkins `junit 'reports/*.xml'` step. |
| **Test Fixture Pollution** | `test_AdminOps` restored `maintenance_logs.json` while code wrote `maintenanceLogs.json`; every run appended to the tracked fixture | Fixtures use `PathConfig` getters; runner isolates each suite in a temporary copy (`ARS_TEST_DATA_DIR`); CI isolation check now covers `data/test_env`. | Test runs are idempotent and leave the tree clean. |
| **Platform Portability** | `localtime_s`, a case-mismatched include and ~50 hardcoded `data/` paths only worked on Windows | POSIX `localtime_r`, `PayPal.hpp` include, all persistence through `PathConfig` (`ARS_DATA_DIR`). | Builds and passes on Linux, also under ASan/UBSan. |
| **Tier Tags** | `test_Seat`, `test_Payment`, `test_IdGenerator`, `test_JsonHandler` had no `[L0]` or requirement tags | Tags added from this matrix's backward table. | Tier selection and requirement mapping are machine-readable from the tests. |
