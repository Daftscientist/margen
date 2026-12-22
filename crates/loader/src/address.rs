// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! Private and local addresses, which [`crate::Controls`] refuses by default: a page must not make the host fetch
//! from its own machine, its local network or a cloud metadata service (server-side request forgery).
//!
//! The crate never resolves names (it has no network), so it can judge only what a URL says: addresses written in
//! the URL, `localhost` and well-known metadata names. A hook that resolves names itself (an HTTP client) should
//! check each address it is about to connect to with [`is_private_ip`] as well, since a public name can resolve to a
//! private address.

use core::net::{IpAddr, Ipv4Addr, Ipv6Addr};

/// Why a host is private, in words, or `None` for a host that may be public.
pub fn private_host_reason(host: &str) -> Option<&'static str> {
    let host = host.trim_end_matches('.');
    if let Some(ip) = parse_ip(host) {
        return private_ip_reason(ip);
    }
    let lower = |name: &str| host.eq_ignore_ascii_case(name);
    let ends = |suffix: &str| host.len() > suffix.len() && host[host.len() - suffix.len()..].eq_ignore_ascii_case(suffix);
    if lower("localhost") || ends(".localhost") {
        return Some("localhost is this machine");
    }
    if lower("metadata.google.internal") || lower("metadata") || lower("instance-data") || ends(".internal") {
        return Some("a cloud metadata or internal name");
    }
    if ends(".local") {
        return Some("a name on the local network (mDNS)");
    }
    None
}

/// Whether an address is private or local (see [`private_ip_reason`]).
pub fn is_private_ip(ip: IpAddr) -> bool {
    private_ip_reason(ip).is_some()
}

/// Why an address is not public, or `None`: loopback, unspecified, private (RFC 1918, unique local), shared (RFC
/// 6598), link-local (which holds the cloud metadata address 169.254.169.254), multicast and broadcast, and IPv6
/// addresses that carry such an IPv4 address.
pub fn private_ip_reason(ip: IpAddr) -> Option<&'static str> {
    match ip {
        IpAddr::V4(v4) => private_v4_reason(v4),
        IpAddr::V6(v6) => private_v6_reason(v6),
    }
}

fn private_v4_reason(ip: Ipv4Addr) -> Option<&'static str> {
    let [a, b, c, _] = ip.octets();
    if ip == Ipv4Addr::new(169, 254, 169, 254) {
        return Some("the cloud metadata address");
    }
    match (a, b, c) {
        (0, ..) => Some("an unspecified or this-network address (0.0.0.0/8)"),
        (127, ..) => Some("a loopback address (127.0.0.0/8)"),
        (10, ..) => Some("a private address (10.0.0.0/8)"),
        (172, 16..=31, _) => Some("a private address (172.16.0.0/12)"),
        (192, 168, _) => Some("a private address (192.168.0.0/16)"),
        (100, 64..=127, _) => Some("a shared address (100.64.0.0/10)"),
        (169, 254, _) => Some("a link-local address (169.254.0.0/16)"),
        (192, 0, 0) => Some("an IETF protocol address (192.0.0.0/24)"),
        (198, 18..=19, _) => Some("a benchmarking address (198.18.0.0/15)"),
        (224..=239, ..) => Some("a multicast address"),
        (240..=255, ..) => Some("a reserved or broadcast address"),
        _ => None,
    }
}

fn private_v6_reason(ip: Ipv6Addr) -> Option<&'static str> {
    if ip.is_loopback() {
        return Some("the IPv6 loopback address");
    }
    if ip.is_unspecified() {
        return Some("the unspecified IPv6 address");
    }
    // An IPv4 address mapped (::ffff:a.b.c.d), compatible (::a.b.c.d) or translated (64:ff9b::a.b.c.d) into IPv6 is
    // judged as the IPv4 address it carries.
    let segments = ip.segments();
    if let Some(v4) = ip.to_ipv4_mapped() {
        return private_v4_reason(v4);
    }
    if segments[..6] == [0; 6] || segments[..6] == [0x64, 0xff9b, 0, 0, 0, 0] {
        let [.., c, d] = segments;
        return private_v4_reason(Ipv4Addr::new((c >> 8) as u8, c as u8, (d >> 8) as u8, d as u8));
    }
    match segments[0] {
        s if s & 0xfe00 == 0xfc00 => Some("a unique local IPv6 address (fc00::/7)"),
        s if s & 0xffc0 == 0xfe80 => Some("a link-local IPv6 address (fe80::/10)"),
        s if s & 0xffc0 == 0xfec0 => Some("a site-local IPv6 address (fec0::/10)"),
        s if s & 0xff00 == 0xff00 => Some("a multicast IPv6 address"),
        _ => None,
    }
}

