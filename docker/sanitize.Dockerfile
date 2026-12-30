# syntax=docker/dockerfile:1.10
# The toolchain that runs the crates' tests with AddressSanitizer and UndefinedBehaviorSanitizer. The security workflow
# (.github/workflows/security.yml) runs scripts/gha-build/security.sh in it, on a GitHub-hosted runner.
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
