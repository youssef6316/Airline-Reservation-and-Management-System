# Jenkins CI/CD Integration & AFRP Onboarding Guide

**Testbed Project:** Airline Reservation and Management System
**Platform:** Linux only (Debian bookworm container, `g++` 13, GNU Make) | **Test Framework:** Catch2 v2.13.10
**CI Architecture:** a four-layer contract between the repository and AFRP (the Agentic Failure Resolution Platform)

---

## 1. Architecture: four decoupled layers

AFRP must be able to onboard any repository without rewriting that repository's pipeline. The integration is
therefore split into four layers. Only layers 1 and 2 live in this repository.

```mermaid
flowchart TD
    subgraph L1["Layer 1: Repository CI (Jenkinsfile, runs in ci/Dockerfile)"]
        P[Preflight] --> B[Build Production Binary]
        B --> T0[Tier L0: Unit] --> T1[Tier L1: Integration] --> T2[Tier L2: System UAT]
        T2 --> I[Verify Test Data Isolation]
    end

    subgraph ART["Standardized artifacts (reports/)"]
        A1["junit_&lt;tier&gt;_&lt;suite&gt;.xml"]
        A2["summary_&lt;tier&gt;.json"]
        A3["logs/build.log, logs/&lt;tier&gt;_&lt;suite&gt;.log"]
    end

    subgraph L2["Layer 2: Adapter manifest"]
        M["afrp.config.json"]
    end

    subgraph L3["Layer 3: AFRP failure hook (on the Jenkins host)"]
        H["/opt/afrp/afrp_hook.py (stdlib only)"]
    end

    subgraph L4["Layer 4: AFRP Orchestrator"]
        O["Webhook -> triage -> Mind Map -> Analyzer ... Gate 3 -> PR"]
    end

    T0 & T1 & T2 -.-> A1 & A2 & A3
    B -.-> A3
    I -->|all green| S[SUCCESS]
    B -->|build error| F[FAILURE]
    T0 & T1 & T2 -->|test failure| F
    I -->|data mutated| F
    F -->|post failure| H
    H -->|reads| M
    H -->|zips + uploads| ART
    H -->|HMAC-signed POST| O
    O -->|opens bugfix/KEY PR, CI runs again| L1
```

1. **Layer 1, `Jenkinsfile`.** Builds and tests the project, writes every result to `reports/`, and calls one
   generic hook on failure. It contains no failure parsing and no agent logic.
2. **Layer 2, `afrp.config.json`.** Declares the language, toolchain, build and test commands, test conventions,
   artifact locations, paths agents may never change, and Mind Map exclusions. AFRP reads only this file to learn
   the project.
3. **Layer 3, the failure hook.** A stdlib-only Python script on the Jenkins host. It packages `reports/` and the
   manifest, adds the build metadata, and POSTs everything to the Orchestrator. It never changes the build result.
4. **Layer 4, the AFRP Orchestrator.** Ingests the package, classifies the failure (build, test or infrastructure)
   and runs the agentic loop. The fix arrives as a `bugfix/<KEY>` pull request, which this same pipeline then
   verifies.

---

## 2. Agent prerequisites

| Requirement | Why |
|---|---|
| Linux Jenkins agent with Docker | The pipeline uses `agent { dockerfile { filename 'ci/Dockerfile' } }`. |
| Plugins: **Pipeline**, **Docker Pipeline**, **Git**, **JUnit**, **Timestamper** | Declarative pipeline, Dockerfile agent, checkout, `junit` step, `timestamps()`. |
| `/opt/afrp/afrp_hook.py` on the host (only if the hook is enabled) | Mounted read-only into the build container (`-v /opt/afrp:/opt/afrp:ro`). |
| Outbound HTTPS from the agent to the Orchestrator | The hook uploads the failure package. |

The image (`ci/Dockerfile`) is `gcc:13-bookworm` plus `git` and `python3`. **The AFRP sandbox uses the same
image**, so a fix that passes in the sandbox passes on the toolchain CI uses. Change the base tag deliberately and in
that one place.

> **No Docker on the agent?** Replace the `agent { dockerfile { ... } }` block with `agent { label 'linux' }`.
> Then install `g++` (13 or newer), `make`, `git`, `python3` and `coreutils` on that agent. The rest of the
> pipeline is unchanged.

---

## 3. Pipeline parameters

| Parameter | Default | Meaning |
|---|---|---|
| `RUN_CLEAN_BUILD` | `true` | Run `make clean` before building. |
| `ARS_RANDOM_SEED` | `20260101` | Seed for `IdGenerator`. Keep it fixed so a failing build replays identically in the AFRP sandbox. |
| `ENABLE_AFRP_HOOK` | `false` | Send the failure package to AFRP when the build fails. |
| `AFRP_HOOK_CMD` | `python3 /opt/afrp/afrp_hook.py` | Hook command. Its arguments are fixed by the pipeline (section 5). |

Fixed environment: `TZ=UTC` and `LC_ALL=C.UTF-8`. Date formatting in `Flight` and `Reservation` uses local time,
so a fixed time zone keeps results identical on every machine.

---

## 4. Stages

| # | Stage | What it does | Artifacts | On failure |
|---|---|---|---|---|
| 1 | Preflight & Environment | Prints OS and tool versions and the commit, validates `afrp.config.json`, recreates `reports/`, lists suites. | `reports/logs/suites.tsv` | Infrastructure failure: no `build.log` is written. |
| 2 | Build Production Binary | `make clean` (optional), then `make -j$(nproc) all`. | `reports/logs/build.log` | Stops the pipeline (fail fast). |
| 3 | Tier L0: Unit Tests | `./scripts/run_tests.sh --tier l0 --xml` | `junit_l0_*.xml`, `summary_l0.json`, `logs/l0_*.log` | Stage red, later stages still run. |
| 4 | Tier L1: Integration Tests | `--tier l1` | same pattern, `l1` | same |
| 5 | Tier L2: System & UAT Tests | `--tier l2` | same pattern, `l2` | same |
| 6 | Verify Test Data Isolation | `git status --porcelain --untracked-files=all -- data/ tests/` must be empty. | none | Build fails: a test touched tracked data. |

