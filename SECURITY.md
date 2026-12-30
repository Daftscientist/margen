# Security

Margen parses and renders HTML, CSS, images and fonts, which often come from sources a program does not trust. A bug that lets such input crash a program, read or write memory it should not, or run code is a security bug, and we want to hear about it.

## Supported versions

Margen is in early development and has no releases yet. Security fixes go to the `main` branch only.

## Reporting a vulnerability

Please do not put the details of a vulnerability in a public issue, pull request or discussion.

1. If the repository's [Security tab](https://github.com/Daftscientist/margen/security) offers **Report a vulnerability**, use it. The report is visible only to you and the maintainers.
2. If it does not, open an [issue](https://github.com/Daftscientist/margen/issues/new) that says only that you have a security report, with no details, and a maintainer will arrange a private way to send it.

A useful report says:

- which crate, or which part of the engine, is affected, and at which commit;
- the input that triggers the problem (the smallest HTML, CSS, image or font you can make), or a test that fails;
- what happens: a crash, a sanitizer report, wrong memory being read or written;
- what you think the effect is.

## What to expect

This is a small project without a security team, so there are no guaranteed response times. A maintainer will acknowledge your report as soon as they can, tell you whether the problem can be reproduced, and credit you in the fix unless you prefer otherwise.

## Bugs in WebKit itself

Much of Margen's engine code comes from WebKit ([NOTICE.md](NOTICE.md)). If the problem is also present in upstream WebKit, please report it to the WebKit project as well, following [WebKit's security policy](https://webkit.org/security-policy/); a fix there helps far more people. Tell us too, so that Margen picks the fix up.

## How Margen looks for security bugs itself

- **Fuzzing.** [`fuzz/`](fuzz/README.md) has seven libFuzzer targets: the HTML tokenizer and tree builder, the XML parser, the CSS parsers, selector matching and style computation. They run every night for 15 minutes each, and for a minute each on pull requests that change them, under AddressSanitizer and UndefinedBehaviorSanitizer ([`.github/workflows/security.yml`](.github/workflows/security.yml)); the inputs that once crashed or hung the engine are kept as regression tests and replayed on every run. The files for [OSS-Fuzz](https://github.com/google/oss-fuzz) are ready in [`fuzz/oss-fuzz/`](fuzz/oss-fuzz/); Margen is not accepted there yet. What the fuzzers found is in [docs/FUZZING.md](docs/FUZZING.md). Crashes and hangs you find yourself are welcome as reports.
- **Sanitizers.** The tests of every crate that has C++ also run every night with their C++ compiled with AddressSanitizer (memory errors) and UndefinedBehaviorSanitizer (signed overflow, bad shifts, null and misaligned accesses and the like), in the same [workflow](.github/workflows/security.yml). The fuzzers and the sanitizer runs cover the Margen crates, not the older whole-engine build that `tests/fuzz/` was made against; see [docs/FUZZING.md](docs/FUZZING.md) for what each covers.
- **What none of this proves.** Fuzzing finds bugs; it does not show their absence. Only the code that the targets reach is exercised: not yet layout, painting, image and font decoding or the language bindings. [docs/FUZZING.md](docs/FUZZING.md) lists the gaps.

## Keeping up with WebKit's security fixes

Most of Margen's engine code is WebKit's (see [NOTICE.md](NOTICE.md)), so a security fix that WebKit makes to a file Margen has is a fix Margen needs. WebKit publishes its fixes as ordinary commits, and the files no longer sit where WebKit keeps them: the crates own them, in `crates/*/native/`. [`scripts/upstream-sync.py`](scripts/upstream-sync.py) bridges that. Given a clone of the [WebKit repository](https://github.com/WebKit/WebKit) and a range of its commits, it finds where each changed file lives in Margen (through the paths of the files and `native/PROVENANCE.tsv`, which names the original WebKit path of every file that was moved) and says whether the change applies there.

```bash
git clone https://github.com/WebKit/WebKit ~/src/WebKit        # once; large
# What does WebKit's range since our last sync change in our files, and does it apply?
scripts/upstream-sync.py --upstream ~/src/WebKit <last-synced>..<new-head> --out /tmp/conflicts
# The same for the commits whose messages name a security fix, each on its own, applied to the working tree where they fit:
scripts/upstream-sync.py --upstream ~/src/WebKit <last-synced>..<new-head> --security-only --apply
scripts/upstream-sync.py --where Source/WebCore/css/CSSRule.h   # where does this WebKit file live in Margen?
```

For each changed file it reports `clean`, `shifted` (applies only if the surrounding lines are ignored: read it), `conflict` (Margen changed the same code; the patch is written for a person to port), `not-present` (Margen has no such file), `new-upstream` (a new file, with the crate that holds its directory), `renamed` or `binary`. `--apply` changes the working tree only, commit by commit, never a commit; build and test the crates it touched (`scripts/margen-build`, and with the sanitizers `gh workflow run security.yml --ref <branch> -f run=sanitizers -f crates="<crates>"`) before committing, and commit the result with the WebKit commit ids in the message. Which commits count as security fixes is decided by wording (a CVE number, a sanitizer or a memory-safety term in the message): it finds candidates, it does not replace reading the range. WebKit's own security advisories name CVEs; check them against the range as well.

Margen was imported from WebKitGTK 2.54.3 (tag `webkitgtk-2.54.3-pristine`). Record the WebKit revision a sync reached in the commit message so the next sync knows where to start.

