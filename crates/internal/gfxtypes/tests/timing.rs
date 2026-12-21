//! Easing curves solved by the engine.

use gfxtypes::{Spring, UnitBezier};

#[test]
fn css_ease_curve() {
    // Reference: bisection on the same Bézier (x(t) = 0.5 at t = 0.4...; y there is 0.80240).
    let y = UnitBezier::EASE.solve(0.5, 1e-7);
    assert!((y - 0.802_403_4).abs() < 1e-5, "{y}");
    let y = UnitBezier::EASE.solve(0.25, 1e-7);
    assert!((y - 0.408_510_6).abs() < 1e-5, "{y}");
    assert_eq!(UnitBezier::EASE.solve(0.0, 1e-7), 0.0);
    assert!((UnitBezier::EASE.solve(1.0, 1e-7) - 1.0).abs() < 1e-9);
}

#[test]
fn linear_bezier_is_the_identity() {
    let linear = UnitBezier::new(0.0, 0.0, 1.0, 1.0);
    for x in [0.1, 0.33, 0.5, 0.9] {
        assert!((linear.solve(x, 1e-7) - x).abs() < 1e-6, "{x}");
    }
}

#[test]
fn springs_start_at_zero_and_settle_at_one() {
    // Under-damped: overshoots, then settles.
    let bouncy = Spring { mass: 1.0, stiffness: 100.0, damping: 5.0, initial_velocity: 0.0 };
    assert!(bouncy.solve(0.0).abs() < 1e-12);
    let peak = (1..200).map(|i| bouncy.solve(i as f64 * 0.01)).fold(f64::MIN, f64::max);
    assert!(peak > 1.2, "an under-damped spring overshoots: peak {peak}");
    assert!((bouncy.solve(10.0) - 1.0).abs() < 1e-6);

    // Critically damped: never overshoots.
    let critical = Spring { mass: 1.0, stiffness: 100.0, damping: 20.0, initial_velocity: 0.0 };
    for i in 0..300 {
        let value = critical.solve(i as f64 * 0.01);
        assert!(value <= 1.0 + 1e-12, "t = {}: {value}", i as f64 * 0.01);
    }
    assert!((critical.solve(5.0) - 1.0).abs() < 1e-6);
}
