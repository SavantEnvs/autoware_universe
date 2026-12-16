#!/usr/bin/env bash
#
# mayhem/build.sh — build this repo's fuzz harness(es). EDIT per repo.
#
# Runs inside the commit image (mayhem/Dockerfile) as `mayhem` in /mayhem. The base image
# (ghcr.io/savantenvs/base) already exports the build contract — use these, don't redefine:
#   CC, CXX             stock clang / clang++
#   LIB_FUZZING_ENGINE  -fsanitize=fuzzer   (link into each harness that has a LLVMFuzzer entry)
#   SANITIZER_FLAGS     -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
#                       (ASan + UBSan, both set to HALT — so Mayhem catches memory AND UB defects)
#   DEBUG_FLAGS         -g -gdwarf-3   (DWARF debug info — always on for fuzz/standalone builds,
#                       independent of the sanitizer off-switch; DWARF version must be < 4)
#   RUST_DEBUG_FLAGS    -C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3
#                       (thread through RUSTFLAGS on every cargo-fuzz build)
#   GO_DEBUG_FLAGS      -gcflags=all=-N -l
#                       (thread through go build / go-fuzz-build so the linked ELF keeps symbols)
#   SRC                 /mayhem (the repo source)
#
# Contract: build EVERYTHING here — one runnable binary per fuzz harness, AND the project's test
# suite (so mayhem/test.sh only has to RUN it, never compile). Keep it ADDITIVE (build upstream as
# upstream documents; don't edit upstream files). IMPORTANT: build the PROJECT ITSELF with
# $SANITIZER_FLAGS and $DEBUG_FLAGS (not just the harness) so the fuzzed code is instrumented
# AND carries DWARF < 4 symbols — otherwise ASan/UBSan only see the harness, not the library
# you're trying to find bugs in, and backtraces won't resolve project source lines. Build the TEST
# suite with the project's NORMAL flags (a clean, independent build) so test.sh stays an honest
# functional oracle and won't false-fail on benign UB. Leave the test binary/runner where test.sh
# expects it.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

# Build knobs come from the ENVIRONMENT (overridable), with sane defaults — no if-statements,
# just parameter-expansion fallbacks. Default sanitizers are the base's ASan+UBSan (halting); override
# per build via the Dockerfile's `--build-arg SANITIZER_FLAGS="..."`.
# NB: SANITIZER_FLAGS uses `=` (no colon) on purpose — `=` only fills when the var is UNSET, so an
# explicit EMPTY value (`--build-arg SANITIZER_FLAGS=`) is honored and builds with NO sanitizers
# (useful when you want the program's natural crash / full backtrace, not an ASan report). The other
# knobs use `:=` (default on empty too). MAYHEM_JOBS sets build parallelism (falls back to nproc).
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
# DEBUG_FLAGS carries DWARF debug info INDEPENDENTLY of the sanitizer off-switch (so an empty
# SANITIZER_FLAGS still yields DWARF symbols). DWARF MUST be < 4 (Mayhem triage can't read >=4); clang-19's
# plain `-g` emits DWARF-5, so `-gdwarf-3` is explicit. Apply $DEBUG_FLAGS to the fuzz/harness/standalone
# builds (NOT the test/oracle build). Rust/Go carry the same intent via their language flags below.
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${RUST_DEBUG_FLAGS:=-C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3}"
: "${GO_DEBUG_FLAGS:=-gcflags=all=-N -l}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
# COVERAGE_FLAGS: empty by default → no effect on the normal oracle build. Set it via the Dockerfile's
# `--build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping"` to instrument the TEST
# build for source-coverage measurement (how much of the project the test suite actually exercises —
# a quality signal for the oracle; complements the anti-reward-hack sabotage check). APPEND it to the
# test build's compile+link flags in step 3 (NOT the fuzz build); after `test.sh` runs, merge with
# `llvm-profdata` and report with `llvm-cov`. Empty value is honored (`=`, not `:=`).
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS RUST_DEBUG_FLAGS GO_DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# autoware_interpolation (autoware_core) is an external dependency of the vehicle map loaders; the
# Dockerfile builds it from a pinned release into /opt/toolchains/deps (SPEC §6.2 item 19).
: "${AUTOWARE_CORE_DIR:=/opt/toolchains/deps/autoware_core-1.9.0}"
INTERP_INC="$AUTOWARE_CORE_DIR/src/common/autoware_interpolation/include"
INTERP_LIB="$AUTOWARE_CORE_DIR/lib/libautoware_interpolation.a"
: "${AUTOWARE_UTILS_DIR:=/opt/toolchains/deps/autoware_utils-1.9.0}"

