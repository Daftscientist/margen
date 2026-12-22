// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! A load hook that serves files under one directory, for Margen's loader.
//!
//! The engine never reads files: a page's `<link href=style.css>` reaches the host as a request, and this hook
//! answers it from disk. It serves only what lies inside its root directory, so untrusted HTML cannot ask for
//! `file:///etc/passwd` or climb out with `../`: such requests are refused, and so are symbolic links that lead
//! outside the root.
//!
//! Two ways to name files:
//!
//! - [`Files::new`] serves `file:` URLs whose path is inside the root: a page at `file:///site/index.html` with the
//!   root `/site` gets `file:///site/style.css`.
//! - [`Files::at`] serves the URLs under a prefix from the root, so a site can be rendered offline under its real
//!   address: with the prefix `https://example.com/` and the root `./public`, `https://example.com/css/a.css` is
//!   `./public/css/a.css`.
//!
//! ```no_run
//! use load_files::Files;
//! use loader::{hook, Kind, Load, Request};
//!
//! let files = Files::at("https://example.com/", "./public").unwrap();
//! let load = Load::new(files);
//! let answer = hook::load_blocking(&**load.hook(), Request::get("https://example.com/css/a.css", Kind::Style));
//! ```
//!
//! A missing file is an error of kind [`ErrorKind::NotFound`]; a URL the hook does not serve is
//! [`ErrorKind::Refused`]. Put the hook inside [`loader::Controls`] for limits, a log or recording.

use std::fs;
use std::io;
use std::path::{Component, Path, PathBuf};

use loader::{ErrorKind, Hook, LoadError, LoadResult, Reply, Request, Response};

/// Serves files under one root directory. See the [crate documentation](crate).
#[derive(Clone, Debug)]
pub struct Files {
    root: PathBuf,
    prefix: Option<String>,
}

impl Files {
    /// Serves `file:` URLs whose path lies inside `root`. Fails if `root` is not a directory.
    pub fn new(root: impl AsRef<Path>) -> io::Result<Files> {
        Ok(Files { root: canonical_dir(root.as_ref())?, prefix: None })
    }

    /// Serves the URLs that start with `prefix` (which should end with `/`) from `root`: the rest of the URL's path
    /// is the file's path inside `root`. Fails if `root` is not a directory.
    pub fn at(prefix: &str, root: impl AsRef<Path>) -> io::Result<Files> {
        Ok(Files { root: canonical_dir(root.as_ref())?, prefix: Some(prefix.to_string()) })
    }

    /// The root directory, as an absolute path with symbolic links resolved.
    pub fn root(&self) -> &Path {
        &self.root
    }

    /// The answer for `request`, read now.
    pub fn read(&self, request: &Request) -> LoadResult {
        let relative = self.relative_path(&request.url)?;
        let path = self.root.join(&relative);
        // Resolve symbolic links and check that the file is still inside the root.
        let resolved = match fs::canonicalize(&path) {
            Ok(resolved) => resolved,
            Err(error) if error.kind() == io::ErrorKind::NotFound => return Err(LoadError::new(ErrorKind::NotFound, format!("{} does not exist", path.display()))),
            Err(error) => return Err(LoadError::new(ErrorKind::Network, format!("{} cannot be read: {error}", path.display()))),
        };
        if !resolved.starts_with(&self.root) {
            return Err(LoadError::new(ErrorKind::Refused, format!("{} leads outside {}", path.display(), self.root.display())));
        }
        if resolved.is_dir() {
            return Err(LoadError::new(ErrorKind::NotFound, format!("{} is a directory", path.display())));
        }
        let body = fs::read(&resolved).map_err(|error| LoadError::new(ErrorKind::Network, format!("{} cannot be read: {error}", path.display())))?;
        let mut response = Response::ok(content_type(&resolved), body);
        response.url = request.url.clone();
        Ok(response)
    }

