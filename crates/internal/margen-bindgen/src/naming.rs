//! Names: C and Rust spellings of IDL names, and WebKit's rules for the C++ names its bindings call.

/// Splits an IDL identifier into words at case changes, keeping acronyms together: `HTMLInputElement` gives
/// `HTML Input Element`, `getBoundingClientRect` gives `get Bounding Client Rect`, `baseURI` gives `base URI`,
/// `margin-top` gives `margin top`. SVG names its interfaces after elements, some of one letter, so its prefix is a word of
/// its own and the element's name stays whole: `SVGAElement` gives `SVG A Element`, `SVGFEBlendElement` gives
/// `SVG FE Blend Element` and `SVGTSpanElement` gives `SVG TSpan Element`.
pub fn words(name: &str) -> Vec<String> {
    if let Some(rest) = name.strip_prefix("SVG").filter(|rest| rest.starts_with(|c: char| c.is_ascii_uppercase())) {
        let mut out = vec!["SVG".to_string()];
        match SVG_ELEMENTS_IN_ONE_WORD.iter().find(|element| rest.starts_with(**element)) {
            Some(element) => {
                out.push(element.to_string());
                out.extend(split_words(&rest[element.len()..]));
            }
            None => out.extend(split_words(rest)),
        }
        return out;
    }
    split_words(name)
}

/// The SVG elements whose interface has two capitals at the start of the element's name (`<tspan>`, `<tref>`, `<mpath>`).
const SVG_ELEMENTS_IN_ONE_WORD: &[&str] = &["TSpan", "TRef", "MPath"];

fn split_words(name: &str) -> Vec<String> {
    // `getBBox` is `get BBox` (bounding box), not `get B Box`.
    let name = &name.replace("BBox", "Bbox");
    let chars: Vec<char> = name.chars().collect();
    let mut out: Vec<String> = Vec::new();
    let mut cur = String::new();
    for i in 0..chars.len() {
        let c = chars[i];
        if c == '-' || c == '_' || c == ' ' {
            if !cur.is_empty() {
                out.push(std::mem::take(&mut cur));
            }
            continue;
        }
        if !cur.is_empty() {
            let prev = chars[i - 1];
            let next = chars.get(i + 1).copied();
            // A digit run starts a word when an upper-case letter follows it (`Matrix2DInit` is `Matrix 2D Init`);
            // otherwise it stays with its word (`p1`, `m11`, `translate3d`).
            let digit_word = c.is_ascii_digit() && prev.is_alphabetic() && {
                let mut j = i;
                while j < chars.len() && chars[j].is_ascii_digit() {
                    j += 1;
                }
                chars.get(j).is_some_and(|n| n.is_uppercase())
            };
            let boundary =
                (c.is_uppercase() && prev.is_lowercase()) || (c.is_uppercase() && prev.is_uppercase() && next.is_some_and(|n| n.is_lowercase())) || digit_word;
            if boundary {
                out.push(std::mem::take(&mut cur));
            }
        }
        cur.push(c);
    }
    if !cur.is_empty() {
        out.push(cur);
    }
    out
}

/// `HTMLInputElement` to `html_input_element`.
pub fn snake(name: &str) -> String {
    words(name).iter().map(|w| w.to_lowercase()).collect::<Vec<_>>().join("_")
}

/// `HTMLInputElement` to `HTML_INPUT_ELEMENT`.
pub fn upper_snake(name: &str) -> String {
    words(name).iter().map(|w| w.to_uppercase()).collect::<Vec<_>>().join("_")
}

/// Rust type name: `HTMLInputElement` to `HtmlInputElement`, `DOMTokenList` to `DomTokenList`.
pub fn rust_type(name: &str) -> String {
    words(name)
        .iter()
        .map(|w| {
            let mut cs = w.chars();
            match cs.next() {
                Some(f) => f.to_uppercase().collect::<String>() + &cs.as_str().to_lowercase(),
                None => String::new(),
            }
        })
        .collect()
}

