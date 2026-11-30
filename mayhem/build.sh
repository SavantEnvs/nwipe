#!/usr/bin/env bash
# mayhem/build.sh — build nwipe twice (sanitized+SanCov for the fuzz harnesses, normal flags for the
# test oracle), out of tree under mayhem/build-{fuzz,test} (gitignored), then link the harnesses.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS
# git_hash.h is generated from this (avoids calling git at build time).
export NWIPE_GIT_HASH="${NWIPE_GIT_HASH:-mayhem}"

cd "$SRC"
# Regenerate configure (gitignored upstream) from configure.ac — idempotent, offline.
[ -x configure ] || ./autogen.sh >/dev/null

# configure once per build dir; a re-run reuses config.status (idempotent).
conf() { # <dir> <cflags>
  local dir="$1" flags="$2"
  mkdir -p "$dir"
  if [ ! -f "$dir/config.status" ]; then
    (cd "$dir" && env -u CFLAGS -u CXXFLAGS -u LDFLAGS "$SRC/configure" CC="$CC" CXX="$CXX" \
        CFLAGS="$flags" CXXFLAGS="$flags" >/dev/null)
  fi
}

# 1) Sanitized + SanCov project build (objects are what the harnesses link).
FUZZ_CFLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
FB="$SRC/mayhem/build-fuzz"
conf "$FB" "$FUZZ_CFLAGS"
make -C "$FB/src" -j"$MAYHEM_JOBS" nwipe >/dev/null

# 2) Normal-flags build for the oracle (the nwipe binary, the upstream unit test, our known-answer test).
TB="$SRC/mayhem/build-test"
conf "$TB" "-O1 -g $COVERAGE_FLAGS"
make -C "$TB/src" -j"$MAYHEM_JOBS" nwipe test_round_size >/dev/null

# Project objects for linking: everything nwipe is built from except nwipe.c (main + a few
# globals, which mayhem/harnesses/nwipe_main_stubs.c provides).
proj_objs() { find "$1/src" -name '*.o' ! -name 'nwipe-nwipe.o' | LC_ALL=C sort; }
# Harnesses link mayhem/harnesses/parted_stubs.c instead of libparted (see that file for why);
# the oracle links the real libparted.
LIBS="$(pkg-config --libs ncurses panel libconfig libnvme) -lpthread -lm"
TLIBS="$(pkg-config --libs ncurses panel libconfig libparted libnvme) -lpthread -lm"
INC="-include $FB/config.h -I$SRC/src -I$FB/src"
H="$SRC/mayhem/harnesses"
mkdir -p "$SRC/mayhem/bin"
mapfile -t FOBJS < <(proj_objs "$FB")

# 3) Harnesses: libFuzzer binary + run-once standalone reproducer each.
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$FB/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$FB/standalone_main.o"
$CC $FUZZ_CFLAGS $INC -c "$H/nwipe_main_stubs.c" -o "$FB/nwipe_main_stubs.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS $(pkg-config --cflags libparted) -c "$H/parted_stubs.c" -o "$FB/parted_stubs.o"
for t in fuzz_model_name fuzz_string_helpers fuzz_hpa_dco fuzz_smartctl; do
  $CC $FUZZ_CFLAGS $INC -c "$H/$t.c" -o "$FB/$t.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$FB/$t.o" "$FB/nwipe_main_stubs.o" "$FB/parted_stubs.o" \
      "${FOBJS[@]}" "$FB/lsan_off.o" $LIBS -o "$SRC/mayhem/bin/$t"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$FB/$t.o" "$FB/nwipe_main_stubs.o" "$FB/parted_stubs.o" "$FB/standalone_main.o" \
      "${FOBJS[@]}" "$FB/lsan_off.o" $LIBS -o "$SRC/mayhem/bin/$t-standalone"
done

# 4) Oracle known-answer test, normal flags, against the test build's objects.
mapfile -t TOBJS < <(proj_objs "$TB" | grep -v '/test_round_size')
TINC="-include $TB/config.h -I$SRC/src -I$TB/src"
$CC -O1 -g $COVERAGE_FLAGS $TINC -c "$H/nwipe_main_stubs.c" -o "$TB/nwipe_main_stubs.o"
$CC -O1 -g $COVERAGE_FLAGS -c "$SRC/mayhem/selftest.c" -o "$TB/selftest.o"
$CXX $COVERAGE_FLAGS "$TB/selftest.o" "$TB/nwipe_main_stubs.o" "${TOBJS[@]}" $TLIBS -o "$TB/nwipe_selftest"
echo "build.sh: done"
