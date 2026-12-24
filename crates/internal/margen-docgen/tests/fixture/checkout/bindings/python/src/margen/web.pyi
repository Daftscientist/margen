# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Test input: a few declarations as the real binding writes them.

class DOMTokenList:
    """`DOMTokenList`"""
    def add(self, *tokens: str) -> None:
        """`undefined add(DOMString... tokens)`"""
    async def add_async(self, *tokens: str) -> None: ...
    def __len__(self) -> int: ...

class Element(Node):
    """`Element`"""
    @classmethod
    def downcast(cls, object: EventTarget) -> Self | None:
        """`object` as this interface, or None if it is not one."""
    def get_attribute(self, qualified_name: str) -> str | None:
        """`DOMString? getAttribute(DOMString qualifiedName)`"""
    async def get_attribute_async(self, qualified_name: str) -> str | None: ...
    @property
    def id(self) -> str:
        """`attribute DOMString id; (getter)`"""
    @id.setter
    def id(self, value: str) -> None: ...
    @property
    def class_list(self) -> DOMTokenList:
        """`attribute DOMTokenList classList; (getter)`"""
    @class_list.setter
    def class_list(self, value: str) -> None: ...
