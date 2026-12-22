# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Test input: a few declarations as the real binding writes them.

class DOMTokenList(Handle):
    def add(self, *tokens: str) -> None:
        """`undefined add(DOMString... tokens)`"""


class Element(Handle):
    def get_attribute(self, qualified_name: str) -> Optional[str]:
        """`DOMString? getAttribute(DOMString qualifiedName)`"""

    @property
    def id(self) -> str:
        """`attribute DOMString id`"""

    @id.setter
    def id(self, value: str) -> None:
        """`attribute DOMString id; (setter)`"""

    @property
    def class_list(self) -> "DOMTokenList":
        """`attribute DOMTokenList classList`"""


class EventListener(Handle):
    def __init__(self, callback: Callable[["Event"], None]) -> None:
        """`callback interface EventListener { undefined handleEvent(Event event); }`"""