const RUST_KEYWORDS: &[&str] = &[
    "as", "async", "await", "box", "break", "const", "continue", "crate", "do", "dyn", "else", "enum", "extern", "false", "final", "fn", "for", "gen", "if",
    "impl", "in", "let", "loop", "macro", "match", "mod", "move", "mut", "override", "priv", "pub", "ref", "return", "self", "static", "struct", "super",
    "trait", "true", "try", "type", "typeof", "unsafe", "unsized", "use", "virtual", "where", "while", "yield", "abstract", "become",
];

/// A Rust identifier: snake case, with a trailing underscore for keywords (`type` becomes `type_`).
pub fn rust_ident(name: &str) -> String {
    let s = snake(name);
    let s = if s.starts_with(|c: char| c.is_ascii_digit()) { format!("_{s}") } else { s };
    if RUST_KEYWORDS.contains(&s.as_str()) {
        format!("{s}_")
    } else {
        s
    }
}

/// A field name of a `#[repr(C)]` struct in the Rust `ffi` modules: the C name, as a raw identifier if it is a Rust keyword
/// (`box` becomes `r#box`). The C names never use `self`, `super` or `crate`, which cannot be raw.
pub fn ffi_field(c_name: &str) -> String {
    if RUST_KEYWORDS.contains(&c_name) {
        format!("r#{c_name}")
    } else {
        c_name.to_string()
    }
}

const C_KEYWORDS: &[&str] = &[
    "auto",
    "break",
    "case",
    "char",
    "const",
    "continue",
    "default",
    "do",
    "double",
    "else",
    "enum",
    "extern",
    "float",
    "for",
    "goto",
    "if",
    "inline",
    "int",
    "long",
    "register",
    "restrict",
    "return",
    "short",
    "signed",
    "sizeof",
    "static",
    "struct",
    "switch",
    "typedef",
    "union",
    "unsigned",
    "void",
    "volatile",
    "while",
    "bool",
    "true",
    "false",
    "self",
    "result",
    "class",
    "new",
    "delete",
    "this",
    "template",
    "typename",
    "namespace",
    "operator",
    "private",
    "protected",
    "public",
    "virtual",
    "explicit",
    "friend",
    "mutable",
    "using",
    "catch",
    "throw",
    "try",
    "and",
    "or",
    "not",
    "xor",
    "document",
    "impl",
];

/// A C parameter or field name: snake case, with a trailing underscore for C and C++ keywords and for names the generated
/// code uses itself (`self`, `result`, `document`, `impl`).
pub fn c_ident(name: &str) -> String {
    let s = snake(name);
    let s = if s.starts_with(|c: char| c.is_ascii_digit()) { format!("_{s}") } else { s };
    if C_KEYWORDS.contains(&s.as_str()) {
        format!("{s}_")
    } else {
        s
    }
}

/// The upper-case C name of an enumeration value: `"smooth"` to `SMOOTH`, `""` to `EMPTY`, `"2d"` to `_2D`,
/// `"no-preference"` to `NO_PREFERENCE`, `"isolate-override"` to `ISOLATE_OVERRIDE`.
pub fn enum_value_c(value: &str) -> String {
    if value.is_empty() {
        return "EMPTY".into();
    }
    let mut s: String = value.chars().map(|c| if c.is_ascii_alphanumeric() { c.to_ascii_uppercase() } else { '_' }).collect();
    if s.starts_with(|c: char| c.is_ascii_digit()) {
        s.insert(0, '_');
    }
    s
}

/// The Rust variant name of an enumeration value: `"no-preference"` to `NoPreference`, `""` to `Empty`, `"2d"` to `_2d`.
pub fn enum_value_rust(value: &str) -> String {
    if value.is_empty() {
        return "Empty".into();
    }
    let mut out = String::new();
    for part in value.split(|c: char| !c.is_ascii_alphanumeric()).filter(|p| !p.is_empty()) {
        let mut cs = part.chars();
        if let Some(f) = cs.next() {
            out.extend(f.to_uppercase());
            out.push_str(cs.as_str());
        }
    }
    if out.is_empty() {
        out = "Value".into();
    }
    if out.starts_with(|c: char| c.is_ascii_digit()) {
        out.insert(0, '_');
    }
    out
}

