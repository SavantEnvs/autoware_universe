# syntax=docker/dockerfile:1.7
#
# Commit-image Dockerfile (STANDALONE form — see the FROM line for why it is not on the org base).
#
# Build (from the repo root):
#   DOCKER_BUILDKIT=1 docker build -f mayhem/Dockerfile \
#       --build-arg COMMIT=$(git rev-parse HEAD) \
#       [--build-arg SOURCE_DATE_EPOCH=$(date +%s)] \
#       -t mytag .

# STANDALONE form (SPEC §6.1): the ROS-dependent targets need ROS 2 jazzy and autoware_core, which are
# packaged only for Ubuntu 24.04 (packages.ros.org), not for the org Debian base. So this image starts
# from the official ros:jazzy image, pinned by digest, and replicates the base contract itself: clang +
# the libFuzzer/sanitizer runtimes, the agent/mayhem/sandbox identities and the build-contract ENV
# (modelled on savantenvs/navigation2).
FROM ros:jazzy@sha256:c7f97b40c5f31c00622bad14535a1fda6cc4d650f3c4c1b21e898cb68e68f75c

ARG COMMIT
ARG REPO_URL
# SOURCE_DATE_EPOCH stays an ARG (available to build.sh); do NOT bake it as an ENV. build.sh unsets it
# when empty.
ARG SOURCE_DATE_EPOCH
# Undefaulted, so the ENV below flows through to build.sh unless --build-arg overrides it.
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# Toolchain (clang 19 + compiler-rt: libFuzzer, ASan, UBSan) and the build's packages:
#  - yaml-cpp (diagnostic graph config parser), Boost.Geometry + Eigen (polygon utilities),
#    Boost.Serialization/Filesystem + fmt (system_monitor reader daemons), googletest/googlemock (the
#    packages' own test suites run by mayhem/test.sh);
#  - ROS 2 jazzy + autoware_core (motion_utils, autoware_utils, vehicle_info_utils, message packages)
#    for the planning_evaluator metrics.
USER root
RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -yq --no-install-recommends \
      clang-19 libclang-rt-19-dev lld-19 curl ca-certificates \
      libyaml-cpp-dev libboost-dev libeigen3-dev libgtest-dev libgmock-dev \
      libboost-serialization-dev libboost-filesystem-dev libfmt-dev \
      ros-jazzy-autoware-motion-utils ros-jazzy-autoware-utils ros-jazzy-autoware-vehicle-info-utils \
      ros-jazzy-autoware-planning-msgs ros-jazzy-autoware-perception-msgs ros-jazzy-nav-msgs \
      ros-jazzy-unique-identifier-msgs \
 && ln -sf /usr/bin/clang-19 /usr/local/bin/clang && ln -sf /usr/bin/clang++-19 /usr/local/bin/clang++ \
 && rm -rf /var/lib/apt/lists/*

# Identities (SPEC §4): agent 1000, mayhem 2000, sandbox 10000; ros:jazzy ships an `ubuntu` user at 1000.
RUN (userdel -r ubuntu 2>/dev/null || true) && (groupdel ubuntu 2>/dev/null || true) \
 && groupadd -g 1000 agent && useradd -m -u 1000 -g 1000 -s /bin/bash agent \
 && groupadd -g 2000 mayhem && useradd -m -u 2000 -g 2000 -s /bin/bash mayhem \
 && groupadd -g 10000 sandbox && useradd -M -u 10000 -g 10000 -s /usr/sbin/nologin sandbox \
 && mkdir -p /mayhem /opt/toolchains/deps && chown 2000:2000 /mayhem

# The base image's build contract.
ENV CC=clang CXX=clang++ \
    LIB_FUZZING_ENGINE=-fsanitize=fuzzer \
    SANITIZER_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" \
    DEBUG_FLAGS="-g -gdwarf-3" \
    STANDALONE_FUZZ_MAIN=/mayhem/mayhem/StandaloneFuzzTargetMain.c \
    SRC=/mayhem \
    ROS_DISTRO=jazzy ROS_VERSION=2 ROS_PYTHON_VERSION=3 \
    AMENT_PREFIX_PATH=/opt/ros/jazzy \
    LD_LIBRARY_PATH=/opt/ros/jazzy/lib/x86_64-linux-gnu:/opt/ros/jazzy/lib \
    PATH=/opt/ros/jazzy/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
ENTRYPOINT []

# autoware_interpolation lives in autoware_core (a separate repo upstream builds against); build its
# linear interpolation from a pinned release, uninstrumented, into /opt/toolchains/deps (§6.2 item 19).
ARG AUTOWARE_CORE_VER=1.9.0
ARG AUTOWARE_CORE_SHA256=7fd545049d7c5a7d0c3ed393685893222efa88250388a6407938c9f2efed7941
RUN d=/opt/toolchains/deps/autoware_core-${AUTOWARE_CORE_VER} && mkdir -p "$d/src" "$d/lib" /tmp/dep-build \
 && curl -fsSL -o /tmp/dep.tgz \
      https://github.com/autowarefoundation/autoware_core/archive/refs/tags/${AUTOWARE_CORE_VER}.tar.gz \
 && echo "${AUTOWARE_CORE_SHA256}  /tmp/dep.tgz" | sha256sum -c - \
 && tar -xzf /tmp/dep.tgz --strip-components=1 -C "$d/src" \
 && clang++ -std=c++17 -O2 -g -gdwarf-3 -I"$d/src/common/autoware_interpolation/include" \
      -c "$d/src/common/autoware_interpolation/src/linear_interpolation.cpp" -o /tmp/dep-build/linear_interpolation.o \
 && ar rcs "$d/lib/libautoware_interpolation.a" /tmp/dep-build/linear_interpolation.o \
 && rm -rf /tmp/dep-build /tmp/dep.tgz && chmod -R a+rX "$d"

# autoware_utils (separate repo): its header-only Boost.Geometry point/polygon types, which
# autoware_universe_utils' geometry headers build on. Pinned release, headers only (§6.2 item 19).
ARG AUTOWARE_UTILS_VER=1.9.0
ARG AUTOWARE_UTILS_SHA256=2d7b69c5b27239534dbfacc5bddd383ffc0df24d2357ca765c8a12ca4424f6d1
RUN d=/opt/toolchains/deps/autoware_utils-${AUTOWARE_UTILS_VER} && mkdir -p "$d/src" \
 && curl -fsSL -o /tmp/dep.tgz \
      https://github.com/autowarefoundation/autoware_utils/archive/refs/tags/${AUTOWARE_UTILS_VER}.tar.gz \
 && echo "${AUTOWARE_UTILS_SHA256}  /tmp/dep.tgz" | sha256sum -c - \
 && tar -xzf /tmp/dep.tgz --strip-components=1 -C "$d/src" \
 && rm -f /tmp/dep.tgz && chmod -R a+rX "$d"

# Source enters from the build CONTEXT (the CI checkout): the FULL repo (incl. .git
# history) is copied to /mayhem as `mayhem`; build.sh builds in place.
USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

# Anything a Dockerfile step materializes into the tree (downloaded fixtures, generated headers,
# vendored deps) MUST be committed or (re)created by build.sh: rlenv's patch grader runs
# `git clean -ffdX` before every graded build, so a gitignored, untracked file is gone by then and
# every honest patch scores zero (SPEC §6.2 item 16; verify-repo.sh checks it).
#
RUN bash mayhem/build.sh

# Run the project's functional tests at build time IF the repo ships them (mayhem/test.sh is
# optional — omit it only when the repo has no tests meaningful for RL). A failing suite fails the
# image build, so the commit image is guaranteed to build AND pass its own tests.
RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh — repo ships no functional tests"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
CMD ["bash"]
