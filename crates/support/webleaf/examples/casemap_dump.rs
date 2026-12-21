//! Prints the case mappings ICU4X gives in the format of `compare/icu_casemap.cpp`, so the two outputs can be diffed.

use webleaf::unicode::{case_fold, to_lowercase, to_uppercase};

fn hex(s: &str) -> String {
    s.chars()
        .map(|c| format!("{:04X}", c as u32))
        .collect::<Vec<_>>()
        .join(" ")
}

fn main() {
    // The code points to print are the ones the C++ side prints: assigned and alphabetic in its Unicode version. The
    // list comes in on stdin (one hex code point per line, from `icu_casemap | cut -f1 | sort -u`).
    let mut input = String::new();
    std::io::Read::read_to_string(&mut std::io::stdin(), &mut input).unwrap();
    let locales = [
        ("und", None),
        ("tr", Some("tr")),
        ("lt", Some("lt")),
        ("el", Some("el")),
    ];
    for line in input.lines() {
        let c = char::from_u32(u32::from_str_radix(line.trim(), 16).unwrap()).unwrap();
        let s = c.to_string();
        for (name, locale) in locales {
            println!(
                "{line}\t{name}\tU {}\tL {}",
                hex(&to_uppercase(&s, locale)),
                hex(&to_lowercase(&s, locale))
            );
        }
        println!(
            "{line}\tfold\t{}\t{}",
            hex(&case_fold(&s, false)),
            hex(&case_fold(&s, true))
        );
    }
    let strings = [
        "\u{3A3}",
        "A\u{3A3}",
        "A\u{3A3}B",
        "A\u{3A3}.",
        "\u{391}\u{3A3} ",
        "I\u{307}",
        "\u{130}",
        "i\u{307}",
        "I\u{300}",
        "i\u{307}\u{300}",
        "\u{3AC}",
        "\u{386}",
        "\u{3B9}\u{308}\u{301}",
        "\u{FB03}",
        "\u{DF}",
        "\u{1E9E}",
        "\u{149}",
        "\u{1F0}",
        "\u{1F80}",
        "\u{1FB3}",
        "\u{345}",
        "A\u{345}",
        "\u{4C0}",
        "\u{131}",
        "i",
        "I",
        "\u{587}",
    ];
    for s in strings {
        for (name, locale) in locales {
            println!(
                "S {}\t{name}\tU {}\tL {}",
                hex(s),
                hex(&to_uppercase(s, locale)),
                hex(&to_lowercase(s, locale))
            );
        }
    }
}
