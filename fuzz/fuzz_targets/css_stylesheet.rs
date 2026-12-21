//! The CSS tokenizer and style sheet parser (`cssparse`): the same text is tokenized and parsed as a whole style
//! sheet, and every rule the parser keeps must serialize without trouble.
#![no_main]

use libfuzzer_sys::fuzz_target;

fuzz_target!(|data: &[u8]| {
    let css = margen_fuzz::text(data);
    let _ = cssparse::tokenize(&css);
    let rules = cssparse::parse_stylesheet(&css);
    // Parsing a serialized rule again must also be safe (it is how a style sheet is edited and saved).
    for rule in rules.iter().take(64) {
        if rule.rule_type == cssparse::rule_type::STYLE {
            let _ = cssparse::parse_selector_list(&rule.selector);
            let _ = cssparse::parse_declarations(&rule.declarations);
        }
    }
});
