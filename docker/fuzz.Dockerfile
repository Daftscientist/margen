# syntax=docker/dockerfile:1.10
# The toolchain of the libFuzzer targets of fuzz/. The security workflow (.github/workflows/security.yml) runs
# scripts/gha-build/security.sh in it, on a GitHub-hosted runner: it builds the targets with cargo-fuzz and runs each for a fixed
# time, starting from the corpus in fuzz/corpus.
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
