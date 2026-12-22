// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! Allow and deny rules for [`crate::Controls`].

use alloc::string::String;

use crate::request::{Kind, Request};
use crate::url;

/// A rule that matches requests. Every part that is set must match; a rule with no parts matches every request.
///
/// ```
/// use loader::{Kind, Request, Rule};
/// let fonts_from_cdn = Rule::new().scheme("https").host("*.example-cdn.com").kind(Kind::Font);
/// assert!(fonts_from_cdn.matches(&Request::get("https://fonts.example-cdn.com/a.woff2", Kind::Font)));
/// assert!(!fonts_from_cdn.matches(&Request::get("https://example-cdn.com/a.woff2", Kind::Font)));
/// assert!(!fonts_from_cdn.matches(&Request::get("https://fonts.example-cdn.com/a.png", Kind::Image)));
/// ```
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Rule {
    /// The URL's scheme (`"https"`), compared without regard to ASCII case.
    pub scheme: Option<String>,
    /// The URL's host: a name or address compared without regard to ASCII case, `"*.example.com"` for every
    /// subdomain of example.com (not example.com itself, as in Content-Security-Policy), or `"*"` for any host.
    pub host: Option<String>,
    /// A pattern for the whole URL, where `*` stands for any run of characters (`"https://example.com/static/*"`).
    pub url: Option<String>,
    /// What the request is for.
    pub kind: Option<Kind>,
}

impl Rule {
    /// A rule with no parts, which matches every request.
    pub fn new() -> Rule {
        Rule::default()
    }

    pub fn scheme(mut self, scheme: &str) -> Rule {
        self.scheme = Some(scheme.into());
        self
    }

    pub fn host(mut self, host: &str) -> Rule {
        self.host = Some(host.into());
        self
    }

    pub fn url(mut self, pattern: &str) -> Rule {
        self.url = Some(pattern.into());
        self
    }

    pub fn kind(mut self, kind: Kind) -> Rule {
        self.kind = Some(kind);
        self
    }

    /// Whether `request` matches every part of the rule that is set.
    pub fn matches(&self, request: &Request) -> bool {
        if self.kind.is_some_and(|kind| kind != request.kind) {
            return false;
        }
        if let Some(pattern) = &self.url {
            if !glob(pattern.as_bytes(), request.url.as_bytes()) {
                return false;
            }
        }
        if self.scheme.is_none() && self.host.is_none() {
            return true;
        }
        let Some(parts) = url::split(&request.url) else { return false };
        if self.scheme.as_deref().is_some_and(|scheme| !scheme.eq_ignore_ascii_case(parts.scheme)) {
            return false;
        }
        match &self.host {
            None => true,
            Some(pattern) => host_matches(pattern, parts.host),
        }
    }
}

fn host_matches(pattern: &str, host: &str) -> bool {
    let pattern = pattern.strip_prefix('[').and_then(|p| p.strip_suffix(']')).unwrap_or(pattern);
    if pattern == "*" {
        return true;
    }
    if let Some(suffix) = pattern.strip_prefix("*.") {
        return host.len() > suffix.len() + 1
            && host[host.len() - suffix.len()..].eq_ignore_ascii_case(suffix)
            && host.as_bytes()[host.len() - suffix.len() - 1] == b'.';
    }
    pattern.eq_ignore_ascii_case(host)
}

/// Matches `text` against `pattern`, where `*` stands for any run of bytes (iterative, with backtracking to the last
/// star only, so it takes time proportional to the product of the lengths at worst).
pub(crate) fn glob(pattern: &[u8], text: &[u8]) -> bool {
    let (mut p, mut t) = (0, 0);
    let mut star: Option<(usize, usize)> = None;
    while t < text.len() {
        if p < pattern.len() && pattern[p] == b'*' {
            star = Some((p, t));
            p += 1;
        } else if p < pattern.len() && pattern[p] == text[t] {
            p += 1;
            t += 1;
        } else if let Some((star_p, star_t)) = star {
            p = star_p + 1;
            t = star_t + 1;
            star = Some((star_p, star_t + 1));
        } else {
            return false;
        }
    }
    pattern[p..].iter().all(|&b| b == b'*')
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn globs() {
        assert!(glob(b"https://a.com/*", b"https://a.com/x/y.css"));
        assert!(glob(b"*.css", b"https://a.com/x/y.css"));
        assert!(!glob(b"*.css", b"https://a.com/x/y.png"));
        assert!(glob(b"*", b""));
        assert!(glob(b"a*b*c", b"aXXbYYc"));
        assert!(!glob(b"a*b*c", b"aXXbYY"));
    }

    #[test]
    fn hosts() {
        assert!(host_matches("example.com", "EXAMPLE.com"));
        assert!(host_matches("*.example.com", "a.b.example.com"));
        assert!(!host_matches("*.example.com", "example.com"));
        assert!(!host_matches("*.example.com", "badexample.com"));
        assert!(host_matches("[::1]", "::1"));
        assert!(host_matches("*", "anything"));
    }
}