/// WebKit's `WK_ucfirst` (CodeGenerator.pm).
pub fn wk_ucfirst(s: &str) -> String {
    let mut cs = s.chars();
    let mut r = match cs.next() {
        Some(f) => f.to_uppercase().collect::<String>() + cs.as_str(),
        None => return String::new(),
    };
    let fix = |r: &mut String, from: &str, to: &str, cond: bool| {
        if cond {
            *r = r.replacen(from, to, 1);
        }
    };
    let rc = r.clone();
    fix(&mut r, "Xml", "XML", rc.starts_with("Xml") && rc[3..].chars().next().is_some_and(|c| !c.is_ascii_lowercase()));
    fix(&mut r, "Svg", "SVG", rc.starts_with("Svg"));
    fix(&mut r, "Srgb", "SRGB", rc.starts_with("Srgb"));
    fix(&mut r, "Cenc", "cenc", rc.starts_with("Cenc"));
    fix(&mut r, "Cbcs", "cbcs", rc.starts_with("Cbcs"));
    fix(&mut r, "Pq", "PQ", rc == "Pq");
    fix(&mut r, "Hlg", "HLG", rc.starts_with("Hlg"));
    fix(&mut r, "Ios", "iOS", rc.starts_with("Ios"));
    fix(&mut r, "Hls", "HLS", rc.starts_with("Hls"));
    r
}

/// WebKit's `WK_lcfirst` (CodeGenerator.pm): `URL` becomes `url`, `CSSText` becomes `cssText`.
pub fn wk_lcfirst(s: &str) -> String {
    let mut cs = s.chars();
    let mut r = match cs.next() {
        Some(f) => f.to_lowercase().collect::<String>() + cs.as_str(),
        None => return String::new(),
    };
    for (from, to) in [("dOM", "dom"), ("hTML", "html"), ("uRL", "url"), ("jS", "js"), ("xML", "xml"), ("xSLT", "xslt"), ("cSS", "css"), ("rTC", "rtc")] {
        if r.starts_with(from) {
            r = r.replacen(from, to, 1);
        }
    }
    r
}

/// WebKit's C++ enumerator name for an IDL enumeration value (`GetEnumerationValueName` in CodeGeneratorJS.pm).
pub fn cpp_enumerator(value: &str) -> String {
    if value.is_empty() {
        return "EmptyString".into();
    }
    if value == "webrtc" {
        return "WebRTC".into();
    }
    let mut s: String = value.split('-').map(wk_ucfirst).collect();
    if s.starts_with(|c: char| c.is_ascii_digit()) {
        s.insert(0, '_');
    }
    s
}

fn is_class_name_word_boundary(name: &str, i: isize) -> bool {
    let len = name.len() as isize;
    let i = if i < 0 { i + len } else { i };
    if i < 0 || i > len {
        return false;
    }
    if i == 0 || i == len {
        return true;
    }
    let check: Vec<char> = name[(i - 1) as usize..].chars().collect();
    let lower_then_upper = check.len() >= 2 && !check[0].is_ascii_uppercase() && check[1].is_ascii_uppercase();
    let upper_upper_lower = check.len() >= 3 && check[0].is_ascii_uppercase() && check[1].is_ascii_uppercase() && !check[2].is_ascii_uppercase();
    lower_then_upper || upper_upper_lower
}

fn is_prefix_removable(class: &str, name: &str, i: usize) -> bool {
    let ii = i as isize;
    is_class_name_word_boundary(name, ii)
        && ((is_class_name_word_boundary(class, ii) && class.get(..i) == name.get(..i))
            || (is_class_name_word_boundary(class, -ii) && class.len() >= i && class.get(class.len() - i..) == name.get(..i)))
}

