// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Test input: a few declarations as the real binding writes them.

impl EventListener {
    /// Makes a listener from a function.
    pub fn new(f: impl Fn(&Event) + Send + 'static) -> EventListener {
    }
}

pub trait ElementMethods {
    /// `Element.DOMString? getAttribute(DOMString qualifiedName)`
    fn get_attribute(&self, qualified_name: &str) -> Result<Option<String>, DomException>;
}

impl Element {
    /// `Element.attribute DOMString id; (getter)`
    pub fn id(&self) -> String {
    }
    /// `Element.attribute DOMString id; (setter)`
    pub fn set_id(&self, value: &str) -> Result<(), DomException> {
    }
    /// `Element.attribute DOMTokenList classList; (getter)`
    pub fn class_list(&self) -> DomTokenList {
    }
}

impl DomTokenList {
    /// `DOMTokenList.undefined add(DOMString... tokens)`
    pub fn add(&self, tokens: &[&str]) -> Result<(), DomException> {
    }
    /// `DOMTokenList.boolean contains(DOMString token)`
    pub fn contains(&self, token: &str) -> Result<bool, DomException> {
    }
}
