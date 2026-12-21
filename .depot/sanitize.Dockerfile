# syntax=docker/dockerfile:1.10
# Remote sanitizer runner on Depot builders: builds each crate in $CRATES with AddressSanitizer and UndefinedBehaviorSanitizer
# and runs its tests. Driven by scripts/margen-sanitize, which documents the interface.
#
# What is instrumented: the C++ (WebKit's code and the crates' shims), which is where memory and undefined-behaviour bugs
# can happen, compiled by clang with -fsanitize. The Rust code is not instrumented (that would need the nightly compiler);
# the sanitizer runtimes are linked into each test binary by using clang as the linker. The build is the release profile
# (NDEBUG), as in cargo.Dockerfile: the crates do not link with WebKit's assertions on yet (a debug build lacks the symbols of
# the logging that the assertions use, for example WebCore::notImplementedLoggingChannel).
FROM ubuntu:24.04 AS toolchain
# As in cargo.Dockerfile, plus the sanitizer runtimes (libclang-rt) and llvm-symbolizer (llvm-20), which turn addresses in a
# report into function names and source lines.
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
      build-essential clang-20 lld-20 llvm-20 libclang-rt-20-dev pkg-config libglib2.0-dev libicu-dev libharfbuzz-dev libxml2-dev \
      libpng-dev libjpeg-turbo8-dev libwebp-dev liblcms2-dev curl ca-certificates git \
      libfontconfig-dev libfreetype-dev libexpat1-dev zlib1g-dev \
 && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal
ENV PATH=/root/.cargo/bin:$PATH
ARG SCCACHE_VERSION=v0.21.0
RUN curl -fsSL https://github.com/mozilla/sccache/releases/download/${SCCACHE_VERSION}/sccache-${SCCACHE_VERSION}-x86_64-unknown-linux-musl.tar.gz | tar xz -C /tmp \
 && mv /tmp/sccache-*/sccache /usr/local/bin/ && rm -rf /tmp/sccache-*

FROM toolchain AS check
WORKDIR /src
COPY . .
ARG CRATES
ARG DEPOT_ORG
ARG JOBS=
ARG CACHEBUST
# The sanitizers to enable: "address,undefined" (the default), "address" or "undefined".
ARG SANITIZERS=address,undefined
ARG HALT_ON_ERROR=1
# -fno-sanitize=vptr: WebKit builds without RTTI, which the vptr check needs.
# The first undefined-behaviour report stops the test (HALT_ON_ERROR=1), like an AddressSanitizer report does; 0 runs the tests
# on and lists every report, to see what a crate has. The code is built so that a suppressed or listed report lets it go on
# (no -fno-sanitize-recover), which is what makes the suppression list in .depot/ubsan.supp safe to use.
# -O1 keeps reports precise and the tests fast enough; -g1 gives file and line numbers.
RUN --mount=type=secret,id=DEPOT_TOKEN,env=SCCACHE_WEBDAV_PASSWORD \
    --mount=type=cache,target=/root/.cargo/registry \
    export SCCACHE_WEBDAV_ENDPOINT=https://cache.depot.dev SCCACHE_WEBDAV_USERNAME=$DEPOT_ORG RUSTC_WRAPPER=sccache CARGO_INCREMENTAL=0; \
    export CXXFLAGS="-fsanitize=$SANITIZERS -fno-sanitize=vptr -fno-omit-frame-pointer -O1 -g1"; \
    export CFLAGS="$CXXFLAGS"; \
    export RUSTFLAGS="-C linker=clang-20 -C link-arg=-fuse-ld=lld -C link-arg=-fsanitize=$SANITIZERS -C link-arg=-Wl,--error-limit=0"; \
    export RUSTDOCFLAGS="$RUSTFLAGS"; \
    export ASAN_OPTIONS=detect_leaks=0:abort_on_error=0:symbolize=1:allocator_may_return_null=0 \
           UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=$HALT_ON_ERROR:suppressions=/src/.depot/ubsan.supp ASAN_SYMBOLIZER_PATH=/usr/lib/llvm-20/bin/llvm-symbolizer; \
    mkdir -p /out; sccache --start-server >/dev/null; \
    for c in $CRATES; do \
      s=$(date +%s); \
      if cargo test --release --no-run -j ${JOBS:-$(nproc)} -p $c > /out/$c.build.log 2>&1; then b=OK; else b=FAIL; fi; bt=$(( $(date +%s)-s )); \
      t=SKIP; tt=0; if [ $b = OK ]; then s=$(date +%s); if cargo test --release -j ${JOBS:-$(nproc)} -p $c > /out/$c.test.log 2>&1; then t=OK; else t=FAIL; fi; tt=$(( $(date +%s)-s )); fi; \
      n=$(grep -h "^test result" /out/$c.test.log 2>/dev/null | awk '{p+=$4} END{print p+0}'); \
      e=$(grep -h -c -E "ERROR: AddressSanitizer|runtime error:|SUMMARY: .*Sanitizer" /out/$c.test.log 2>/dev/null); \
      echo "$c build=$b ${bt}s test=$t ${tt}s tests_passed=$n sanitizer_reports=${e:-0}" | tee -a /out/results.txt; \
    done; \
    sccache --show-stats > /out/sccache.txt 2>&1

FROM scratch
COPY --from=check /out /
