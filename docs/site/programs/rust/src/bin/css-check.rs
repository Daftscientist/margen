// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

fn main() {
    for (property, value) in [("color", "RED"), ("width", "calc(1px + 2px)"), ("color", "lemon")] {
        match cssparse::parse_value(property, value) {
            Some(css) => println!("{property}: {css}"),
            None => println!("{property}: {value} is not valid"),
        }
    }
}
