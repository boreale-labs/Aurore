# The Switch 2's toolchain: devkitPro's Switch image with ounce-devkit's
# packages (libounce, OunceVK, libkaihen) from its pacman repository, and what
# that repository does not carry, built from source at pinned commits:
# drakotools (drakodef, drakomme), drako3d (deko3d's API on the Switch 2's GPU),
# libkaihen 1.0.0 (the repository still carries an older one) and uam2 (its shader compiler, which builds Mesa's NAK backend). One image
# for every Boréale repository that builds for the Switch 2. By hand:
#   docker build -t ounce-devkit-drako3d switch2/scripts
# Built by the CI's `switch2` job (Aurore), published by `toolchain-images.yml`,
# its pins watched by `switch2-upstream.yml`.
# The ounce packages are the repository's current ones: the image is pinned by
# its digest once published, not by this file alone.
#
# Three stages: `ounce` (the base and ounce-devkit), `build` (the compilers
# and sources, thrown away) and the image itself, which takes from `build`
# only what was built: no Rust, meson, sources or -dev packages.
FROM devkitpro/devkita64:20260219@sha256:1fc388c3a0d34bd2045a6dadcb1020e069d5f876a187fd705de14b4440c00282 AS ounce

ENV DEBIAN_FRONTEND=noninteractive \
    DEVKITPRO=/opt/devkitpro \
    PATH=/opt/devkitpro/tools/bin:/opt/devkitpro/devkitA64/bin:/usr/local/bin:$PATH

