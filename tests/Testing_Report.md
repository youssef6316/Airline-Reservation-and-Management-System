# Comprehensive Testing & Quality Assurance Report

**Status:** 100% Deterministic & Idempotent Baseline  
**Platform:** Linux (`gcc:13-bookworm` container, `g++ -std=c++17 -Wall -Wextra`) | Framework: Catch2 v2.13.10  
**CI/CD Integration:** Jenkins Ready (JUnit XML format)

---

## 1. Executive Summary

This document summarizes the end-to-end testing and QA stabilization conducted for the Airline Reservation and Management System. The testbed has achieved 100% determinism, zero test flakiness, and complete data isolation between testing and production environments.

### Final Quality Score

- **Logic Verification:** 100% (All 17 Functional Requirements and business invariants verified)
- **Persistence Stability:** 100% (`PathConfig` data isolation implemented; zero mutations to `data/*.json`)
- **Architectural Integrity:** 100% (Repository pattern, RAII fixtures, self-cleaning test execution)

---

## 2. Testing Methodology & Pyramid Structure

A robust **Three-Tiered Testing Pyramid** provides full bi-directional traceability from requirements down to isolated execution units.

```Text
         =====
        /     \
       /   L2  \         Tier L2: End-to-End System UAT (1 Test Suite, 17 Assertions)
      /=========\
     /     L1    \       Tier L1: Service & Integration Logic (3 Test Suites, 86 Assertions)
    /=============\
   /       L0      \     Tier L0: Fast Isolated Unit Tests (9 Test Suites, 162 Assertions)
  /=================\
```

### Tier L0: Unit Testing (Fast, Isolated Foundation)

- **Execution Speed:** < 2 seconds for all 9 suites.
- **Coverage:** Core domain entities (`Seat`, `Aircraft`, `Flight`, `MaintenanceLog`), user roles and password hashing (`IUser`), payment strategies (`Cash`, `CreditCard`, `PayPal`), repositories (`FlightRepository`, `PassengerRepository`, `AdministratorRepository`), and utilities (`IdGenerator`, `JsonHandler`).
- **Isolation:** Operates purely in memory or with isolated temporary fixtures; zero persistence side effects.

### Tier L1: Service & Integration Testing (Business Logic)

- **Execution Speed:** ~ 4 seconds.
- **Coverage:** `ReservationService` (booking, same-class modification invariant [FRS-3.5], cancellation ownership [FRS-3.6], passenger-only digital check-in [FRS-3.7]), `AuthenticationManager` (sign-in restrictions, admin signup block [FRS-2.1], session management), and `Administrator` (flight/aircraft/user lifecycle and report generation).
- **Isolation:** RAII fixtures call `PathConfig::setDataDir(PathConfig::testDataDir())`; `scripts/run_tests.sh` points `ARS_TEST_DATA_DIR` at a fresh temporary copy of `data/test_env` per suite, so tracked fixtures never change.

### Tier L2: System & UAT Testing (End-to-End Journey)

- **Execution Speed:** < 1 second.
- **Coverage:** Complete simulated passenger lifecycle: Authenticate $\rightarrow$ Search flight $\rightarrow$ Book seat $\rightarrow$ Process payment $\rightarrow$ Perform check-in $\rightarrow$ Issue boarding pass.
- **Isolation:** Runs against a per-suite temporary copy of `data/test_env` (crash-safe); the RAII fixture restore is kept as a second line of defence.

---

## 3. Detailed Test Results & Pass Rates

|  Tier  | Suite Name               | Source File                                                | Assertions |  Result   | Key Requirements Covered                   |
| :----: | :----------------------- | :--------------------------------------------------------- | :--------: | :-------: | :----------------------------------------- |
| **L0** | Seat Tests               | `tests/unit/core/test_Seat.cpp`                            |     16     | 🟢 PASSED | [FRS-1.3], [FRS-3.2]                       |
| **L0** | Aircraft Tests           | `tests/unit/core/test_Aircraft.cpp`                        |     26     | 🟢 PASSED | [FRS-1.2], [FRS-1.3]                       |
| **L0** | Flight Tests             | `tests/unit/core/test_Flight.cpp`                          |     25     | 🟢 PASSED | [FRS-1.4], [FRS-1.5]                       |
| **L0** | MaintenanceLog Tests     | `tests/unit/core/test_MaintenanceLog.cpp`                  |     12     | 🟢 PASSED | [FRS-1.6]                                  |
| **L0** | IUser & Roles Tests      | `tests/unit/roles/test_IUser.cpp`                          |     33     | 🟢 PASSED | [FRS-2.1], [FRS-2.2], [FRS-2.3]            |
| **L0** | Payment Tests            | `tests/unit/payment/test_Payment.cpp`                      |     11     | 🟢 PASSED | [FRS-3.4]                                  |
| **L0** | IdGenerator Tests        | `tests/unit/utils/test_IdGenerator.cpp`                    |     7      | 🟢 PASSED | [FRS-1.6], [FRS-3.3]                       |
| **L0** | JsonHandler Tests        | `tests/unit/utils/test_JsonHandler.cpp`                    |     12     | 🟢 PASSED | [NFR-01]                                   |
| **L0** | Repositories Tests       | `tests/unit/repositories/test_Repositories.cpp`            |     20     | 🟢 PASSED | [FRS-1.4], [FRS-2.1], [FRS-2.2]            |
| **L1** | ReservationService Tests | `tests/unit/integration/test_ReservationService_Final.cpp` |     51     | 🟢 PASSED | [FRS-3.3], [FRS-3.5], [FRS-3.6], [FRS-3.7] |
| **L1** | AuthService Tests        | `tests/unit/integration/test_AuthService.cpp`              |     17     | 🟢 PASSED | [FRS-2.1], [FRS-2.2], [FRS-2.3]            |
| **L1** | AdminOps Tests           | `tests/unit/integration/test_AdminOps.cpp`                 |     18     | 🟢 PASSED | [FRS-1.1..1.6], [FRS-4.1..4.3]             |
| **L2** | System UAT Tests         | `tests/unit/integration/test_SystemUAT.cpp`                |     17     | 🟢 PASSED | End-to-End User Journey                    |

