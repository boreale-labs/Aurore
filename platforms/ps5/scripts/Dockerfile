# The PS5's toolchain: LLVM 23's clang and lld, ps5-payload-dev's SDK (sysroot,
# stubs of the console's libraries, `prospero-*` wrappers), LLVM's runtimes
# rebuilt from the compiler's own release (so C++23's library, with exceptions,
# RTTI and threads), and the boilerplate's converter and clean-room libc.prx,
# which turn an executable into a title folder. Everything is pinned in
# toolchain.env (releases by digest, repositories by commit). The CI's `ps5` job
# builds it; by hand:
#   docker build -t aurore-ps5 platforms/ps5/scripts
#   docker run --rm -v $(pwd):/src aurore-ps5 "cmake -S platforms/ps5/demo -B build ..."  (docs/platforms.md)
# The image is published as ghcr.io/boreale-labs/aurore-ps5 by toolchain-images.yml.
# It holds GPL-3.0 parts (the SDK, the converter): what it builds is GPL-3.0.

ARG UBUNTU=ubuntu:24.04@sha256:fe81560990fae86dc4743202b2cb4d3df98d0bcf949173cecef15ce1127ef852

# ---- the host tools, and LLVM's sources
FROM ${UBUNTU} AS llvm
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && \
    apt-get install -y --no-install-recommends ca-certificates curl xz-utils && \
    rm -rf /var/lib/apt/lists/*
COPY toolchain.env install-llvm.sh /scripts/
RUN bash /scripts/install-llvm.sh /opt/llvm /opt/llvm-src

# ---- the SDK, the runtimes and the title tools, built with those
# gcc: clang links the host tools (zlib's configure, the converter) with its crt files and libgcc
FROM ${UBUNTU} AS build
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && \
    apt-get install -y --no-install-recommends ca-certificates curl git patch make cmake ninja-build \
        python3 xz-utils wget unzip gcc libc6-dev libstdc++-13-dev zlib1g && \
    rm -rf /var/lib/apt/lists/*
COPY --from=llvm /opt/llvm /opt/llvm
COPY --from=llvm /opt/llvm-src /opt/llvm-src
COPY toolchain.env fetch-commit.sh build-sdk.sh build-runtimes.sh build-title-tools.sh libcxx-ps5.patch /scripts/
ENV PATH=/opt/llvm/bin:$PATH LLVM_CONFIG=/opt/llvm/bin/llvm-config
RUN bash /scripts/build-sdk.sh /opt/ps5-payload-sdk
RUN bash /scripts/build-runtimes.sh /opt/llvm-src /opt/ps5-payload-sdk
RUN bash /scripts/build-title-tools.sh /opt/ps5-title

# ---- what stays: no sources, no build trees
FROM ${UBUNTU}
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && \
    apt-get install -y --no-install-recommends ca-certificates git make cmake ninja-build python3 \
        libstdc++-13-dev zlib1g && \
    rm -rf /var/lib/apt/lists/*
COPY --from=llvm /opt/llvm /opt/llvm
COPY --from=build /opt/ps5-payload-sdk /opt/ps5-payload-sdk
COPY --from=build /opt/ps5-title /opt/ps5-title
ENV LLVM_CONFIG=/opt/llvm/bin/llvm-config \
    PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk \
    PS5_TITLE_TOOLS=/opt/ps5-title \
    PATH=/opt/llvm/bin:/opt/ps5-payload-sdk/bin:$PATH
LABEL org.opencontainers.image.source="https://github.com/boreale-labs/aurore" \
      org.opencontainers.image.description="Aurore's PS5 toolchain (C++23, title folder). Never run on a console." \
      org.opencontainers.image.licenses="GPL-3.0-or-later"
RUN mkdir /src
WORKDIR /src
ENTRYPOINT ["/bin/bash", "-c"]
