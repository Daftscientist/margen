//! Work dispatched from other threads calls the host's waker, and runs on the loop's thread during the
//! host's next `run_pending` call, in the order it was dispatched.
//!
//! WebKit has one main thread per process, so every check runs in this one test, on the thread that
//! attaches the loop.

use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::mpsc::{self, RecvTimeoutError, TryRecvError};
use std::sync::{Arc, Mutex};
use std::thread;
use std::time::{Duration, Instant};

use margen_wtf::{HostLoop, Timer};

const WAIT: Duration = Duration::from_secs(10);

#[test]
fn dispatch_from_other_threads_wakes_the_host() {
    let host = HostLoop::attach().expect("this test's thread is WebKit's main thread");
    let loop_thread = thread::current().id();
    assert_eq!(host.run_pending(Instant::now()), None);

    let (wake, woken) = mpsc::channel::<()>();
    let wake_count = Arc::new(AtomicUsize::new(0));
    host.set_waker({
        let wake_count = wake_count.clone();
        move || {
            wake_count.fetch_add(1, Ordering::SeqCst);
            let _ = wake.send(());
        }
    });

    // One function dispatched from another thread: the waker is called, the function waits for the host.
    let ran_on = Arc::new(Mutex::new(Vec::new()));
    let dispatcher = host.dispatcher();
    thread::spawn({
        let ran_on = ran_on.clone();
        move || dispatcher.dispatch(move || ran_on.lock().unwrap().push(thread::current().id()))
    })
    .join()
    .unwrap();
    woken.recv_timeout(WAIT).expect("the waker is called for work dispatched from another thread");
    assert!(ran_on.lock().unwrap().is_empty(), "dispatched work runs only inside run_pending");
    assert_eq!(host.run_pending(Instant::now()), None);
    assert_eq!(*ran_on.lock().unwrap(), [loop_thread]);

    // Many threads dispatching at once: the host sleeps until woken and runs everything exactly once, each
    // thread's functions in the order that thread dispatched them.
    const THREADS: usize = 4;
    const PER_THREAD: usize = 200;
    let order = Arc::new(Mutex::new(Vec::new()));
    let senders: Vec<_> = (0..THREADS)
        .map(|t| {
            let dispatcher = host.dispatcher();
            let order = order.clone();
            thread::spawn(move || {
                for i in 0..PER_THREAD {
                    let order = order.clone();
                    dispatcher.dispatch(move || order.lock().unwrap().push((t, i)));
                }
            })
        })
        .collect();
    let deadline = Instant::now() + WAIT;
    while order.lock().unwrap().len() < THREADS * PER_THREAD {
        match woken.recv_timeout(deadline.saturating_duration_since(Instant::now())) {
            Ok(()) => {
                while host.run_pending(Instant::now()).is_some() {}
            }
            Err(RecvTimeoutError::Timeout) => panic!("not woken for all dispatched work"),
            Err(RecvTimeoutError::Disconnected) => unreachable!(),
        }
    }
    for sender in senders {
        sender.join().unwrap();
    }
    let order = order.lock().unwrap();
    assert_eq!(order.len(), THREADS * PER_THREAD);
    for t in 0..THREADS {
        let mine: Vec<usize> = order.iter().filter(|(thread, _)| *thread == t).map(|(_, i)| *i).collect();
        assert_eq!(mine, (0..PER_THREAD).collect::<Vec<_>>(), "thread {t}'s functions ran once each, in order");
    }
    drop(order);
    while woken.try_recv().is_ok() {}

    // A timer started by the host thread wakes the host only if it moves the next deadline earlier.
    let later = Timer::new(&host, || {});
    later.start_one_shot(Duration::from_secs(3600));
    assert_eq!(woken.try_recv(), Ok(()), "the first timer is the new earliest deadline");
    let even_later = Timer::new(&host, || {});
    even_later.start_one_shot(Duration::from_secs(7200));
    assert_eq!(woken.try_recv(), Err(TryRecvError::Empty), "a later deadline needs no wake-up");

    // Work the loop's own thread schedules while run_pending runs does not call the waker: run_pending's
    // result already says to run again now.
    let nested_ran = Arc::new(AtomicUsize::new(0));
    host.dispatcher().dispatch({
        let dispatcher = host.dispatcher();
        let nested_ran = nested_ran.clone();
        move || {
            dispatcher.dispatch(move || {
                nested_ran.fetch_add(1, Ordering::SeqCst);
            })
        }
    });
    assert_eq!(woken.try_recv(), Ok(()), "dispatching outside run_pending wakes the host, even from its own thread");
    let wakes_before = wake_count.load(Ordering::SeqCst);
    let now = Instant::now();
    assert_eq!(host.run_pending(now), Some(now), "work dispatched during the call is waiting");
    assert_eq!(nested_ran.load(Ordering::SeqCst), 0, "it runs in the next call, not this one");
    assert_eq!(wake_count.load(Ordering::SeqCst), wakes_before);
    let next = host.run_pending(Instant::now()).expect("the two timers are still scheduled");
    assert_eq!(nested_ran.load(Ordering::SeqCst), 1);
    assert!(next > Instant::now() + Duration::from_secs(3000));

    // Without a waker nothing is called, and dispatched work still waits for run_pending.
    host.clear_waker();
    let late = Arc::new(AtomicUsize::new(0));
    let dispatcher = host.dispatcher();
    thread::spawn({
        let late = late.clone();
        move || dispatcher.dispatch(move || {
            late.fetch_add(1, Ordering::SeqCst);
        })
    })
    .join()
    .unwrap();
    assert_eq!(woken.try_recv(), Err(TryRecvError::Disconnected), "the cleared waker was released");
    assert_eq!(late.load(Ordering::SeqCst), 0);
    host.run_pending(Instant::now());
    assert_eq!(late.load(Ordering::SeqCst), 1);
}
