//! The system's fonts, found by reading its font directories.
//!
//! The directories are the ones each system installs fonts into (below). Every `.ttf`, `.otf`, `.ttc` and
//! `.otc` file in them (and their subdirectories) is opened and its faces described from their OpenType tables:
//! the family name from `name` (the typographic family, ID 16, when there is one, else ID 1), weight and width
//! from `OS/2`, italic and oblique from `OS/2` (or `head` when there is no `OS/2`). Only those few tables are
//! read, not the whole file. The list is built once, on first use; the bytes of a face are read when the engine
//! loads it.
//!
//! | System | Directories |
//! |---|---|
//! | Linux and other Unix | `/usr/share/fonts`, `/usr/local/share/fonts`, `$XDG_DATA_HOME/fonts` (or `~/.local/share/fonts`), `~/.fonts` |
//! | macOS | `/System/Library/Fonts`, `/Library/Fonts`, `~/Library/Fonts` |
//! | Windows | `%WINDIR%\Fonts`, `%LOCALAPPDATA%\Microsoft\Windows\Fonts` |
//!
//! [`SystemFonts::with_directories`] lists other directories instead (for tests, or an application's own fonts).

use std::fs::File;
use std::io::{Read, Seek, SeekFrom};
use std::path::{Path, PathBuf};
use std::sync::OnceLock;

use margen_platform::{FontData, FontFace, FontStyle, Fonts};

/// The fonts of a set of directories (by default the system's).
pub struct SystemFonts {
    directories: Option<Vec<PathBuf>>,
    faces: OnceLock<Vec<FontFace>>,
}

impl SystemFonts {
    /// The system's font directories.
    pub(crate) const fn new() -> Self {
        SystemFonts { directories: None, faces: OnceLock::new() }
    }

    /// The fonts of these directories, searched with their subdirectories.
    pub fn with_directories(directories: Vec<PathBuf>) -> Self {
        SystemFonts { directories: Some(directories), faces: OnceLock::new() }
    }

    fn scan(&self) -> Vec<FontFace> {
        let directories = self.directories.clone().unwrap_or_else(system_directories);
        let mut files = Vec::new();
        for directory in &directories {
            collect_font_files(directory, 0, &mut files);
        }
        files.sort();
        files.dedup();
        let mut faces = Vec::new();
        for file in files {
            if let Ok(found) = describe_file(&file) {
                faces.extend(found);
            }
        }
        faces
    }
}

impl Fonts for SystemFonts {
    fn faces(&self) -> Vec<FontFace> {
        self.faces.get_or_init(|| self.scan()).clone()
    }

    fn load(&self, face: &FontFace) -> Option<FontData> {
        std::fs::read(&face.locator).ok().map(FontData::new)
    }
}

fn home() -> Option<PathBuf> {
    std::env::var_os(if cfg!(windows) { "USERPROFILE" } else { "HOME" }).map(PathBuf::from)
}

fn system_directories() -> Vec<PathBuf> {
    let mut directories = Vec::new();
    if cfg!(windows) {
        let windows = std::env::var_os("WINDIR").map_or_else(|| PathBuf::from(r"C:\Windows"), PathBuf::from);
        directories.push(windows.join("Fonts"));
        if let Some(local) = std::env::var_os("LOCALAPPDATA") {
            directories.push(PathBuf::from(local).join(r"Microsoft\Windows\Fonts"));
        }
    } else if cfg!(target_vendor = "apple") {
        directories.push(PathBuf::from("/System/Library/Fonts"));
        directories.push(PathBuf::from("/Library/Fonts"));
        if let Some(home) = home() {
            directories.push(home.join("Library/Fonts"));
        }
    } else {
        directories.push(PathBuf::from("/usr/share/fonts"));
        directories.push(PathBuf::from("/usr/local/share/fonts"));
        match std::env::var_os("XDG_DATA_HOME") {
            Some(data) => directories.push(PathBuf::from(data).join("fonts")),
            None => {
                if let Some(home) = home() {
                    directories.push(home.join(".local/share/fonts"));
                }
            }
        }
        if let Some(home) = home() {
            directories.push(home.join(".fonts"));
        }
    }
    directories
}

/// Font directories nest a few levels (`/usr/share/fonts/truetype/dejavu`); deeper is a loop or not fonts.
const MAX_DEPTH: usize = 8;

