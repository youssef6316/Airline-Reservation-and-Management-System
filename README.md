# Airline Reservation System

A console-based airline reservation application written in C++. Passengers can create accounts and manage travel reservations, while booking agents and administrators access role-based workflows for airline operations.

## Requirements

- GNU Make
- `g++` with C++17 support
- Linux (the supported platform; CI and the AFRP sandbox use the `ci/Dockerfile` image: Debian bookworm, g++ 13)
- `bash`, `git`, `coreutils` (`timeout`, `mktemp`) for the test runner

## Build and run

From the project root, run:

```sh
make
make run
```

The executable is created at `bin/AirlineReservationSystem`. You can also build and run it in one step with `make run`.

Run the application from the project root so it can access the JSON files in `data/`, or point it elsewhere with `ARS_DATA_DIR=/path/to/data ./bin/AirlineReservationSystem`.

## Testing Framework

The project employs a tiered testing strategy to ensure high reliability:

### Testing Tiers

- **L0 (Unit Tests):** Isolated logic tests (IdGenerator, Seat, Payment).
- **L1 (Integration Tests):** Business rule verification via `ReservationService` and mocked repositories.
- **L2 (System Tests/UAT):** End-to-end user journeys (Sign-up $\rightarrow$ Book $\rightarrow$ Persist).

### How to Run Tests

Tests use **Catch2** (v2.13.10). Every `tests/unit/**/test_*.cpp` file is one suite, and every test case carries a tier tag (`[L0]`, `[L1]`, `[L2]`) plus the requirement tags it verifies (`[FRS-3.5]`, ...):

```sh
./scripts/run_tests.sh --tier all            # all 13 suites
./scripts/run_tests.sh --tier l1             # one tier: l0 | l1 | l2
./scripts/run_tests.sh --tier all --xml      # JUnit XML + summary JSON under reports/ (what CI runs)
./scripts/run_tests.sh --suite test_Seat     # one suite
./scripts/run_tests.sh --list                # suites, source files and tiers
```

or through `make`: `make test`, `make test-l0|test-l1|test-l2`, `make test-xml`, `make list-suites`.
`make SANITIZE=1 tests && ./scripts/run_tests.sh --no-build` runs every suite under AddressSanitizer and UBSan.

The runner gives each suite a fresh temporary copy of `data/test_env` and fixes `TZ=UTC` and `ARS_RANDOM_SEED`, so runs are deterministic and never modify tracked files.

### CI/CD & Automated Agentic Debugging (AFRP)

The testbed includes a fully standardized **Jenkins CI/CD** pipeline and an **AFRP adapter manifest**:
- **Pipeline:** [`Jenkinsfile`](/Jenkinsfile) runs a 6-stage Linux pipeline inside [`ci/Dockerfile`](/ci/Dockerfile) and triggers a generic AFRP failure hook.
- **Manifest:** [`afrp.config.json`](/afrp.config.json) defines project language, toolchain, paths, and commands in a declarative format.
- **Setup Guide:** See [Jenkins CI/CD & AFRP Onboarding Guide](/docs/jenkins_setup.md) for full configuration steps.
- **Traceability:** See [Bi-Directional Traceability Matrix](/docs/traceability_matrix.md) mapping all functional requirements to tests.

### Regression Status

The testbed achieves a **100% passing baseline (265 assertions in 16 test cases across 13 suites, also clean under ASan/UBSan)** with zero test flakiness and zero pollution of production `data/` files. See the comprehensive [Testing Report](/tests/Testing_Report.md) for full metrics.

## Clean build files

```sh
make clean
```

This removes the generated `build/` and `bin/` directories.
