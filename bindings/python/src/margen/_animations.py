"""`animation.ready` and `animation.finished`. The engine has no promises (docs/BINDINGS.md, section 14), so these are made
here, from the state of the animation. That state changes in two places only: in a call the program makes on the animation or
its effect, and in `window.advance()`. After each of them the promises are brought up to date, so a program that awaits one
has to move the clock somewhere else, as a page needs its frames.
"""

import asyncio
import functools
import threading
import weakref
from concurrent.futures import Future
from typing import Any, Generator

from .errors import AbortError
from .web import Animation, AnimationEffect

_ABORTED = 20   # the number of an AbortError in the C API


class AnimationFuture(Future):
    """The result is the animation; for one that was canceled, `AbortError`. `await` it in asyncio, or ask it with `done()` and
    `result(timeout)` as any `concurrent.futures.Future`."""

    def __await__(self) -> Generator[Any, None, Animation]:
        return asyncio.wrap_future(self).__await__()


class _Promises:
    """The two promises of one animation. What they need to know of it, `pending` and `play_state`, is read before `_lock` is
    taken: a call to the engine may wait for a listener, and the listener may want the lock."""

    def __init__(self) -> None:
        self.ready = AnimationFuture()
        self.finished = AnimationFuture()
        self.idle = True

    def update(self, animation: Animation, pending: bool, state: str) -> None:
        idle = state == "idle"
        if idle and not self.idle:
            for future in (self.ready, self.finished):
                if not future.done():
                    future.set_exception(AbortError(_ABORTED, "AbortError", "the animation was canceled"))
            self.ready, self.finished = AnimationFuture(), AnimationFuture()
        self.idle = idle
        if pending and self.ready.done():
            self.ready = AnimationFuture()
        if not pending and not self.ready.done():
            self.ready.set_result(animation)
        if state == "finished":
            if not self.finished.done():
                self.finished.set_result(animation)
        elif self.finished.done():
            self.finished = AnimationFuture()

    @property
    def waiting(self) -> bool:
        return not self.ready.done() or not self.finished.done()


_lock = threading.RLock()
#: The promises of each animation whose `ready` or `finished` was read.
_known: "weakref.WeakKeyDictionary[Animation, _Promises]" = weakref.WeakKeyDictionary()
#: For each window, the animations a program may be waiting for, which stay alive for that.
_windows: "weakref.WeakKeyDictionary[Any, set]" = weakref.WeakKeyDictionary()


def _window_of(animation: Animation):
    """The open window that shows the animation's element, or the window made last."""
    target = getattr(animation.effect, "target", None)
    document = target.owner_document if target is not None else None
    with _lock:
        windows = [window for window in _windows if not window.closed]
    return next((window for window in windows if window.document is document), windows[-1] if windows else None)


def _update(animation: Animation) -> None:
    with _lock:
        promises = _known.get(animation)
    if promises is None:
        return
    pending, state, window = animation.pending, animation.play_state, _window_of(animation)
    with _lock:
        promises.update(animation, pending, state)
        animations = _windows.get(window) if window is not None else None
        if animations is not None:
            (animations.add if promises.waiting else animations.discard)(animation)


def attach(window) -> None:
    """Called for a new window."""
    with _lock:
        _windows[window] = set()


def detach(window) -> None:
    """Called for a window that is closed: nothing moves its clock any more."""
    with _lock:
        _windows.pop(window, None)


def _waiting(windows) -> list:
    with _lock:
        return [animation for window in list(windows) for animation in _windows.get(window, ())]


def advanced(window) -> None:
    """Called after the window's clock was moved: settles what the new time settles."""
    for animation in _waiting([window]):
        _update(animation)


def _promise(name: str, doc: str) -> property:
    def get(self):
        with _lock:
            promises = _known.setdefault(self, _Promises())
        _update(self)
        return getattr(promises, name)

    return property(get, doc=doc)


def _followed(function, after):
    """A member of the generated class that brings the promises up to date after it."""

    @functools.wraps(function)
    def following(self, *args, **kwargs):
        try:
            return function(self, *args, **kwargs)
        finally:
            after(self)

    return following


def _followed_attribute(member, after) -> property:
    """An attribute of the generated class that brings the promises up to date after it was set. `member` is a property, or
    the compiled member that took its place (`_native`), which has no `fset`."""

    def set_(self, value):
        try:
            member.__set__(self, value)
        finally:
            after(self)

    return property(member.__get__, set_, doc=member.__doc__)


def _timing_changed(_effect) -> None:
    # A change of an effect's timing can finish its animation.
    for animation in _waiting(_windows):
        _update(animation)


def _install() -> None:
    from ._runtime import _async_variant

    Animation.ready = _promise("ready", "`animation.ready`: settles when the animation has started or paused.")
    Animation.finished = _promise("finished", "`animation.finished`: settles when the animation has reached its end.")
    operations = [(Animation, name, _update) for name in ("cancel", "finish", "play", "pause", "reverse", "update_playback_rate")]
    for cls, name, after in [*operations, (AnimationEffect, "update_timing", _timing_changed)]:
        function = _followed(cls.__dict__[name], after)
        setattr(cls, name, function)
        setattr(cls, f"{name}_async", _async_variant(function))
    for name in ("effect", "timeline", "start_time", "current_time", "playback_rate"):
        setattr(Animation, name, _followed_attribute(Animation.__dict__[name], _update))


_install()
