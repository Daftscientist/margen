# C++ parity fixtures

`cpp/` holds what the engine's C++ snapshot codec (`webkit/Source/Margen/snapshot/SnapshotSerialize.cpp`, format 0.1) produced from the test documents of `tests/common`. `tests/cpp_parity.rs` compares the Rust codec with these files. They are test data, committed so that the tests run without a C++ compiler.

| File | What it is |
|---|---|
| `<variant>.msnap` | The C++ encoder's bytes after decoding the Rust-written snapshot of that variant. |
| `<variant>.json` | The C++ JSON view of it. |
| `<variant>.txt` | The C++ layout text of it. |
| `version-0.1.msnap`, `version-0.3.msnap`, `version-1.0.msnap` | The tree-only snapshot with these version numbers written by the C++ encoder, for the version checks. |
| `../layout-all.txt` | A copy of `cpp/all.txt`, the golden layout text used by `tests/codec.rs`. |

The variants are the section combinations in `VARIANTS` in `tests/common/mod.rs`. The C++ codec does not know the `images` table of format 0.2: it ignores it, so `all.msnap` and `all.json` come out without images, and the tests compare that variant without them.

## Regenerating

Only needed when the test document or the format changes:

```sh
crates/docshot/tests/data/regenerate.sh <dir containing flatbuffers/flatbuffers.h>
```

It needs `clang++` and `cargo`. The engine's generated header pins FlatBuffers 2.0.8; with a different release set `FLATBUFFERS_ANY_VERSION=1`, which drops that check in a temporary copy (the wire format is the same). The script writes `examples/write_test_documents.rs` output to a temporary directory, runs it through `cpp_oracle.cpp`, and replaces `cpp/`. After regenerating, copy `cpp/all.txt` to `layout-all.txt` and review the diff: a changed fixture means the two codecs now disagree or the test document changed.
