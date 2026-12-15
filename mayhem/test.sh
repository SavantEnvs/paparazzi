#!/usr/bin/env bash
#
# mayhem/test.sh — run paparazzi's host tests that mayhem/build.sh built (normal flags):
#  1. upstream's TAP unit tests, as tests/Makefile `test:` runs them: tests/math (test_pprz_math 6,
#     test_pprz_geodetic 13, test_state_interface 1) and tests/utils (test_framed_ring_buffer 23);
#     each "ok"/"not ok" line is one test, and a planned test that never reports counts as failed.
#  2. a known-answer test of sw/logalizer/sd2log: convert a known SD log
#     (mayhem/fuzz_sd2log/testsuite/basic.log, made by mayhem/tools/make_sd2log_seed.py) and diff the
#     decoded .data against mayhem/tests/sd2log_basic.expected, plus check the .log/.tlm outputs.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

OUT=mayhem/out
passed=0; failed=0

# 1) upstream TAP unit tests (tests/Makefile `test:`: tests/math, then tests/utils), with each test's plan
run_tap() {  # run_tap <runner> <planned tests>
  local run="$OUT/$1.run" plan="$2" tap ok nok missing
  if [ -x "$run" ]; then
    tap="$("$run" 2>&1)"; echo "$tap"
    ok=$(grep -c '^ok ' <<<"$tap"); nok=$(grep -c '^not ok ' <<<"$tap")
    passed=$((passed + ok)); failed=$((failed + nok))
    # tests the plan promised but never reported count as failures
    missing=$((plan - ok - nok)); [ "$missing" -gt 0 ] && failed=$((failed + missing))
  else
    echo "FAIL: $run missing (build.sh should have built it)" >&2
    failed=$((failed + plan))
  fi
  return 0
}
run_tap test_pprz_math 6
run_tap test_pprz_geodetic 13
run_tap test_state_interface 1
run_tap test_framed_ring_buffer 23

# 2) sd2log known-answer tests
check() { if eval "$2"; then echo "ok - $1"; passed=$((passed + 1)); else echo "not ok - $1"; failed=$((failed + 1)); fi; }
tmp="$(mktemp -d "${TMPDIR:-/tmp}/sd2log_test.XXXXXX")"
PAPARAZZI_HOME="${PAPARAZZI_HOME:-/opt/toolchains/deps/pprzlink-eb8c6f0/home}" \
  "$OUT/sd2log" mayhem/fuzz_sd2log/testsuite/basic.log "$tmp" --tlm </dev/null
data="$(ls "$tmp"/*.data 2>/dev/null | head -1)"
check "sd2log decodes ALIVE/ATTITUDE/GPS/PPRZ_MODE frames" \
  '[ -n "$data" ] && diff -u mayhem/tests/sd2log_basic.expected "$data"'
check "sd2log names outputs from the GPS week/tow in the log" '[ -f "$tmp/24_02_07__11_59_41_SD.log" ]'
check "sd2log .log embeds the message definitions" \
  'grep -q "<message name=\"GPS\" id=\"8\">" "$tmp"/*.log 2>/dev/null'
check "sd2log writes the .tlm copy of the raw log" \
  'cmp -s mayhem/fuzz_sd2log/testsuite/basic.log "$tmp"/*.tlm'
rm -rf "$tmp"

emit_ctrf "tap+sd2log-golden" "$passed" "$failed"
