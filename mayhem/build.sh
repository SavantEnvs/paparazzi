#!/usr/bin/env bash
#
# mayhem/build.sh — build paparazzi's fuzz harnesses and its host unit test.
# Paparazzi's firmware is cross-compiled per airframe by an OCaml generator chain; the
# parsers fuzzed here are host-buildable C files compiled straight from sw/airborne with
# the stub headers upstream's own host tests use (tests/modules, tests/common).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${STANDALONE_FUZZ_MAIN:?STANDALONE_FUZZ_MAIN must point at the base image run-once driver}"

cd "$SRC"
A=sw/airborne
H=mayhem/harnesses
OUT=mayhem/out           # gitignored build dir (mayhem/.gitignore)
mkdir -p "$OUT"
CFLAGS_COMMON="-O1 -I$A -Isw/include -Itests/modules -I$A/arch/sim -DPPRZ_TESTS -std=gnu11 -Wno-unused-function"

build_target() {   # build_target <name> <extra cflags> <sources...>
  local name="$1" extra="$2"; shift 2
  # shellcheck disable=SC2086
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS $CFLAGS_COMMON $extra $LIB_FUZZING_ENGINE \
      "$@" mayhem/lsan_off.c -lm -o "$OUT/$name"
  # shellcheck disable=SC2086
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS $CFLAGS_COMMON $extra \
      "$STANDALONE_FUZZ_MAIN" "$@" mayhem/lsan_off.c -lm -o "$OUT/$name-standalone"
}

build_target fuzz_rtcm3 "-I$A/modules/gps/librtcm3" \
  "$H/fuzz_rtcm3.c" "$H/crc24q_tu.c" "$A/math/pprz_geodetic_float.c" "$A/math/pprz_geodetic_double.c"
# -funsigned-char: syslink.c matches its sync bytes as `c == syslink_stx[i]` (uint8_t vs plain char from
# "\xbc\xcf"). The firmware runs on ARM, where plain char is unsigned (AAPCS); on x86 it is signed, so 0xBC
# would never equal '\xbc' and no frame would ever be parsed.
build_target fuzz_syslink "-funsigned-char" \
  "$H/fuzz_syslink.c" "$A/modules/datalink/bitcraze/syslink.c"
build_target fuzz_framed_ring_buffer "-I$A/utils" \
  "$H/fuzz_framed_ring_buffer.c" "$A/utils/framed_ring_buffer.c"
build_target fuzz_fast9 "-I$A/modules/computer_vision" \
  "$H/fuzz_fast9.c" "$A/modules/computer_vision/lib/vision/fast_rosten.c" \
  "$A/modules/computer_vision/lib/vision/act_fast.c" "$A/modules/computer_vision/lib/vision/image.c" \
  "$A/modules/computer_vision/lib/vision/lucas_kanade.c"
# GPS parsers (NMEA, Skytraq, SiRF). abi_messages.h (generated from conf/abi.xml by the OCaml gen_abi in a firmware
# build) is replaced by a stand-in in mayhem/harnesses/include that only declares the GPS publish.
PPRZLINK=/opt/toolchains/deps/pprzlink-eb8c6f0
build_target fuzz_nmea "-Imayhem/harnesses/include -I$PPRZLINK/include -DBOARD_CONFIG=\"dummy.h\" -DGPS_TYPE_H=\"modules/gps/gps_nmea.h\" -DUSE_GPS -include mayhem/harnesses/include/gps_link.h" \
  "$H/fuzz_nmea.c" "$A/modules/gps/gps_nmea.c" \
  "$A/math/pprz_geodetic_float.c" "$A/math/pprz_geodetic_int.c" "$A/math/pprz_geodetic_double.c"

GPSFLAGS="-Imayhem/harnesses/include -I$PPRZLINK/include -DBOARD_CONFIG=\"dummy.h\" -DUSE_GPS -include mayhem/harnesses/include/gps_link.h"
build_target fuzz_skytraq "$GPSFLAGS -DGPS_TYPE_H=\"modules/gps/gps_skytraq.h\"" \
  "$H/fuzz_skytraq.c" "$A/modules/gps/gps_skytraq.c" \
  "$A/math/pprz_geodetic_float.c" "$A/math/pprz_geodetic_int.c" "$A/math/pprz_geodetic_double.c"
build_target fuzz_sirf "$GPSFLAGS -DGPS_TYPE_H=\"modules/gps/gps_sirf.h\"" \
  "$H/fuzz_sirf.c" "$A/modules/gps/gps_sirf.c" \
  "$A/math/pprz_geodetic_float.c" "$A/math/pprz_geodetic_int.c" "$A/math/pprz_geodetic_double.c"

# PPRZ uplink framing: pprzlink's pprz_transport.c (the fuzzed code, so it is built instrumented) from the
# pinned pprzlink. A firmware build copies lib/v2.0/C/*.h into var/include/pprzlink/; do the same under $OUT.
mkdir -p "$OUT/pprzlink-include/pprzlink"
cp "$PPRZLINK/src/lib/v2.0/C/pprz_transport.h" "$OUT/pprzlink-include/pprzlink/"
build_target fuzz_pprz_transport "-I$OUT/pprzlink-include -I$PPRZLINK/include" \
  "$H/fuzz_pprz_transport.c" "$PPRZLINK/src/lib/v2.0/C/pprz_transport.c"

# sd2log: SD-card log converter (single-file host tool, links zlib); the harness includes
# sw/logalizer/sd2log.c and calls its convert_file().
build_target fuzz_sd2log "-Wno-unused-parameter" "$H/fuzz_sd2log.c" -lz
# The tool itself, with normal flags, for test.sh.
$CC -O2 -g $COVERAGE_FLAGS sw/logalizer/sd2log.c -lz -lm -o "$OUT/sd2log"

# Upstream's own host unit test (tests/utils/Makefile: TAP test of the framed ring buffer),
# built with the project's normal flags (tests/utils/Makefile FLAGS=-Wall -g -O0).
# shellcheck disable=SC2086
$CC -Wall -g -O0 $COVERAGE_FLAGS -I$A/utils -Isw/include -Itests/common \
    tests/common/tap.c tests/utils/test_framed_ring_buffer.c $A/utils/framed_ring_buffer.c \
    -o "$OUT/test_framed_ring_buffer.run"

# Upstream's tests/math suite (tests/Makefile `test:` runs `make -C math test` first): TAP tests of the math
# library, built as tests/math/Makefile does (tap.c + the test + libpprzmath = sw/airborne/math/*.c, -lm;
# the library's own Makefile uses -std=gnu99). Linked statically instead of via libpprzmath.so so test.sh
# needs no LD_LIBRARY_PATH. test_state_interface also links sw/airborne/state.c, as its Makefile rule says.
for t in test_pprz_math test_pprz_geodetic test_state_interface; do
  extra=""; [ "$t" = test_state_interface ] && extra="$A/state.c"
  # shellcheck disable=SC2086
  $CC -std=gnu99 -g -O0 $COVERAGE_FLAGS -I$A -Isw/include -Itests/common \
      tests/common/tap.c "tests/math/$t.c" $extra $A/math/*.c -lm -o "$OUT/$t.run"
done
