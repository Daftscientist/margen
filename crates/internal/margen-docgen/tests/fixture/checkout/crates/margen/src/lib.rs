// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
// Test input: a few declarations as the real binding writes them.

pub enum Engine {
    Style,
    Layout,
    Animations,
    Load(Load),
}

fn number(engine: &Engine) -> sys::margen_engine {
    match engine {
        Engine::Style => sys::MARGEN_ENGINE_STYLE,
        Engine::Layout => sys::MARGEN_ENGINE_LAYOUT,
        Engine::Animations => sys::MARGEN_ENGINE_ANIMATIONS,
        Engine::Load(_) => sys::MARGEN_ENGINE_LOAD,
    }
}

pub struct WindowInit {
    pub html: Option<String>,
    /// The address. The real binding has no `url` either; this comment must not count as one.
    pub content_type: Option<String>,
    pub width: u32,
    pub color_scheme: Option<String>,
    pub engines: Vec<Engine>,
}

impl Window {
    pub fn new(init: WindowInit) -> Result<Window, DomException> {
    }
    pub fn document(&self) -> dom::Document {
    }
    pub fn batch<R: Send>(&self, f: impl FnOnce(&dom::Document) -> R + Send) -> Result<R, DomException> {
    }
}