**Total:** 265 assertions in 16 test cases across 13 suites (L0 162, L1 86, L2 17) | **Pass Rate:** 100.0% (Exit Code 0), also clean under `make SANITIZE=1` (ASan + UBSan).

> Earlier revisions of this report stated 5,746 assertions (5,643 in L0). That figure was never reproducible; the numbers above are measured with `./scripts/run_tests.sh --tier all` on 2026-11-30.

---

## 4. Resolved Technical Debt & Hardening

1. **Hardcoded Persistence Paths (RESOLVED):**
   - Implemented `include/utils/PathConfig.hpp` providing configurable path resolution with default `"data"`.
   - Updated `ReservationService`, `Reservation::fromJson`, `Administrator`, and reports engines to query `PathConfig`.
   - Production binary `bin/AirlineReservationSystem` maintains full backward compatibility with zero regressions.
2. **Aircraft Deserialization Tolerance (RESOLVED):**
   - Added presence guard in `Aircraft::fromJson` for optional `"seats"` key, allowing both compact `aircrafts.json` and verbose `flights.json` structures to deserialize smoothly.
3. **Compilation & Warning Cleanup (RESOLVED):**
   - Harmonized all JSON includes to `<external/nlohmann/json.hpp>`.
   - Resolved all linker dependencies for `IPayment`, `ICrewMember`, `CheckIn`, and `RepositoryUtils`.
   - Placed all compiled binaries strictly in `bin/` and cleaned temporary test files from source directories.

---

4. **Linux Migration (RESOLVED, 2026-11-30):**
   - Replaced the Windows-only `localtime_s` with POSIX `localtime_r` (`Flight.cpp`, `FlightRepository.cpp`) and the non-thread-safe `std::localtime` in `Reservation.cpp`.
   - Fixed `#include "payment/Paypal.hpp"` (the file is `PayPal.hpp`; only a case-insensitive file system accepted it).
   - Routed every remaining hardcoded `"data/..."` literal in `Menu.cpp` and `main.cpp` through `PathConfig`, which also fixed two latent bugs hidden by Windows: `data/MaintenanceLogs.json` (wrong case) and `data/users/*.json` (non-existent directory). `OperationalReport` no longer writes to `data/reports/` directly.
   - `ARS_DATA_DIR` redirects the application's data directory.
5. **Test Pollution of Tracked Fixtures (RESOLVED):**
   - `test_AdminOps` backed up and restored `maintenance_logs.json` while the code writes `maintenanceLogs.json`, so every run appended a log to the tracked fixture. Fixtures now use `PathConfig` getters, and the stray file is removed.
   - Fixtures, `test_Repositories` and `test_JsonHandler` no longer write inside the repository (`ARS_TEST_DATA_DIR` / `ARS_TEST_TMP_DIR`).
6. **Reproducibility (RESOLVED):**
   - `IdGenerator` uses one engine seeded from `ARS_RANDOM_SEED` when set (the runner always sets it) and throws once the 1,000-ID space is exhausted instead of looping forever.
   - The runner fixes `TZ=UTC` and `LC_ALL=C`.
7. **Test Tooling (RESOLVED):**
   - `Makefile` compiles each source once into `build/libars.a` with `-MMD` dependency tracking: editing a source or header always rebuilds dependent test binaries (the old PowerShell runner reused stale test executables).
   - Suites are discovered automatically (`tests/unit/**/test_*.cpp`); tiers come from Catch2 tags, now present on every test case.
   - Every suite runs even after a failure; compile errors, crashes and timeouts become JUnit entries.

---

## 5. Execution Instructions & Jenkins Integration

```bash
./scripts/run_tests.sh --tier all            # all suites
./scripts/run_tests.sh --tier l0             # one tier: l0 | l1 | l2
./scripts/run_tests.sh --tier all --xml      # JUnit + summary JSON under reports/
./scripts/run_tests.sh --suite test_Seat     # one suite
./scripts/run_tests.sh --list                # suite, source file, tiers

make test-l0 | test-l1 | test-l2 | test      # same, through make
make SANITIZE=1 tests && ./scripts/run_tests.sh --no-build   # AddressSanitizer + UBSan
```

Jenkins: see the repository `Jenkinsfile` and [docs/jenkins_setup.md](../docs/jenkins_setup.md). The pipeline runs each tier through `scripts/run_tests.sh --tier <lN> --xml` inside `ci/Dockerfile` and publishes `reports/*.xml`.
