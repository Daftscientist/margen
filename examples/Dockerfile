# syntax=docker/dockerfile:1.10
# The examples against the real engine, on a Depot builder: scripts/gha-build/examples.sh holds the steps. The results and logs are
# the output; the build itself never fails, the caller reads summary.txt.
#
#   depot build --project ... -f examples/Dockerfile --build-context steps=scripts/gha-build \
#     --secret id=DEPOT_TOKEN,env=DEPOT_TOKEN --build-arg DEPOT_ORG=... --output type=local,dest=build/.margen-examples .
#
# The examples workflow (.github/workflows/examples.yml) runs the same steps on a GitHub-hosted runner, in the bindings' toolchain
# image. On a machine that has the toolchains, "sh examples/run.sh target/release/libmargen.so build/reports" is enough.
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
COPY --from=steps examples.sh /usr/local/bin/margen-examples-steps
ARG DEPOT_ORG
ARG JOBS=
ARG CACHEBUST
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG JOBS="$JOBS" OUT=/out margen-examples-steps steps

FROM scratch
COPY --from=check /out /
