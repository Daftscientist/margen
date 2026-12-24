//! Syntax colouring for code blocks: a small tokenizer per language that marks keywords, types, strings, numbers,
//! comments and called functions with `<span class="...">`. Good enough to read by, and no dependency.

use crate::markdown::escape;

struct Syntax {
    keywords: &'static [&'static str],
    line_comment: &'static [&'static str],
    block_comment: bool,
    /// Capitalised identifiers are types.
    capital_types: bool,
}

const RUST: Syntax = Syntax {
    keywords: &[
        "as", "async", "await", "break", "const", "continue", "crate", "dyn", "else", "enum", "extern", "false", "fn", "for", "if", "impl", "in", "let", "loop",
        "match", "mod", "move", "mut", "pub", "ref", "return", "self", "Self", "static", "struct", "super", "trait", "true", "type", "unsafe", "use", "where",
        "while", "bool", "u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64", "f32", "f64", "usize", "str",
    ],
    line_comment: &["//"],
    block_comment: true,
    capital_types: true,
};

const C: Syntax = Syntax {
    keywords: &[
        "auto", "break", "case", "char", "const", "continue", "default", "do", "double", "else", "enum", "extern", "float", "for", "goto", "if", "inline",
        "int", "long", "register", "return", "short", "signed", "sizeof", "static", "struct", "switch", "typedef", "union", "unsigned", "void", "volatile",
        "while", "bool", "true", "false", "NULL", "size_t", "int8_t", "uint8_t", "int16_t", "uint16_t", "int32_t", "uint32_t", "int64_t", "uint64_t",
        "#include", "#define", "#if", "#endif", "#ifdef", "#ifndef",
    ],
    line_comment: &["//"],
    block_comment: true,
    capital_types: false,
};

const CPP: Syntax = Syntax {
    keywords: &[
        "auto", "break", "case", "catch", "char", "class", "const", "constexpr", "continue", "default", "delete", "do", "double", "else", "enum", "explicit",
        "extern", "false", "float", "for", "if", "inline", "int", "long", "namespace", "new", "noexcept", "nullptr", "operator", "private", "protected", "public",
        "return", "short", "signed", "sizeof", "static", "struct", "switch", "template", "this", "throw", "true", "try", "typedef", "typename", "union",
        "unsigned", "using", "virtual", "void", "while", "bool", "std", "#include", "#define", "#pragma",
    ],
    line_comment: &["//"],
    block_comment: true,
    capital_types: true,
};

const PYTHON: Syntax = Syntax {
    keywords: &[
        "False", "None", "True", "and", "as", "assert", "async", "await", "break", "class", "continue", "def", "del", "elif", "else", "except", "finally", "for",
        "from", "global", "if", "import", "in", "is", "lambda", "nonlocal", "not", "or", "pass", "raise", "return", "try", "while", "with", "yield", "self",
    ],
    line_comment: &["#"],
    block_comment: false,
    capital_types: true,
};

const TS: Syntax = Syntax {
    keywords: &[
        "async", "await", "break", "case", "catch", "class", "const", "constructor", "continue", "declare", "default", "delete", "do", "else", "export",
        "extends", "false", "finally", "for", "from", "function", "if", "implements", "import", "in", "instanceof", "interface", "let", "module", "new", "null",
        "of", "readonly", "return", "static", "super", "switch", "this", "throw", "true", "try", "type", "typeof", "undefined", "var", "void", "while",
        "string", "number", "boolean",
    ],
    line_comment: &["//"],
    block_comment: true,
    capital_types: true,
};

const SHELL: Syntax = Syntax {
    keywords: &["cd", "export", "if", "then", "fi", "for", "do", "done", "sudo"],
    line_comment: &["#"],
    block_comment: false,
    capital_types: false,
};

