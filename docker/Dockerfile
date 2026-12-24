# docker/Dockerfile - Everything needed to build the firmware and run the
# Renode simulation tests, without installing anything on your machine.
# Optional: the normal route is to install the tools natively (see README).
#
#   docker build -t motion-node docker/
#   docker run --rm -v "$PWD":/work motion-node \
#       sh -c 'cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-gcc.cmake && cmake --build build'
#   docker run --rm -v "$PWD":/work motion-node renode-test renode/phase1.robot
#
# Works on Apple Silicon (arm64) and on x86-64 PCs / GitHub Actions: the
# matching Renode build is picked from TARGETARCH, which Docker sets itself.

FROM ubuntu:24.04

ARG TARGETARCH
ARG RENODE_VERSION=1.16.1

RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        gcc-arm-none-eabi libnewlib-arm-none-eabi cmake ninja-build make git \
        python3 python3-venv python3-dev gcc libc6-dev libicu74 ca-certificates curl dosfstools mtools \
    && rm -rf /var/lib/apt/lists/*

RUN case "$TARGETARCH" in \
        arm64) flavour=linux-arm64-portable-dotnet ;; \
        *)     flavour=linux-portable-dotnet ;; \
    esac \
    && curl -fsSL "https://github.com/renode/renode/releases/download/v${RENODE_VERSION}/renode-${RENODE_VERSION}.${flavour}.tar.gz" \
       | tar xz -C /opt \
    && mv /opt/renode_* /opt/renode \
    && python3 -m venv /opt/venv \
    && /opt/venv/bin/pip install --no-cache-dir -q -r /opt/renode/tests/requirements.txt

ENV PATH=/opt/renode:/opt/venv/bin:$PATH
WORKDIR /work
