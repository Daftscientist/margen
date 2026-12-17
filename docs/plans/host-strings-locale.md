# Plan: user-visible strings, numbers, dates and locales

> Written on 2026-12-17 (branch `agent/host-strings-locale`), after the `webdata` (#94) and `gfxtypes` (#95) crates. Later decisions in [ROADMAP.md](../ROADMAP.md) and [DECISIONS.md](../DECISIONS.md) take precedence.

## The gap

After `webdata` and `gfxtypes`, `domtree`, `markdom` and `svgdom` failed to link on 153, 155 and 153 undefined symbols. Most of them are resource loading (`resload`) and fonts (`textshape`), which have crates planned. Two groups had no planned home:

- **User-visible strings, 46 symbols.** WebCore's `LocalizedStrings`: the labels of form controls ("Submit", "Reset", "Choose File", "No file selected"), validation messages ("Fill out this field", "Use at least 5 characters"), accessibility labels of the parts of date and time fields, the default `<summary>` text ("Details"), and the two shadow-tree style sheets of `<details>` and `<meter>` (`detailsElementShadowUserAgentStyleSheet`, `meterElementShadowUserAgentStyleSheet`).
- **Numbers, dates and locales, 37 symbols.** `Decimal` (17: the exact decimal arithmetic of `<input type=number>` and `step`), `DateComponents` (14: parsing and serialising the values of date, time, month, week and datetime-local inputs), `DateTimeFormat::parse` (1: the reader of LDML date patterns such as `yyyy-MM-dd`) and `Locale` (5: turning `1234.5` into what a user in a given locale would type, and back).

## The split

The two groups mix two kinds of code, and they go to different places.

### Pure value code goes to `webdata`

`Decimal`, `DateComponents` and `DateTimeFormat` read and write numbers and dates with no platform call: they need WTF only (`DateMath`, `StringBuilder`, the parsing helpers). They are values in the same sense as URLs and MIME types, so they join `webdata`, moved with `git mv`:

| File | From |
|---|---|
| `platform/Decimal.h` | `domtree` |
| `platform/Decimal.cpp` | `webkit/` |
| `platform/DateComponents.h` | `domtree` |
| `platform/DateComponents.cpp` | `webkit/` |
| `platform/text/DateTimeFormat.h` | `domtree` |
| `platform/text/DateTimeFormat.cpp` | `webkit/` |

Their `sources.txt` and `PROVENANCE.tsv` lines move with them (#94's pattern). `domtree` already depends on `webdata`, and every crate above it sees `webdata`'s include roots, so no include changes.

### Strings and locale formatting go behind a host interface in `domtree`

What a label says and how a number or date is written depend on the user's language, which only the application knows. In WebKitGTK they come from gettext (`platform/gtk/LocalizedStringsGtk.cpp` and the `_()` in `LocalizedStrings.h`) and from ICU's locale data (`platform/text/LocaleICU.cpp`). Neither may run inside a crate. So:

- **The engine side stays WebKit's.** `platform/LocalizedStrings.cpp` (every English string and the formatted messages), `platform/text/PlatformLocale.cpp` (the `Locale` base class: number conversion, date formatting from LDML patterns) and `platform/text/LocaleNone.cpp` (WebKit's own locale for ports without one) move from `webkit/` into `domtree`, the lowest crate that uses them. `platform/NotImplemented.h`, which `LocalizedStrings.cpp` includes for three accessibility verbs, moves down from `markdom` to `domtree` for the same reason (`markdom` still reaches it through `domtree`'s include roots).
- **The host side is a pair of providers that `domtree` declares**, following ARCHITECTURE.md's rule that each crate declares the callbacks it needs:
  - *User strings*: given an English string (and, for a few strings, a disambiguating context, or a plural pair with a count), return the text to show, or nothing to keep English.
  - *Locale*: given a locale identifier (`fr-FR`), describe it: the ten digits, decimal and group separators, sign prefixes and suffixes, the LDML date, month and time patterns, month names and AM/PM labels, and the writing direction. Anything it leaves out keeps the plain value.
- **Built-in defaults make the providers optional.** With nothing installed the engine shows WebKit's English strings (the ones its GTK port shows without a translation: "Submit", "Use at least one character", "Use at least 5 characters") and formats with `LocaleNone`: ASCII digits, a `.` decimal separator, `yyyy-MM-dd`, `HH:mm`, English month names. Nothing breaks when no host installs one.
- **How a host installs them**: C functions in `crates/domtree/include/margen/localization.h` (margen-abi conventions: `margen_str` in, callback structs `{ invoke, user_data, free_user_data }`) and a Rust API over them, `domtree::localization` (traits `UserStrings` and `LocaleProvider`, a `LocaleData` value, `set_user_strings`, `set_locale_provider`). The native code reaches the providers through a small C++ interface in `platform/margen/HostLocalization.{h,cpp}`; the C functions live in the crate's shim.
- **Safety of translated formats.** A few messages are `printf` formats ("Use at least %d characters"). A translation whose conversions (`%d`, `%s`, ...) differ from the English ones is ignored for that message, so a host can never make the engine read the wrong argument type.

The whole-engine build keeps its gettext and ICU path: `LocalizedStringsGtk.cpp` and `LocaleICU.cpp` stay in `webkit/`, and `LocalizedStrings.cpp` uses them when it is compiled with `GETTEXT_PACKAGE` (as the GTK port's CMake build does). Only builds without gettext (every crate build) take the host path.

### The shadow-tree style sheets

`detailsElementShadowUserAgentStyleSheet` and `meterElementShadowUserAgentStyleSheet` are not translations: they are CSS text that WebKit's build generates into `UserAgentStyleSheetsData.cpp` from the `.css` files with `css/make-css-file-arrays.pl`. `domtree` already owns the generated header (`UserAgentStyleSheets.h`) but nothing held the data. The data file, regenerated with the same script and the same inputs (its header comes out byte-identical to the one `domtree` has), joins `domtree`'s `native/generated/`, next to its header: one generated header, one data file, one owner. It holds all fourteen sheets the header declares; the HTML, quirks and SVG sheets are used by style resolution later.

## What stays out

| Code | Where it stays | Why |
|---|---|---|
| `platform/gtk/LocalizedStringsGtk.cpp` | `webkit/` | gettext; the whole-engine host's implementation. Its GTK-only context-menu labels (with mnemonics, such as "Paste As Plain _Text") have no generic definition and no crate needs them yet; see STUBS.md |
| `platform/text/LocaleICU.cpp` | `webkit/` | ICU locale data loading (`udat`, `unum`); the whole-engine host's locale. A host that wants ICU's data can build a `LocaleData` from it |
| `PlatformKeyboardEvent::currentCapsLockState`, `DragData::asFilenames`, `Icon`, `SleepDisabler` | `webkit/` | Four small platform pieces in the same undefined list; each needs its own host question (caps-lock state, a drag's file list, file icons, preventing sleep). Recorded in STUBS.md for the crates that own input and media |

## Tests

- `webdata`: a test fixture (C++, linked only by the tests, as `margen-abi` does) drives `Decimal`, `DateComponents` and `DateTimeFormat` through their own C++ API: arithmetic and rounding, parsing and serialising each input type's value, reading an LDML pattern into fields and literals.
- `domtree`: `tests/localization.rs` installs a custom user-strings provider and a custom locale through the Rust API, and checks that the engine's own functions (`submitButtonDefaultLabel()`, `validationMessageTooShortText()`, `Locale::convertToLocalizedNumber()`, `Locale::formatDateTime()` and others, called through a test fixture) return the provider's text; then removes them and checks the English defaults and the plain locale. A C test covers the same ground through the C header. The fixture keeps these tests linkable while the rest of `domtree` still waits for `resload`.

## Expected result

The `domtree` undefined-symbol list loses the 46 string symbols and the 37 number, date and locale symbols, with nothing added; `markdom` and `svgdom` lose the same groups. The counts before and after are in the pull request.

## Result

`margen-build webdata domtree markdom svgdom cssparse htmlparse rendertree` (release, 2026-12-17), compared with `main` at 966091ab:

| Crate | Undefined symbols on `main` | After | Removed | Added |
|---|---|---|---|---|
| `domtree` | 153 | 70 | 83 (46 strings, 37 numbers, dates and locales) | 0 |
| `markdom` | 155 | 72 | 83 (the same) | 0 |
| `svgdom` | 153 | 70 | 83 (the same) | 0 |

`webdata` passes 18 tests (14 before: the 4 new ones are `tests/numbers_dates.rs`), `cssparse` 18, `htmlparse` 8, `rendertree` 16, as on `main`. `domtree`'s 8 localization tests, including the C test, pass on their own (`cargo test -p domtree --test localization`); its `tree` test, and `markdom`'s and `svgdom`'s tests, still wait for `resload`.
