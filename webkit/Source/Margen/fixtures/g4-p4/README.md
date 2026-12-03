# G4 P4 anchor plumbing fixtures

Build `scripts/build.sh margen_g4_p4_plumbing`, then run
`build/g1/bin/margen_g4_p4_plumbing` from any working directory. The optional target
is excluded from the default build. The lead owns adding it to check-quick.

The first eight HTML files are the extraction's original untracked fixtures from
`build/p4-anchors`. Expected integer absolute bounding rectangles come from the
saved pre-extraction engine (`build/p4-baseline-bin/margen_snapshot --size 400x300`),
whose original 800x600 JSON and 400x300 PNG outputs were retained during P4 parity
verification. The new clipped and scrolled-transform fixtures were measured using
that same pre-P4 binary; scroll paint values were independently captured with
`build/p4-baseline-bin/margen_drive`. Expectations are constants in the target,
not regenerated using the implementation under test. Snapshot bounding rectangles
use `absoluteBoundingBoxRect(true)`, which the target compares directly.

Coverage: anchor and anchor-size dimensions; chained and cyclic/missing fallback;
RTL/vertical writing; scoped names and pseudo layout; transformed containing blocks;
sticky anchors; fallback ordering at both 400x300 and 800x600; clipped visibility;
and a scrolling non-sticky anchor inside a translated containing block.

The clipped anchor begins at y=140 outside a 100px scroller, while its follower
remains at [40,150,30,20] inside the viewport. The clip walk must return true,
and pixel (45,155) must be white. Changing only position-visibility to always must make it blue (anchors-visible is
the engine default).
The non-sticky anchor scrolls from [25,75,40,20] to [25,35,40,20]; pixel (70,40)
changes from white to blue as its follower tracks it, and returns to white after
reverse scrolling. The sticky fixture also asserts real offsets and painted
forward/reverse movement. The position-try box selects x=260 at 400px, x=390 at
800px in independently loaded documents.

A local, uncommitted break of StyleAnchorSessionAdapter::evaluate returning
nullopt must make every fixture report FAIL; restoring it must return all ten to
PASS. This check is performed during PR #38 review verification. No golden list,
existing test, tolerance or check/gate script is changed.

Observed review-round negative control: the temporary return of nullopt produced
19 assertion failures across all ten fixtures and exited 1. After restoration,
all ten fixtures passed with zero failures. The source break, patch and logs
remain uncommitted in build/p4-review-break*; the production adapter was restored
byte for byte before the final build and commit.