/// Parses a host as an IP address: an IPv6 address (with or without brackets), or an IPv4 address in any form the
/// URL standard accepts (`127.0.0.1`, `0x7f.1`, `2130706433`, `017700000001`).
pub fn parse_ip(host: &str) -> Option<IpAddr> {
    let host = host.strip_prefix('[').and_then(|h| h.strip_suffix(']')).unwrap_or(host);
    if host.contains(':') {
        return host.parse::<Ipv6Addr>().ok().map(IpAddr::V6);
    }
    parse_ipv4(host).map(IpAddr::V4)
}

/// The URL standard's IPv4 parser: up to four parts, each decimal, octal (leading 0) or hexadecimal (0x), the last
/// filling the remaining bytes.
fn parse_ipv4(host: &str) -> Option<Ipv4Addr> {
    let host = host.strip_suffix('.').unwrap_or(host);
    if host.is_empty() {
        return None;
    }
    let mut numbers = [0u64; 4];
    let mut count = 0;
    for part in host.split('.') {
        if count == 4 {
            return None;
        }
        numbers[count] = parse_ipv4_number(part)?;
        count += 1;
    }
    let (last, init) = numbers[..count].split_last()?;
    if init.iter().any(|&n| n > 255) || *last >= 1u64 << (8 * (5 - count)) {
        return None;
    }
    let mut value = *last;
    for (i, &n) in init.iter().enumerate() {
        value += n << (8 * (3 - i));
    }
    Some(Ipv4Addr::from(value as u32))
}

fn parse_ipv4_number(part: &str) -> Option<u64> {
    if part.is_empty() {
        return None;
    }
    let (digits, radix) = if let Some(hex) = part.strip_prefix("0x").or_else(|| part.strip_prefix("0X")) {
        (hex, 16)
    } else if part.len() > 1 && part.starts_with('0') {
        (&part[1..], 8)
    } else {
        (part, 10)
    };
    if digits.is_empty() {
        return Some(0);
    }
    if digits.len() > 12 {
        return None;
    }
    u64::from_str_radix(digits, radix).ok()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ipv4_forms() {
        assert_eq!(parse_ip("127.0.0.1"), Some(IpAddr::V4(Ipv4Addr::LOCALHOST)));
        assert_eq!(parse_ip("2130706433"), Some(IpAddr::V4(Ipv4Addr::LOCALHOST)));
        assert_eq!(parse_ip("0x7f.1"), Some(IpAddr::V4(Ipv4Addr::LOCALHOST)));
        assert_eq!(parse_ip("017700000001"), Some(IpAddr::V4(Ipv4Addr::LOCALHOST)));
        assert_eq!(parse_ip("example.com"), None);
        assert_eq!(parse_ip("1.2.3.4.5"), None);
        assert_eq!(parse_ip("256.1.1.1"), None);
    }

    #[test]
    fn private() {
        for host in ["127.0.0.1", "10.1.2.3", "172.20.0.1", "192.168.1.1", "169.254.169.254", "::1", "[::1]", "fd00::1", "fe80::1", "::ffff:10.0.0.1", "localhost", "a.localhost", "metadata.google.internal", "0.0.0.0"] {
            assert!(private_host_reason(host).is_some(), "{host} is private");
        }
        for host in ["93.184.216.34", "example.com", "2606:4700::1111", "172.32.0.1", "8.8.8.8"] {
            assert!(private_host_reason(host).is_none(), "{host} is public");
        }
    }
}
