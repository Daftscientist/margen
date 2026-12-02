# Package-owned G5 outputs

The central G5-ownership.tsv remains the exclusive base-file inventory.
A source package declares every new output in docs/cut/g5/owned/<pkg>.txt,
one WebCore-relative file path per line (blank lines and # comments allowed).
Paths must exist inside that package's rendering/stage/<pkg>/,
layout/algorithms/g5/<pkg>/ or paint/g5/<pkg>/ namespace. Escaping paths,
foreign namespaces, central-table overrides and duplicate declarations fail.

Each declared output also needs exactly one row in the package's own
docs/cut/g5/<pkg>-stages.tsv, with the existing columns:
package, path, stage, symbol_regex, evidence (tab separated).
The package name must match the fragment and namespace. Only the exclusive
owner's fragment may replace a shared P0 baseline stage row for an existing file.
Neither a foreign fragment nor a second row may claim it.

The gate derives exclusive ownership from these declarations, checks active
compiled inputs against it, and adds declared rendertree/boxlayout outputs to
per-file include scans, including --package scans, before R reconciles the
final native manifests. New paint outputs remain upper-stage files.
