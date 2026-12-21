//! The WHATWG URL parser (the `url` crate), shaped like the web's `URL` object.
//!
//! The getters and setters are the ones of the URL Standard's API (`protocol`, `host`, `pathname`, ...), so a caller
//! that implements `URL`, `<a href>` or `location` over this type gets the same answers the standard's tests expect.

use alloc::string::String;

/// A parsed URL. Every getter returns what the web's `URL` attribute of the same name returns.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Url(::url::Url);

/// Why a string is not a URL.
pub type ParseError = ::url::ParseError;

impl Url {
    /// Parse `input`, relative to `base` when there is one. Equivalent to `new URL(input, base)`.
    pub fn parse(input: &str, base: Option<&str>) -> Result<Url, ParseError> {
        let base = match base {
            Some(base) => Some(::url::Url::parse(base)?),
            None => None,
        };
        ::url::Url::options().base_url(base.as_ref()).parse(input).map(Url)
    }

    /// `URL.canParse`: whether `parse` would succeed.
    pub fn can_parse(input: &str, base: Option<&str>) -> bool {
        Url::parse(input, base).is_ok()
    }

    /// Equivalent to `url.href`.
    pub fn href(&self) -> &str {
        ::url::quirks::href(&self.0)
    }

    /// Equivalent to `url.origin`: the ASCII serialization of the origin, `"null"` for an opaque one.
    pub fn origin(&self) -> String {
        ::url::quirks::origin(&self.0)
    }

    /// Equivalent to `url.protocol` (with the trailing colon).
    pub fn protocol(&self) -> &str {
        ::url::quirks::protocol(&self.0)
    }

    /// Equivalent to `url.username`.
    pub fn username(&self) -> &str {
        ::url::quirks::username(&self.0)
    }

    /// Equivalent to `url.password`.
    pub fn password(&self) -> &str {
        ::url::quirks::password(&self.0)
    }

    /// Equivalent to `url.host` (host name and, when it is not the scheme's default, the port).
    pub fn host(&self) -> &str {
        ::url::quirks::host(&self.0)
    }

    /// Equivalent to `url.hostname`.
    pub fn hostname(&self) -> &str {
        ::url::quirks::hostname(&self.0)
    }

    /// Equivalent to `url.port`: empty when there is none or it is the scheme's default.
    pub fn port(&self) -> &str {
        ::url::quirks::port(&self.0)
    }

    /// Equivalent to `url.pathname`.
    pub fn pathname(&self) -> &str {
        ::url::quirks::pathname(&self.0)
    }

    /// Equivalent to `url.search` (empty, or starting with `?`).
    pub fn search(&self) -> &str {
        ::url::quirks::search(&self.0)
    }

    /// Equivalent to `url.hash` (empty, or starting with `#`).
    pub fn hash(&self) -> &str {
        ::url::quirks::hash(&self.0)
    }

    /// Equivalent to assigning `url.href`. On failure the URL is unchanged.
    pub fn set_href(&mut self, value: &str) -> Result<(), ParseError> {
        ::url::quirks::set_href(&mut self.0, value)
    }

    /// Equivalent to assigning `url.protocol`. A value the standard ignores leaves the URL unchanged.
    pub fn set_protocol(&mut self, value: &str) {
        let _ = ::url::quirks::set_protocol(&mut self.0, value);
    }

    /// Equivalent to assigning `url.username`.
    pub fn set_username(&mut self, value: &str) {
        let _ = ::url::quirks::set_username(&mut self.0, value);
    }

    /// Equivalent to assigning `url.password`.
    pub fn set_password(&mut self, value: &str) {
        let _ = ::url::quirks::set_password(&mut self.0, value);
    }

    /// Equivalent to assigning `url.host` (a host name, optionally followed by `:port`).
    pub fn set_host(&mut self, value: &str) {
        let _ = ::url::quirks::set_host(&mut self.0, value);
    }

    /// Equivalent to assigning `url.hostname`.
    pub fn set_hostname(&mut self, value: &str) {
        let _ = ::url::quirks::set_hostname(&mut self.0, value);
    }

    /// Equivalent to assigning `url.port`.
    pub fn set_port(&mut self, value: &str) {
        let _ = ::url::quirks::set_port(&mut self.0, value);
    }

    /// Equivalent to assigning `url.pathname`.
    pub fn set_pathname(&mut self, value: &str) {
        ::url::quirks::set_pathname(&mut self.0, value);
    }

    /// Equivalent to assigning `url.search`.
    pub fn set_search(&mut self, value: &str) {
        ::url::quirks::set_search(&mut self.0, value);
    }

    /// Equivalent to assigning `url.hash`.
    pub fn set_hash(&mut self, value: &str) {
        ::url::quirks::set_hash(&mut self.0, value);
    }
}

impl core::fmt::Display for Url {
    fn fmt(&self, f: &mut core::fmt::Formatter<'_>) -> core::fmt::Result {
        f.write_str(self.href())
    }
}

/// The ASCII form of a domain (`domainToASCII`): IDNA processing as the URL Standard defines it. Empty on failure.
pub fn domain_to_ascii(domain: &str) -> String {
    ::url::quirks::domain_to_ascii(domain)
}

/// The Unicode form of a domain (`domainToUnicode`).
pub fn domain_to_unicode(domain: &str) -> String {
    ::url::quirks::domain_to_unicode(domain)
}
