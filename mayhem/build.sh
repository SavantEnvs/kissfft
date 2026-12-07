#!/usr/bin/env bash
#
# mayhem/build.sh — kissfft fuzz harnesses + upstream's self-checking C tests.
#
# kissfft is five small C files with no dependencies but libm, so each harness compiles the
# library sources straight in (as upstream's own tests do), with $SANITIZER_FLAGS so the
# library itself is instrumented. Float scalars (upstream's default datatype).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
LIB_SRCS="kiss_fft.c kiss_fftr.c kiss_fftnd.c kiss_fftndr.c kfc.c"
H=mayhem/harnesses
OBJ=build/mayhem-fuzz        # gitignored (upstream .gitignore: build)
mkdir -p "$OBJ"

# LeakSanitizer off at build time (leaks are not the bug class fuzzed here).
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$OBJ/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OBJ/standalone_main.o"

# build_target <name> <harness.c> [extra cflags...]
build_target() {
  local name="$1" src="$2"; shift 2
  local srcs="$src $LIB_SRCS"   # the fastfir harness #includes tools/kiss_fastfir.c itself
  # shellcheck disable=SC2086
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 -I. -I"$H" "$@" $LIB_FUZZING_ENGINE \
      $srcs "$OBJ/lsan_off.o" -lm -o "/mayhem/$name"
  # shellcheck disable=SC2086
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 -I. -I"$H" "$@" \
      $srcs "$OBJ/standalone_main.o" "$OBJ/lsan_off.o" -lm -o "/mayhem/$name-standalone"
}

build_target fuzz_fft     "$H/fuzz_fft.c"
build_target fuzz_fftr    "$H/fuzz_fftr.c"
build_target fuzz_fftnd   "$H/fuzz_fftnd.c"
build_target fuzz_fftndr  "$H/fuzz_fftndr.c"
build_target fuzz_fastfir "$H/fuzz_fastfir.c"
build_target fuzz_fastfirr "$H/fuzz_fastfir.c" -DREAL_FASTFIR

# Upstream's self-checking tests (test/Makefile `make test` / test/CMakeLists.txt): next_fast_size,
# tsizeval, tndralloc, tndalign, tcustalloc, tr (real-FFT SNR check), tkfc (kfc cache test) and
# fastfilt-float (tools/fftutil.c, driven by test/testkiss.py against NumPy), built with NORMAL
# flags for mayhem/test.sh.
TB=build/mayhem-tests        # gitignored
mkdir -p "$TB"
TFLAGS="-O2 -I. $COVERAGE_FLAGS"
# shellcheck disable=SC2086
{
  $CC $TFLAGS test/next_fast_size.c $LIB_SRCS -lm -o "$TB/next_fast_size"
  $CC $TFLAGS test/test_size_validation.c $LIB_SRCS -lm -o "$TB/tsizeval"
  $CC $TFLAGS test/test_fftndr_alloc.c $LIB_SRCS -lm -o "$TB/tndralloc"
  $CC $TFLAGS test/test_nd_alignment.c kiss_fft.c kfc.c -lm -o "$TB/tndalign"
  $CC $TFLAGS test/test_custom_alloc.c -lm -o "$TB/tcustalloc"
  $CC $TFLAGS test/test_real.c $LIB_SRCS -lm -o "$TB/tr"
  # tkfc: kfc.c with -DKFC_TEST (as test/Makefile), its main() renamed so mayhem/tests/tkfc_main.c
  # can add a success marker and a known-answer check.
  $CC $TFLAGS -DKFC_TEST -Dmain=kfc_upstream_main -c kfc.c -o "$TB/kfc_test.o"
  $CC $TFLAGS mayhem/tests/tkfc_main.c "$TB/kfc_test.o" kiss_fft.c -lm -o "$TB/tkfc"
  $CC $TFLAGS tools/fftutil.c $LIB_SRCS -lm -o "$TB/fastfilt-float"
}
echo "build.sh: done"
