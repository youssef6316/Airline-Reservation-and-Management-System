#!/usr/bin/env bash
# ==============================================================================
# Test runner for the Airline Reservation System (Linux, Catch2 v2).
#
# Every tests/unit/**/test_*.cpp file is one suite (one binary). Tiers are Catch2 tags inside the suites:
# [L0] fast unit, [L1] service/integration, [L2] end-to-end UAT. A suite with no test case for the requested
# tier is reported as "skipped".
#
# Guarantees:
#   * Isolation    each suite runs against a fresh temporary copy of data/test_env (ARS_TEST_DATA_DIR) and a
#                  private scratch dir (ARS_TEST_TMP_DIR); tracked files are never modified, even on a crash.
#   * Determinism  TZ=UTC, LC_ALL=C and a fixed ARS_RANDOM_SEED (printed, overridable) for every suite.
#   * Fidelity     every suite runs even after another one fails; compile errors, crashes and timeouts each
#                  become a failing JUnit test case, so CI and AFRP always see what happened.
#   * Machine-readable output  <report-dir>/summary.json describes every suite result.
#
# Usage: scripts/run_tests.sh [--tier l0|l1|l2|all] [--suite NAME]... [--filter SPEC] [--xml]
#                             [--report-dir DIR] [--no-build] [--keep-tmp] [--jobs N] [--list] [--help]
# Exit codes: 0 all selected suites passed, 1 at least one failed, 2 usage or setup error.
# ==============================================================================
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

TIER="all"
SUITES=()
FILTER=""
XML=0
REPORT_DIR="reports"
BUILD=1
KEEP_TMP=0
LIST=0
JOBS="$(nproc 2>/dev/null || echo 2)"
SUITE_TIMEOUT="${ARS_SUITE_TIMEOUT:-300}"

usage() { sed -n '2,20p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; }

while [[ $# -gt 0 ]]; do
    case "$1" in
        --tier)       TIER="${2:-}"; shift 2 ;;
        --suite)      SUITES+=("${2:-}"); shift 2 ;;
        --filter)     FILTER="${2:-}"; shift 2 ;;
        --xml)        XML=1; shift ;;
        --report-dir) REPORT_DIR="${2:-}"; shift 2 ;;
        --no-build)   BUILD=0; shift ;;
        --keep-tmp)   KEEP_TMP=1; shift ;;
        --jobs)       JOBS="${2:-}"; shift 2 ;;
        --list)       LIST=1; shift ;;
        -h|--help)    usage; exit 0 ;;
        *) echo "run_tests.sh: unknown argument '$1'" >&2; usage >&2; exit 2 ;;
    esac
done

case "$TIER" in
    l0|l1|l2) TAG="[L${TIER#l}]" ;;
    all)      TAG="" ;;
    *) echo "run_tests.sh: --tier must be l0, l1, l2 or all (got '$TIER')" >&2; exit 2 ;;
esac

export TZ=UTC LC_ALL=C
export ARS_RANDOM_SEED="${ARS_RANDOM_SEED:-20260101}"

# ------------------------------------------------------------------------------ discovery
mapfile -t ALL_SOURCES < <(find tests/unit -name 'test_*.cpp' | LC_ALL=C sort)
declare -A SOURCE_OF=()
for src in "${ALL_SOURCES[@]}"; do
    name="$(basename "$src" .cpp)"
    if [[ -n "${SOURCE_OF[$name]:-}" ]]; then
        echo "run_tests.sh: duplicate suite name '$name' (${SOURCE_OF[$name]} and $src)" >&2
        exit 2
    fi
    SOURCE_OF[$name]="$src"
done

tiers_of() { grep -o '\[L[0-2]\]' "$1" | sort -u | tr -d '[]' | tr '\n' ',' | sed 's/,$//'; }

if [[ $LIST -eq 1 ]]; then
    printf 'suite\tsource\ttiers\n'
    for src in "${ALL_SOURCES[@]}"; do
        printf '%s\t%s\t%s\n' "$(basename "$src" .cpp)" "$src" "$(tiers_of "$src")"
    done
    exit 0
