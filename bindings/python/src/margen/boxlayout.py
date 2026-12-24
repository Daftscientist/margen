"""Geometry: the `Layout` engine for `Window(engines=[Style(), Layout()])`. With it, elements answer
`get_bounding_client_rect()`, `offset_top`, `client_width` and the other members about where they are."""

from .window import Layout

__all__ = ["Layout"]