`post { always }` publishes `reports/*.xml` to the JUnit view and archives `reports/**` together with
`afrp.config.json`. `post { failure }` calls the hook when it is enabled.

### What `scripts/run_tests.sh` guarantees

- **Isolation.** Each suite runs against a fresh temporary copy of `data/test_env`, passed in through
  `ARS_TEST_DATA_DIR`, plus a private scratch directory, `ARS_TEST_TMP_DIR`. Tracked files never change, even if a
  test crashes halfway, which is why stage 6 can be strict about `data/test_env` too.
- **Fidelity.** Every selected suite runs, even after another fails. A compile error, a crash (signal) and a timeout
  (300 s per suite) each become a failing JUnit test case named `compile`, `crash` or `timeout`, so nothing is
  silently missing from the report.
- **Machine-readable results.** `reports/summary_<tier>.json` lists, per suite, the source file, tiers, status
  (`passed`, `failed`, `compile_error`, `crashed`, `timeout` or `skipped`), exit code, duration, log path and JUnit
  path.
- **Automatic registration.** Every `tests/unit/**/test_*.cpp` file is a suite. Tiers come from the Catch2 tags
  `[L0]`, `[L1]` and `[L2]`. Adding a test needs no change to the Makefile or this pipeline.

---

## 5. The AFRP failure hook contract

On failure, with `ENABLE_AFRP_HOOK=true`, the pipeline runs:

```sh
timeout 120 $AFRP_HOOK_CMD \
  --job "$JOB_NAME" --build-number "$BUILD_NUMBER" --build-url "$BUILD_URL" \
  --commit "$(git rev-parse HEAD)" \
  --repo-url "<origin URL with credentials stripped>" \
  --branch "${BRANCH_NAME:-$GIT_BRANCH without origin/}" \
  --config afrp.config.json --reports-dir reports \
  || echo "[AFRP HOOK] hook failed ...; build result unchanged"
```

| Argument | Notes |
|---|---|
| `--commit` | Always a real SHA, from `git rev-parse HEAD`. Never the literal `HEAD`, which the AFRP Git Agent rejects. |
| `--repo-url` | Taken from `git config remote.origin.url`. Any `user:token@` part is stripped before it leaves the agent. |
| `--branch` | Can be empty in a plain (non-multibranch) job. AFRP then uses `repository.default_base_branch` from the manifest. |
| `--reports-dir` | The hook zips this directory, because the Orchestrator cannot read the Jenkins workspace. |

Hook rules, implemented in the AFRP repository at `afrp/integrations/jenkins/afrp_hook.py`:
- It uses only the Python standard library.
- It is HMAC-signed with `AFRP_WEBHOOK_SECRET`.
- The upload is capped at 20 MB, with logs tail-truncated.
- It always exits 0.
- The Orchestrator de-duplicates on `job#build_number` and on (repo, failing tests, commit).

---

## 6. `afrp.config.json` (schema 2.0) at a glance

| Section | Used by AFRP for |
|---|---|
| `project` | Language, standard, toolchain and container image, which select the sandbox. |
| `repository` | Default base branch and protected branches, which the Git Agent never pushes to. |
| `environment` | Variables every sandbox run must set (`TZ`, `LC_ALL`, `ARS_RANDOM_SEED`). |
| `commands` | Build, a sanitizer build (`make SANITIZE=1`), all, tier, single-suite and single-test-case runs. The Fixer's inner loop uses `test_case` and `test_suite`. |
| `tests` | Suite discovery, binary location, tier tags, the requirement tag pattern (`[FRS-x.y]`), the isolation mechanism and the timeout. |
| `artifacts` | Where the JUnit files, `summary_*.json` and logs are, so the ingestion parser needs no guessing. |
| `change_policy.protected_paths` | Paths the Fixer may never write: production `data/*.json`, vendored code, CI files. |
| `mind_map.exclude` | Vendored and generated directories that graphify must skip. Vendored headers are about 65% of the raw graph. |

---

## 7. Local verification (without Jenkins)

```sh
make -j"$(nproc)"                              # application -> bin/AirlineReservationSystem
./scripts/run_tests.sh --tier all              # all suites, console output
./scripts/run_tests.sh --tier l1 --xml         # one tier, JUnit + summary under reports/
./scripts/run_tests.sh --suite test_ReservationService_Final --filter "ReservationService Integration Logic"
./scripts/run_tests.sh --list                  # suite, source, tiers
make clean && make SANITIZE=1 -j"$(nproc)" all tests && ./scripts/run_tests.sh --no-build   # ASan + UBSan
```

To reproduce CI exactly, run inside the same image:

```sh
docker build -t ars-ci ci/
docker run --rm -v "$PWD":/workspace -w /workspace ars-ci ./scripts/run_tests.sh --tier all --xml
```

---

## 8. Onboarding another project to AFRP

1. Make the test runner emit JUnit XML under `reports/`, and per-stage logs under `reports/logs/`.
2. Make test runs isolated (no tracked file may change) and deterministic (fixed time zone and seeds).
3. Add `afrp.config.json` with at least these sections: `project`, `repository`, `commands` (`build`, `test_all`,
   `test_suite`), `tests`, `artifacts` and `change_policy`.
4. Copy the `post { failure { ... } }` block from this `Jenkinsfile` exactly as it is. The hook arguments are the
   same for every project.
