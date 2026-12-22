# syntax=docker/dockerfile:1.10
# The language bindings against the real engine, on a Depot builder (scripts/margen-bindings): builds libmargen (the
# margen crate), runs the margen crate's tests (the Window, the library's exports and Rust's conformance runner), then the
# shared conformance suite in C, C++, Python and Bun against the library (bindings/conformance/run-engine.sh), and checks
# that every supported language ran every case. Node, Go, .NET and Swift run their thread tests and a per-call cost
# measurement against the library too, in the same step. The results and logs are the output; the build itself never
# fails, the script reads summary.txt.
FROM ubuntu:24.04 AS toolchain
# The cargo runner's packages (.depot/cargo.Dockerfile: the engine's C++ and the libraries it links), Python for the
# Python package and the suite's checker, unzip for Bun's release archive.
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
      libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev curl ca-certificates git \
      libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev python3 unzip \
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

FROM toolchain AS check
WORKDIR /src
COPY . .
ARG DEPOT_ORG
ARG JOBS=
ARG CACHEBUST
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    export SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0; \
    mkdir -p /out/reports; sccache --start-server >/dev/null; j=${JOBS:-$(nproc)}; \
    step() { name=$1; shift; s=$(date +%s); if "$@" > /out/$name.log 2>&1; then r=OK; else r=FAIL; fi; \
             echo "$name=$r $(( $(date +%s)-s ))s" | tee -a /out/summary.txt; }; \
    step build cargo build --release -j $j -p margen; \
    step rust env MARGEN_CONFORMANCE_REPORT=/out/reports/rust.txt cargo test --release -j $j -p margen; \
    step languages sh bindings/conformance/run-engine.sh target/release/libmargen.so /out/reports; \
    step check python3 bindings/conformance/check.py --engine /out/reports; \
    sccache --show-stats > /out/sccache.txt 2>&1

# ---------------------------------------------------------------------------------------------------------------------
# Go, C# and Swift against the C test double, each on its language's own image (the workflow's jobs for them run on
# GitHub-hosted runners; these stages run the same scripts on a Depot builder, so a change to them can be tested before
# it is pushed). One stage per language, each with its own export target, none of them part of the default build:
#
#   depot build -f .depot/bindings.Dockerfile --target go-result --output type=local,dest=out .
#
# (and csharp-result, swift-result). The export holds <language>.log and <language>.summary (one line, "go=OK" or
# "go=FAIL", plus the seconds); the build itself never fails, as for the engine run.
FROM golang:1.22-bookworm AS go
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends python3 build-essential \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY bindings bindings
ARG CACHEBUST
RUN mkdir /out; s=$(date +%s); if sh bindings/go/test/run.sh > /out/go.log 2>&1; then r=OK; else r=FAIL; fi; \
    echo "go=$r $(( $(date +%s)-s ))s" > /out/go.summary; cp bindings/go/build/conformance.txt /out/go.conformance.txt 2>/dev/null || true
FROM scratch AS go-result
COPY --from=go /out /

FROM mcr.microsoft.com/dotnet/sdk:8.0 AS csharp
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends python3 build-essential \
 && rm -rf /var/lib/apt/lists/*
ENV DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
WORKDIR /src
COPY bindings bindings
ARG CACHEBUST
ARG TEST_ARGS=
RUN mkdir /out; s=$(date +%s); if sh bindings/csharp/test/run.sh $TEST_ARGS > /out/csharp.log 2>&1; then r=OK; else r=FAIL; fi; \
    echo "csharp=$r $(( $(date +%s)-s ))s" > /out/csharp.summary; cp bindings/csharp/build/conformance.txt /out/csharp.conformance.txt 2>/dev/null || true
FROM scratch AS csharp-result
COPY --from=csharp /out /

FROM swift:5.10 AS swift
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends python3 build-essential \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY bindings bindings
ARG CACHEBUST
RUN mkdir /out; s=$(date +%s); if sh bindings/swift/test/run.sh > /out/swift.log 2>&1; then r=OK; else r=FAIL; fi; \
    echo "swift=$r $(( $(date +%s)-s ))s" > /out/swift.summary; cp bindings/swift/.build/conformance.txt /out/swift.conformance.txt 2>/dev/null || true
FROM scratch AS swift-result
COPY --from=swift /out /

# The default target (the last stage): the engine run above.
FROM scratch
COPY --from=check /out /
