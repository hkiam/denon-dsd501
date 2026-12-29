# Reproducible Microchip XC16 (PIC24 C compiler) toolchain image.
# XC16 ships x86_64 Linux binaries, so the image is linux/amd64 (emulated on
# Apple Silicon via Rosetta/QEMU). XC16 is a licensed Microchip download; this
# installs the FREE edition unattended (--mode unattended accepts the EULA; no
# PRO key is supplied, so it runs as the free compiler).
# Build:  docker build --platform linux/amd64 -t dsd501-xc16 tools/xc16/
# build.sh pins --platform too. mkconv.py runs on the HOST, not in this image.
FROM --platform=linux/amd64 ubuntu:22.04

ARG XC16_VER=2.10
ARG XC16_RUN=xc16-v${XC16_VER}-full-install-linux64-installer.run
ARG XC16_URL=https://ww1.microchip.com/downloads/aemDocuments/documents/DEV/ProductDocuments/SoftwareTools/${XC16_RUN}

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && \
    apt-get install -y --no-install-recommends \
        ca-certificates curl libc6-i386 lib32stdc++6 make && \
    rm -rf /var/lib/apt/lists/*

RUN curl -fSL "${XC16_URL}" -o /tmp/${XC16_RUN} && \
    chmod +x /tmp/${XC16_RUN} && \
    /tmp/${XC16_RUN} --mode unattended --unattendedmodeui none \
        --netservername localhost \
        --prefix /opt/microchip/xc16/v${XC16_VER} && \
    rm -f /tmp/${XC16_RUN}

ENV PATH=/opt/microchip/xc16/v${XC16_VER}/bin:${PATH}
WORKDIR /work
RUN xc16-gcc --version | head -1
