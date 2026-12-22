# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Test input: a few declarations as the real binding writes them.

class DOMTokenList(Handle):
    def add(self, *tokens: str) -> None:
        """`undefined add(DOMString... tokens)`"""


class Element(Handle):
    def get_attribute(self, qualified_name: str) -> Optional[str]:
        """`DOMString? getAttribute(DOMString qualifiedName)`"""

    async def get_attribute_async(self, qualified_name: str) -> Optional[str]:
        """`get_attribute` for asyncio: it runs on a thread of the library's own while the event loop goes on (`margen.run_async`).
        """
        return await run_async(self.get_attribute, qualified_name)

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
