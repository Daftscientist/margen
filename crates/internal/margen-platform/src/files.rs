//! The files a document may name: a file chosen in a form, a `file:` URL, a blob backed by a file.
//!
//! The engine has no file access of its own. A host that lets documents use files gives this service; without it
//! ([`Platform::files`](crate::Platform::files) returns `None`) every file is missing. The service is what the
//! engine uses and no more: it reads and describes files, lists directories, and removes the temporary files that
//! form submission makes. Paths are the host's own, passed through unchanged; the engine joins and splits them
//! with `/`, which every system accepts.

use alloc::string::String;
use alloc::vec::Vec;

use crate::host;

/// What a path names.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
#[repr(u8)]
pub enum FileKind {
    /// An ordinary file (or anything else that is neither of the others, such as a device).
    Regular = 0,
    /// A directory.
    Directory = 1,
    /// A symbolic link; only reported when links are not followed.
    SymbolicLink = 2,
}

/// The description of a file.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct FileInfo {
    /// What it is.
    pub kind: FileKind,
    /// Its length in bytes.
    pub size: u64,
    /// When its contents last changed, in nanoseconds since 1970-01-01 00:00:00 UTC, if the host knows.
    pub modified_nanos: Option<i64>,
    /// A number that tells this file from the others on its volume, whatever its path, if the host has one.
    pub id: Option<u64>,
    /// A number for the volume (the mounted file system) that holds it, if the host has one.
    pub volume: Option<u64>,
}

/// One entry of a directory.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct DirectoryEntry {
    /// The entry's name, without the directory's path.
    pub name: String,
    /// What it is; a link is reported as a link.
    pub kind: FileKind,
}

/// The host's files (see [`Platform::files`](crate::Platform::files)).
pub trait Files: Sync {
    /// Describes a file, or `None` if there is none. With `follow_links`, a symbolic link is described as the
    /// file it leads to.
    fn info(&self, path: &str, follow_links: bool) -> Option<FileInfo>;

    /// The whole contents of a file, or `None` if it cannot be read.
    fn read(&self, path: &str) -> Option<Vec<u8>>;

    /// Removes a file (not a directory). `true` if it is gone because of this call.
    fn remove(&self, path: &str) -> bool;

    /// The entries of a directory, in no particular order, without `.` and `..`; `None` if it cannot be read.
    fn list(&self, path: &str) -> Option<Vec<DirectoryEntry>>;
}

/// Describes a file; `None` when there is none, or the host has no files.
pub fn info(path: &str, follow_links: bool) -> Option<FileInfo> {
    host().files()?.info(path, follow_links)
}

/// The whole contents of a file.
pub fn read(path: &str) -> Option<Vec<u8>> {
    host().files()?.read(path)
}

/// Removes a file.
pub fn remove(path: &str) -> bool {
    host().files().is_some_and(|files| files.remove(path))
}

/// The entries of a directory.
pub fn list(path: &str) -> Option<Vec<DirectoryEntry>> {
    host().files()?.list(path)
}