RUN apt-get update && \
    apt-get install -y --no-install-recommends ca-certificates curl && \
    rm -rf /var/lib/apt/lists/*

# devkitA64 at the repository's current version, as ounce-devkit's own image
# does: programs are built with the newest compiler, and their C++ library
# must be at least as new
# pkg.devkitpro.org sometimes answers 403 to a CI runner: try again a few times
RUN for try in 1 2 3 4 5; do \
        dkp-pacman -Sy --noconfirm devkitA64 && break; \
        echo "dkp-pacman failed (try $try), waiting"; sleep $((try * 20)); \
        test $try -lt 5; \
    done && \
    aarch64-none-elf-gcc --version | head -n 1

# ounce-devkit: libounce, ouncevk, libkaihen. install.sh checks the signing
# key's fingerprint before it trusts the repository; the script is at the
# commit below
ARG OUNCE_DEVKIT_COMMIT=707bcc9f2ce4042bd34eff03b6d3f7eb2670aa2b
RUN curl -fsSL -o /tmp/install.sh \
        https://raw.githubusercontent.com/ouncebrew/ounce-devkit/${OUNCE_DEVKIT_COMMIT}/install.sh && \
    for try in 1 2 3 4 5; do \
        sh /tmp/install.sh && break; \
        echo "install.sh failed (try $try), waiting"; sleep $((try * 20)); \
        test $try -lt 5; \
    done && \
    rm /tmp/install.sh

FROM ounce AS build
ENV PATH=/opt/venv/bin:$PATH

# What the three builds need: a compiler for the host tools, bison and flex
# for drakotools, libraries for uam2 (Mesa's NAK), libclang for bindgen
RUN apt-get update && \
    apt-get install -y --no-install-recommends \
        git make ninja-build pkg-config bison flex \
        python3 python3-venv python3-dev gcc g++ libclang-dev \
        zlib1g-dev libzstd-dev libdrm-dev libexpat1-dev spirv-tools spirv-headers && \
    rm -rf /var/lib/apt/lists/*

# meson 1.7 or later (Debian's is older) and Mesa's Python modules, in a venv
RUN python3 -m venv /opt/venv && \
    /opt/venv/bin/pip install --no-cache-dir meson==1.9.1 mako==1.3.10 pyyaml==6.0.3 packaging==25.0

# drakotools: drako3d's build needs `drakodef` and `drakomme` on the PATH
ARG DRAKOTOOLS_COMMIT=6569f54518b6cea88ef59c1b9486b3d163d31313
RUN set -e && \
    git clone -q https://github.com/ouncebrew/drakotools /tmp/drakotools && \
    git -C /tmp/drakotools checkout -q ${DRAKOTOOLS_COMMIT} && \
    meson setup /tmp/drakotools/build /tmp/drakotools --prefix=/usr/local && \
    ninja -C /tmp/drakotools/build install && \
    command -v drakodef drakomme && \
    rm -rf /tmp/drakotools

# drako3d 0.5.1: installs into $DEVKITPRO/libounce
ARG DRAKO3D_COMMIT=7ee3311e7ae37d00ce0a40429d74455b90400a3a
RUN set -e && \
    git clone -q https://github.com/ouncebrew/drako3d /tmp/drako3d && \
    git -C /tmp/drako3d checkout -q ${DRAKO3D_COMMIT} && \
    . $DEVKITPRO/switch2vars.sh && \
    make -C /tmp/drako3d -j"$(nproc)" && \
    make -C /tmp/drako3d install && \
    ls $DEVKITPRO/libounce/lib | grep -i drako3d && \
    rm -rf /tmp/drako3d

# libkaihen at kaiHEN 1.0.0, installed over the repository's 20261201.1:
# plugins built with an older one run on one core, and 1.0.0's headers are what
# plugins written for it need. To drop once the repository has 1.0.0 or later
# (dkp-pacman goes on naming the older version meanwhile).
# The patch lets a plugin start under a kaiHEN newer than 1.0.0: its HEN hands a
# plugin a third handle (plugin runtime 3, on kaiHEN's main since 2026-12-30),
# which 1.0.0's runtime refuses. To drop once the libkaihen used here takes both
# two and three handles (kaiHEN's pull request 108) and runs on 1.0.0.
COPY libkaihen-newer-hen.patch /tmp/
ARG KAIHEN_COMMIT=fc233a0618d8b3b5e1fbdfd3e2056612798c0f17
RUN set -e && \
    git clone -q https://github.com/ouncebrew/kaihen /tmp/kaihen && \
    git -C /tmp/kaihen checkout -q ${KAIHEN_COMMIT} && \
    git -C /tmp/kaihen apply /tmp/libkaihen-newer-hen.patch && \
    make -C /tmp/kaihen/libkaihen -j"$(nproc)" install && \
    rm -rf /tmp/kaihen /tmp/libkaihen-newer-hen.patch

# uam2, the shader compiler, a host tool: Rust (rustc, bindgen, cbindgen) is
# installed for this step alone; meson fetches Mesa 26.3.0 (its subproject
# wrap checks the archive's hash) and the first build compiles its shader
# compiler, which takes several minutes
ARG RUST_VERSION=1.92.0
ARG UAM2_COMMIT=57adc81037550ed5c03bf31610fcfe2cc5db74f6
RUN set -e && \
    export RUSTUP_HOME=/tmp/rustup CARGO_HOME=/tmp/cargo && \
    export PATH=/tmp/cargo/bin:$PATH && \
    curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal --default-toolchain ${RUST_VERSION} && \
    cargo install --locked bindgen-cli@0.72.1 cbindgen@0.29.2 && \
    git clone -q https://github.com/ouncebrew/uam2 /tmp/uam2 && \
    git -C /tmp/uam2 checkout -q ${UAM2_COMMIT} && \
    meson setup /tmp/uam2/build /tmp/uam2 && \
    ninja -C /tmp/uam2/build && \
    install -D -m 0755 /tmp/uam2/build/source/uam2 $DEVKITPRO/tools/bin/uam2 && \
    uam2 --version && \
    rm -rf /tmp/uam2 /tmp/rustup /tmp/cargo

# The image: the base with ounce-devkit, what the build stage built, and the
# libraries uam2 loads. git and make are for the builds that run in it.
FROM ounce
RUN apt-get update && \
    apt-get install -y --no-install-recommends git make ninja-build \
        zlib1g libzstd1 libdrm2 libexpat1 spirv-tools && \
    rm -rf /var/lib/apt/lists/*
COPY --from=build /usr/local/bin/drakodef /usr/local/bin/drakomme /usr/local/bin/
COPY --from=build /opt/devkitpro/libounce /opt/devkitpro/libounce
COPY --from=build /opt/devkitpro/portlibs/switch2 /opt/devkitpro/portlibs/switch2
COPY --from=build /opt/devkitpro/tools/bin/uam2 /opt/devkitpro/tools/bin/uam2

# What the image carries, in the build log
RUN dkp-pacman -Q libounce ouncevk libkaihen devkitA64 && \
    ls $DEVKITPRO/libounce/cmake/Switch2.cmake $DEVKITPRO/libounce/lib/*drako3d* && \
    grep -q "define HEN_PROTOCOL_VERSION 15" $DEVKITPRO/portlibs/switch2/include/kaihen/protocol.h && \
    uam2 --version && command -v drakodef drakomme

WORKDIR /src
