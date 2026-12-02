# Current Cargo artifacts and native export graphs

G5 isolation builds/tests a copied workspace with no WebKit tree or engine
build. A machine-wide isolation lock covers build, direct inspection and hashes.
Cargo JSON compiler-artifact messages identify every requested test executable,
including fresh cached executables; no wall-clock timestamp or bounded directory
sample selects them. Both defined and unresolved symbols are scanned with nm.
Inspection failures, missing libraries, forbidden engine/raster dependencies,
upper-stage Cargo dependencies and reverse rendertree -> boxlayout edges fail.
Input-file hashes and the exact inspected executable hashes record provenance.

Cargo compiler-artifact and build-script-executed messages also identify current
staticlibs, rlibs and native static archives, with their artifact kind, package ownership and content
hashes. The G5 link gate validates those hashes and the current source inputs.
It extracts ELF object members from those archives into its private native graph;
Rust metadata members are excluded because they are not linked code. Every
object records all archive/member origins. Exact native build-script archives
take precedence over aggregate staticlibs/rlibs when assigning dependency bodies.
Cargo's per-package output layout can place both kinds under build/.../out, so
directory names never determine their kind. Byte-identical runtime objects
repeated by aggregate staticlibs are coalesced only with exact content/membership
proof from the current Rust sysroot archives; those proofs are hashed and checked
again at the end. Every such object, symbol and relocation stays in the graph and
under the forbidden-symbol rules. Unproven duplicate native bodies, ambiguous
ownership and unsupported or stale archive members fail closed.

Repeated dependency paths and stat reads are cached within a report snapshot;
the stale-object checks still compare every object's timestamp with its inputs.
A fresh dependency snapshot is checked again after all reports, together with the
native artifact and runtime-ownership hashes.

The native graph requires each C ABI export, then includes every additional
export with that crate's ABI prefix. It measures plain and initializer-aware
closure, forbidden edges and unresolved upper symbols. A boxlayout-owned body
is also forbidden to rendertree. Integrated legacy-root measurements remain in
their separate parity-build graph and retain their original numerical reports.
Neither graph can supply missing exports for the other.

Self-tests cover a real Cargo-built Rust staticlib whose ABI exports are outside
libWebCore, archive/object ownership and cache validation, stale archives, direct
symbol scans beyond the historical first-20 sample, unresolved forbidden symbols,
and two consecutive successful Cargo builds/tests/audits with an unchanged cached
test executable (same hash and mtime, Cargo fresh=true).

The native-present regression also builds boxlayout depending on rendertree with
both crates emitting Cargo staticlibs and rlibs in the newer per-package output
layout. It checks all required boxlayout exports and runtime ownership proofs,
and rejects duplicated custom objects that cannot be proved to be compiler
runtime support. Current example executables are inspected as well as tests.