const IDL: Syntax = Syntax {
    keywords: &[
        "interface", "partial", "mixin", "includes", "dictionary", "enum", "callback", "namespace", "attribute", "readonly", "static", "const", "optional",
        "required", "sequence", "FrozenArray", "undefined", "boolean", "byte", "octet", "short", "long", "unsigned", "float", "double", "unrestricted",
        "DOMString", "USVString", "constructor", "or", "null", "true", "false",
    ],
    line_comment: &["//"],
    block_comment: true,
    capital_types: true,
};

fn syntax(lang: &str) -> Option<&'static Syntax> {
    Some(match lang {
        "rust" | "rs" => &RUST,
        "c" | "h" => &C,
        "cpp" | "c++" | "hpp" => &CPP,
        "python" | "py" | "pyi" => &PYTHON,
        "ts" | "typescript" | "js" | "javascript" => &TS,
        "sh" | "bash" | "shell" | "console" => &SHELL,
        "webidl" | "idl" => &IDL,
        _ => return None,
    })
}

fn span(class: &str, text: &str) -> String {
    format!("<span class=\"{class}\">{}</span>", escape(text))
}

/// Where the string that starts at `i` ends, or `None` when no string starts there. Python's triple quotes, JavaScript's
/// backticks, raw strings of Rust and C++, and Rust's plain strings go on over line ends.
fn string_end(lang: &str, chars: &[char], i: usize) -> Option<usize> {
    let at = |i: usize, s: &str| s.chars().enumerate().all(|(k, c)| chars.get(i + k) == Some(&c));
    let find = |from: usize, close: &str, escapes: bool| {
        let mut j = from;
        while j < chars.len() && !at(j, close) {
            j += if escapes && chars[j] == '\\' { 2 } else { 1 };
        }
        (j + close.chars().count()).min(chars.len())
    };
    match lang {
        "python" | "py" => {
            for quotes in ["\"\"\"", "\'\'\'"] {
                if at(i, quotes) {
                    return Some(find(i + 3, quotes, true));
                }
            }
        }
        "ts" | "typescript" | "js" | "javascript" if at(i, "`") => return Some(find(i + 1, "`", true)),
        "rust" if at(i, "r\"") || at(i, "r#") => {
            let hashes = chars[i + 1..].iter().take_while(|c| **c == '#').count();
            if chars.get(i + 1 + hashes) == Some(&'"') {
                return Some(find(i + 2 + hashes, &format!("\"{}", "#".repeat(hashes)), false));
            }
        }
        "cpp" if at(i, "R\"") => {
            let name: String = chars[i + 2..].iter().take_while(|c| **c != '(').collect();
            return Some(find(i + 3 + name.chars().count(), &format!("){name}\""), false));
        }
        "rust" if at(i, "\"") => return Some(find(i + 1, "\"", true)),
        _ => {}
    }
    let quote = chars[i];
    if quote != '"' && (quote != '\'' || lang == "rust") {
        return None;
    }
    let mut j = i + 1;
    while j < chars.len() && chars[j] != quote && chars[j] != '\n' {
        j += if chars[j] == '\\' { 2 } else { 1 };
    }
    Some((j + 1).min(chars.len()))
}

