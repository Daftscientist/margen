//! Prints what Fontations reads from a font, in the format of `compare/freetype_dump.cpp`, so the two outputs can be
//! diffed (see `compare/run.sh`).
//!
//!   cargo run -p webleaf --release --example font_dump -- <font file> [face index] [axis=value ...]

#[path = "../tests/common/font_dump.rs"]
mod font_dump;

use webleaf::fonts::Font;

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let data = std::fs::read(&args[0]).expect("cannot read the font");
    let index: u32 = args
        .get(1)
        .filter(|a| !a.contains('='))
        .map(|a| a.parse().unwrap())
        .unwrap_or(0);
    let font = Font::new(&data, index).expect("cannot open the font");
    let settings: Vec<(String, f32)> = args
        .iter()
        .filter_map(|a| a.split_once('=').map(|(k, v)| (k.to_string(), v.parse().unwrap())))
        .collect();
    let settings: Vec<(&str, f32)> = settings.iter().map(|(k, v)| (k.as_str(), *v)).collect();
    print!("{}", font_dump::dump(&font, &settings));
}
