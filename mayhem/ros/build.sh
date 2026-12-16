#!/usr/bin/env bash
# WIP: build the ROS-dependent targets against ROS 2 jazzy + autoware_core from apt (mayhem/ros/Dockerfile).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
cd "$SRC"
ROS=/opt/ros/jazzy
ROS_INC="-isystem $ROS/include"
for d in "$ROS"/include/*/; do ROS_INC="$ROS_INC -isystem $d"; done
ROS_INC="$ROS_INC -isystem /usr/include/eigen3"
OUT="$SRC/mayhem/build/ros"
mkdir -p "$OUT"
FUZZ_FLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link"

PE=evaluator/autoware_planning_evaluator
PE_SRCS="$PE/src/metrics_calculator.cpp $PE/src/metrics/deviation_metrics.cpp $PE/src/metrics/metrics_utils.cpp
  $PE/src/metrics/stability_metrics.cpp $PE/src/metrics/trajectory_metrics.cpp"
objs=""
for s in $PE_SRCS; do
  o="$OUT/$(echo "$s" | tr '/' '_' | sed 's/\.cpp$//').o"
  # shellcheck disable=SC2086
  $CXX -std=c++17 $FUZZ_FLAGS -I"$SRC/$PE/include" $ROS_INC -c "$SRC/$s" -o "$o" &
  objs="$objs $o"
done
wait
# shellcheck disable=SC2086
$CXX -std=c++17 $FUZZ_FLAGS -I"$SRC/$PE/include" $ROS_INC -c mayhem/ros/harnesses/fuzz_planning_metrics.cpp \
  -o "$OUT/fuzz_planning_metrics.o"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"
LIBS="-L$ROS/lib -L$ROS/lib/x86_64-linux-gnu -Wl,-rpath,$ROS/lib -Wl,-rpath,$ROS/lib/x86_64-linux-gnu
  -lautoware_motion_utils -lautoware_utils_geometry -lvehicle_info_utils -lautoware_interpolation
  -lrclcpp -lrcutils -lrcl -lrmw -lrosidl_runtime_c -lrosidl_typesupport_cpp -ltf2"
# shellcheck disable=SC2086
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/fuzz_planning_metrics.o" $objs "$OUT/lsan_off.o" \
  $LIBS -o "$SRC/fuzz_planning_metrics"
# shellcheck disable=SC2086
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/standalone_main.o" "$OUT/fuzz_planning_metrics.o" $objs "$OUT/lsan_off.o" \
  $LIBS -o "$SRC/fuzz_planning_metrics-standalone"
echo "built /mayhem/fuzz_planning_metrics"
