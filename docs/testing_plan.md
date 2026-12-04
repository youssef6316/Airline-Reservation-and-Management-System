# Comprehensive Engineering Test & QA Specification

## 1. Philosophy & Objectives

This project rejects "happy-path" testing. Our goal is not to prove the system works, but to **attempt to break it**, moving beyond basic functional verification to ensure industrial-grade reliability. We prioritize memory safety, data persistence integrity, and architectural robustness over UI validation.

### Core Pillars

- **Zero Leak Policy:** Every test must pass memory audits and resource cleanup checks.
- **Persistence Resilience:** The system must survive, handle, or recover from corrupted or missing data files.
- **Logic Isolation:** Business rules are verified headlessly via mocking, bypassing the UI.
- **Strict RBAC:** Security and role-based access control are treated as primary functional requirements.

### Quality Gate Criteria

A feature is considered "Done" only when:

1.  **L0-L2 Tests Pass:** All tiered tests pass without failure.
2.  **Memory Clean:** No leaks or invalid accesses are detected by ASan/Valgrind (0 bytes leaked).
3.  **Persistence Validated:** Data is successfully round-tripped (Serialized $\rightarrow$ Modified $\rightarrow$ Deserialized).
4.  **Negative Scenarios Handled:** All identified "Sad Paths" are handled gracefully without system crashes.

---

## 2. Tiered Testing Architecture

### Tier L0: Unit Tests (Instant Foundation)

- **Focus:** Pure functions, utility classes, and isolated domain logic verified in milliseconds.
- **Targets:**
  - `IdGenerator`: Uniqueness across $10^6$ calls.
  - `Seat`: State and transition logic (Available $\rightarrow$ Reserved $\rightarrow$ Checked-in).
  - `Payment`: Mathematical correctness of `Cash`, `CreditCard`, and `PayPal` strategy calculations.
  - `JsonHandler`: Basic string-to-json and json-to-string conversions.
- **Requirements:** Zero external dependencies, no Disk/Network I/O, and execution time < 1s.

### Tier L1: Integration Tests (Fast Business Logic)

- **Focus:** Interactions between the service layer and repositories using isolated test environments.
- **Targets:**
  - `ReservationService`: Flight availability, seat reservation locking, cancellation ownership guards, same-`SeatClass` modification, and passenger check-in.
  - `AuthenticationManager`: Role-based registration restrictions (admin self-registration blocked), password hashing verification, and session management.
  - `Administrator`: Flight management, aircraft management, crew assignments, user management, and report generation engines.
- **Requirements:** Headless execution targeting isolated environments (`data/test_env/`) managed via RAII fixtures, eliminating mutation of production data.

### Tier L2: System & Persistence Tests (The Reality)

- **Focus:** End-to-end user flows, role enforcement, and JSON file stability.
- **Targets:** Full reservation lifecycle (Create User $\rightarrow$ Search Flight $\rightarrow$ Book $\rightarrow$ Pay $\rightarrow$ Check-in).
- **Data Round-Trip:** Write flights/reservations to JSON $\rightarrow$ Read them back $\rightarrow$ Compare object equality.
- **RBAC Enforcement:** Login as a `Passenger` $\rightarrow$ Attempt to call admin functions $\rightarrow$ Verify access denial.
- **Requirements:** Executed inside dedicated test environments (`data/test_env/`) configured via `PathConfig::setDataDir("data/test_env")` to guarantee complete isolation from production data.

---

## 3. The "Elite" Robustness & Stress Suite

### A. Memory & Resource Audit

C++ requires explicit memory management. To prevent a "slow death" by memory leaks, the compilation and pipeline checks include:

- **Static Analysis:** Use `cppcheck` or `clang-tidy` to identify potential null-pointer dereferences.
- **Dynamic Analysis:** Every CI/CD run must compile with `AddressSanitizer (ASan)` and `UndefinedBehaviorSanitizer (UBSan)`.
- **Leak Detection:** Valgrind `memcheck` reports must enforce `0 bytes leaked` across long sessions and service lifecycles.
- **Focus Areas:** Ensuring virtual destructors exist in all `IUser`, `IPayment`, and `IRepository` hierarchies.

### B. JSON "Chaos" Testing (Persistence Fuzzing)

Because JSON files represent a single point of failure, the `JsonHandler` is subjected to data-boundary fuzzing:

- **Malformed Input:** Intentionally inject syntax errors (e.g., deleting a closing brace `}` in `users.json`) to verify the system alerts the user of corruption instead of crashing.
- **Type Mismatches:** Swap a numeric `seatId` or array `[]` with a string or object `{}` to verify graceful deserialization handling.
- **Boundary Files:** Test against $0$-byte empty files as well as $10$ MB dummy data loads to identify performance degradation.
- **Atomic Writes:** Simulate a crash mid-write to ensure data is not left in a partially written, unrecoverable state.

### C. Concurrency & Contention Simulation

The underlying business logic must maintain absolute thread safety:

- **The Double-Booking Paradox:** Mock and simulate two simultaneous calls to `bookSeat()` for the exact same flight and seat ID.
- **Verification:** Ensure exactly one reservation succeeds while the second receives a clear "Seat Unavailable" error.
- **State Conflict:** Attempt to check-in a passenger whose reservation was cancelled simultaneously in a separate session.

### D. Security & RBAC Penetration

- **Role Escalation:** Attempt to call `Administrator` functions (e.g., `generateMaintenanceReport`) using a `Passenger` session token.
- **Credential Audit:** Verify that passwords undergo secure transformations and absolutely no plain-text passwords exist in the written `data/*.json` files.

