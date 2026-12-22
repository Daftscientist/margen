// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The parts of an absolute URL that the controls look at. The engine gives hooks URLs its URL parser has already
//! serialized, so this only splits them; it does not resolve or normalise.

/// The scheme, host and port of an absolute URL.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct UrlParts<'a> {
    /// Lower-cased by the engine's parser; compared without regard to ASCII case here.
    pub scheme: &'a str,
    /// The host without brackets (an IPv6 address is given as `::1`, not `[::1]`); empty for URLs with no host
    /// (`data:`, `about:`) and for `file:` URLs of the local machine.
    pub host: &'a str,
    pub port: Option<u16>,
}

/// Splits `url`, or gives `None` when it has no scheme.
pub fn split(url: &str) -> Option<UrlParts<'_>> {
    let colon = url.find(':')?;
    let scheme = &url[..colon];
    if scheme.is_empty() || !scheme.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'+' || b == b'-' || b == b'.') {
        return None;
    }
    let rest = &url[colon + 1..];
    let Some(authority) = rest.strip_prefix("//") else {
        return Some(UrlParts { scheme, host: "", port: None });
    };
    let end = authority.find(['/', '?', '#']).unwrap_or(authority.len());
    let authority = &authority[..end];
    // Credentials come before the last '@'.
    let host_port = authority.rsplit_once('@').map_or(authority, |(_, host)| host);
    let (host, port) = if let Some(bracketed) = host_port.strip_prefix('[') {
        let close = bracketed.find(']')?;
        let port = bracketed[close + 1..].strip_prefix(':');
        (&bracketed[..close], port)
    } else {
        match host_port.rsplit_once(':') {
            Some((host, port)) => (host, Some(port)),
            None => (host_port, None),
        }
    };
    let port = match port {
        Some("") | None => None,
        Some(port) => Some(port.parse().ok()?),
    };
    Some(UrlParts { scheme, host, port })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn splits() {
        assert_eq!(split("https://example.com/a?b#c"), Some(UrlParts { scheme: "https", host: "example.com", port: None }));
        assert_eq!(split("http://user:pw@10.0.0.1:8080/"), Some(UrlParts { scheme: "http", host: "10.0.0.1", port: Some(8080) }));
        assert_eq!(split("http://[::1]:80/x"), Some(UrlParts { scheme: "http", host: "::1", port: Some(80) }));
        assert_eq!(split("file:///etc/passwd"), Some(UrlParts { scheme: "file", host: "", port: None }));
        assert_eq!(split("data:text/css,a"), Some(UrlParts { scheme: "data", host: "", port: None }));
        assert_eq!(split("no scheme"), None);
    }
}
