# fuzz/

libFuzzer targets for the code that reads untrusted input: the HTML tokenizer and tree builder, the XML parser, the CSS parsers, selector matching and style computation. They are a [cargo-fuzz](https://rust-fuzz.github.io/book/cargo-fuzz.html) project, so `cargo fuzz` and [OSS-Fuzz](https://google.github.io/oss-fuzz/) build them as they are. What the fuzzers found, and how to read a finding, is in [docs/FUZZING.md](../docs/FUZZING.md); how to report a security bug is in [SECURITY.md](../SECURITY.md).

| Target | Crate it fuzzes | What one input does |
|---|---|---|
| `html_tokenizer` | `htmlparse` | Tokenizes the text as HTML; the token list must end with an end-of-file token |
| `html_document` | `markdom` | Parses the text as a whole document, then as a fragment (`innerHTML`) in a context element chosen from the text, then serializes both. A NUL byte separates the document from the fragment |
| `xml_document` | `markdom` | Parses the text as XML or, by the first byte, XHTML |
| `css_stylesheet` | `cssparse` | Tokenizes the text and parses it as a style sheet, then parses what the parser kept again |
| `css_values` | `cssparse` | Parses the text as a declaration list, a selector list and the value of a property; a NUL byte splits it into a property and a value |
| `selector_match` | `domtree` with `cssstyle` | Uses the text as a selector in `querySelector`, `querySelectorAll` and `matches`, on a fixed page with every kind of element; after a NUL byte, on the page that follows |
| `style_compute` | `cssstyle` | Puts the text in a `<style>` element of a page (the fixed page, or the one after a NUL byte), then reads the computed value of many properties, and of every property the text names, on every element |

The Rust APIs take `&str`, so a byte that is not valid UTF-8 becomes U+FFFD before it reaches the engine. Inputs are limited to 64 KiB. A target fails on a crash, a sanitizer report, a Rust panic, an input that takes over 30 seconds, or one that uses over 4 GiB.

## Running them

The engine's C++ is large, so it is compiled and fuzzed on a remote machine. On GitHub's runners, with nothing to set up but the [GitHub CLI](https://cli.github.com), every target runs under both sanitizers; the run's artifacts hold the logs and the inputs it found ([when it runs by itself](../docs/FUZZING.md#on-github-the-security-workflow)):

```bash
gh workflow run security.yml --ref <your pushed branch> -f run=fuzzers -f fuzz_seconds=60
```

On a Depot builder, from your working tree (setup in [CONTRIBUTING.md](../CONTRIBUTING.md#building-and-testing-a-crate)):

```bash
scripts/margen-fuzz                      # every target for 60 seconds, with AddressSanitizer
FUZZ_SECONDS=600 scripts/margen-fuzz html_document css_stylesheet
FUZZ_SANITIZER=undefined scripts/margen-fuzz     # UndefinedBehaviorSanitizer instead
FUZZ_PROFILE=debug scripts/margen-fuzz           # WebKit's assertions on
scripts/margen-fuzz --list
```

Each target first replays `fuzz/corpus/<target>/` and `fuzz/regressions/<target>/`, which must pass, and then fuzzes starting from the corpus. Results are in `.margen-fuzz/` (the header of [`scripts/margen-fuzz`](../scripts/margen-fuzz) lists them).

With a machine that has clang 20, a nightly Rust toolchain and cargo-fuzz you can also run one target by hand, with the flags that [`scripts/gha-build/security.sh`](../scripts/gha-build/security.sh) sets:

```bash
export CXXFLAGS="-fsanitize=address,fuzzer-no-link -fno-sanitize=vptr -fno-omit-frame-pointer -O1 -g1"
cd fuzz && cargo +nightly fuzz run html_document corpus/html_document -- -dict=dictionaries/html.dict -max_len=65536
```

## Layout

| Path | What |
|---|---|
| `fuzz_targets/` | One file per target |
| `src/lib.rs` | What the targets share: turning bytes into text, the fixed page, walking elements |
| `corpus/<target>/` | The seed corpus: small inputs that between them reach most of what the target can reach. Kept small on purpose; it is replayed in every run |
| `regressions/<target>/` | Inputs that once crashed or hung a target. Each stays after its bug is fixed and is replayed in every run |
| `dictionaries/` | Tokens that libFuzzer pastes into inputs (`html.dict`, `css.dict`) |
| `oss-fuzz/` | The files for [OSS-Fuzz](https://github.com/google/oss-fuzz): `project.yaml`, `Dockerfile`, `build.sh` |

## When a target finds something

1. The input that did it is in `artifacts/`, and the log in `logs/<target>.log` has the report with the stack: in `.margen-fuzz/` after `scripts/margen-fuzz`, in the run's `fuzz-address` or `fuzz-undefined` artifact on GitHub.
2. If it is a security bug (memory corruption, or an input that makes a program using Margen run code it should not), report it as [SECURITY.md](../SECURITY.md) says, and do not publish the input before it is fixed.
3. Fix the bug in the engine. Do not narrow the target, filter inputs or lengthen the timeout to make it pass.
4. Copy the input to `fuzz/regressions/<target>/<short-name>` (give it a name that says what it was, not its hash) and note the finding in [docs/FUZZING.md](../docs/FUZZING.md).

To grow the seed corpus after a long run, `scripts/margen-fuzz --keep` copies the inputs that reach new code from `.margen-fuzz/merged/` into `corpus/`. Keep the corpus small: it is replayed on every run and every nightly job.

## OSS-Fuzz

`oss-fuzz/` is ready to be submitted to OSS-Fuzz as `projects/margen/`: copy its three files there and open a pull request at google/oss-fuzz. OSS-Fuzz then builds the targets with its own compiler, runs them continuously, and reports crashes to the project's contacts. Two things are for a maintainer to do first: put a contact address in `primary_contact` of `project.yaml` (it is empty on purpose), and accept OSS-Fuzz's [criteria](https://google.github.io/oss-fuzz/getting-started/accepting-new-projects/). `build.sh` has not been run inside OSS-Fuzz's own image; it does what `scripts/gha-build/security.sh` does, which has been run.