/// The code as HTML with highlighting spans (escaped either way).
pub fn highlight(lang: &str, code: &str) -> String {
    let Some(sx) = syntax(lang) else { return escape(code) };
    let chars: Vec<char> = code.chars().collect();
    let mut o = String::new();
    let mut i = 0;
    let starts = |i: usize, s: &str| -> bool {
        let n = s.chars().count();
        i + n <= chars.len() && chars[i..i + n].iter().copied().eq(s.chars())
    };
    while i < chars.len() {
        let c = chars[i];
        if let Some(lc) = sx.line_comment.iter().find(|lc| starts(i, lc)) {
            // `#include` is a directive in C, not a comment.
            if *lc == "#" && (lang == "c" || lang == "cpp") {
            } else {
                let start = i;
                while i < chars.len() && chars[i] != '\n' {
                    i += 1;
                }
                o.push_str(&span("c", &chars[start..i].iter().collect::<String>()));
                continue;
            }
        }
        if sx.block_comment && starts(i, "/*") {
            let start = i;
            i += 2;
            while i < chars.len() && !starts(i, "*/") {
                i += 1;
            }
            i = (i + 2).min(chars.len());
            o.push_str(&span("c", &chars[start..i].iter().collect::<String>()));
            continue;
        }
        if let Some(end) = string_end(lang, &chars, i) {
            o.push_str(&span("s", &chars[i..end].iter().collect::<String>()));
            i = end;
            continue;
        }
        if c.is_ascii_digit() && (i == 0 || !(chars[i - 1].is_alphanumeric() || chars[i - 1] == '_')) {
            let start = i;
            while i < chars.len() && (chars[i].is_ascii_alphanumeric() || chars[i] == '.' || chars[i] == '_') {
                i += 1;
            }
            o.push_str(&span("n", &chars[start..i].iter().collect::<String>()));
            continue;
        }
        if c.is_alphabetic() || c == '_' || (c == '#' && (lang == "c" || lang == "cpp")) {
            let start = i;
            i += 1;
            while i < chars.len() && (chars[i].is_alphanumeric() || chars[i] == '_') {
                i += 1;
            }
            let word: String = chars[start..i].iter().collect();
            let next = chars.get(i).copied();
            if sx.keywords.contains(&word.as_str()) {
                o.push_str(&span("k", &word));
            } else if (sx.capital_types && word.chars().next().is_some_and(|x| x.is_uppercase()) && !word.chars().all(|x| x.is_uppercase() || x == '_' || x.is_ascii_digit()))
                || (lang == "c" && word.starts_with("margen_") && next != Some('('))
            {
                o.push_str(&span("t", &word));
            } else if next == Some('(') || next == Some('!') && lang == "rust" {
                o.push_str(&span("f", &word));
            } else if word.chars().all(|x| x.is_uppercase() || x == '_' || x.is_ascii_digit()) && word.len() > 1 {
                o.push_str(&span("n", &word));
            } else {
                o.push_str(&escape(&word));
            }
            continue;
        }
        o.push_str(&escape(&c.to_string()));
        i += 1;
    }
    o
}

#[cfg(test)]
mod tests {
    use super::highlight;

    /// A string over several lines is one string, and the code after it is code again.
    #[test]
    fn strings_over_lines() {
        for (lang, code, string) in [
            ("python", "a = f(\"\"\"\n<li class=\"x\">Plum\n\"\"\").b", "\"\"\"\n<li class=\"x\">Plum\n\"\"\""),
            ("ts", "a = f(`\n<li class=\"x\">Plum\n`).b", "`\n<li class=\"x\">Plum\n`"),
            ("rust", "a = f(r#\"\n<li class=\"x\">Plum\n\"#).b", "r#\"\n<li class=\"x\">Plum\n\"#"),
            ("rust", "a = f(\"\n<li>Plum\n\").b", "\"\n<li>Plum\n\""),
            ("cpp", "a = f(R\"x(\n<li class=\"x\">Plum\n)x\").b", "R\"x(\n<li class=\"x\">Plum\n)x\""),
        ] {
            let want = format!("a = <span class=\"f\">f</span>(<span class=\"s\">{}</span>).b", crate::markdown::escape(string));
            assert_eq!(highlight(lang, code), want, "{lang}");
        }
    }

    #[test]
    fn strings_that_never_end() {
        for lang in ["python", "ts", "rust", "cpp", "c"] {
            for code in ["\"\"\"a\\", "`a\\", "r#\"a", "R\"x(a", "\"a\\", "R\"", "r#", "\"a\nb"] {
                let text = highlight(lang, code).replace("&quot;", "\"");
                assert!(text.contains('a') || !code.contains('a'), "{lang} {code}");
            }
        }
    }
}
