# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""The fonts of the test runners: Margen's bundled fonts and the test suite's own, never the machine's.

A runner calls environment() for the environment of its worker processes. The engine finds fonts through fontconfig,
which reads the one file FONTCONFIG_FILE names. That file is written here for each run: it includes fonts.conf (the
bundle and its generic families) and lists the directories of fonts the suite needs.
"""
import os
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
CONFIG = os.path.join(HERE, "fonts.conf")
BUNDLE = os.path.abspath(os.path.join(HERE, "..", "..", "crates", "support", "margen-fonts", "fonts"))


def write_config(path, cache, directories=(), includes=()):
    """Writes the fontconfig file of one run at path.

    cache is fontconfig's cache directory. directories hold the suite's own fonts; includes are more fontconfig files,
    read before the bundle's so that the names they map reach its generic families."""
    # Without the bundle every page would render with no font at all, and pages without text would still pass.
    if not os.path.isfile(os.path.join(BUNDLE, "NotoSans.ttf")):
        raise SystemExit("missing the bundled fonts in %s: the tests run with no other fonts" % BUNDLE)
    root = ET.Element("fontconfig")
    for name in (*includes, CONFIG):
        ET.SubElement(root, "include").text = os.path.abspath(name)
    for name in directories:
        ET.SubElement(root, "dir").text = os.path.abspath(name)
    ET.SubElement(root, "cachedir").text = os.path.abspath(cache)
    with open(path, "wb") as f:
        f.write(b'<?xml version="1.0"?>\n<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">\n')
        ET.ElementTree(root).write(f, encoding="utf-8")


def environment(path, cache, directories=(), includes=()):
    """write_config(), and the environment for a program that runs with these fonts and with no desktop settings."""
    write_config(path, cache, directories, includes)
    return dict(os.environ, FONTCONFIG_FILE=os.path.abspath(path), GSETTINGS_BACKEND="memory", LC_ALL="C.UTF-8")
