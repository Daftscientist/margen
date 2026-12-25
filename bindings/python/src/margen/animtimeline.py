"""Animations: the `Animations` engine for `Window(engines=[Style(), Animations()])`, and the interfaces of the Web Animations
API. With it CSS animations and transitions run, `element.animate()` works, and `window.advance(milliseconds)` moves the
clock they run on."""

from ._animations import AnimationFuture
from .web import (
    Animation,
    AnimationEffect,
    AnimationEvent,
    AnimationPlaybackEvent,
    AnimationTimeline,
    ComputedKeyframe,
    CSSAnimation,
    CSSTransition,
    DocumentTimeline,
    Keyframe,
    KeyframeEffect,
    PropertyIndexedKeyframes,
    ScrollTimeline,
    TransitionEvent,
    ViewTimeline,
)
from .window import Animations

__all__ = [
    "Animation",
    "AnimationEffect",
    "AnimationEvent",
    "AnimationFuture",
    "AnimationPlaybackEvent",
    "AnimationTimeline",
    "Animations",
    "CSSAnimation",
    "CSSTransition",
    "ComputedKeyframe",
    "DocumentTimeline",
    "Keyframe",
    "KeyframeEffect",
    "PropertyIndexedKeyframes",
    "ScrollTimeline",
    "TransitionEvent",
    "ViewTimeline",
]
