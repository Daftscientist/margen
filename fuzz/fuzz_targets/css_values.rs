//! CSS value, declaration-list and selector-list parsing (`cssparse`). The input is a property name and a value
//! separated by the first NUL byte; without a NUL the whole text is a declaration list and a selector list, and
//! the value is tried against a property chosen from the text.
#![no_main]

use libfuzzer_sys::fuzz_target;

/// Properties whose value grammars differ most (colours, lengths, calc, grids, fonts, transforms, images, custom).
const PROPERTIES: &[&str] = &[
    "color", "width", "margin", "font", "font-family", "background", "background-image", "border", "grid-template-areas",
    "grid-template-columns", "transform", "transition", "animation", "content", "counter-reset", "clip-path", "filter",
    "box-shadow", "src", "unicode-range", "--custom", "aspect-ratio", "inset", "container", "mask", "offset-path",
    "text-decoration", "font-variation-settings", "will-change", "quotes", "cursor", "list-style",
];

fuzz_target!(|data: &[u8]| {
    let (first, second) = margen_fuzz::split_nul(data);
    match second {
        Some(value) => {
            let _ = cssparse::parse_value(&first, &value);
        }
        None => {
            let _ = cssparse::parse_declarations(&first);
            let _ = cssparse::parse_selector_list(&first);
            let pick = data.iter().fold(0usize, |h, &b| h.wrapping_mul(31).wrapping_add(b as usize));
            let _ = cssparse::parse_value(PROPERTIES[pick % PROPERTIES.len()], &first);
        }
    }
});
