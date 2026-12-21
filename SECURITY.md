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

## Fuzzing

The engine has fuzzers for HTML and CSS input, and the inputs that once made it crash or hang are kept as regression tests in [`tests/fuzz/`](tests/fuzz/). [docs/FUZZING.md](docs/FUZZING.md) describes the fuzzers and what they found. They run against the whole-engine build from before the split into crates, not yet against the crates. Crashes and hangs found by fuzzing are welcome as reports.
