<!-- Thank you for the change. CONTRIBUTING.md explains each line of the checklist. -->

## What changed and why

<!-- What the change does and the reason for it. Link the issue it closes, if there is one. -->

## How it was checked

<!-- The commands you ran and their results: the crates built and tested, the checks below. -->

## Checklist

- [ ] The branch is short-lived and targets `main`.
- [ ] `scripts/margen-build` (or `cargo test -p`) passes for the crates I touched and the crates above them.
- [ ] `python3 scripts/check-one-owner.py` passes, if I added, moved or removed engine files.
- [ ] `python3 scripts/check-doc-links.py` passes, if I changed any Markdown.
- [ ] `python3 scripts/crate-licence.py` passes, if I added files that carry a licence notice or moved files between crates; my commits carry a `Signed-off-by` line.
- [ ] Dependencies still point down: no lower crate reaches into a higher one.
- [ ] No test was weakened, skipped or deleted, and no placeholder definition was added to make something link.
- [ ] A feature removed on purpose is recorded in `docs/STUBS.md`; a design decision is recorded in `docs/DECISIONS.md`.
- [ ] A changed `Cargo.lock` is in its own final commit.
