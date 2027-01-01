# The Switch's toolchain at devkitA64 r31 (GCC 16.2, binutils 2.47), which
# devkitPro publishes as pacman packages but not yet as a Docker image (the
# latest one still holds r29.2, GCC 15.2): that image with r31's packages and
# the current switch-cmake installed over it, each checked against the SHA-256
# it had when pinned (SHA256SUMS). libnx and the portlibs stay those of the
# pinned image, which are the repository's current ones. The published image
# keeps the name it got with r30: a new name would start private. By hand:
#   docker build -t aurore-devkita64-r30 switch/scripts
# Built by the CI's `switch (gcc 16)` job.
FROM devkitpro/devkita64:20260219@sha256:1fc388c3a0d34bd2045a6dadcb1020e069d5f876a187fd705de14b4440c00282

# ccache for the CI's builds
RUN apt-get update && \
    apt-get install -y --no-install-recommends ccache && \
    rm -rf /var/lib/apt/lists/*

# The packages from devkitPro's repository, through dkp-pacman (which
# checks devkitPro's signatures; pkg.devkitpro.org serves pacman, not curl),
# then each checked against the SHA-256 it had when pinned: a newer build
# fails here, and moving to it is a change of this file
COPY SHA256SUMS /tmp/toolchain/SHA256SUMS
RUN set -e && \
    cd /tmp/toolchain && \
    { for try in 1 2 3 4 5; do dkp-pacman -Sy && break; echo "dkp-pacman failed (try $try), waiting"; sleep $((try * 20)); test $try -lt 5; done; } && \
    dkp-pacman -Sw --noconfirm --cachedir /tmp/toolchain devkitA64 devkita64-gcc devkita64-binutils devkita64-newlib switch-cmake && \
    sha256sum *.pkg.tar.zst && \
    sha256sum -c SHA256SUMS && \
    test "$(ls *.pkg.tar.zst | wc -l)" = "$(wc -l < SHA256SUMS)" && \
    dkp-pacman -U --noconfirm $(cut -d' ' -f3 SHA256SUMS) && \
    cd / && rm -rf /tmp/toolchain && \
    /opt/devkitpro/devkitA64/bin/aarch64-none-elf-gcc --version | head -1