RVC=vehicle/autoware_raw_vehicle_cmd_converter
DGA=system/autoware_diagnostic_graph_aggregator
# ROS 2 is not packaged for Debian; mayhem/shims stands in for the ROS API the fuzzed code touches
# (logging, time, message structs, package-share lookup) — see mayhem/shims/README.md.
COMMON_INC="-I$SRC/mayhem/shims"
RVC_INC="$COMMON_INC -I$SRC/$RVC/include -I$INTERP_INC"
DGA_INC="$COMMON_INC -I$SRC/$DGA/src/common"
AUU=common/autoware_universe_utils
AUU_INC="$COMMON_INC -I$SRC/$AUU/include -I$AUTOWARE_UTILS_DIR/src/autoware_utils/include"
AUU_INC="$AUU_INC -I$AUTOWARE_UTILS_DIR/src/autoware_utils_geometry/include -I/usr/include/eigen3"
AUU_SRCS="alt_geometry ear_clipping gjk_2d sat_2d"
SMR=system/autoware_system_monitor
SMR_INC="-I$SRC/$SMR/include"
SMR_LIBS="-lboost_serialization -lboost_filesystem -lfmt -pthread"
# planning_evaluator's metrics, against ROS 2 jazzy + autoware_core from the image's apt packages.
PE=evaluator/autoware_planning_evaluator
ROS=/opt/ros/jazzy
PE_INC="-I$SRC/$PE/include -isystem $ROS/include"
for d in "$ROS"/include/*/; do PE_INC="$PE_INC -isystem $d"; done
PE_INC="$PE_INC -isystem /usr/include/eigen3"
PE_SRCS="metrics_calculator metrics/deviation_metrics metrics/metrics_utils metrics/stability_metrics
  metrics/trajectory_metrics"
PE_LIBS="-L$ROS/lib -L$ROS/lib/x86_64-linux-gnu -Wl,-rpath,$ROS/lib -Wl,-rpath,$ROS/lib/x86_64-linux-gnu
  -lautoware_motion_utils -lautoware_utils_geometry -lvehicle_info_utils -lautoware_interpolation
  -lrclcpp -lrcutils -lrcl -lrmw -lrosidl_runtime_c -lrosidl_typesupport_cpp -ltf2"
RVC_SRCS="csv_loader accel_map brake_map steer_map pid vgr"
DGA_SRCS="config/entity config/errors config/loader config/substitutions config/yaml utils/logger
  graph/graph graph/units graph/nodes graph/diags graph/links graph/logic graph/levels
  logics/and logics/or logics/diag logics/const logics/remap"

OUT="$SRC/mayhem/build"   # gitignored by upstream's top-level `build/` rule
mkdir -p "$OUT/fuzz" "$OUT/test"

# compile <outdir> <flags> <include flags> <src> -> object path on stdout
compile() {
  local dir="$1" flags="$2" inc="$3" src="$4"
  local obj="$dir/$(echo "$src" | tr '/' '_' | sed 's/\.cpp$//').o"
  # shellcheck disable=SC2086
  $CXX -std=c++17 $flags $inc -c "$SRC/$src" -o "$obj"
  echo "$obj"
}
export -f compile
export SRC

# 1) The project code, instrumented (ASan+UBSan halting, SanCov for the fuzzer), DWARF 3.
FUZZ_FLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link"
build_objs() {  # <outdir> <flags> -> object lists in $outdir/{rvc,dga}.list
  local dir="$1" flags="$2"
  for s in $RVC_SRCS; do echo "$dir|$flags|$RVC_INC|$RVC/src/$s.cpp"; done > "$dir/rvc.jobs"
  for s in $DGA_SRCS; do echo "$dir|$flags|$DGA_INC|$DGA/src/common/$s.cpp"; done > "$dir/dga.jobs"
  for s in $AUU_SRCS; do echo "$dir|$flags|$AUU_INC|$AUU/src/geometry/$s.cpp"; done > "$dir/auu.jobs"
  # The reader daemons' sources; hdd_reader.cpp is a whole executable, so its main() is renamed.
  echo "$dir|$flags|$SMR_INC|$SMR/reader/traffic_reader/traffic_reader_service.cpp" > "$dir/smr.jobs"
  echo "$dir|$flags -Dmain=hdd_reader_main|$SMR_INC|$SMR/reader/hdd_reader/hdd_reader.cpp" >> "$dir/smr.jobs"
  for s in $PE_SRCS; do echo "$dir|$flags|$PE_INC|$PE/src/$s.cpp"; done > "$dir/pe.jobs"
  for l in rvc dga auu smr pe; do
    tr '\n' '\0' < "$dir/$l.jobs" | xargs -0 -P"$MAYHEM_JOBS" -I{} bash -c \
      'IFS="|" read -r d f i s <<< "$1"; compile "$d" "$f" "$i" "$s"' _ {} > "$dir/$l.list"
  done
}
build_objs "$OUT/fuzz" "$FUZZ_FLAGS"

# 2) Harnesses: libFuzzer binary + standalone reproducer each, LSan off (SPEC §6.2 item 15).
# shellcheck disable=SC2086
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OUT/fuzz/lsan_off.o"
# shellcheck disable=SC2086
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/fuzz/standalone_main.o"
link_harness() {  # <name> <include flags> <object list> <extra libs>
  local name="$1" inc="$2" objs="$3" libs="$4"
  # shellcheck disable=SC2086
  $CXX -std=c++17 $FUZZ_FLAGS $inc -c "$SRC/mayhem/harnesses/$name.cpp" -o "$OUT/fuzz/$name.o"
  # shellcheck disable=SC2086
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/fuzz/$name.o" $objs \
    "$OUT/fuzz/lsan_off.o" $libs -o "$SRC/$name"
  # shellcheck disable=SC2086
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/fuzz/standalone_main.o" "$OUT/fuzz/$name.o" $objs \
    "$OUT/fuzz/lsan_off.o" $libs -o "$SRC/$name-standalone"
}
link_harness fuzz_vehicle_cmd_map "$RVC_INC" "$(cat "$OUT/fuzz/rvc.list")" "$INTERP_LIB"
link_harness fuzz_diag_graph_config "$DGA_INC" "$(cat "$OUT/fuzz/dga.list")" "-lyaml-cpp"
link_harness fuzz_polygon_geometry "$AUU_INC" "$(cat "$OUT/fuzz/auu.list")" ""
link_harness fuzz_system_monitor_reader "$SMR_INC" "$(cat "$OUT/fuzz/smr.list")" "$SMR_LIBS"
link_harness fuzz_planning_metrics "$PE_INC" "$(cat "$OUT/fuzz/pe.list")" "$PE_LIBS"

# 3) Upstream's own gtest suites for both packages, with normal flags (no sanitizers), for test.sh.
TEST_FLAGS="-O1 $COVERAGE_FLAGS"
build_objs "$OUT/test" "$TEST_FLAGS"   # (auu/smr/pe objects are unused by the suites; cheap)
# shellcheck disable=SC2086
$CXX -std=c++17 $TEST_FLAGS $RVC_INC "$SRC/$RVC/test/test_autoware_raw_vehicle_cmd_converter.cpp" \
  $(cat "$OUT/test/rvc.list") "$INTERP_LIB" -lgtest -lgtest_main -pthread \
  -o "$OUT/test/test_autoware_raw_vehicle_cmd_converter"
DGA_TESTS=""
for t in test_graph_load test_logics test_levels test_remove test_others tests/utils tests/timeline; do
  DGA_TESTS="$DGA_TESTS $SRC/$DGA/test/src/$t.cpp"
done
# shellcheck disable=SC2086
$CXX -std=c++17 $TEST_FLAGS $DGA_INC -I"$SRC/$DGA/test/src" \
  -DTEST_RESOURCE_PATH="\"$SRC/$DGA/test/files\"" $DGA_TESTS $(cat "$OUT/test/dga.list") \
  -lyaml-cpp -lgmock -lgtest -lgtest_main -pthread -o "$OUT/test/gtest_autoware_diagnostic_graph_aggregator"

echo "built: /mayhem/fuzz_vehicle_cmd_map /mayhem/fuzz_diag_graph_config /mayhem/fuzz_polygon_geometry /mayhem/fuzz_system_monitor_reader /mayhem/fuzz_planning_metrics (+ -standalone), test suites in $OUT/test"
