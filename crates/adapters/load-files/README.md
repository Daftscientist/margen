# load-files

**A ready-made load hook for Margen's loader: the files under one directory, and nothing outside it.**

A host gives Margen's [loader](../../loader/README.md) a hook that answers each request a page makes. This crate is one such hook. It serves `file:` URLs (or a URL prefix you choose, such as `https://example.com/`) from one directory on disk.

```rust
use load_files::Files;
use loader::{hook, Kind, Request};

let files = Files::at("https://example.com/", "site").unwrap();
let answer = hook::load_blocking(&files, Request::get("https://example.com/style.css", Kind::Style));
```

- A path is percent-decoded, then resolved inside the directory. `..`, backslashes, NUL bytes and symbolic links that lead outside the directory are refused.
- A missing file is a `NotFound` error and a directory is refused, so a page sees a failed load, as a browser would.
- The `Content-Type` comes from the file's extension (`.css`, `.woff2`, `.png`, `.svg` and the other common web types).

It uses Rust's `std` to read files, which is why it is an adapter and not part of the engine: the engine itself never touches files. It does not need the loader's engine side and turns that feature off.

```bash
margen-build load-files      # or: cargo test -p load-files
```
