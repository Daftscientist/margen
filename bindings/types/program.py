"""A program against the package's types, checked by `check.sh` with `mypy --strict --warn-unused-ignores`; it is never run.
Each `type: ignore` is a mistake the types must catch: mypy fails if such a line has no error."""

from typing import Optional

import margen
from margen.cssstyle import CSSStyleSheetInit, Style

window = margen.Window(html="<p>", engines=[Style()], color_scheme="dark")
document = window.document
card = document.query_selector(".card")
assert isinstance(card, margen.HTMLElement)

# Elements, attributes and lists
card.class_list.add("active")
card.append("text", document.create_element("p"))
card.text_content = None
card.dataset["status"] = "online"
identifier: Optional[str] = card.get_attribute("id")
names = [child.tag_name.lower() for child in card.children]

# Listeners and observers
card.add_event_listener("click", lambda event: None, {"once": True})
card.dispatch_event(margen.Event("click", bubbles=True))
observer = margen.MutationObserver(document, lambda records, observer: None)
observer.observe(card, child_list=True)

# Styles
card.style.background_color = "red"
color: str = window.get_computed_style(card).background_color
init: CSSStyleSheetInit = {"media": "print"}

card.style = "color: red"
card.class_list = "card active"

card.append_child(5)  # type: ignore[arg-type]
card.nothing  # type: ignore[attr-defined]
card.id = 5  # type: ignore[assignment]
card.style = 5  # type: ignore[assignment]
