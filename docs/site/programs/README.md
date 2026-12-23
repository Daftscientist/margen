# The programs of the documentation

Every piece of code on the site is a program here, and every result on the site is what that program printed.

| Path | What |
|---|---|
| `python/`, `bun/`, `rust/`, `cpp/`, `c/` | One file for each program, named as the guides name it |
| `pages/` | The HTML files the programs open, and `pictures.txt`, the pictures to draw |
| `output/`, `pictures/` | What the programs printed and drew, as recorded |
| `recorded.tsv` | The hash of each program when its result was recorded |

## Run them

```sh
docs/site/programs/remote.sh            # run all on Depot and compare
docs/site/programs/remote.sh --record   # run all and keep the new results
python3 docs/site/programs/check.py     # no engine needed: is every result up to date?
```

After `--record`, look at what changed before you commit it. The [docs workflow](../../../.github/workflows/docs.yml)
runs `check.py` on every push. For a pull request and on `main` it also runs every program (`ci.sh`), and fails when
one prints something else than the site shows.

With an engine of your own, `run.sh LIBRARY HTML_TO_PNG OUTPUT_DIR` does the same work without Depot.

## Record from CI

Without Depot and without an engine, let the Docs workflow run the programs. Its job "Every program on the real engine"
runs for a pull request, and keeps what they printed even when it differs:

```sh
gh run download RUN_ID --name program-results --dir target/program-results
python3 docs/site/programs/check.py --record target/program-results/recorded
```

## Add a program

1. Write a short file in each language that can do the job. It starts with the licence header, which readers do not see.
2. Print something, so that there is a result to compare.
3. Record its result: `remote.sh --record`, or [from CI](#record-from-ci).
4. Name it in a guide, on a line of its own: `{{program read}}`.

The examples of the reference are the program `reference` of each language. For Rust, C++ and C, `margen-docgen programs`
writes it from the descriptions in [`docs/reference/`](../../reference/README.md), so run that after a change there. For
Python and Bun it is written by hand.

A `[step name]` mark in a comment picks out the line that the home page shows for that step of its demo.
