# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import MutationObserver, Window

def changes(document, node, edit):
    """What `edit` changed in `node`."""
    observer = MutationObserver(document, lambda records, observer: None)
    observer.observe(node, child_list=True)
    edit()
    return observer.take_records()

document = Window(html="<ul><li>Lemon</li></ul>").document
fruit = document.query_selector("ul")

for change in changes(document, fruit, fruit.first_child.remove):
    print(change.target.tag_name, "lost", change.removed_nodes[0].text_content)
