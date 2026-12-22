# syntax=docker/dockerfile:1.10
# A release, built and tried on a Depot builder (distribution/dry-run, and the release workflow): builds libmargen from the
# crates, packs everything a release publishes (distribution/package.py), then installs each artifact the way a user does, in
# an image that has nothing of Margen's and none of the libraries the engine needs (one image per language, distribution/smoke.py),
# and runs the shared conformance suite through it. Nothing is published from here; the files are the output.
#
# Output:  release/     every file a release publishes (SDK archive, wheel, npm tarballs, crates, SHA256SUMS)
#          crates/      the two crates as they are published, sources and tests
#          summary.txt  one line per step: name=OK|FAIL and its time
#          *.log        the log of each step
#
# Build arguments: TAG (v0.0.1, or test-v0.0.1 for a rehearsal) and COMMIT (the 40-digit commit the release is made from).
FROM ubuntu:24.04 AS toolchain
# The packages of the cargo runner (.depot/cargo.Dockerfile: the engine's C++ and the libraries it links), and what the packing
# needs: Python with auditwheel (the wheel's manylinux tag, and the libraries the wheel must carry), patchelf, cmake.
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
      libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev curl ca-certificates git \
      libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev python3 python3-venv python3-pip unzip \
      patchelf cmake \
 && rm -rf /var/lib/apt/lists/*
RUN python3 -m venv /opt/tools && /opt/tools/bin/pip install --no-cache-dir auditwheel==6.8.2
RUN curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal
ENV PATH=/opt/tools/bin:/root/.cargo/bin:/root/.bun/bin:$PATH
ARG SCCACHE_VERSION=v0.21.0
RUN curl -fsSL https://github.com/mozilla/sccache/releases/download/${SCCACHE_VERSION}/sccache-${SCCACHE_VERSION}-x86_64-unknown-linux-musl.tar.gz | tar xz -C /tmp \
 && mv /tmp/sccache-*/sccache /usr/local/bin/ && rm -rf /tmp/sccache-*

