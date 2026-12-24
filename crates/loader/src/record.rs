// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! Record and replay: keep every answer once, then render from the recording with no hook at all.

use alloc::collections::BTreeMap;
use alloc::format;
use alloc::string::String;
use alloc::sync::Arc;
use alloc::vec::Vec;

use margen_platform::Mutex;

use crate::hook::{Hook, Reply};
use crate::request::{ErrorKind, LoadError, LoadResult, Request, Response};

/// The answers to a set of requests, keyed by method and URL.
///
/// [`crate::Controls::record`] adds every answer its hook gives; [`Recording::replay`] is a hook that gives them back,
/// so a page renders the same way again with nothing loaded (the same bytes give the same style, fonts and layout).
/// [`Recording::to_bytes`] and [`Recording::from_bytes`] turn it into bytes for the host to keep; the crate itself has
/// no files.
#[derive(Clone)]
pub struct Recording {
    entries: Arc<Mutex<BTreeMap<String, LoadResult>>>,
}

impl Default for Recording {
    fn default() -> Recording {
        Recording { entries: Arc::new(Mutex::new(BTreeMap::new())) }
    }
}

const MAGIC: &[u8; 8] = b"MGNLOAD1";

impl Recording {
    pub fn new() -> Recording {
        Recording::default()
    }

    /// Keeps `result` as the answer to `request`, replacing an earlier one.
    pub fn insert(&self, request: &Request, result: LoadResult) {
        self.entries.lock().insert(request.key(), result);
    }

    /// The answer kept for `request`.
    pub fn get(&self, request: &Request) -> Option<LoadResult> {
        self.entries.lock().get(&request.key()).cloned()
    }

    pub fn len(&self) -> usize {
        self.entries.lock().len()
    }

    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    /// The keys (`"GET https://..."`) in order.
    pub fn keys(&self) -> Vec<String> {
        self.entries.lock().keys().cloned().collect()
    }

    /// A hook that answers from this recording, and refuses a request it has no answer for with
    /// [`ErrorKind::NotFound`].
    pub fn replay(&self) -> Replay {
        Replay { recording: self.clone() }
    }

    /// The recording as bytes: a versioned binary format that [`Recording::from_bytes`] reads back on any machine.
    pub fn to_bytes(&self) -> Vec<u8> {
        let entries = self.entries.lock();
        let mut out = Vec::new();
        out.extend_from_slice(MAGIC);
        put_u32(&mut out, entries.len() as u32);
        for (key, result) in entries.iter() {
            put_bytes(&mut out, key.as_bytes());
            match result {
                Ok(response) => {
                    out.push(0);
                    put_u32(&mut out, response.status as u32);
                    put_bytes(&mut out, response.status_text.as_bytes());
                    put_bytes(&mut out, response.url.as_bytes());
                    put_u32(&mut out, response.headers.len() as u32);
                    for (name, value) in &response.headers {
                        put_bytes(&mut out, name.as_bytes());
                        put_bytes(&mut out, value.as_bytes());
                    }
                    put_bytes(&mut out, &response.body);
                }
                Err(error) => {
                    out.push(1);
                    put_u32(&mut out, error.kind as u32);
                    put_bytes(&mut out, error.message.as_bytes());
                }
            }
        }
        out
    }

    /// Reads bytes written by [`Recording::to_bytes`].
    pub fn from_bytes(bytes: &[u8]) -> Result<Recording, LoadError> {
        let mut reader = Reader { bytes, at: 0 };
        if reader.take(MAGIC.len())? != MAGIC {
            return Err(corrupt("it does not start with a Margen recording's header"));
        }
        let count = reader.u32()?;
        let mut entries = BTreeMap::new();
        for _ in 0..count {
            let key = reader.string()?;
            let result = match reader.take(1)?[0] {
                0 => {
                    let status = u16::try_from(reader.u32()?).map_err(|_| corrupt("a status is out of range"))?;
                    let status_text = reader.string()?;
                    let url = reader.string()?;
                    let mut headers = Vec::new();
                    for _ in 0..reader.u32()? {
                        headers.push((reader.string()?, reader.string()?));
                    }
                    let body = reader.bytes()?.to_vec();
                    Ok(Response { url, status, status_text, headers, body })
                }
                1 => {
                    let kind = ErrorKind::from_raw(reader.u32()?).ok_or_else(|| corrupt("an error kind is unknown"))?;
                    Err(LoadError::new(kind, reader.string()?))
                }
                _ => return Err(corrupt("an entry is neither a response nor an error")),
            };
            entries.insert(key, result);
        }
        if reader.at != bytes.len() {
            return Err(corrupt("there are bytes after the last entry"));
        }
        Ok(Recording { entries: Arc::new(Mutex::new(entries)) })
    }
}

/// The hook of [`Recording::replay`].
pub struct Replay {
    recording: Recording,
}

impl Hook for Replay {
    fn load(&self, request: Request, reply: Reply) {
        reply.send(self.recording.get(&request).unwrap_or_else(|| Err(LoadError::new(ErrorKind::NotFound, format!("{} is not in the recording", request.url)))));
    }
}

fn corrupt(why: &str) -> LoadError {
    LoadError::new(ErrorKind::Network, format!("the recording cannot be read: {why}"))
}

fn put_u32(out: &mut Vec<u8>, value: u32) {
    out.extend_from_slice(&value.to_le_bytes());
}

fn put_bytes(out: &mut Vec<u8>, bytes: &[u8]) {
    put_u32(out, bytes.len() as u32);
    out.extend_from_slice(bytes);
}

struct Reader<'a> {
    bytes: &'a [u8],
    at: usize,
}

impl<'a> Reader<'a> {
    fn take(&mut self, n: usize) -> Result<&'a [u8], LoadError> {
        let end = self.at.checked_add(n).filter(|&end| end <= self.bytes.len()).ok_or_else(|| corrupt("it ends early"))?;
        let slice = &self.bytes[self.at..end];
        self.at = end;
        Ok(slice)
    }

    fn u32(&mut self) -> Result<u32, LoadError> {
        let bytes = self.take(4)?;
        Ok(u32::from_le_bytes([bytes[0], bytes[1], bytes[2], bytes[3]]))
    }

    fn bytes(&mut self) -> Result<&'a [u8], LoadError> {
        let len = self.u32()? as usize;
        self.take(len)
    }

    fn string(&mut self) -> Result<String, LoadError> {
        let bytes = self.bytes()?;
        String::from_utf8(bytes.to_vec()).map_err(|_| corrupt("a text is not UTF-8"))
    }
}
