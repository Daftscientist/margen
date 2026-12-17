# Margen vendor stage on Depot: a configured (never compiled) engine tree for scripts/syntax-check.sh.
# Driven by scripts/margen-vendor, which documents the interface, how the engine tree is reassembled from webkit/ and the crates,
# the cache layout and when the tree re-configures.
#
# Contexts: the main context is the worktree (webkit/, scripts/, crates/ without target/, Cargo.toml; see vendor.Dockerfile.dockerignore),
# bind-mounted read-only at /ctx. The named context `gitobjects` is the repository's object store ($(git rev-parse --git-common-dir)/objects),
# so the base commit for --bundles can be read even when the worktree's .git is a gitfile.
# Cache mounts: /margen is the reassembled engine tree at a fixed path, /cache holds the configured tree /cache/htmlcss; the job runs on a
# private copy. The job writes its results to /out, exported through the final scratch stage.
# No "# syntax=" line on purpose: the builder's built-in Dockerfile frontend supports everything used here (cache and bind mounts,
# named contexts, ARG expansion in mount ids), and an external frontend image is one more container to start, which failed on an
# overloaded builder ("frontend grpc server closed unexpectedly") while built-in-frontend builds still ran.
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
ARG MODE=syntax
ARG FILES=
ARG BUNDLES=0
ARG HEAD_SHA
ARG BASE_SHA=
ARG SYNTAX_FLAGS=
ARG SYNTAX_GREP=
ARG SYNTAX_LINES=
ARG SYNTAX_JOBS=
ARG SYNTAX_INJECT_ERROR=
ARG SYNTAX_VERBOSE=
ARG CACHE_NS=
ARG CACHEBUST
# Both steps always exit 0 and record their status in /out, so failures still export their logs.
# Step 1 holds the shared cache mounts (sharing=locked: one run at a time) only to bring the engine tree and the configured tree up to
# date and copy them into two cache mounts private to this run (ids derived from CACHEBUST, unique per run).
RUN --mount=type=bind,target=/ctx \
    --mount=type=bind,from=gitobjects,target=/gitobjects \
    --mount=type=cache,id=margen-vendor${CACHE_NS}-src,target=/margen,sharing=locked \
    --mount=type=cache,id=margen-vendor${CACHE_NS}-tree,target=/cache,sharing=locked \
    --mount=type=cache,id=margen-vendor-run-${CACHEBUST}-src,target=/private/margen \
    --mount=type=cache,id=margen-vendor-run-${CACHEBUST}-tree,target=/private/cache \
    cp /ctx/scripts/margen-vendor /opt/margen-vendor && bash /opt/margen-vendor --stage prepare
# Step 2 runs the syntax checks on the private copy, mounted at the paths the tree was configured with, then deletes it. /slots (shared by
# every run on the builder machine) holds the lock files that cap how many compiler processes all concurrent runs start together.
RUN --mount=type=bind,from=gitobjects,target=/gitobjects \
    --mount=type=cache,id=margen-vendor-slots,target=/slots,sharing=shared \
    --mount=type=cache,id=margen-vendor-run-${CACHEBUST}-src,target=/margen \
    --mount=type=cache,id=margen-vendor-run-${CACHEBUST}-tree,target=/cache \
    bash /opt/margen-vendor --stage job || { [ -f /out/status ] || echo "fail: job step" > /out/status; }

FROM scratch
COPY --from=job /out /
