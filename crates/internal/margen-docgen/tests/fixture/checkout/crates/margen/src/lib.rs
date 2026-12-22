// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Test input: a few declarations as the real binding writes them.

impl Window {
    pub fn new(init: WindowInit) -> Result<Window, DomException> {
    }
    pub fn document(&self) -> dom::Document {
    }
    pub fn batch<R: Send>(&self, f: impl FnOnce(&dom::Document) -> R + Send) -> Result<R, DomException> {
    }
}
