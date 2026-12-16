# syntax=docker/dockerfile:1.7
#
# WIP standalone commit image for the ROS-dependent autoware_universe targets (SPEC §6.1: the
# project cannot build on the org Debian base because ROS 2 jazzy and autoware_core are only
# packaged for Ubuntu 24.04). Replicates the base contract: clang + libFuzzer/sanitizer runtimes,
# the agent/mayhem/sandbox identities, and the build-contract ENV. Modelled on savantenvs/navigation2.
FROM ros:jazzy@sha256:c7f97b40c5f31c00622bad14535a1fda6cc4d650f3c4c1b21e898cb68e68f75c

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

USER root
RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -yq --no-install-recommends \
      clang-19 libclang-rt-19-dev lld-19 \
      libyaml-cpp-dev nlohmann-json3-dev libeigen3-dev libboost-dev libgtest-dev libgmock-dev \
      ros-jazzy-autoware-motion-utils ros-jazzy-autoware-utils ros-jazzy-autoware-vehicle-info-utils \
      ros-jazzy-autoware-planning-msgs ros-jazzy-autoware-perception-msgs \
      ros-jazzy-autoware-internal-planning-msgs ros-jazzy-autoware-internal-debug-msgs \
      ros-jazzy-autoware-route-handler ros-jazzy-autoware-lanelet2-utils ros-jazzy-autoware-lanelet2-extension \
      ros-jazzy-autoware-test-utils ros-jazzy-autoware-trajectory ros-jazzy-autoware-planning-factor-interface \
      ros-jazzy-grid-map-core ros-jazzy-grid-map-ros ros-jazzy-grid-map-cv \
      ros-jazzy-pcl-ros ros-jazzy-pcl-conversions \
      ros-jazzy-tf2-ros ros-jazzy-tf2-geometry-msgs ros-jazzy-tf2-eigen \
      ros-jazzy-nav-msgs ros-jazzy-diagnostic-msgs ros-jazzy-unique-identifier-msgs \
 && ln -sf /usr/bin/clang-19 /usr/local/bin/clang && ln -sf /usr/bin/clang++-19 /usr/local/bin/clang++ \
 && rm -rf /var/lib/apt/lists/*

# Identities (SPEC §4): agent 1000, mayhem 2000, sandbox 10000; ros:jazzy ships an `ubuntu` user at 1000.
RUN (userdel -r ubuntu 2>/dev/null || true) && (groupdel ubuntu 2>/dev/null || true) \
 && groupadd -g 1000 agent && useradd -m -u 1000 -g 1000 -s /bin/bash agent \
 && groupadd -g 2000 mayhem && useradd -m -u 2000 -g 2000 -s /bin/bash mayhem \
 && groupadd -g 10000 sandbox && useradd -M -u 10000 -g 10000 -s /usr/sbin/nologin sandbox \
 && mkdir -p /mayhem /opt/toolchains && chown 2000:2000 /mayhem

ENV CC=clang CXX=clang++ \
    LIB_FUZZING_ENGINE=-fsanitize=fuzzer \
    SANITIZER_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" \
    DEBUG_FLAGS="-g -gdwarf-3" \
    STANDALONE_FUZZ_MAIN=/mayhem/mayhem/ros/StandaloneFuzzTargetMain.c \
    SRC=/mayhem \
    ROS_DISTRO=jazzy ROS_VERSION=2 ROS_PYTHON_VERSION=3 \
    AMENT_PREFIX_PATH=/opt/ros/jazzy \
    LD_LIBRARY_PATH=/opt/ros/jazzy/lib/x86_64-linux-gnu:/opt/ros/jazzy/lib \
    PATH=/opt/ros/jazzy/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
ENTRYPOINT []

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem
RUN bash mayhem/ros/build.sh

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"
USER mayhem
WORKDIR /mayhem
CMD ["bash"]