fn collect_font_files(directory: &Path, depth: usize, files: &mut Vec<PathBuf>) {
    let Ok(entries) = std::fs::read_dir(directory) else { return };
    for entry in entries.flatten() {
        let path = entry.path();
        let Ok(kind) = entry.file_type() else { continue };
        if kind.is_dir() || (kind.is_symlink() && path.is_dir()) {
            if depth < MAX_DEPTH {
                collect_font_files(&path, depth + 1, files);
            }
        } else if is_font_file(&path) {
            files.push(path);
        }
    }
}

fn is_font_file(path: &Path) -> bool {
    let extension = path.extension().and_then(|e| e.to_str()).map(str::to_ascii_lowercase);
    matches!(extension.as_deref(), Some("ttf" | "otf" | "ttc" | "otc"))
}

/// Reads parts of a file at given offsets.
struct Reader {
    file: File,
}

impl Reader {
    fn read(&mut self, offset: u64, length: usize) -> std::io::Result<Vec<u8>> {
        let mut bytes = vec![0; length];
        self.file.seek(SeekFrom::Start(offset))?;
        self.file.read_exact(&mut bytes)?;
        Ok(bytes)
    }
}

fn u16_at(bytes: &[u8], at: usize) -> Option<u16> {
    Some(u16::from_be_bytes(bytes.get(at..at + 2)?.try_into().ok()?))
}

fn u32_at(bytes: &[u8], at: usize) -> Option<u32> {
    Some(u32::from_be_bytes(bytes.get(at..at + 4)?.try_into().ok()?))
}

fn invalid() -> std::io::Error {
    std::io::Error::new(std::io::ErrorKind::InvalidData, "not an OpenType font")
}

/// Every face of one font file.
fn describe_file(path: &Path) -> std::io::Result<Vec<FontFace>> {
    let mut reader = Reader { file: File::open(path)? };
    let header = reader.read(0, 12)?;
    let offsets: Vec<u32> = if &header[0..4] == b"ttcf" {
        let count = u32_at(&header, 8).ok_or_else(invalid)?.min(256) as usize;
        let table = reader.read(12, count * 4)?;
        (0..count).filter_map(|i| u32_at(&table, i * 4)).collect()
    } else {
        vec![0]
    };
    let locator = path.to_string_lossy().into_owned();
    let mut faces = Vec::new();
    for (index, offset) in offsets.into_iter().enumerate() {
        if let Some(face) = describe_face(&mut reader, offset as u64, index as u32, &locator) {
            faces.push(face);
        }
    }
    Ok(faces)
}

/// One face, from its table directory at `offset`.
fn describe_face(reader: &mut Reader, offset: u64, index: u32, locator: &str) -> Option<FontFace> {
    let header = reader.read(offset, 12).ok()?;
    let version = u32_at(&header, 0)?;
    // TrueType outlines (0x00010000 or 'true') or CFF outlines ('OTTO').
    if version != 0x0001_0000 && &header[0..4] != b"OTTO" && &header[0..4] != b"true" {
        return None;
    }
    let tables = u16_at(&header, 4)?.min(512) as usize;
    let directory = reader.read(offset + 12, tables * 16).ok()?;
    let find = |tag: &[u8; 4]| {
        (0..tables).find_map(|i| {
            let record = &directory[i * 16..i * 16 + 16];
            (&record[0..4] == tag).then(|| (u32_at(record, 8).unwrap_or(0) as u64, u32_at(record, 12).unwrap_or(0) as usize))
        })
    };

    let (name_offset, name_length) = find(b"name")?;
    let name = reader.read(name_offset, name_length.min(1 << 20)).ok()?;
    let family = family_name(&name)?;

    let mut weight = 400;
    let mut stretch = 100;
    let mut style = FontStyle::Normal;
    if let Some((os2_offset, os2_length)) = find(b"OS/2") {
        if let Ok(os2) = reader.read(os2_offset, os2_length.min(128)) {
            weight = u16_at(&os2, 4).filter(|w| (1..=1000).contains(w)).unwrap_or(400);
            stretch = match u16_at(&os2, 6) {
                Some(1) => 50,
                Some(2) => 62,
                Some(3) => 75,
                Some(4) => 87,
                Some(6) => 112,
                Some(7) => 125,
                Some(8) => 150,
                Some(9) => 200,
                _ => 100,
            };
            let selection = u16_at(&os2, 62).unwrap_or(0);
            if selection & (1 << 9) != 0 {
                style = FontStyle::Oblique;
            } else if selection & 1 != 0 {
                style = FontStyle::Italic;
            }
        }
    } else if let Some((head_offset, _)) = find(b"head") {
        // No OS/2 table (some old Mac fonts): the bold and italic bits of head.macStyle.
        if let Ok(head) = reader.read(head_offset, 54) {
            let mac_style = u16_at(&head, 44).unwrap_or(0);
            if mac_style & 1 != 0 {
                weight = 700;
            }
            if mac_style & 2 != 0 {
                style = FontStyle::Italic;
            }
        }
    }

    Some(FontFace { family, weight, style, stretch, index, locator: locator.to_owned() })
}

