# syntax=docker/dockerfile:1.10
# SPDX-License-Identifier: MIT OR Apache-2.0
# SPDX-FileCopyrightText: 2026 Margen contributors
#
# The web-platform-tests testharness.js pages under Bun, on a Depot builder (scripts/verify/wpt-bun/margen-wpt-bun):
# builds libmargen (the margen crate), fetches the in-scope directories of the pinned web-platform-tests checkout, runs
# the pages under Bun and compares them with tests/wpt/baseline.tsv, then replays the traces through the bindings of
# Python, Rust, C and C++. The steps are in job.sh; the results and logs are the output, and the build itself never fails.
FROM ubuntu:24.04 AS toolchain
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
      libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev curl ca-certificates git \
      libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev python3 unzip \
 && rm -rf /var/lib/apt/lists/* && git config --global --add safe.directory '*'
RUN curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal
ENV PATH=/root/.cargo/bin:/root/.bun/bin:$PATH
ARG SCCACHE_VERSION=v0.21.0
RUN curl -fsSL https://github.com/mozilla/sccache/releases/download/${SCCACHE_VERSION}/sccache-${SCCACHE_VERSION}-x86_64-unknown-linux-musl.tar.gz | tar xz -C /tmp \
 && mv /tmp/sccache-*/sccache /usr/local/bin/ && rm -rf /tmp/sccache-*
ARG BUN_VERSION=1.1.38
RUN curl -fsSL -o /tmp/bun.zip https://github.com/oven-sh/bun/releases/download/bun-v${BUN_VERSION}/bun-linux-x64.zip \
 && unzip -q /tmp/bun.zip -d /tmp && mkdir -p /root/.bun/bin && mv /tmp/bun-linux-x64/bun /root/.bun/bin/ && rm -rf /tmp/bun*

FROM toolchain AS job
WORKDIR /src
COPY . .
ARG DEPOT_ORG
ARG STEPS=fetch,build,replayers,bun,replay
ARG PAGES=
ARG UPDATE=
ARG KEEP=
ARG CACHEBUST
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    --mount=type=cache,id=margen-wpt-bun-checkout,target=/cache/wpt,sharing=locked \
    export SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0; \
    STEPS="$STEPS" PAGES="$PAGES" UPDATE="$UPDATE" KEEP="$KEEP" bash scripts/verify/wpt-bun/job.sh

FROM scratch
COPY --from=job /out /
