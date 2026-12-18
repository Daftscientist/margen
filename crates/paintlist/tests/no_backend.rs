//! Replay needs a paint backend (the engine asks it for the platform's form controls). Without one the Rust API refuses
//! with a message instead of letting the engine abort. This file is its own test process, so nothing has installed a
//! backend in it.

use paintlist::Recorder;

#[test]
#[should_panic(expected = "replaying a display list needs a paint backend")]
fn replaying_without_a_backend_is_refused() {
    let list = Recorder::new(10.0, 10.0).take();
    list.replay(&mut Recorder::new(10.0, 10.0));
}
