# OSS-Fuzz build image for Margen (see fuzz/README.md). The packages are the ones the engine's C++ links, as in
# .depot/fuzz.Dockerfile.
FROM gcr.io/oss-fuzz-base/base-builder-rust
RUN apt-get update && apt-get install -y --no-install-recommends \
      pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev libpng-dev libjpeg-turbo8-dev libwebp-dev \
      liblcms2-dev libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev python3 \
 && rm -rf /var/lib/apt/lists/*
RUN git clone --depth 1 https://github.com/Daftscientist/margen $SRC/margen
WORKDIR $SRC/margen
COPY build.sh $SRC/
