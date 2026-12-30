# syntax=docker/dockerfile:1.10
# The toolchains of every supported language, for the language bindings against the real engine. The bindings workflow
# (.github/workflows/bindings.yml) runs scripts/gha-build/bindings.sh in it, on a GitHub-hosted runner. The examples and the
# documentation's programs run in it too.
FROM ubuntu:24.04 AS toolchain
# The cargo runner's packages (docker/cargo.Dockerfile: the engine's C++ and the libraries it links), Python for the
# Python package and the suite's checker (with its headers, for the package's compiled module), unzip for Bun's release archive.
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
      libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev curl ca-certificates git \
      libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev python3 python3-dev python3-pip unzip \
      libclang-rt-20-dev llvm-20 \
      golang-go dotnet-sdk-8.0 nodejs \
      binutils libcurl4-openssl-dev libedit2 libsqlite3-0 libncurses-dev tzdata \
 && rm -rf /var/lib/apt/lists/*
# Swift (the language packages are tested against its 5.x language mode, which this compiler also builds).
ARG SWIFT_VERSION=6.0.3
RUN curl -fsSL https://download.swift.org/swift-${SWIFT_VERSION}-release/ubuntu2404/swift-${SWIFT_VERSION}-RELEASE/swift-${SWIFT_VERSION}-RELEASE-ubuntu24.04.tar.gz \
    | tar xz -C /opt && mv /opt/swift-${SWIFT_VERSION}-RELEASE-ubuntu24.04 /opt/swift
ENV PATH=/opt/swift/usr/bin:$PATH DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
RUN curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal
ENV PATH=/root/.cargo/bin:/root/.bun/bin:$PATH
ARG SCCACHE_VERSION=v0.21.0
RUN curl -fsSL https://github.com/mozilla/sccache/releases/download/${SCCACHE_VERSION}/sccache-${SCCACHE_VERSION}-x86_64-unknown-linux-musl.tar.gz | tar xz -C /tmp \
 && mv /tmp/sccache-*/sccache /usr/local/bin/ && rm -rf /tmp/sccache-*
ARG BUN_VERSION=1.1.38
RUN curl -fsSL -o /tmp/bun.zip https://github.com/oven-sh/bun/releases/download/bun-v${BUN_VERSION}/bun-linux-x64.zip \
 && unzip -q /tmp/bun.zip -d /tmp && mkdir -p /root/.bun/bin && mv /tmp/bun-linux-x64/bun /root/.bun/bin/ && rm -rf /tmp/bun*
# The checkers of the TypeScript types and the Python type stubs (bindings/types/check.sh).
ARG TYPESCRIPT_VERSION=5.9.3
ARG MYPY_VERSION=1.18.2
RUN bun add -g typescript@${TYPESCRIPT_VERSION} && tsc --version \
 && pip install --break-system-packages --no-cache-dir mypy==${MYPY_VERSION} && mypy --version
