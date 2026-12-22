// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//! The request log of [`crate::Controls`].

use alloc::string::String;

use crate::request::{Kind, LoadError};

/// One request that went through the controls, and how it ended.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct LogEntry {
    pub url: String,
    pub kind: Kind,
    pub outcome: Outcome,
}

/// How a request ended.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Outcome {
    /// A response came: from the hook, or from the cache.
    Loaded { status: u16, bytes: u64, from_cache: bool },
    /// No response: refused by a rule (with the rule's reason), over a limit, timed out, or an error of the hook.
    Failed(LoadError),
}

impl Outcome {
    /// Whether a response came.
    pub fn is_loaded(&self) -> bool {
        matches!(self, Outcome::Loaded { .. })
    }
}
