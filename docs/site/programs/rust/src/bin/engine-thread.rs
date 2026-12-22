// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

use std::sync::mpsc::{channel, Sender};
use std::thread;

use margen::{Window, WindowInit};

type Job = (String, Sender<Option<String>>);

fn main() {
    let (jobs, inbox) = channel::<Job>();
    // One thread owns every window. Others send it work.
    thread::spawn(move || {
        for (html, reply) in inbox {
            let window = Window::new(WindowInit { html: Some(html), ..Default::default() }).unwrap();
            let title = window.document().query_selector("h1").unwrap();
            reply.send(title.and_then(|h1| h1.text_content())).unwrap();
        }
    });

    let workers: Vec<_> = ["Lemon", "Plum"]
        .map(|name| {
            let jobs = jobs.clone();
            thread::spawn(move || {
                let (reply, answer) = channel();
                jobs.send((format!("<h1>{name}</h1>"), reply)).unwrap();
                answer.recv().unwrap().unwrap()
            })
        })
        .into();
    for worker in workers {
        println!("{}", worker.join().unwrap());
    }
}