/// The family name from a `name` table: the typographic family (ID 16) if present, else the family (ID 1);
/// English (United States) first, then any Windows or Unicode name, then a Macintosh Roman one.
fn family_name(name: &[u8]) -> Option<String> {
    let count = u16_at(name, 2)? as usize;
    let strings = u16_at(name, 4)? as usize;
    let mut best: Option<(u32, String)> = None;
    for i in 0..count {
        let record = name.get(6 + i * 12..6 + i * 12 + 12)?;
        let platform = u16_at(record, 0)?;
        let encoding = u16_at(record, 2)?;
        let language = u16_at(record, 4)?;
        let id = u16_at(record, 6)?;
        let length = u16_at(record, 8)? as usize;
        let offset = u16_at(record, 10)? as usize;
        if id != 1 && id != 16 {
            continue;
        }
        let Some(raw) = name.get(strings + offset..strings + offset + length) else { continue };
        let (text, platform_rank) = match (platform, encoding) {
            (0, _) | (3, 0 | 1 | 10) => (utf16_be(raw), if language == 0x0409 { 0 } else { 1 }),
            (1, 0) => (raw.iter().map(|&b| if b < 0x80 { b as char } else { '\u{FFFD}' }).collect(), 2),
            _ => continue,
        };
        if text.trim().is_empty() {
            continue;
        }
        // The typographic family beats the family; within each, the language and platform order above.
        let rank = (if id == 16 { 0 } else { 10 }) + platform_rank;
        if best.as_ref().is_none_or(|(best_rank, _)| rank < *best_rank) {
            best = Some((rank, text));
        }
    }
    best.map(|(_, text)| text)
}

fn utf16_be(raw: &[u8]) -> String {
    let units = raw.as_chunks::<2>().0.iter().map(|pair| u16::from_be_bytes(*pair));
    char::decode_utf16(units).map(|c| c.unwrap_or('\u{FFFD}')).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A `name` table with the given (platform, encoding, language, id, text) records, UTF-16 for Windows.
    fn name_table(records: &[(u16, u16, u16, u16, &str)]) -> Vec<u8> {
        let mut strings = Vec::new();
        let mut table = Vec::new();
        table.extend_from_slice(&0u16.to_be_bytes());
        table.extend_from_slice(&(records.len() as u16).to_be_bytes());
        table.extend_from_slice(&((6 + records.len() * 12) as u16).to_be_bytes());
        for &(platform, encoding, language, id, text) in records {
            let bytes: Vec<u8> = if platform == 1 {
                text.bytes().collect()
            } else {
                text.encode_utf16().flat_map(u16::to_be_bytes).collect()
            };
            for value in [platform, encoding, language, id, bytes.len() as u16, strings.len() as u16] {
                table.extend_from_slice(&value.to_be_bytes());
            }
            strings.extend_from_slice(&bytes);
        }
        table.extend_from_slice(&strings);
        table
    }

    #[test]
    fn typographic_family_wins_over_family() {
        let table = name_table(&[(3, 1, 0x0409, 1, "Noto Sans Light"), (3, 1, 0x0409, 16, "Noto Sans")]);
        assert_eq!(family_name(&table).as_deref(), Some("Noto Sans"));
    }

    #[test]
    fn english_windows_name_wins_over_others() {
        let table = name_table(&[(1, 0, 0, 1, "Mac Name"), (3, 1, 0x0407, 1, "Deutsch"), (3, 1, 0x0409, 1, "English")]);
        assert_eq!(family_name(&table).as_deref(), Some("English"));
    }

    #[test]
    fn macintosh_name_is_the_last_resort() {
        let table = name_table(&[(1, 0, 0, 1, "Geneva")]);
        assert_eq!(family_name(&table).as_deref(), Some("Geneva"));
    }

    #[test]
    fn no_family_name_is_none() {
        assert_eq!(family_name(&name_table(&[(3, 1, 0x0409, 4, "Full Name")])), None);
    }
}
