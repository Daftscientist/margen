# Deep-cut workflow: packages, pull requests, cross-model review

Each work package (G1 P1-P8, later gates) is implemented on its own branch (`g1-pN`) in its own worktree on the build container, starting from the same `rust-workspace` commit, and lands through a pull request into `rust-workspace` on GitHub.

## Flow

1. **Implement** (package agent): logical compiling commits on `g1-pN`; changed TUs and all Margen targets build; `scripts/check-quick.sh` GREEN; golden lists unchanged; include-gate counts before/after reported. Shared-interface additions go in separate `P0b:` commits.
2. **Open the PR** (package agent; the build container is logged in to GitHub): push `g1-pN` and `gh pr create --base rust-workspace --head g1-pN` with the author model, the change summary, every `P0b:` commit and the verification evidence (build log tail, quick-tier ratchet line, gate counts) in the description. A pre-push hook on the container lets agents push only `g1-*`, `pkg-*` and `agent/*` branches, fast-forward only; `main` and `rust-workspace` change only through the lead (`MARGEN_LEAD=1`). The repository is private on a free plan, so GitHub branch protection is unavailable; the lead also audits the heads of `main` and `rust-workspace`.
3. **Review** (a reviewer from a different provider than the author): reads `gh pr diff`, checks the items below, posts `gh pr review` with findings (file:line, concrete failure).
4. **Fix**: the author (or the lead for small findings) pushes fixes to the branch; re-review if the findings were substantive.
5. **Merge** (lead): after the lead reruns the build and quick tier on the merged result; P1 and P6 also get a full tier run.

## Review depth by author model

The depth follows the measured strength of the authoring model on long agentic coding tasks (Nov 2026 public leaderboards: Terminal-Bench 4.1, Artificial Analysis Coding Agent Index, Arena agent coding) and our own experience on this repository.

| Author | Review depth |
|---|---|
| Claude Opus 5.5 / Fable 5.2 | Reviewer reads the risky functions (ownership, lifetimes, guards, concurrency); lead reruns the tests. Practitioner reports (Nov 2026) note over-complicated designs and more concurrency defects, so no spot-check-only reviews. |
| GPT-6.1 Sol (Codex, high effort) | Full review of every changed function: practitioners report that on large C++ refactors a sizeable share of its output needs cleanup; lead reruns the tests. |
| Claude Opus 4.6 / Sonnet 5.5 / Gemini 4 Hydrogen | Reviewer reads every changed function in the risky areas; Hydrogen additionally gets the strict checks below (reported weak tail behaviour in long agent runs). |
| DeepSeek V4 Pro / V4.1 Flash and other OpenCode models | Full line-by-line review of the diff by a top-tier reviewer; explicit checks that no test, golden list, tolerance, harness or check script was weakened, that behaviour is preserved rather than just compiling (call order, guards, defaults, object lifetimes), and that no rewrite routes back through the page runtime (downcasts, `localFrame()` back pointers); lead reruns build, quick tier and the affected reftest directories. |

## Review checklist (all PRs)

- Every rewritten call site keeps the original call order, guards, default arguments and lifetimes (RefPtr/CheckedPtr protection across callbacks).
- No downcast to `LocalFrameView`, no use of `DocumentHost::localFrame()` in lower layers, no new page-runtime include in a lower-layer file.
- `P0b:` commits are minimal and consistent with the interface design; conflicting additions from different packages are reconciled before merge.
- No change to tests/golden, test tolerances, harness or check scripts unless the PR is explicitly about them.
- Include-gate counts for the package's files went down, never up.
