# syntax=docker/dockerfile:1.10
# The tests of each crate in $CRATES with AddressSanitizer and UndefinedBehaviorSanitizer (scripts/gha-build/security.sh holds the
# steps). On Depot, scripts/margen-sanitize builds the check stage, with Depot Cache as the compiler cache. The security workflow
# (.github/workflows/security.yml) builds only the toolchain stage and runs the same steps in it on a GitHub-hosted runner.
#
# What is instrumented: the C++ (WebKit's code and the crates' shims), which is where memory and undefined-behaviour bugs
# can happen, compiled by clang with -fsanitize. The Rust code is not instrumented (that would need the nightly compiler);
# the sanitizer runtimes are linked into each test binary by using clang as the linker. The build is the release profile
# (NDEBUG), as in cargo.Dockerfile: the crates do not link with WebKit's assertions on yet (a debug build lacks the symbols of
# the logging that the assertions use, for example WebCore::notImplementedLoggingChannel).
FROM ubuntu:24.04 AS toolchain
# As in cargo.Dockerfile, plus the sanitizer runtimes (libclang-rt) and llvm-symbolizer (llvm-20), which turn addresses in a
# report into function names and source lines.
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 llvm-20 libclang-rt-20-dev pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
      libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev curl ca-certificates git \
      libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev \
 && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal
ENV PATH=/root/.cargo/bin:$PATH
ARG SCCACHE_VERSION=v0.21.0
RUN curl -fsSL https://github.com/mozilla/sccache/releases/download/${SCCACHE_VERSION}/sccache-${SCCACHE_VERSION}-x86_64-unknown-linux-musl.tar.gz | tar xz -C /tmp \
 && mv /tmp/sccache-*/sccache /usr/local/bin/ && rm -rf /tmp/sccache-*

FROM toolchain AS check
WORKDIR /src
COPY . .
# The steps, shared with the security workflow; margen-sanitize passes scripts/gha-build as the "steps" build context.
COPY --from=steps security.sh /usr/local/bin/margen-security
ARG CRATES
ARG DEPOT_ORG
ARG JOBS=
ARG CACHEBUST
# The sanitizers to enable: "address,undefined" (the default), "address" or "undefined".
ARG SANITIZERS=address,undefined
# 1: the first undefined-behaviour report stops the test, like an AddressSanitizer report does; 0: run on and list every report.
ARG HALT_ON_ERROR=1
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG \
    CRATES="$CRATES" JOBS="$JOBS" SANITIZERS="$SANITIZERS" HALT_ON_ERROR="$HALT_ON_ERROR" OUT=/out margen-security steps sanitize

FROM scratch
COPY --from=check /out /