/// WebKit's name for an enumeration or dictionary declared in the same file as an interface: it is nested in the interface's
/// class, with words shared with the class name removed from its start (`GetNestedClassName` in CodeGeneratorJS.pm):
/// `MutationObserverInit` in `MutationObserver` becomes `MutationObserver::Init`.
pub fn nested_class_name(class: &str, name: &str) -> String {
    let member = wk_ucfirst(name);
    let len = member.len();
    let mut longest = 0;
    let bytes: Vec<char> = member.chars().collect();
    if bytes.len() >= 2 && bytes[0].is_ascii_uppercase() {
        for i in 2..len.saturating_sub(1) {
            if is_prefix_removable(class, &member, i) {
                longest = i;
            }
        }
    }
    format!("{class}::{}", &member[longest..])
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn snake_cases() {
        assert_eq!(snake("HTMLInputElement"), "html_input_element");
        assert_eq!(snake("getBoundingClientRect"), "get_bounding_client_rect");
        assert_eq!(snake("innerHTML"), "inner_html");
        assert_eq!(snake("baseURI"), "base_uri");
        assert_eq!(snake("DOMTokenList"), "dom_token_list");
        assert_eq!(snake("CSSStyleDeclaration"), "css_style_declaration");
        assert_eq!(snake("querySelectorAll"), "query_selector_all");
        assert_eq!(snake("clientX"), "client_x");
        assert_eq!(snake("margin-top"), "margin_top");
        assert_eq!(snake("DOMMatrix2DInit"), "dom_matrix_2d_init");
        assert_eq!(snake("is2D"), "is_2d");
        assert_eq!(snake("p1"), "p1");
        assert_eq!(snake("m11"), "m11");
        assert_eq!(snake("toJSON"), "to_json");
        assert_eq!(snake("SVGAElement"), "svg_a_element");
        assert_eq!(snake("SVGSVGElement"), "svg_svg_element");
        assert_eq!(snake("SVGFEBlendElement"), "svg_fe_blend_element");
        assert_eq!(snake("SVGFEFuncRElement"), "svg_fe_func_r_element");
        assert_eq!(snake("SVGTSpanElement"), "svg_tspan_element");
        assert_eq!(snake("SVGMPathElement"), "svg_mpath_element");
        assert_eq!(snake("SVGAnimatedLengthList"), "svg_animated_length_list");
        assert_eq!(snake("createSVGLength"), "create_svg_length");
        assert_eq!(snake("getBBox"), "get_bbox");
        assert_eq!(snake("getScreenCTM"), "get_screen_ctm");
    }

    #[test]
    fn rust_names() {
        assert_eq!(rust_type("HTMLInputElement"), "HtmlInputElement");
        assert_eq!(rust_type("DOMTokenList"), "DomTokenList");
        assert_eq!(rust_type("SVGGElement"), "SvgGElement");
        assert_eq!(rust_type("SVGTSpanElement"), "SvgTspanElement");
        assert_eq!(rust_ident("type"), "type_");
        assert_eq!(enum_value_rust("no-preference"), "NoPreference");
        assert_eq!(enum_value_rust(""), "Empty");
    }

    #[test]
    fn webkit_cpp_names() {
        assert_eq!(cpp_enumerator("smooth"), "Smooth");
        assert_eq!(cpp_enumerator("no-preference"), "NoPreference");
        assert_eq!(cpp_enumerator(""), "EmptyString");
        assert_eq!(nested_class_name("MutationObserver", "MutationObserverInit"), "MutationObserver::Init");
        assert_eq!(nested_class_name("Node", "GetRootNodeOptions"), "Node::GetRootNodeOptions");
        assert_eq!(nested_class_name("TextTrack", "TextTrackKind"), "TextTrack::Kind");
        assert_eq!(wk_lcfirst("CSSText"), "cssText");
        assert_eq!(wk_ucfirst("xmlbase"), "Xmlbase");
    }
}
