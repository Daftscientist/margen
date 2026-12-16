# syntax=docker/dockerfile:1.10
# Margen vendor stage on Depot: a configured (never compiled) engine tree for scripts/extract-native.py and scripts/syntax-check.sh.
# Driven by scripts/margen-vendor, which documents the interface, the cache layout and when the tree re-configures.
#
# Contexts: the main context is the worktree (webkit/, scripts/, crates/ without target/, Cargo.toml; see vendor.Dockerfile.dockerignore),
# bind-mounted read-only at /ctx. The named context `gitobjects` is the repository's object store ($(git rev-parse --git-common-dir)/objects),
# so extract-native.py sees the full history (HEAD_SHA and the pristine tag) even when the worktree's .git is a gitfile.
# Cache mounts (both sharing=locked, so one job at a time owns them): /margen is the repo at a fixed path, /cache holds the configured
# tree /cache/htmlcss. The job writes its results to /out, exported through the final scratch stage.
FROM ubuntu:24.04 AS toolchain
# docs/PROJECT.md 2.2 package list, plus python3 and git.
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      cmake ninja-build clang-20 lld-20 llvm-20 ruby gperf ccache pkg-config unzip rsync \
      libharfbuzz-dev libicu-dev libjpeg-dev libwebp-dev libxml2-dev libsqlite3-dev libwoff-dev liblcms2-dev libbrotli-dev \
      libfreetype-dev libfontconfig-dev libpng-dev libglib2.0-dev libsdl2-dev libcairo2-dev libepoxy-dev libgcrypt20-dev \
      libtasn1-6-dev libsoup-3.0-dev libegl-dev libgles-dev libgbm-dev libdrm-dev libx11-dev zlib1g-dev unifdef \
      python3 git ca-certificates \
 && rm -rf /var/lib/apt/lists/* \
 && test -x /usr/bin/ccache && test -x /usr/bin/clang++-20 \
 && git config --global --add safe.directory '*'

FROM toolchain AS job
ARG MODE=vendor
ARG CRATES=
ARG FILES=
ARG BUNDLES=0
ARG HEAD_SHA
ARG TAG_SHA
ARG BASE_SHA=
ARG SYNTAX_FLAGS=
ARG SYNTAX_GREP=
ARG SYNTAX_LINES=
ARG SYNTAX_JOBS=
ARG SYNTAX_INJECT_ERROR=
ARG SYNTAX_VERBOSE=
ARG CACHEBUST
# The job script always exits 0 and records its own status in /out/status, so failures still export their logs.
RUN --mount=type=bind,target=/ctx \
    --mount=type=bind,from=gitobjects,target=/gitobjects \
    --mount=type=cache,id=margen-vendor-src,target=/margen,sharing=locked \
    --mount=type=cache,id=margen-vendor-tree,target=/cache,sharing=locked \
    bash /ctx/scripts/margen-vendor --stage

FROM scratch
COPY --from=job /out /
