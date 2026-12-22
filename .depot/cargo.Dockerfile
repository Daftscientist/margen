# syntax=docker/dockerfile:1.10
# Remote cargo runner: builds and tests each crate in $CRATES on its own (scripts/gha-build/crates.sh).
# On Depot (scripts/margen-build) the check stage runs, with Depot Cache as the compiler cache (sccache). The GitHub Actions
# backend (.github/workflows/remote-build.yml) builds only the toolchain stage and runs the same script in it.
FROM ubuntu:24.04 AS toolchain
# libpng, libjpeg-turbo, libwebp (with its demuxer) and lcms2 are the codec and colour libraries imgcodec's decoders link;
# imgcodec finds them with pkg-config. The last line is what the engine's Skia links besides libpng and libjpeg
# (margen-skia): fonts through fontconfig and FreeType, the XML parser of its OpenType SVG glyph support, and zlib for
# its PDF writer.
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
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
# The build-and-test loop, shared with the GitHub Actions backend; margen-build passes scripts/gha-build as the
# "steps" build context.
COPY --from=steps crates.sh /usr/local/bin/margen-crates
ARG CRATES
ARG DEPOT_ORG
ARG JOBS=
ARG CACHEBUST
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG \
    CRATES="$CRATES" JOBS="$JOBS" OUT=/out margen-crates

FROM scratch
COPY --from=check /out /
