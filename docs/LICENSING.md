# Licensing: obligations and release checklist

Not legal advice. Have a lawyer review this before distributing binaries, especially the static-linking and relinking points.

## What applies

Margen is a derivative of WebKit. The licence map is in [LICENSE.md](../LICENSE.md); attribution and the trademark statement are in [NOTICE.md](../NOTICE.md).

**Hosting is not distribution.** The LGPL's obligations start when copies of the library go to other people (binaries, crates, wheels, npm packages, container images, downloads). Keeping the repository private, and internal use, trigger nothing. The repository can start private and become public at the first release; nothing in the licence forces it to be public earlier.

**When Margen is distributed** (LGPL 2.1; verify against the full text in `COPYING.LGPL-2.1`):

1. **Source.** Recipients get the complete corresponding source of the LGPL-covered library, including every Margen modification (or a written offer, valid for at least three years). The simplest way is a public repository at the exact release tag, linked from the package metadata.
2. **Modification notices (section 2a).** Every modified LGPL file carries a prominent notice that it was changed, and the date. Modified files are listed by `git diff --name-status webkitgtk-2.54.3-pristine -- webkit` (status `M`); a release script adds the notice comment (see the checklist).
3. **Keep notices.** All copyright and licence headers stay. Binary distributions include the LGPL text and the notices of the BSD and other bundled components (`THIRD_PARTY_NOTICES.md`, generated from the third-party directories that remain in the tree at release; many, such as ANGLE and pdf.js, were removed in Phase 1).
4. **Relinking (section 6).** Applications that use the library can have any licence, but users must be able to modify the library and relink the application against it. Ship `libmargen` as a shared library (simplest), or ship the object files needed to relink. Language packages that bundle the shared library satisfy this if a user can swap in their own build; document how.

   > **Needs review for the crates.** This item was written for the single-library design, one shared `libmargen`. The crates instead build static libraries that Cargo links into the application, so a user cannot swap the library by replacing one file. How the relinking obligation is met for statically linked crates (for example by shipping the object files or the application's source and build, or by offering a shared-library build) has not been worked out and needs legal review.
5. **No extra restrictions** on the library, such as terms that forbid debugging a modified build.

**Why Margen's own code is LGPL-2.1-or-later.** Code that becomes part of the same library as WebCore must be distributed under the LGPL as a whole, so the new library code uses the same licence. Applications built on Margen are not affected.

**New crates written from the specifications are `MIT OR Apache-2.0`** (rule of 2026-12-21, [DECISIONS.md](DECISIONS.md), "when a crate may be rewritten in Rust, and how the licence stays clean"). A crate that was written for Margen without taking code from WebKit or another project is not part of WebCore's library and does not need the LGPL; [`boxpaint`](../crates/boxpaint/README.md) and the [`html-to-png`](../examples/html-to-png/README.md) example are the first, and carry `LICENSE-MIT` and `LICENSE-APACHE` in their folders. A crate that ports WebCore files keeps their licences. Every Rust crate's README says which method it used, and for ports the files it came from.

**Naming.** Renaming is fine; the licence does not restrict the name. "WebKit" is Apple's trademark: use it descriptively ("based on WebKit"), do not imply endorsement, and keep the disclaimer in `NOTICE.md`.

**Mixed licences inside the tree.** WebCore, WTF and bmalloc files are mostly LGPL-2-or-later with some BSD-2-clause files. All are compatible with LGPL distribution; keep each file's header. Nobody has audited the third-party directories for anything incompatible (for example GPL-only code); the checklist includes a scan.

## Release checklist (before the first binary distribution or the public flip)

- [ ] Run a licence scan over the shipped file set (SPDX identifiers and headers); investigate anything that is not LGPL-compatible.
- [ ] Add modification notices to every modified LGPL file (script, driven by the diff against the pristine tag).
- [ ] Generate `THIRD_PARTY_NOTICES.md` from the third-party directories still present.
- [ ] Decide the copyright holder name for Margen files (placeholder: "Margen contributors") and set the real git author identity.
- [ ] Re-check tracked files and history for machine-specific or personal details (the history was rebuilt clean before the first push).
- [ ] Choose the distribution form that satisfies relinking (open for the statically linked crates; see item 4) and document how to swap it in each language package.
- [ ] Legal review.
- [ ] Tag the release; the public repository at that tag is the source offer.
