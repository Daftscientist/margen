//! Timers on the host loop fire in deadline order under a fake clock, and only when the host's time
//! reaches them.
//!
//! WebKit has one main thread per process, so every check runs in this one test, on the thread that
//! attaches the loop.

use std::cell::RefCell;
use std::rc::Rc;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::Arc;
use std::time::{Duration, Instant};

use margen_wtf::{HostLoop, Timer};

fn ms(n: u64) -> Duration {
    Duration::from_millis(n)
}

/// Times cross to the native side as floating-point seconds, so a deadline comes back within a few
/// nanoseconds of the exact sum. (It is never early: calling `run_pending` at it fires the timer.)
#[track_caller]
fn assert_deadline(actual: Option<Instant>, expected: Instant) -> Instant {
    let actual = actual.expect("a deadline");
    let error = if actual > expected { actual - expected } else { expected - actual };
    assert!(error < Duration::from_micros(1), "deadline off by {error:?}");
    actual
}

#[test]
fn timers_fire_in_deadline_order_under_a_fake_clock() {
    let host = HostLoop::attach().expect("this test's thread is WebKit's main thread");

    // The fake clock: `base` plus an offset that only this test moves.
    let base = Instant::now();
    let elapsed = Arc::new(AtomicU64::new(0));
    let clock = {
        let elapsed = elapsed.clone();
        move || base + Duration::from_nanos(elapsed.load(Ordering::SeqCst))
    };
    host.set_clock(clock.clone());
    let advance_to = |time: Instant| {
        elapsed.store((time - base).as_nanos() as u64, Ordering::SeqCst);
        assert_eq!(clock(), time);
        time
    };
    assert_deadline(Some(host.now()), base);

    let log = Rc::new(RefCell::new(Vec::<&'static str>::new()));
    let timer = |name: &'static str| {
        let log = log.clone();
        Timer::new(&host, move || log.borrow_mut().push(name))
    };

    // Started out of deadline order; `d` has the same deadline as `b` and was started after it.
    let c = timer("c");
    let a = timer("a");
    let b = timer("b");
    let d = timer("d");
    c.start_one_shot(ms(30));
    a.start_one_shot(ms(10));
    b.start_one_shot(ms(20));
    d.start_one_shot(ms(20));
    let cancelled = timer("cancelled");
    cancelled.start_one_shot(ms(5));
    cancelled.stop();
    assert!(!cancelled.is_active());

    // Nothing is due yet: the host is told the earliest deadline.
    let first = assert_deadline(host.run_pending(base), base + ms(10));
    assert!(log.borrow().is_empty());

    // Just before the first deadline, still nothing.
    let now = advance_to(first - Duration::from_micros(1));
    assert_deadline(host.run_pending(now), base + ms(10));
    assert!(log.borrow().is_empty());

    // At it, `a` fires and the next deadline is `b`'s.
    let now = advance_to(first);
    assert_deadline(host.run_pending(now), base + ms(20));
    assert_eq!(*log.borrow(), ["a"]);
    assert!(!a.is_active());
    assert!(b.is_active());

    // Long after the rest: they all fire in one call, earliest first, `b` before `d`; then nothing is left.
    let now = advance_to(base + ms(100));
    assert_eq!(host.run_pending(now), None);
    assert_eq!(*log.borrow(), ["a", "b", "d", "c"]);
    log.borrow_mut().clear();

    // A repeating timer is rescheduled from the clock's time when it fires.
    let repeating = timer("repeating");
    repeating.start_repeating(ms(10)); // first at 110
    // Priorities order the timers that are due in the same call, as GLib orders sources.
    let low = timer("low priority");
    low.set_priority(100);
    low.start_one_shot(ms(5)); // 105
    let high = timer("high priority");
    high.set_priority(-10);
    high.start_one_shot(ms(8)); // 108
    assert_deadline(host.run_pending(now), base + ms(105));

    let now = advance_to(base + ms(120));
    let next = assert_deadline(host.run_pending(now), base + ms(130));
    assert_eq!(*log.borrow(), ["high priority", "repeating", "low priority"]);
    assert!(repeating.is_active());

    let now = advance_to(next);
    assert_deadline(host.run_pending(now), base + ms(140));
    assert_eq!(*log.borrow(), ["high priority", "repeating", "low priority", "repeating"]);

    // A timer started from inside a callback is scheduled against the same fake clock.
    log.borrow_mut().clear();
    repeating.stop();
    let follow_up = Rc::new(timer("follow-up"));
    let starter = {
        let follow_up = follow_up.clone();
        let log = log.clone();
        Timer::new(&host, move || {
            log.borrow_mut().push("starter");
            follow_up.start_one_shot(ms(7));
        })
    };
    starter.start_one_shot(ms(0));
    let next = assert_deadline(host.run_pending(now), now + ms(7));
    assert_eq!(*log.borrow(), ["starter"]);
    let now = advance_to(next);
    assert_eq!(host.run_pending(now), None);
    assert_eq!(*log.borrow(), ["starter", "follow-up"]);

    // Dropping an active timer cancels it.
    let dropped = timer("dropped");
    dropped.start_one_shot(ms(1));
    drop(dropped);
    let now = advance_to(base + ms(200));
    assert_eq!(host.run_pending(now), None);
    assert_eq!(*log.borrow(), ["starter", "follow-up"]);

    host.clear_clock();
}
