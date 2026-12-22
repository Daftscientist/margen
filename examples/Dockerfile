# syntax=docker/dockerfile:1.10
# The examples against the real engine, on a Depot builder: builds libmargen (the margen crate) and the Rust examples,
# runs every example in Rust, C, C++, Python and Bun (examples/run.sh), and checks that the outputs shown in
# docs/EXAMPLES.md and examples/README.md are what the examples print (examples/check-docs.py). The results and logs are
# the output; the build itself never fails, the caller reads summary.txt.
#
#   depot build --project ... -f examples/Dockerfile --secret id=DEPOT_TOKEN,env=DEPOT_TOKEN --build-arg DEPOT_ORG=... \
#     --output type=local,dest=build/.margen-examples .
#
# The workflow .github/workflows/examples.yml does that; "sh examples/run.sh target/release/libmargen.so build/reports"
# does the same on a machine that has the toolchains.
FROM ubuntu:24.04 AS toolchain
# The cargo runner's packages (.depot/cargo.Dockerfile: the engine's C++ and the libraries it links), Python for the
# Python package, unzip for Bun's release archive.
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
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
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    export SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0; \
    mkdir -p /out/reports; sccache --start-server >/dev/null; j=${JOBS:-$(nproc)}; \
    step() { name=$1; shift; s=$(date +%s); if "$@" > /out/$name.log 2>&1; then r=OK; else r=FAIL; fi; \
             echo "$name=$r $(( $(date +%s)-s ))s" | tee -a /out/summary.txt; }; \
    step build cargo build --release -j $j -p margen -p margen-examples; \
    step examples sh examples/run.sh target/release/libmargen.so /out/reports; \
    step docs python3 examples/check-docs.py /out/reports docs/EXAMPLES.md examples/README.md; \
    sccache --show-stats > /out/sccache.txt 2>&1

FROM scratch
COPY --from=check /out /
