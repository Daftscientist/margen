// SPDX-License-Identifier: LGPL-2.1-or-later
//! Two fresh engine processes, so neither the host nor the font cache is shared.
use margen_host_test::TestHost;
use margen_platform::{FontData, FontFace, FontStyle};
use std::process::Command;
use textshape::{installed_family, Family, FontCascade, FontDescription, FontList, FontSet};

const DIRECTORY: &str = "MARGEN_TEST_FONT_DIRECTORY";
const PAGE: &str = include_str!("data/page.html");

#[test]
fn same_page_on_two_hosts() {
    if let Some(directory) = std::env::var_os(DIRECTORY) {
        textshape::install();
        static HOST: TestHost = TestHost::new();
        margen_platform::install(&HOST).unwrap();
        for entry in std::fs::read_dir(directory).unwrap() {
            let bytes = std::fs::read(entry.unwrap().path()).unwrap();
            HOST.add_font(
                FontFace {
                    family: "Inter".into(),
                    weight: 400,
                    style: FontStyle::Normal,
                    stretch: 100,
                    index: 0,
                    locator: String::new(),
                },
                FontData::new(bytes),
            );
        }
        let mut description = FontDescription::new();
        description.set_size(20.0, 20.0);
        description.set_families(&[
            Family::Named("Inter".into()),
            Family::Generic("-webkit-sans-serif".into()),
        ]);
        let cascade = FontCascade::new(&description);
        assert_eq!(cascade.primary_font().family, "Noto Sans");
        assert_eq!(installed_family("Inter"), None);

        // Each paragraph is one directional run. Compare advance bits,
        // including fractional advances, without decimal rounding.
        for line in PAGE.lines().filter(|line| line.starts_with("<p")) {
            let (tag, body) = line.split_once('>').unwrap();
            let text = body.strip_suffix("</p>").unwrap();
            let run = cascade.shape(text, cascade.shaper(text), tag.contains("rtl"));
            assert!(!run.glyphs.is_empty());
            if text == "😀" {
                // WidthIterator emits a zero-width continuation for the
                // low surrogate. Compare both entries across hosts.
                assert_eq!(run.glyphs.len(), 2);
                let emoji = cascade.glyph('😀').unwrap();
                assert_ne!(emoji.glyph, 0);
                assert_eq!(run.glyphs[0].glyph, emoji.glyph);
                assert!(run.glyphs[0].advance > 0.0);
                let low = &run.glyphs[1];
                assert_eq!((low.glyph, low.advance, low.offset), (0, 0.0, Some(1)));
            } else {
                assert!(run.glyphs.iter().all(|g| g.glyph != 0), "{text}: {run:?}");
            }
            for glyph in run.glyphs {
                println!(
                    "GLYPH {} {} {:08x}",
                    glyph.family,
                    glyph.glyph,
                    glyph.advance.to_bits()
                );
            }
        }
        // Positive control. Only the populated host can resolve the CSS first choice.
        let mut list = FontList::empty();
        let count = list.add_system();
        list.add_bundled();
        FontSet::new(&list).run(|| {
            let font = FontCascade::new(&description);
            let name = font.glyph('a').unwrap().family;
            assert_eq!(name, if count == 0 { "Noto Sans" } else { "Inter" });
            println!("OPTED_IN {name}");
        });
        assert_eq!(installed_family("Inter"), None);
        return;
    }

    let dir = std::env::temp_dir().join(format!("margen-compare-fonts-{}", std::process::id()));
    std::fs::create_dir(&dir).unwrap();
    let shape = |expected: &str| {
        let output = Command::new(std::env::current_exe().unwrap())
            .args(["--exact", "same_page_on_two_hosts", "--nocapture"])
            .env(DIRECTORY, &dir)
            .output()
            .unwrap();
        let log = String::from_utf8(output.stdout).unwrap();
        assert!(
            output.status.success(),
            "{log}\n{}",
            String::from_utf8_lossy(&output.stderr)
        );
        assert!(log.contains(&format!("OPTED_IN {expected}")), "{log}");
        log.lines()
            .filter(|line| line.starts_with("GLYPH "))
            .map(str::to_owned)
            .collect::<Vec<_>>()
    };
    let empty = shape("Noto Sans");
    let file = dir.join("Inter.ttf");
    std::fs::write(
        &file,
        include_bytes!("../../webleaf/tests/data/fonts/Inter.var.subset.ttf"),
    )
    .unwrap();
    let populated = shape("Inter");
    std::fs::remove_file(file).unwrap();
    std::fs::remove_dir(dir).unwrap();
    assert!(empty.len() > 25);
    for family in [
        "Noto Sans Arabic",
        "Noto Sans Hebrew",
        "Noto Sans Devanagari",
        "Noto Sans CJK SC",
        "Noto Emoji",
    ] {
        assert!(
            empty.iter().any(|entry| entry.contains(family)),
            "{family}: {empty:?}"
        );
    }
    assert_eq!(empty, populated);
}
