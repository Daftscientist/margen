# syntax=docker/dockerfile:1.10
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# Runs every program the documentation site shows against the real engine, on a Depot builder: builds libmargen and
# html-to-png, runs the programs of the five languages (run.sh), draws the site's pictures, and compares all of it with
# what is committed (check.py). The build itself never fails; the caller reads summary.txt.
# docs/site/programs/remote.sh and .github/workflows/docs.yml start it.
FROM ubuntu:24.04 AS toolchain
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 libclang-rt-20-dev pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
      libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev curl ca-certificates git \
      libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev python3 unzip \
 && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal
ENV PATH=/root/.cargo/bin:/root/.bun/bin:$PATH
ARG SCCACHE_VERSION=v0.21.0
RUN curl -fsSL https://github.com/mozilla/sccache/releases/download/${SCCACHE_VERSION}/sccache-${SCCACHE_VERSION}-x86_64-unknown-linux-musl.tar.gz | tar xz -C /tmp \
 && mv /tmp/sccache-*/sccache /usr/local/bin/ && rm -rf /tmp/sccache-*
ARG BUN_VERSION=1.1.38
RUN curl -fsSL -o /tmp/bun.zip https://github.com/oven-sh/bun/releases/download/bun-v${BUN_VERSION}/bun-linux-x64.zip \
 && unzip -q /tmp/bun.zip -d /tmp && mkdir -p /root/.bun/bin && mv /tmp/bun-linux-x64/bun /root/.bun/bin/ && rm -rf /tmp/bun*

FROM toolchain AS check
WORKDIR /src
COPY . .
ARG DEPOT_ORG
ARG JOBS=
ARG CACHEBUST
# library/ also gets the declarations that distribution/package.py needs to stage the published Rust crates, so that the
# Rust programs can be tried on a machine that does not build the engine (README.md).
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    export SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0; \
    mkdir -p /out/recorded /out/library; sccache --start-server >/dev/null; j=${JOBS:-$(nproc)}; \
    step() { name=$1; shift; s=$(date +%s); if "$@" > /out/$name.log 2>&1; then r=OK; else r=FAIL; fi; \
             echo "$name=$r $(( $(date +%s)-s ))s" | tee -a /out/summary.txt; }; \
    step build cargo build --release -j $j -p margen -p html-to-png; \
    cp target/release/libmargen.so target/release/html-to-png /out/library/; \
    for name in abi window; do crate=margen; [ $name = abi ] && crate=margen-abi; \
      cp "$(find target/release/build -path "*/$crate/*/out/ffi.rs" -o -path "*/$crate-????????????????/out/ffi.rs" | head -1)" /out/library/ffi-$name.rs; done; \
    step programs env MARGEN_DOCS_CARGO=--keep-going CC=clang-20 CXX=clang++-20 CARGO_TARGET_DIR=/src/target sh docs/site/programs/run.sh target/release/libmargen.so target/release/html-to-png /out/recorded; \
    step recorded python3 docs/site/programs/check.py --against /out/recorded; \
    sccache --show-stats > /out/sccache.txt 2>&1

FROM scratch
COPY --from=check /out /
