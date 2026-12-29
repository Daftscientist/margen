# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors

from margen import MutationObserver, Window

def report(changes, observer):
    for change in changes:
        print(change.target.tag_name, "lost", change.removed_nodes[0].text_content)

window = Window(html="<ul><li>Lemon</li></ul>")
fruit = window.document.query_selector("ul")

observer = MutationObserver(window.document, report)
observer.observe(fruit, child_list=True)

fruit.first_child.remove()
window.run_tasks()  # calls report
