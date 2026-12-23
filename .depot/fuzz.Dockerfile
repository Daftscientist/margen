# syntax=docker/dockerfile:1.10
# The libFuzzer targets of fuzz/: builds them with cargo-fuzz and runs each for a fixed time, starting from the corpus in
# fuzz/corpus (scripts/gha-build/security.sh holds the steps). On Depot, scripts/margen-fuzz builds the run stage, with Depot
# Cache as the compiler cache. The security workflow (.github/workflows/security.yml) builds only the toolchain stage and runs
# the same steps in it on a GitHub-hosted runner.
#
# cargo-fuzz needs the nightly Rust compiler (it instruments the Rust code and links the sanitizer runtime). The C++ of
# WebKit and the crates is instrumented by clang through CXXFLAGS: coverage for libFuzzer's guidance (fuzzer-no-link) and
# the sanitizer that finds the bug.
FROM ubuntu:24.04 AS toolchain
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 llvm-20 libclang-rt-20-dev pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
      libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev curl ca-certificates git \
      libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev \
 && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal --default-toolchain nightly
ENV PATH=/root/.cargo/bin:$PATH
# Not --locked: the lock file of the release pins a library that no longer compiles with a current nightly.
RUN cargo install cargo-fuzz --version "^0.13"
ARG SCCACHE_VERSION=v0.21.0
RUN curl -fsSL https://github.com/mozilla/sccache/releases/download/${SCCACHE_VERSION}/sccache-${SCCACHE_VERSION}-x86_64-unknown-linux-musl.tar.gz | tar xz -C /tmp \
 && mv /tmp/sccache-*/sccache /usr/local/bin/ && rm -rf /tmp/sccache-*

FROM toolchain AS run
WORKDIR /src
COPY . .
# The steps, shared with the security workflow; margen-fuzz passes scripts/gha-build as the "steps" build context.
COPY --from=steps security.sh /usr/local/bin/margen-security
ARG DEPOT_ORG
ARG JOBS=
ARG CACHEBUST
ARG TARGETS
ARG SECONDS_PER_TARGET=60
# The sanitizer that finds the bugs: "address" (the default) or "undefined".
ARG SANITIZER=address
# "release" builds with NDEBUG like the shipped crates; "debug" keeps WebKit's ASSERTs active.
ARG PROFILE=release
# "fuzz" (the default), or "reproduce": run the inputs in fuzz/.reproduce/<target>/ once each and report, without fuzzing.
ARG MODE=fuzz
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG \
    TARGETS="$TARGETS" JOBS="$JOBS" SECONDS_PER_TARGET="$SECONDS_PER_TARGET" SANITIZER="$SANITIZER" PROFILE="$PROFILE" MODE="$MODE" \
    OUT=/out margen-security steps fuzz

FROM scratch
COPY --from=run /out /
