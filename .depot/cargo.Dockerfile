# syntax=docker/dockerfile:1.10
# Remote cargo runner on Depot builders: builds and tests each crate in $CRATES on its own, through Depot Cache (sccache).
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
ARG CRATES
ARG DEPOT_ORG
ARG JOBS=
ARG CACHEBUST
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    export SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0; \
    mkdir -p /out; sccache --start-server >/dev/null; \
    for c in $CRATES; do \
      s=$(date +%s); \
      if cargo build --release -j ${JOBS:-$(nproc)} -p $c > /out/$c.build.log 2>&1; then b=OK; else b=FAIL; fi; bt=$(( $(date +%s)-s )); \
      t=SKIP; tt=0; if [ $b = OK ]; then s=$(date +%s); if cargo test --release -j ${JOBS:-$(nproc)} -p $c > /out/$c.test.log 2>&1; then t=OK; else t=FAIL; fi; tt=$(( $(date +%s)-s )); fi; \
      n=$(grep -h "^test result" /out/$c.test.log 2>/dev/null | awk '{p+=$4} END{print p+0}'); \
      echo "$c build=$b ${bt}s test=$t ${tt}s tests_passed=$n" | tee -a /out/results.txt; \
    done; \
    sccache --show-stats > /out/sccache.txt 2>&1

FROM scratch
COPY --from=check /out /