    /// The path inside the root that `url` names, or why it names none.
    fn relative_path(&self, url: &str) -> Result<PathBuf, LoadError> {
        let refuse = |why: &str| Err(LoadError::new(ErrorKind::Refused, format!("{url} {why}")));
        let path = match &self.prefix {
            Some(prefix) => match url.strip_prefix(prefix.as_str()) {
                Some(rest) => rest,
                None => return refuse(&format!("is not under {prefix}, the prefix this hook serves")),
            },
            None => {
                let Some(rest) = url.strip_prefix("file://") else { return refuse("is not a file: URL") };
                // file://localhost/path and file:///path name the same file; another host is not this machine.
                let rest = rest.strip_prefix("localhost").unwrap_or(rest);
                if !rest.starts_with('/') {
                    return refuse("names a file on another machine");
                }
                rest
            }
        };
        let path = path.split(['?', '#']).next().unwrap_or("");
        let decoded = percent_decode(path).ok_or_else(|| LoadError::new(ErrorKind::Refused, format!("{url} has a path that is not UTF-8 once decoded")))?;
        if decoded.contains('\0') || decoded.contains('\\') {
            return refuse("has a NUL or a backslash in its path");
        }
        let candidate = PathBuf::from(&decoded);
        let relative = match &self.prefix {
            Some(_) => candidate,
            None => match candidate.strip_prefix(&self.root) {
                Ok(inside) => inside.to_path_buf(),
                Err(_) => return refuse(&format!("is outside {}", self.root.display())),
            },
        };
        let mut clean = PathBuf::new();
        for component in relative.components() {
            match component {
                Component::Normal(part) => clean.push(part),
                Component::CurDir | Component::RootDir => {}
                Component::ParentDir | Component::Prefix(_) => return refuse("climbs out of the directory it is served from"),
            }
        }
        Ok(clean)
    }
}

impl Hook for Files {
    fn load(&self, request: Request, reply: Reply) {
        reply.send(self.read(&request));
    }
}

fn canonical_dir(root: &Path) -> io::Result<PathBuf> {
    let root = fs::canonicalize(root)?;
    if !root.is_dir() {
        return Err(io::Error::new(io::ErrorKind::InvalidInput, format!("{} is not a directory", root.display())));
    }
    Ok(root)
}

fn percent_decode(text: &str) -> Option<String> {
    let bytes = text.as_bytes();
    let mut out = Vec::with_capacity(bytes.len());
    let mut i = 0;
    while i < bytes.len() {
        if bytes[i] == b'%' && i + 2 < bytes.len() {
            let hex = |b: u8| (b as char).to_digit(16);
            if let (Some(high), Some(low)) = (hex(bytes[i + 1]), hex(bytes[i + 2])) {
                out.push((high * 16 + low) as u8);
                i += 3;
                continue;
            }
        }
        out.push(bytes[i]);
        i += 1;
    }
    String::from_utf8(out).ok()
}

/// The content type for a file, by its extension: the types a page's subresources use.
pub fn content_type(path: &Path) -> &'static str {
    let extension = path.extension().and_then(|e| e.to_str()).map(|e| e.to_ascii_lowercase());
    match extension.as_deref() {
        Some("css") => "text/css",
        Some("html" | "htm") => "text/html",
        Some("xhtml") => "application/xhtml+xml",
        Some("xml") => "application/xml",
        Some("svg") => "image/svg+xml",
        Some("png") => "image/png",
        Some("jpg" | "jpeg") => "image/jpeg",
        Some("gif") => "image/gif",
        Some("webp") => "image/webp",
        Some("avif") => "image/avif",
        Some("ico") => "image/x-icon",
        Some("bmp") => "image/bmp",
        Some("woff") => "font/woff",
        Some("woff2") => "font/woff2",
        Some("ttf") => "font/ttf",
        Some("otf") => "font/otf",
        Some("js" | "mjs") => "text/javascript",
        Some("json") => "application/json",
        Some("txt") => "text/plain",
        _ => "application/octet-stream",
    }
}
