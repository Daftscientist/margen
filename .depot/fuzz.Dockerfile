# syntax=docker/dockerfile:1.10
# Remote fuzzing on Depot builders: builds the libFuzzer targets of fuzz/ with cargo-fuzz and runs each for a fixed time,
# starting from the corpus in fuzz/corpus. Driven by scripts/margen-fuzz, which documents the interface.
#
# cargo-fuzz needs the nightly Rust compiler (it instruments the Rust code and links the sanitizer runtime). The C++ of
# WebKit and the crates is instrumented by clang through CXXFLAGS: coverage for libFuzzer's guidance (fuzzer-no-link) and
# the sanitizer that finds the bug.
FROM ubuntu:24.04 AS toolchain
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 llvm-20 libclang-rt-20-dev pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
      libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev curl ca-certificates git \
      libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev \
 && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal --default-toolchain nightly
ENV PATH=/root/.cargo/bin:$PATH
# Not --locked: the lock file of the release pins a library that no longer compiles with a current nightly.
RUN cargo install cargo-fuzz --version "^0.13"
ARG SCCACHE_VERSION=v0.21.0
RUN curl -fsSL https://github.com/mozilla/sccache/releases/download/${SCCACHE_VERSION}/sccache-${SCCACHE_VERSION}-x86_64-unknown-linux-musl.tar.gz | tar xz -C /tmp \
 && mv /tmp/sccache-*/sccache /usr/local/bin/ && rm -rf /tmp/sccache-*

FROM toolchain AS build
WORKDIR /src
COPY . .
ARG DEPOT_ORG
# The sanitizer that finds the bugs: "address" (the default) or "undefined".
ARG SANITIZER=address
# "release" builds with NDEBUG like the shipped crates; "debug" keeps WebKit's ASSERTs active.
ARG PROFILE=release
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    export SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0; \
    common="-fno-sanitize=vptr -fno-omit-frame-pointer -O1 -g1"; \
    case "$SANITIZER" in \
      address)   export CXXFLAGS="-fsanitize=address,fuzzer-no-link $common"; cf="--sanitizer address"; \
                 export RUSTFLAGS="-C linker=clang-20 -C link-arg=-fuse-ld=lld" ;; \
      undefined) export CXXFLAGS="-fsanitize=undefined,fuzzer-no-link $common"; cf="--sanitizer none"; \
                 export RUSTFLAGS="-C linker=clang-20 -C link-arg=-fuse-ld=lld -C link-arg=-fsanitize=undefined" ;; \
      *) echo "SANITIZER must be address or undefined" >&2; exit 2 ;; \
    esac; \
    export CFLAGS="$CXXFLAGS"; \
    opt=""; [ "$PROFILE" = release ] && opt="-O"; \
    sccache --start-server >/dev/null; \
    cd fuzz && cargo fuzz build $opt $cf > /build.log 2>&1 || { tail -60 /build.log; exit 1; }; \
    mkdir -p /fuzzers && cp target/x86_64-unknown-linux-gnu/*/* /fuzzers/ 2>/dev/null; \
    for f in /fuzzers/*; do [ -f "$f" ] && [ -x "$f" ] || rm -rf "$f"; done; \
    rm -f /fuzzers/*.d; ls /fuzzers

FROM build AS run
ARG TARGETS
ARG SECONDS_PER_TARGET=60
# "fuzz" (the default), or "reproduce": run the inputs in fuzz/.reproduce/<target>/ once each and report, without fuzzing.
ARG MODE=fuzz
ARG SANITIZER=address
ARG CACHEBUST
# Runs every target in parallel (one process each), after replaying the committed corpus and regression inputs, which must
# pass cleanly. New inputs that add coverage go to /out/corpus/<target>, and /out/merged/<target> holds the smallest set of the
# old and new inputs that keeps all their coverage; a crash, hang or out-of-memory input goes to /out/artifacts.
RUN mkdir -p /out/corpus /out/merged /out/artifacts /out/logs; \
    export ASAN_OPTIONS=detect_leaks=0:abort_on_error=0:symbolize=1:allocator_may_return_null=0:handle_abort=1 \
           UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1:abort_on_error=1:suppressions=/src/.depot/ubsan.supp ASAN_SYMBOLIZER_PATH=/usr/lib/llvm-20/bin/llvm-symbolizer; \
    cd /src/fuzz; \
    run_one() { \
      t=$1; seeds=corpus/$t; reg=regressions/$t; dict=""; \
      case $t in html_*|xml_*) dict=dictionaries/html.dict ;; *) dict=dictionaries/css.dict ;; esac; \
      mkdir -p /out/corpus/$t; \
      replay=""; [ -d $seeds ] && replay="$seeds"; [ -d $reg ] && replay="$replay $reg"; \
      start=$(date +%s); \
      if [ "$MODE" = reproduce ]; then \
        /fuzzers/$t -runs=0 -timeout=30 -rss_limit_mb=4096 -max_len=65536 -artifact_prefix=/out/artifacts/$t- .reproduce/$t > /out/logs/$t.log 2>&1; r=$?; \
        echo "$t exit=$r executions=1 coverage=0 artifacts=0 seconds=$(( $(date +%s)-start ))" >> /out/results.txt; return; \
      fi; \
      /fuzzers/$t -runs=0 -timeout=30 -rss_limit_mb=4096 -max_len=65536 $replay > /out/logs/$t.replay.log 2>&1; r=$?; \
      if [ $r -eq 0 ]; then \
        timeout $(( SECONDS_PER_TARGET + 300 )) /fuzzers/$t -max_total_time=$SECONDS_PER_TARGET -timeout=30 -rss_limit_mb=4096 -max_len=65536 \
          -dict=$dict -artifact_prefix=/out/artifacts/$t- -print_final_stats=1 /out/corpus/$t $replay > /out/logs/$t.log 2>&1; r=$?; \
      else cp /out/logs/$t.replay.log /out/logs/$t.log; fi; \
      if [ $r -eq 0 ]; then \
        mkdir -p /out/merged/$t; /fuzzers/$t -merge=1 -timeout=30 -rss_limit_mb=4096 -max_len=65536 /out/merged/$t $replay /out/corpus/$t > /out/logs/$t.merge.log 2>&1; \
      fi; \
      execs=$(grep -o "stat::number_of_executed_units: [0-9]*" /out/logs/$t.log | tail -1 | awk '{print $2}'); \
      cov=$(grep -o "cov: [0-9]*" /out/logs/$t.log | tail -1 | awk '{print $2}'); \
      art=$(ls /out/artifacts/$t-* 2>/dev/null | wc -l); \
      echo "$t exit=$r executions=${execs:-0} coverage=${cov:-0} artifacts=$art seconds=$(( $(date +%s)-start ))" >> /out/results.txt; \
    }; \
    : > /out/results.txt; \
    for t in $TARGETS; do run_one $t & done; wait; \
    sort -o /out/results.txt /out/results.txt

FROM scratch
COPY --from=run /out /
