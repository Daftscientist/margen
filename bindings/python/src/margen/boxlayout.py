"""Geometry: the `Layout` engine for `Window(engines=[Style(), Layout()])`. The library does not run it yet: a window asked
for it raises `NotSupportedError`."""

from .window import Layout

__all__ = ["Layout"]
