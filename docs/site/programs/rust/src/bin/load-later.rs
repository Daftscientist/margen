// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use margen::html::DocumentHtml;
use margen::loader::{Hook, Reply, Request, Response};
use margen::{DomException, Engine, Load, Window, WindowInit};

struct Slow;

impl Hook for Slow {
    fn load(&self, request: Request, reply: Reply) {
        // Your HTTP client's thread, or a task of your async runtime.
        std::thread::spawn(move || {
            let css = format!("h1 {{ content: '{}' }}", request.url);
            reply.send(Ok(Response::ok("text/css", css)));
        });
    }
}

fn main() -> Result<(), DomException> {
    let window = Window::new(WindowInit {
        html: Some("<link rel=stylesheet href=theme.css><h1>Hello</h1>".into()),
        base_url: Some("https://example.com/".into()),
        engines: vec![Engine::Load(Load::new(Slow))],
        ..Default::default()
    })?;
    window.loaded()?;
    println!("{}", window.document().get_ready_state().as_str());
    Ok(())
}
