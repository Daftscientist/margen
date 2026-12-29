# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
# Test input: a few declarations as the real binding writes them.

class Engine:
    pass


class Style(Engine):
    pass


class Window(Handle):
    def __init__(self, *, html: Optional[str] = None, engines: Iterable[Engine] = ()) -> None:
        pass

    @property
    def document(self) -> Document:
        pass

    def batch(self, function: Callable[[Document], Any]) -> Any:
        pass

    async def batch_async(self, function: Callable[[Document], Any]) -> Any:
        pass
