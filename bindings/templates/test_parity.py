"""Every language has every member of the web API: runs bindings/parity/check.py, and checks that it finds what is missing.

It is here because the CI job "Generated files are current" runs the tests of this folder.
"""

import subprocess
import sys
import unittest
from pathlib import Path

PARITY = Path(__file__).resolve().parent.parent / "parity"
sys.path.insert(0, str(PARITY))
import check  # noqa: E402  (bindings/parity/check.py)

READERS = {"c": check.in_c, "cpp": check.in_cpp, "rust": check.in_rust, "python": check.in_python, "bun": check.in_bun}


class Parity(unittest.TestCase):
    def test_every_language_has_every_member_or_a_reason(self):
        ran = subprocess.run([sys.executable, str(PARITY / "check.py")], capture_output=True, text=True)
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)

    def test_the_check_finds_a_member_that_is_taken_out(self):
        """For each language: one function, constant, field and value renamed in what the reader sees must be reported."""
        items = check.wanted()
        samples = ["Element.querySelector (margen_element_query_selector)", "Node.ELEMENT_NODE", "EventInit.bubbles", "ShadowRootMode 'closed'",
                   "Document.title (margen_document_set_title)"]
        original = Path.read_text
        for language, reader in READERS.items():
            for key in samples:
                item = items[key]
                hidden = {"function": item.get("c"), "value": "closed"}.get(item["what"], item["name"])
                try:
                    Path.read_text = lambda path, *a, **k: check.re.sub(rf"(?i)\b(\w*_)?{hidden}\b", "gone", original(path, *a, **k)) \
                        if path.suffix != ".json" else original(path, *a, **k)
                    with self.subTest(language=language, key=key):
                        self.assertFalse(reader()(item), "the check does not see that it is missing")
                finally:
                    Path.read_text = original

    def test_reasons(self):
        items = check.wanted()
        some, other = list(items)[:2]
        missing = lambda item: item is not items[some]   # noqa: E731
        self.assertEqual(check.compare(items, missing, {}), ([some], []))
        self.assertEqual(check.compare(items, missing, {some: "why"}), ([], []))
        self.assertEqual(check.compare(items, missing, {some: "why", other: "why"}), ([], [other]))


if __name__ == "__main__":
    unittest.main()
