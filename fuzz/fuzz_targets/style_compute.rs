//! The cascade, the style builder and computed style (`cssstyle`): the input is the text of a style sheet and,
//! after the first NUL byte, optionally the page it applies to (a whole HTML document; otherwise the fixed page).
//! Every element's computed value is read for a set of properties and for the properties the style sheet itself
//! names. Media queries, viewport units, `calc()`, custom properties and `@layer`, `@container` and `@supports`
//! blocks all end up here.
#![no_main]

use libfuzzer_sys::fuzz_target;

/// Properties read from every element, in addition to those the input names: the ones whose computation needs the
/// parent's style, the font, the viewport, or other properties.
const ALWAYS: &[&str] = &[
    "display", "position", "float", "color", "font-size", "font-family", "line-height", "width", "height", "margin",
    "padding-left", "border", "background", "content", "counter-increment", "transform", "animation", "grid-template-columns",
    "flex", "inset", "--a", "--b", "all", "zoom", "writing-mode",
];

fuzz_target!(|data: &[u8]| {
    let (css, page) = margen_fuzz::split_nul(data);
    let page = page.map(|p| p.into_owned()).unwrap_or_else(|| format!("<!DOCTYPE html><html><head><title>t</title></head>{}</html>", margen_fuzz::FIXTURE_BODY));
    // The style sheet goes into the page's head through the parser, as an author's would.
    let html = page.replacen("</head>", &format!("<style>{css}</style></head>"), 1);
    let html = if html == page { format!("<style>{css}</style>{page}") } else { html };

    let doc = margen_fuzz::styled_document(&html);
    let names = margen_fuzz::property_names(&css, 24);
    margen_fuzz::for_each_element(&doc.node(), 20, |element| {
        for property in ALWAYS.iter().copied().chain(names.iter().map(String::as_str)) {
            let _ = cssstyle::computed_value(element, property);
        }
    });
    // Free the document, then let the engine run what that queued.
    drop(doc);
    margen_fuzz::settle();
});
