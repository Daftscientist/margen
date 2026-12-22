//! The first thing a process does with the engine may be a plain call from a thread of its own, before anything has
//! started the engine thread. The choice of engine thread holds for the whole process, so this file has one test.
mod common;
use common::*;
use std::sync::mpsc;
use std::thread;
use std::time::Duration;

#[test]
fn the_first_call_of_a_process_starts_the_engine_thread_and_returns() {
    let (sender, receiver) = mpsc::channel();
    thread::spawn(move || {
        let object = new_object("first").unwrap();
        sender.send(name(&object))
    });
    assert_eq!(receiver.recv_timeout(Duration::from_secs(60)).expect("the call returned: no deadlock"), "first");
}
