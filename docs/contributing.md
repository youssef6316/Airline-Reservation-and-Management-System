# Setup & Contribution Guide

This guide provides instructions for building, running, and extending the Airline Reservation and Management System.

## 1. Environment Setup
### Prerequisites
- **Compiler**: `g++` supporting C++17.
- **Build Tool**: `GNU Make`.
- **Dependencies**: `nlohmann/json` (included in `include/external`).
- **OS**: Linux (CI and the AFRP sandbox use `ci/Dockerfile`: Debian bookworm, g++ 13).

### Building the Project
Run the following command from the project root:
```sh
make
```
This compiles the source files and links them into the executable located at `bin/AirlineReservationSystem`.

### Running the Project
```sh
make run
```
**Note**: Run the application from the root directory so it can resolve `data/`, or set `ARS_DATA_DIR`. Never hardcode a `"data/..."` path: use the `PathConfig` getters.

## 2. Contribution Workflow

### Adding a New User Role
1. Create a new class inheriting from `IUser`.
2. Create a corresponding repository inheriting from `IRepository`.
3. Update `AuthenticationManager` to handle the new role.
4. Add a new menu function in `Menu` to handle the role's specific workflow.

### Adding a New Payment Method
1. Create a new class inheriting from `IPayment`.
2. Implement the `pay()`, `processRefund()`, and `finishRefund()` methods.
3. Update the `Menu` logic to allow users to select the new payment method.

### Modifying the Data Model
1. Update the `toJson()` and `fromJson()` methods in the relevant core class.
2. Update `docs/data_model.md` to reflect the change.
3. Ensure existing JSON files in `data/` are updated to match the new schema to avoid deserialization errors.

## 3. Testing Strategy

The system is validated by an automated, tiered Catch2 suite (see `docs/testing_plan.md` and `tests/Testing_Report.md`).

### Adding a Test
1. Create `tests/unit/<area>/test_<Name>.cpp` (the file stem must be unique). Start it with `#define CATCH_CONFIG_MAIN` and `#include "catch.hpp"`.
2. Tag every `TEST_CASE` with exactly one tier, `[L0]` (isolated unit), `[L1]` (service/integration) or `[L2]` (end-to-end), and with every requirement it verifies, for example `"[reservation][FRS-3.5][L1]"`.
3. Tests that touch persistence must use an RAII fixture that calls `PathConfig::setDataDir(PathConfig::testDataDir())` and build every path through `PathConfig` getters. Scratch files go under `ARS_TEST_TMP_DIR`, never inside the repository.
4. Run `./scripts/run_tests.sh --suite test_<Name>`. Nothing else needs registering: `make` and CI discover the suite automatically.
5. Add the test to the backward table of `docs/traceability_matrix.md`.

### Before Opening a Pull Request
- `./scripts/run_tests.sh --tier all` passes, and `git status` shows no change under `data/` or `tests/` other than your own edits.
- `make clean && make SANITIZE=1 tests && ./scripts/run_tests.sh --no-build` passes.

*Future Improvement*: extend the project's features and scope by integration with real payment gateways, an interactive GUI, or a database instead of JSON files.