fi

SELECTED=()
if [[ ${#SUITES[@]} -gt 0 ]]; then
    for name in "${SUITES[@]}"; do
        [[ -n "${SOURCE_OF[$name]:-}" ]] || { echo "run_tests.sh: unknown suite '$name'" >&2; exit 2; }
        SELECTED+=("$name")
    done
else
    for src in "${ALL_SOURCES[@]}"; do SELECTED+=("$(basename "$src" .cpp)"); done
fi

binary_of() { local src="${SOURCE_OF[$1]}"; local rel="${src#tests/unit/}"; echo "bin/tests/${rel%.cpp}"; }

# A --filter is a full Catch2 test spec and replaces the tier tag (Catch2 v2 cannot AND two arguments).
SPEC="${FILTER:-$TAG}"
LABEL="${TIER}"
[[ -n "$FILTER" ]] && LABEL="filtered"

mkdir -p "$REPORT_DIR/logs"
BUILD_LOG="$REPORT_DIR/logs/tests_build.log"

echo "================================================================"
echo " Airline Reservation System test runner"
echo " tier=${TIER} suites=${#SELECTED[@]} spec='${SPEC:-<all>}' seed=${ARS_RANDOM_SEED} TZ=${TZ}"
echo "================================================================"

# ------------------------------------------------------------------------------ build
if [[ $BUILD -eq 1 ]]; then
    targets=()
    for name in "${SELECTED[@]}"; do targets+=("$(binary_of "$name")"); done
    echo "[build] make -k -j${JOBS} (log: ${BUILD_LOG})"
    # -k keeps building the other suites when one fails to compile; failures are detected per suite below.
    make -k -j"$JOBS" "${targets[@]}" >"$BUILD_LOG" 2>&1 || true
fi

# ------------------------------------------------------------------------------ helpers
xml_escape() { sed -e 's/&/\&amp;/g' -e 's/</\&lt;/g' -e 's/>/\&gt;/g' -e 's/"/\&quot;/g'; }

# Writes a one-case JUnit file for outcomes Catch2 could not report itself (compile error, crash, timeout).
synthetic_junit() {
    local file="$1" suite="$2" case_name="$3" message="$4" detail_file="$5"
    {
        echo '<?xml version="1.0" encoding="UTF-8"?>'
        echo "<testsuites><testsuite name=\"${suite}\" errors=\"1\" failures=\"0\" tests=\"1\">"
        echo "<testcase classname=\"${suite}\" name=\"${case_name}\" time=\"0\">"
        echo "<error message=\"$(printf '%s' "$message" | xml_escape)\"><![CDATA["
        if [[ -f "$detail_file" ]]; then tail -n 80 "$detail_file" | sed 's/]]>/]]]]><![CDATA[>/g'; fi
        echo "]]></error></testcase></testsuite></testsuites>"
    } >"$file"
}

json_str() { printf '"%s"' "$(printf '%s' "$1" | sed -e 's/\\/\\\\/g' -e 's/"/\\"/g')"; }

RESULTS=()
FAILED=0

# ------------------------------------------------------------------------------ run
for name in "${SELECTED[@]}"; do
    src="${SOURCE_OF[$name]}"
    bin="$(binary_of "$name")"
    log="$REPORT_DIR/logs/${LABEL}_${name}.log"
    junit="$REPORT_DIR/junit_${LABEL}_${name}.xml"
    status="passed"
    code=0
    start=$(date +%s.%N)

    if [[ ! -x "$bin" ]] || ! make -q "$bin" >/dev/null 2>&1; then
        status="compile_error"; code=1
        { grep -n "error" "$BUILD_LOG" || true; echo "---- build log tail ----"; tail -n 60 "$BUILD_LOG" 2>/dev/null || true; } >"$log"
        [[ $XML -eq 1 ]] && synthetic_junit "$junit" "$name" "compile" "suite failed to compile" "$log"
        echo "  [COMPILE ERROR] $name (see $log)"
    elif [[ -n "$SPEC" ]] && [[ -z "$("$bin" --list-test-names-only "$SPEC" 2>/dev/null | grep -v '^\s*$' || true)" ]]; then
        status="skipped"
        echo "  [skipped] $name (no test case matches '$SPEC')"
    else
        tmp="$(mktemp -d "${TMPDIR:-/tmp}/ars_${name}.XXXXXX")"
        cp -a data/test_env "$tmp/data"
        mkdir -p "$tmp/scratch"
        args=()
        [[ -n "$SPEC" ]] && args+=("$SPEC")
        [[ $XML -eq 1 ]] && args+=(-r junit -o "$junit")
        echo "  [running] $name"
        set +e
        ARS_TEST_DATA_DIR="$tmp/data" ARS_TEST_TMP_DIR="$tmp/scratch" \
            timeout --signal=KILL "$SUITE_TIMEOUT" "$bin" "${args[@]}" >"$log" 2>&1
        code=$?
        set -e
        # Catch2 exits with the number of failed assertions (capped at 255), so a code above 128 is a signal only
        # when Catch2 did not get to write its summary.
        reported=0
        if [[ $XML -eq 1 && -s "$junit" ]] || grep -q "test cases:" "$log" 2>/dev/null; then reported=1; fi
        if [[ $code -eq 0 ]]; then
            status="passed"
        elif [[ $code -gt 128 && $reported -eq 1 ]]; then
            status="failed"
        elif [[ $code -eq 137 ]]; then
            status="timeout"
            [[ $XML -eq 1 ]] && synthetic_junit "$junit" "$name" "timeout" "suite exceeded ${SUITE_TIMEOUT}s" "$log"
        elif [[ $code -gt 128 ]]; then
            status="crashed"
            [[ $XML -eq 1 ]] && synthetic_junit "$junit" "$name" "crash" "terminated by signal $((code - 128))" "$log"
        else
            status="failed"
            # A failing suite that died before Catch2 wrote its report still needs a JUnit entry.
            if [[ $XML -eq 1 && ! -s "$junit" ]]; then
                synthetic_junit "$junit" "$name" "run" "exited with code $code" "$log"
            fi
        fi
        if [[ $KEEP_TMP -eq 1 ]]; then echo "    kept test data at $tmp"; else rm -rf "$tmp"; fi
        echo "  [$status] $name (exit $code, log $log)"
    fi

    [[ "$status" == "passed" || "$status" == "skipped" ]] || FAILED=$((FAILED + 1))
    duration=$(awk -v s="$start" -v e="$(date +%s.%N)" 'BEGIN { printf "%.3f", e - s }')
    jpath=""
    [[ $XML -eq 1 && -f "$junit" ]] && jpath="$junit"
    RESULTS+=("{\"suite\":$(json_str "$name"),\"source\":$(json_str "$src"),\"tiers\":$(json_str "$(tiers_of "$src")"),\"status\":$(json_str "$status"),\"exit_code\":$code,\"duration_s\":$duration,\"log\":$(json_str "$log"),\"junit\":$(json_str "$jpath")}")
done

# ------------------------------------------------------------------------------ summary
summary="$REPORT_DIR/summary_${LABEL}.json"
{
    printf '{"schema_version":1,"tier":%s,"spec":%s,"seed":%s,"timezone":"UTC","failed":%d,"suites":[' \
        "$(json_str "$TIER")" "$(json_str "$SPEC")" "$(json_str "$ARS_RANDOM_SEED")" "$FAILED"
    (IFS=,; printf '%s' "${RESULTS[*]}")
    printf ']}\n'
} >"$summary"

echo "================================================================"
if [[ $FAILED -eq 0 ]]; then
    echo " RESULT: all ${#SELECTED[@]} selected suites passed or were skipped (summary: $summary)"
    exit 0
fi
echo " RESULT: ${FAILED} suite(s) failed (summary: $summary)"
exit 1