---

## 4. Verification & Detailed Test Case Matrix

| ID             | Component / Feature                | Technique / Scenario             | Input                                                     | Expected Outcome / Metric                                                       |
| :------------- | :--------------------------------- | :------------------------------- | :-------------------------------------------------------- | :------------------------------------------------------------------------------ |
| **TC-AUTH-01** | **AuthManager**                    | Negative Testing / Invalid Login | Non-existent user or wrong password                       | `AuthFailure` / `AuthenticationException` thrown.                               |
| **TC-BOOK-01** | **ReservationService**             | Boundary Analysis / Full Flight  | Booking the very last seat on a flight                    | First attempt returns `Success`; next throws `SeatUnavailableException`.        |
| **TC-PAY-01**  | **Payment Gateway**                | Strategy Testing / Strategy Swap | Switch dynamic payment from `PayPal` to `Cash`            | Correct `IPayment::process()` implementation executes cleanly.                  |
| **TC-DATA-01** | **FlightRepository / Persistence** | State Testing / Recovery         | Corrupt or delete active `flights.json` files             | System loads backup, enforces constraint violations, or alerts user (no crash). |
| **TC-REP-01**  | **Reports Engine**                 | Data Validation / Zero Activity  | Generate a maintenance/activity report for an empty month | Returns an `EmptyReport` safely without hitting a division-by-zero error.       |
| **TC-RBAC-01** | **Security / RBAC**                | Penetration / Admin Only         | `Passenger` session attempting an admin function          | Blocked immediately with an `AccessDenied` error message.                       |
| **TC-MEM-01**  | **Memory & Resource**              | Dynamic Analysis / Long Session  | Executing 1,000 consecutive client bookings               | Memory usage remains completely stable with 0 bytes leaked.                     |

---

## 5. Regression Suite Execution Flow

The automated pipeline executes regression verification using the following sequential flow:

```Text
Compile
└── Build with flags: -fsanitize=address,undefined -g
│
Tier L0 Run
└── Execute unit tests. Stop immediately on first failure.
│
Tier L1 Run
└── Execute mocked integration tests for business logic validation.
│
Tier L2 Run
└── Execute persistence tests using isolated data environment snapshots.
│
Audit & Analyze
└── Pass binary through Valgrind memory leak checks and capture profiling reports.
│
UI Smoke Check & Export
└── Run quick navigation check; export JUnit-style XML test reports.
```

---

## 6. Tooling Stack & Execution Profiles

- **Testing Framework:** `Catch2` v2.13.10 (`third_party/catch.hpp`).
- **Platform & Toolchain:** Linux, `g++` 13 (`-std=c++17 -Wall -Wextra`), GNU Make; CI and the AFRP sandbox share the `ci/Dockerfile` image.
- **Path Isolation Mechanism:** `include/utils/PathConfig.hpp`. Fixtures call `PathConfig::setDataDir(PathConfig::testDataDir())`; the runner sets `ARS_TEST_DATA_DIR` to a fresh temporary copy of `data/test_env` for every suite, so neither production `data/*.json` nor the tracked fixtures are ever written.
- **Determinism:** `TZ=UTC`, `LC_ALL=C` and `ARS_RANDOM_SEED` (seeds `IdGenerator`) are fixed by the runner.
- **Suite & tier conventions:** every `tests/unit/**/test_*.cpp` is one suite (binary `bin/tests/...`); each `TEST_CASE` carries one tier tag `[L0]`, `[L1]` or `[L2]` and its requirement tags (`[FRS-x.y]`, `[NFR-xx]`).
- **Runner (`scripts/run_tests.sh`):**
  - `./scripts/run_tests.sh --tier all|l0|l1|l2 [--xml]`
  - `./scripts/run_tests.sh --suite <test_Name> [--filter "<Catch2 test spec>"]`
  - Outputs `reports/junit_<tier>_<suite>.xml`, `reports/summary_<tier>.json`, `reports/logs/<tier>_<suite>.log`.
- **Build System Targets (`Makefile`):** `make` (application), `make tests`, `make test`, `make test-l0|test-l1|test-l2`, `make test-xml`, `make list-suites`, `make SANITIZE=1 ...` (ASan + UBSan).
- **Jenkins Pipeline Integration:** each tier stage runs `./scripts/run_tests.sh --tier <lN> --xml`; `post { always { junit 'reports/*.xml' } }`.
- **AFRP CI/CD Specification:** see [Jenkins CI/CD & AFRP Onboarding Guide](jenkins_setup.md) and the manifest `afrp.config.json` (schema 2.0).

---

## 7. Implementation Roadmap

```Text
Phase 1: Infrastructure Setup
├── Integrate Catch2 framework into the build environment.
├── Mirror the structural codebase design under a new /tests directory.
└── Setup deterministic test data snapshots inside data/test_env/.
▼
Phase 2: Bottom-Up Verification
├── Test Utils & Repositories (JsonHandler and IRepository boundary limits).
└── Verify internal logic inside Domain Models (Seat, Flight, and User).
▼
Phase 3: Top-Down Validation
├── Stress-test the core business layers (ReservationService logic).
├── Validate user inputs and clean handling of error messaging in UI/Menus.
└── Map out and run complete End-to-End "Happy Path" and "Sad Path" scenarios.
▼
Phase 4: Regression Baseline
├── Convert all verified manual steps into structured automated suites.
└── Establish a hard, non-negotiable "Pass/Fail" pipeline criteria for every commit.
```
