//! Scripts: which writing system a locale uses, as WebKit decides it for choosing fonts.

use crate::engine::{on_engine_thread, take_string};
use std::fmt;
use std::os::raw::c_char;

extern "C" {
    fn margen_textshape_locale_script(locale: *const c_char, len: usize) -> i32;
    fn margen_textshape_script_from_name(name: *const c_char, len: usize) -> i32;
    fn margen_textshape_script_name(script: i32, len: *mut usize) -> *mut c_char;
}

/// A script, by its ICU number (`UScriptCode`). Per-script font settings are keyed by it.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct Script(pub(crate) i32);

impl Script {
    /// The common script (`Zyyy`): text that belongs to no particular script, and the fallback for every script.
    pub const COMMON: Script = Script(0);

    /// The script for an ISO 15924 code (`"Hant"`, `"arab"`, `"Zyyy"`; case does not matter), or `None` when WebKit
    /// does not know it. As in WebKit's settings, the Japanese kana codes (`Hira`, `Kana`) and `Jpan` name one
    /// script, so that all Japanese text uses the same font setting.
    pub fn from_name(name: &str) -> Option<Script> {
        let name = name.to_owned();
        let code = on_engine_thread(move || unsafe { margen_textshape_script_from_name(name.as_ptr().cast(), name.len()) });
        // USCRIPT_INVALID_CODE is -1.
        (code >= 0).then_some(Script(code))
    }

    /// The script's ISO 15924 short name as ICU spells it (`"Hant"`, `"Arab"`, `"Zyyy"`).
    pub fn name(self) -> String {
        let code = self.0;
        on_engine_thread(move || unsafe {
            let mut len = 0;
            let ptr = margen_textshape_script_name(code, &mut len);
            take_string(ptr, len)
        })
        .unwrap_or_default()
    }

    /// ICU's number for the script (`UScriptCode`).
    pub fn code(self) -> i32 {
        self.0
    }
}

impl fmt::Display for Script {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&self.name())
    }
}

/// The script a BCP 47 locale is written in, for choosing fonts: `"ar"` is Arabic, `"zh-Hant"` and `"zh-TW"` are
/// traditional Chinese, `"ja"` is Japanese kana (`Hrkt`). An explicit script subtag wins; a locale WebKit does not
/// know gives [`Script::COMMON`].
pub fn script_for_locale(locale: &str) -> Script {
    let locale = locale.to_owned();
    Script(on_engine_thread(move || unsafe { margen_textshape_locale_script(locale.as_ptr().cast(), locale.len()) }))
}
