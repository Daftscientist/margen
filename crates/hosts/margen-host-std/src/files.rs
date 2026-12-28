//! The files of the system, through `std::fs`.

use std::fs::{self, FileType, Metadata};
use std::time::UNIX_EPOCH;

use margen_platform::{DirectoryEntry, FileInfo, FileKind, Files};

/// The system's file system.
pub struct SystemFiles;

fn kind(file_type: FileType) -> FileKind {
    if file_type.is_symlink() {
        FileKind::SymbolicLink
    } else if file_type.is_dir() {
        FileKind::Directory
    } else {
        FileKind::Regular
    }
}

fn modified_nanos(metadata: &Metadata) -> Option<i64> {
    match metadata.modified().ok()?.duration_since(UNIX_EPOCH) {
        Ok(after) => i64::try_from(after.as_nanos()).ok(),
        Err(before) => i64::try_from(before.duration().as_nanos()).ok().map(|nanos| -nanos),
    }
}

/// The file's number on its volume, and the volume's number.
#[cfg(unix)]
fn identity(metadata: &Metadata) -> (Option<u64>, Option<u64>) {
    use std::os::unix::fs::MetadataExt;
    (Some(metadata.ino()), Some(metadata.dev()))
}

/// Stable Rust does not expose Windows's file index and volume serial number, so there is no number to give.
#[cfg(not(unix))]
fn identity(_: &Metadata) -> (Option<u64>, Option<u64>) {
    (None, None)
}

impl Files for SystemFiles {
    fn info(&self, path: &str, follow_links: bool) -> Option<FileInfo> {
        let metadata = if follow_links { fs::metadata(path) } else { fs::symlink_metadata(path) }.ok()?;
        let (id, volume) = identity(&metadata);
        Some(FileInfo { kind: kind(metadata.file_type()), size: metadata.len(), modified_nanos: modified_nanos(&metadata), id, volume })
    }

    fn read(&self, path: &str) -> Option<Vec<u8>> {
        fs::read(path).ok()
    }

    fn remove(&self, path: &str) -> bool {
        fs::remove_file(path).is_ok()
    }

    fn list(&self, path: &str) -> Option<Vec<DirectoryEntry>> {
        let entries = fs::read_dir(path).ok()?;
        // An entry that disappears while the directory is read, or whose name is not Unicode, cannot be named to
        // the engine and is left out.
        Some(
            entries
                .flatten()
                .filter_map(|entry| Some(DirectoryEntry { name: entry.file_name().into_string().ok()?, kind: kind(entry.file_type().ok()?) }))
                .collect(),
        )
    }
}
