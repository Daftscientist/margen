"""A program against the package's types, checked by `check.sh` with `mypy --strict --warn-unused-ignores`; it is never run.
Each `type: ignore` is a mistake the types must catch: mypy fails if such a line has no error."""

from typing import Optional

import margen
from margen.cssstyle import CSSStyleSheetInit, Style
from margen.loader import Controls, Limits, Load, Recording, Request, Response, Rule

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


# Loading
def hook(request: Request) -> Response:
    return Response(200, {"content-type": "text/css"}, request.url)


async def later(request: Request) -> Response:
    return hook(request)


record = Recording()
controls = Controls(later, deny=[Rule(kind="font")], limits=Limits(requests=10, page_timeout=None), record=record)
page = margen.Window(engines=[Style(), Load(controls, csp=False), Load(hook), Load(record.replay())])
page.loaded()
page.add_event_listener("load", lambda event: None)
sizes: list[int] = [entry.bytes for entry in controls.log]

Load(5)  # type: ignore[arg-type]
card.append_child(5)  # type: ignore[arg-type]
card.nothing  # type: ignore[attr-defined]
card.id = 5  # type: ignore[assignment]
card.style = 5  # type: ignore[assignment]
