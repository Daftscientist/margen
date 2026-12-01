# G2 P2: query syntax and evaluation

Authors: GPT-6.1 Sol via Codex (split, audits, verification); Claude Opus 5.5 (review, commit, PR).

Feature schemas are nonvirtual model data: feature ID, name, syntax and value types,
allowed identifiers, and dynamic dependencies. The IDs are independent of ENABLE flags.
All 36 media schemas and 11 container schemas retain their original metadata and lookup
identity. A model-only evaluation with an uninstalled ID returns Unknown.

The two style translation units install noncapturing evaluator functions during static
initialization. The style evaluator entry points reference both translation units, so
ordinary static-library links retain their registrations. Model schema lookup never
references those entry points. FeatureEvaluationContext now lives with the generic
style evaluator; its Document, conversion data, and renderer fields are unchanged.
IfConditionEvaluator uses the same dispatch as the other integrated evaluators.

The media value callbacks, container size callbacks, size-query guards, and container
style-query/range bodies were moved mechanically. A whitespace-normalized audit checked
all 36 media callbacks and six container size callback bodies against d466ad5e; the
style-query and range body audit permits only free-function renaming. Identifier matching,
dependency flags, square-is-portrait behavior, all four Quirks paths, builder creation
order, and the existing four inactive scroll-state results are retained.

The unused Document constructor of MediaQueryParserContext is replaced by the DOM-side
inline makeMediaQueryParserContext factory. It constructs CSSParserContext(document), exactly as the removed constructor did.
The default and CSSParserContext constructors remain.

## P0b

- a5bff2aa, "P0b: register the style-layer query evaluation TUs": exactly two Sources.txt
  additions, in alphabetical positions in its style block, authorized by the lead.
  The preceding 93b92ebb supplies empty TUs so both commits build independently.
  No other Sources.txt lines, shared interfaces, gate policy, or manifest entries change.

## Baseline

Branch base: d466ad5e. The initial six-target build passed in 43s.
The registration build passed in 549s, followed by quick ratchets GREEN:
480 golden / 484 current / 0 lost, and 29/29 feature tests.

- G2 CSS: 162 seams, 22.52 MB plain closure, 4.42 MB after cuts.
- G2 resload: 50 seams, 22.52 MB plain closure, 2.71 MB after cuts.
- Query namespace seam sources: 44.
- P2 manifest inputs: 18/18 violating files, 961 file/header pairs, 326 distinct headers.
- Whole model: 282/408 violating TUs, 23,059 pairs, 461 distinct headers.
- G1 CSS: PAGE 141, STOP 355.

The standalone model dispatch probe links without libWebCore. It checks nonpolymorphic
schemas, an initially empty registry, Unknown for uninstalled and missing schemas,
installed dispatch, and removing dispatch. It passes and contains no Document, Node,
render, style, or schema-vtable symbols.

A temporary pixel-parity fixture covers 161 media conditions and 16 container conditions.
Before the split its PNG SHA-256 values are:

- 800x600: 8d514957789dd2e9a18d7b749ea41f6372c1d5c5e10518fcba9827c0b47630e6
- 321x654: 001cf6a9a9de514d4d6a277a2f2fee53b465fe84e3630e09acf4ae33e07f6361

Intermediate include scan: 20 pairs / 3 distinct headers on the same 18 inputs.
Remaining headers are QualifiedName.h, LoadedFromOpaqueSource.h, and
RenderStyleConstants.h; R owns their relocation. They remain measured.

## Resume audit

The carried-over split failed its last full build because SizesAttributeParser.h had
relied on GenericMediaQueryTypes.h transitively declaring WeakPtrImplWithEventTargetData.
One explicit forward declaration fixes that header without adding an upward include.
All 36 media callbacks, metadata, dispatch IDs and wrappers were compared against
a5bff2aa. All six container size bodies, size guards, style/range helpers and lazy-builder
bodies match after whitespace normalization and the free-function rename.
Ten standalone syntax checks pass, including the DOM factory and evaluation-context
headers through a probe TU. The model-only dispatch probe was rebuilt and linked only
against WTF, bmalloc and system libraries; it passes with no upper-layer symbols.

The pinned WPT checkout stores container-query tests under
css/css-conditional/container-queries (the brief names the older css/css-contain path).
A separate temporary manifest applies the existing exclusion and fuzzy rules to that
directory and css/mediaqueries without changing the curated test lists or harness.
The saved pre-split binary produces 63 PASS / 7 FAIL over 70 tests (48 media,
22 container). The seven failures predate this change. The sparse checkout is restored
after each targeted run, before the ordinary tiers regenerate their manifests.

## Merged baseline

82ab2f7e merges rust-workspace a64bdc9b, including G1 P5 (6859cff2) and
G2 P6. Its six targets build independently with the original empty query
evaluation TUs: 385 steps, 978s, success. Its quick tier is GREEN, zero lost,
and all 29 feature tests pass. G2: 160 CSS seams / 22.51 MB plain / 4.41 MB
after cuts; resload 50 / 22.51 MB / 2.70 MB. Query-source seams remain 44.
Whole-model includes: 282/408 violating TUs, 22,959 pairs, 420 distinct headers.
G1 CSS: PAGE 32 / STOP 354. Both link gates remain RED at this intermediate
gate state. This is a measurement, not a claim that G1 or G2 is closed.

2926c629 then merges rust-workspace 0bad85aa (G2 P3), preserving its
StyleImageCreation.cpp registration and both approved query TU registrations.
The reviewed split is restored without conflicts for final verification.

The stronger model probe compiles and links the actual two schema TUs with
WTF, bmalloc and system libraries, without libWebCore. All 46 schemas enabled
in this build return Unknown with no installed evaluator. The 47th schema is
behind disabled APPLICATION_MANIFEST; its ID remains present.
