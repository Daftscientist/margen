# The programs of the documentation

Every piece of code on the site is a program here, and every result on the site is what that program printed.

| Path | What |
|---|---|
| `python/`, `bun/`, `rust/`, `cpp/`, `c/` | One file for each program, named as the guides name it |
| `pages/` | The HTML files the programs open, and `pictures.txt`, the pictures to draw |
| `output/`, `pictures/` | What the programs printed and drew, as recorded |
| `recorded.tsv` | The hash of each program when its result was recorded |

## Run them

The [docs workflow](../../../.github/workflows/docs.yml) runs them on GitHub, for a pull request and on `main`. It fails
when a program prints something else than the site shows. On every push it runs the part that needs no engine:

```sh
python3 docs/site/programs/check.py     # is every result up to date?
```

With an engine of your own, `run.sh LIBRARY HTML_TO_PNG OUTPUT_DIR` runs them all, or only the languages you name.

## Record from CI

The job "Every program on the real engine" keeps what the programs printed, even when it differs:

```sh
gh run download RUN_ID --name program-results --dir target/program-results
python3 docs/site/programs/check.py --record target/program-results/recorded
```

Look at what changed before you commit it.

## Add a program

1. Write a short file in each language that can do the job. It starts with the licence header, which readers do not see.
2. Print something, so that there is a result to compare.
3. Record its result [from CI](#record-from-ci).
4. Name it in a guide, on a line of its own: `{{program find}}`.

The examples of the reference are the program `reference` of each language. `margen-docgen programs` writes
it from the descriptions in [`docs/reference/`](../../reference/README.md), so run that after a change there.

A `[step name]` mark in a comment picks out the line that the home page shows for that step of its demo.
