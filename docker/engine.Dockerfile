# The toolchain that builds and tests the whole engine. The remote build workflow (.github/workflows/remote-build.yml) runs
# `scripts/margen-engine --stage` in it, on a GitHub-hosted runner; scripts/margen-engine says what that does.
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
