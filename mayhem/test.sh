#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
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

# Upstream's self-checking tests (built by build.sh into build/mayhem-tests). Each prints a
# verdict line after asserting computed values (sizes accepted/rejected, next_fast_size results,
# alignment of the packed state, allocator routing), so a test counts as passed only when it
# exits 0 AND printed its own success line — a neutered (exit-0, no output) binary fails.
TB="$SRC/build/mayhem-tests"
passed=0 failed=0
run_one() {  # run_one <binary> <success-regex>
  local bin="$TB/$1" out
  if [ ! -x "$bin" ]; then echo "MISSING: $bin (build.sh should have built it)" >&2; failed=$((failed+1)); return; fi
  out=$("$bin" 2>&1); local rc=$?
  if [ $rc -eq 0 ] && printf '%s\n' "$out" | grep -Eq "$2"; then
    echo "PASS $1"; passed=$((passed+1))
  else
    printf '%s\n' "$out" | tail -20; echo "FAIL $1 (exit $rc)"; failed=$((failed+1))
  fi
}
run_one next_fast_size '^kiss_fft_next_fast_size: all checks passed$'
run_one tsizeval '^PASS$'
run_one tndralloc '^PASS$'
run_one tndalign '^PASS$'
run_one tcustalloc '^PASS$'
# tr: real vs complex FFT, forward and inverse; exit(1) when the SNR is below 10 dB.
run_one tr 'nfft=.*inverse=1, snr='
# tkfc: kfc cache counts (exit(1) on a wrong count) + an impulse known-answer through kfc_fft/ifft.
run_one tkfc '^tkfc: cache counts and impulse known-answer passed$'

# testkiss.py: 1-, 2- and 3-D complex and real FFTs via fastfilt-float, compared with NumPy
# (exit 1 below 90 dB SNR). Run from $TB (it calls ./fastfilt-float) with a fixed NumPy seed so
# the inputs are the same every run; complex as in `make test`, plus -r for the real path.
run_py() {  # run_py <name> [testkiss.py args...]
  local name="$1" out rc; shift
  if [ ! -x "$TB/fastfilt-float" ]; then echo "MISSING: $TB/fastfilt-float" >&2; failed=$((failed+1)); return; fi
  out=$(cd "$TB" && KISSFFT_DATATYPE=float python3 -I -c '
import runpy, sys, numpy
numpy.random.seed(12345)
sys.argv = [sys.argv[1]] + sys.argv[2:]
runpy.run_path(sys.argv[0], run_name="__main__")' "$SRC/test/testkiss.py" "$@" 2>&1); rc=$?
  if [ $rc -eq 0 ] && [ "$(printf '%s\n' "$out" | grep -Ec '^SNR \(compared to NumPy\) : [0-9.]+dB$')" -eq 3 ]; then
    echo "PASS $name"; passed=$((passed+1))
  else
    printf '%s\n' "$out" | tail -20; echo "FAIL $name (exit $rc)"; failed=$((failed+1))
  fi
}
run_py testkiss
run_py testkiss-real -r

# Left out on purpose: st (test/twotonetest.c), bm_kiss (test/benchkiss.c) and the bm_fftw
# benchmark only print SNR / timing and never fail on a wrong result; testcpp only prints timing;
# tsimd needs KISSFFT_DATATYPE=simd (this build uses float).
emit_ctrf "kissfft-selftests" "$passed" "$failed" 0
