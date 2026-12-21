//! Selector parsing and matching (`domtree` with the style layer of `cssstyle`): `querySelector`, `querySelectorAll`
//! and `matches` with a hostile selector, on a fixed page with every kind of element, or on the page that follows the
//! first NUL byte of the input.
#![no_main]

use libfuzzer_sys::fuzz_target;

fuzz_target!(|data: &[u8]| {
    let (selector, page) = margen_fuzz::split_nul(data);
    let own_page = page.map(|html| margen_fuzz::styled_document(&html));
    let doc = own_page.as_ref().unwrap_or_else(|| margen_fuzz::fixture_document());
    let root = doc.node();

    // An invalid selector is a normal error answer; the three entry points share a parser but not a matcher.
    let _ = root.query_selector(&selector);
    let _ = root.query_selector_all_count(&selector);
    // Matching against particular elements exercises ancestor, sibling and structural pseudo-classes from inside.
    let mut budget = 24;
    margen_fuzz::for_each_element(&root, 24, |element| {
        if budget > 0 {
            budget -= 1;
            let _ = element.matches(&selector);
        }
    });
    drop(root);
    drop(own_page);
    margen_fuzz::settle();
});
