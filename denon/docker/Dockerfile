# Pinned Renode 1.17.0 (zd1's version, cli.py RENODE_VERSION) for the Denon emulator, self-contained.
#   docker build -t renode-denon:1.17.0 denon/docker            # arm64 host (Apple Silicon)
#   docker build -t renode-denon:1.17.0 --build-arg ARCH=linux-portable denon/docker   # x86_64 host
FROM debian:bookworm-slim
ARG RENODE_VERSION=1.17.0
ARG ARCH=linux-arm64-portable
RUN apt-get update && apt-get install -y --no-install-recommends \
      python3 libicu72 libssl3 ca-certificates curl \
    && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL -o /tmp/renode.tar.gz \
      "https://github.com/renode/renode/releases/download/v${RENODE_VERSION}/renode-${RENODE_VERSION}.${ARCH}.tar.gz" \
    && tar xzf /tmp/renode.tar.gz -C /opt && rm /tmp/renode.tar.gz \
    && ln -sf "$(find /opt -maxdepth 2 -name renode -type f | head -1)" /usr/local/bin/renode
ENV DOTNET_TieredPGO=0
WORKDIR /work
