# syntax=docker/dockerfile:1.10
# A release, built and tried. The release workflow (.github/workflows/release.yml, scripts/gha-build/release.sh) uses this file
# twice, on a GitHub-hosted runner:
#
# 1. The toolchain stage is the image that libmargen is built in and that everything a release publishes is packed in.
# 2. The smoke stages install each package the way a user does, in an image that has nothing of Margen's and none of the libraries
#    the engine needs (one image per language, distribution/smoke.py), and run the shared conformance suite through it. The
#    packages come from step 1, as the build context named "build". The last stage exports both:
#
#      release/     every file a release publishes (SDK archive, wheel, npm tarballs, crates, SHA256SUMS)
#      crates/      the two crates as they are published, sources and tests
#      summary.txt  one line per step of step 1: name=OK|FAIL and its time; smoke-*.txt the same for each package tried
#      *.log        the log of each step
#
# Nothing is published from here. Build argument: TAG (v0.0.1, or test-v0.0.1 for a rehearsal).
FROM ubuntu:24.04 AS toolchain
# The packages of the cargo runner (docker/cargo.Dockerfile: the engine's C++ and the libraries it links), and what the packing
# needs: Python with its headers (the package's compiled module) and auditwheel (the wheel's manylinux tag, and the libraries the wheel must carry), patchelf, cmake.
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
      libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev curl ca-certificates git \
      libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev python3 python3-dev python3-venv python3-pip unzip \
      patchelf cmake \
 && rm -rf /var/lib/apt/lists/*
# The licence files that ICU and FreeType give out with their sources and Ubuntu leaves out of the packages: ICU's covers its
# dictionaries, and FreeType's says between which two licences one can choose. distribution/libraries.py reads them from here.
RUN sed -i 's/^Types: deb$/Types: deb deb-src/' /etc/apt/sources.list.d/ubuntu.sources && apt-get update -qq \
 && mkdir -p /opt/notices/libicu74 /opt/notices/libfreetype6 /tmp/sources && cd /tmp/sources \
 && apt-get source -qq "icu=$(dpkg-query -W -f='${source:Version}' libicu74)" "freetype=$(dpkg-query -W -f='${source:Version}' libfreetype6)" \
 && notice() { cp "$(find "$2" -name "$3" -printf '%d %p\n' | sort -n | head -1 | cut -d' ' -f2-)" "/opt/notices/$1/$3"; } \
 && notice libicu74 icu-*/ LICENSE && notice libfreetype6 freetype-*/ LICENSE.TXT \
 && notice libfreetype6 freetype-*/ FTL.TXT && notice libfreetype6 freetype-*/ GPLv2.TXT \
 && cd / && rm -rf /tmp/sources /var/lib/apt/lists/*
RUN python3 -m venv /opt/tools && /opt/tools/bin/pip install --no-cache-dir auditwheel==6.8.2
RUN curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal
ENV PATH=/opt/tools/bin:/root/.cargo/bin:/root/.bun/bin:$PATH
ARG SCCACHE_VERSION=v0.21.0
RUN curl -fsSL https://github.com/mozilla/sccache/releases/download/${SCCACHE_VERSION}/sccache-${SCCACHE_VERSION}-x86_64-unknown-linux-musl.tar.gz | tar xz -C /tmp \
 && mv /tmp/sccache-*/sccache /usr/local/bin/ && rm -rf /tmp/sccache-*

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
      build-essential cmake pkg-config python3 \
      libexpat1 libfreetype6 libharfbuzz0b libharfbuzz-icu0 libicu74 libjpeg-turbo8 \
      liblcms2-2 libpng16-16t64 libwebp7 libwebpdemux2 libxml2 \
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
      build-essential curl ca-certificates python3 \
      libexpat1 libfreetype6 libharfbuzz0b libharfbuzz-icu0 libicu74 libjpeg-turbo8 \
      liblcms2-2 libpng16-16t64 libwebp7 libwebpdemux2 libxml2 \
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
