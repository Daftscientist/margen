# Margen

Fork of WebKit's WebCore (pinned WebKitGTK 2.54.3) reduced to an HTML+CSS-only native renderer. Phase 1 strips it; Phase 2 regenerates the DOM API as a C ABI plus py/node/rust/go bindings with no JS engine.

Orient from these, in this order:

- `docs/PROJECT.md` is the single source of truth for scope, decisions, design notes and verified facts about the tree. Read the section you are about to act on before changing scope or design.
- `docs/PHASE1-GOAL.md` holds the Phase 1 steps with completion criteria. Work from it, milestone by milestone.
- `docs/PHASE1-PROGRESS.md` is the milestone log. Read it first when resuming; update it after every milestone, with evidence.
- `docs/DECISIONS.md` (implementation-time decisions) and `docs/STUBS.md` (every stub, with its removal plan) are append-only.
- `docs/transcript/` holds the planning conversation (`TRANSCRIPT.md` readable, `*.jsonl` raw). Search it when the reasoning behind a decision is unclear. It is local only and kept out of git.

Layout and conventions:

- `webkit/` is the fork. Tag `webkitgtk-2.54.3-pristine` is the untouched upstream import; `git diff --stat webkitgtk-2.54.3-pristine -- webkit` measures the fork.
- `build/`, `upstream/` and `third_party/` are untracked and disposable (recreate them with the scripts).
- `scripts/preflight.sh` verifies the machine; `. scripts/env.sh` sets compiler, linker, ccache and job count.
- Decisions marked Decided in `docs/PROJECT.md` stay settled. Record new implementation-time decisions in `docs/DECISIONS.md` and continue.
- This machine is a shared workstation: everything outside this directory belongs to the user.
