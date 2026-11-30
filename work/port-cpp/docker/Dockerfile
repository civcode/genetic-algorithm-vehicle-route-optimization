# C++ toolchain image for the VRP port.
#
# Policy (work/port-to-cpp-concept.md §16.1): nothing C++ is installed on the host. Every compile,
# test, benchmark and debug session happens in an image built from this file.
#
# Pinning strategy:
#   * package series are pinned explicitly (g++-13 / cmake / ninja / gdb / valgrind / ccache),
#   * the resulting image is pinned by digest in docker/images.lock.json, so CI numbers are
#     attributable to one toolchain build,
#   * third-party C++ libraries are NOT installed here: they arrive through CMake FetchContent
#     (docker/deps-manifest.json + docker/deps/*.tar.gz mounted at /work/docker/deps).
ARG BASE_IMAGE=ubuntu:24.04
FROM ${BASE_IMAGE}

# Re-declared after FROM so the tag survives into the recorded toolchain report.
ARG BASE_IMAGE=ubuntu:24.04

ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      g++-13 gcc-13 libc6-dev make pkg-config \
      cmake ninja-build \
      gdb valgrind \
      ccache \
      libasan8 libubsan1 liblsan0 \
      ca-certificates \
 && rm -rf /var/lib/apt/lists/*

# Containers run as the host user (user: "1000:1000" in compose.yaml) so files written into
# build-*/, results/ and figures/ are host-owned, and HOME exists for ccache/CMake state.
# ubuntu:24.04 already ships uid/gid 1000 (user "ubuntu"), so create the identity only when the
# base image does not provide it. HOME is forced to a known writable directory so ccache and CMake
# state never depend on how the numeric user was resolved.
RUN set -eux; \
    if ! getent group 1000 >/dev/null 2>&1; then groupadd --gid 1000 vrp; fi; \
    if ! getent passwd 1000 >/dev/null 2>&1; then useradd --uid 1000 --gid 1000 --shell /bin/bash vrp; fi; \
    mkdir -p /opt/vrp-home /opt/vrp-deps /opt/ccache /ci/build /ci/results; \
    chown -R 1000:1000 /opt/vrp-home /opt/vrp-deps /opt/ccache /ci

# Record the resolved toolchain in the image so any run can report what produced its numbers.
RUN { \
      echo "vrp-cpp toolchain image"; \
      echo "base=${BASE_IMAGE}"; \
      echo "c++ $(g++-13 --version | head -1)"; \
      echo "cc $(gcc-13 --version | head -1)"; \
      echo "cmake $(cmake --version | head -1)"; \
      echo "ninja $(ninja --version)"; \
      echo "gdb $(gdb --version | head -1)"; \
      echo "valgrind $(valgrind --version)"; \
      echo "ccache $(ccache --version | head -1)"; \
      dpkg-query -W -f='${Package} ${Version}\n' g++-13 cmake ninja-build gdb valgrind ccache libasan8 libubsan1; \
    } > /opt/toolchain.txt \
 && cat /opt/toolchain.txt

ENV HOME=/opt/vrp-home \
    CC=gcc-13 \
    CXX=g++-13 \
    CMAKE_GENERATOR=Ninja \
    CCACHE_DIR=/opt/ccache \
    CCACHE_MAXSIZE=2Gi \
    CCACHE_BASEDIR=/work \
    VRP_DEPS_DIR=/opt/vrp-deps

WORKDIR /work
CMD ["bash"]