FROM toolchain AS build
WORKDIR /src
COPY . .
ARG TAG
ARG COMMIT
ARG DEPOT_ORG
ARG JOBS=
ARG CACHEBUST
ENV SDK_TARGET=x86_64-unknown-linux-gnu
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    export SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0; \
    mkdir -p /out/release /out/crates; sccache --start-server >/dev/null; j=${JOBS:-$(nproc)}; \
    step() { name=$1; shift; s=$(date +%s); if "$@" > /out/$name.log 2>&1; then r=OK; else r=FAIL; fi; \
             echo "$name=$r $(( $(date +%s)-s ))s" | tee -a /out/summary.txt; [ $r = OK ]; }; \
    version=${TAG#test-}; version=${version#v}; p=distribution/package.py; t=$SDK_TARGET; \
    step plan python3 $p plan --tag "$TAG" \
 && step build cargo build --release -j $j -p margen \
 && step notices python3 distribution/notices.py --check \
 && step sdk python3 $p sdk --target $t --version $version --library target/release/libmargen.so --output /out/release \
 && step wheel python3 $p wheel --target $t --version $version --sdk-dir /out/release/margen-$version-$t --output /out/release \
 && step npm-native python3 $p npm-native --target $t --version $version --wheel /out/release/margen_engine-$version-py3-none-manylinux_2_38_x86_64.whl --output /out/release \
 && step npm python3 $p npm --version $version --output /out/release \
 && step crates sh -c " \
      abi=\$(find target/release/build -path '*/margen-abi/*/out/ffi.rs' | head -1); window=\$(find target/release/build -path '*/margen/*/out/ffi.rs' | head -1); \
      python3 $p rust --tag $TAG --commit $COMMIT --version $version --archives /out/release --ffi-abi \$abi --ffi-window \$window --output /out/crates \
      && cp /out/crates/target/package/*.crate /out/release/ && rm -rf /out/crates/target /out/crates/Cargo.lock" \
 && step sums python3 $p sums --folder /out/release \
 && step smoke-source python3 distribution/smoke.py rust --scenario fallback --release /out/release --crates /out/crates --tag $TAG --source /src \
 ; sccache --show-stats > /out/sccache.txt 2>&1; ls -la /out/release > /out/release.txt; true

# Each artifact, installed in a machine that has none of Margen's tools and (for the wheel and npm package, which carry theirs) none of the
# libraries the engine needs. A failing step is recorded, not raised: the summary says which.
FROM ubuntu:24.04 AS smoke-python
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends python3 python3-venv python3-pip \
 && rm -rf /var/lib/apt/lists/*
COPY distribution /repo/distribution
COPY bindings /repo/bindings
COPY --from=build /out/release /release
RUN mkdir /result; if python3 /repo/distribution/smoke.py python --wheel /release/margen_engine-*.whl > /result/smoke-python.log 2>&1; then echo smoke-python=OK; else echo smoke-python=FAIL; fi > /result/smoke-python.txt

FROM ubuntu:24.04 AS smoke-bun
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends curl ca-certificates unzip python3 \
 && rm -rf /var/lib/apt/lists/*
ARG BUN_VERSION=1.1.38
RUN curl -fsSL -o /tmp/bun.zip https://github.com/oven-sh/bun/releases/download/bun-v${BUN_VERSION}/bun-linux-x64.zip \
 && unzip -q /tmp/bun.zip -d /tmp && mv /tmp/bun-linux-x64/bun /usr/local/bin/ && rm -rf /tmp/bun*
COPY distribution /repo/distribution
COPY bindings /repo/bindings
COPY --from=build /out/release /release
RUN mkdir /result; if python3 /repo/distribution/smoke.py bun --main /release/margen-[0-9]*.tgz --native /release/margen-margen-linux-x64-*.tgz > /result/smoke-bun.log 2>&1; then echo smoke-bun=OK; else echo smoke-bun=FAIL; fi > /result/smoke-bun.txt

# The SDK is for programs built against it: the compilers are there, and the runtime libraries the SDK's README lists (and nothing else).
FROM ubuntu:24.04 AS smoke-c
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential cmake pkg-config python3 libxml2 libglib2.0-0t64 libicu74 \
 && rm -rf /var/lib/apt/lists/*
COPY distribution /repo/distribution
COPY bindings /repo/bindings
COPY --from=build /out/release /release
ARG TAG
RUN mkdir /result; version=${TAG#test-}; version=${version#v}; \
    if python3 /repo/distribution/smoke.py c --sdk /release/margen-$version-x86_64-unknown-linux-gnu.tar.gz --version $version > /result/smoke-c.log 2>&1; then echo smoke-c=OK; else echo smoke-c=FAIL; fi > /result/smoke-c.txt

# The crates: a Rust toolchain and a linker, the engine's runtime libraries, and no compiler for C++, no libclang, no sources.
FROM ubuntu:24.04 AS smoke-rust
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential curl ca-certificates python3 libxml2 libglib2.0-0t64 libicu74 \
 && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal
ENV PATH=/root/.cargo/bin:$PATH
COPY distribution /repo/distribution
COPY bindings /repo/bindings
COPY --from=build /out/release /release
COPY --from=build /out/crates /crates
ARG TAG
RUN mkdir /result; \
    for scenario in download checksum; do \
      if python3 /repo/distribution/smoke.py rust --scenario $scenario --release /release --crates /crates --tag $TAG > /result/smoke-rust-$scenario.log 2>&1; then echo smoke-rust-$scenario=OK; else echo smoke-rust-$scenario=FAIL; fi; \
    done > /result/smoke-rust.txt

FROM scratch
COPY --from=build /out /
COPY --from=smoke-python /result /
COPY --from=smoke-bun /result /
COPY --from=smoke-c /result /
COPY --from=smoke-rust /result /
