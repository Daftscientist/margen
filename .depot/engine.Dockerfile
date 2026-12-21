# Margen engine stage on Depot: build the integrated engine (webkit/ with every crate's native/Source placed back), link its
# test programs, run the plumbing checks, the web-platform-tests subset and the WebKit reftests.
# Driven by scripts/margen-engine, which documents the interface, the cache layout and what each step writes.
#
# Context: webkit/, scripts/, tests/ and crates/ without target/ (engine.Dockerfile.dockerignore), bind-mounted read-only at /ctx.
# Cache mounts (one run at a time per Depot project, sharing=locked):
#   /cache/src     the reassembled engine tree, synced by content so that ninja rebuilds only what changed
#   /cache/build   the configured and built CMake tree
#   /cache/ccache  the compiler cache, a second line of defence when the build tree is reconfigured
#   /cache/suites  the pinned web-platform-tests and WebKit LayoutTests checkouts
# Results go to /out, exported through the final scratch stage. The step always exits 0 and records its status in /out/status, so a
# failing run still exports its logs.
FROM ubuntu:24.04 AS toolchain
# docs/PROJECT.md 2.2 package list, plus python3 and git, and the fonts the reference results assume (tests/golden/README.md:
# Liberation, DejaVu, Noto and Nimbus).
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      cmake ninja-build clang-20 lld-20 llvm-20 ruby gperf ccache pkg-config unzip rsync \
      libharfbuzz-dev libicu-dev libjpeg-dev libwebp-dev libxml2-dev libsqlite3-dev libwoff-dev liblcms2-dev libbrotli-dev \
      libfreetype-dev libfontconfig-dev libpng-dev libglib2.0-dev libcairo2-dev libepoxy-dev libgcrypt20-dev \
      libtasn1-6-dev libsoup-3.0-dev libegl-dev libgles-dev libgbm-dev libdrm-dev libx11-dev zlib1g-dev unifdef \
      fonts-liberation fonts-dejavu-core fonts-noto-core fonts-urw-base35 fontconfig \
      python3 git ca-certificates gdb \
 && rm -rf /var/lib/apt/lists/* \
 && git config --global --add safe.directory '*'
# The snapshot code is generated for FlatBuffers 2.0.8 (snapshot_generated.h asserts the version); Ubuntu 24.04 ships 23.5.26.
# Only the headers are needed.
RUN git clone -q --depth 1 --branch v2.0.8 https://github.com/google/flatbuffers.git /tmp/flatbuffers \
 && cp -a /tmp/flatbuffers/include/flatbuffers /usr/local/include/ && rm -rf /tmp/flatbuffers

FROM toolchain AS job
ARG STEPS=build,plumbing,wpt,layouttests
ARG TARGETS=
ARG EXEC=
ARG UPDATE=
ARG CACHE_NS=
ARG CACHEBUST
RUN --mount=type=bind,target=/ctx \
    --mount=type=cache,id=margen-engine${CACHE_NS}-src,target=/cache/src,sharing=locked \
    --mount=type=cache,id=margen-engine${CACHE_NS}-build,target=/cache/build,sharing=locked \
    --mount=type=cache,id=margen-engine${CACHE_NS}-ccache,target=/cache/ccache,sharing=locked \
    --mount=type=cache,id=margen-engine-suites,target=/cache/suites,sharing=locked \
    cp /ctx/scripts/margen-engine /opt/margen-engine && bash /opt/margen-engine --stage \
    || { mkdir -p /out; [ -f /out/status ] || echo "fail: engine stage" > /out/status; }

FROM scratch
COPY --from=job /out /
