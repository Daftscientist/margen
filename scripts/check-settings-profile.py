#!/usr/bin/env python3
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
"""Check that the settings profile is the one list of settings, and that every setting it leaves off has a reason.

The profile is SettingsProfile.cpp in the cssparse crate: where Margen differs from the default values of WebCore's
settings, which are in the generated Settings.cpp beside it. This checks that

  1. every setting of the profile exists, is in the list once, and has another value there than by default;
  2. every setting that is off, and that some code reads, is named in docs/DECISIONS.md under "One settings profile";
  3. nothing there is named that is on, or that does not exist;
  4. no crate's shim changes a setting: that would be a second list.

Usage: scripts/check-settings-profile.py [--list]
  --list   print each setting that code reads and that is off, with the files that read it, and check nothing
"""
import os
import re
import sys
from collections import defaultdict

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
CSSPARSE = os.path.join(ROOT, "crates", "cssparse", "native")
SETTINGS_CPP = os.path.join(CSSPARSE, "generated", "WebCore", "DerivedSources", "Settings.cpp")
SETTINGS_H = os.path.join(CSSPARSE, "generated", "WebCore", "DerivedSources", "Settings.h")
PROFILE = os.path.join(CSSPARSE, "Source", "WebCore", "dom", "SettingsProfile.cpp")
DECISIONS = os.path.join(ROOT, "docs", "DECISIONS.md")
SECTION = "One settings profile"

# How the conditions of Settings.cpp come out in Margen's build: it identifies as WebKit's GTK port with its own theme. A
# condition with another name is false (video, web audio and the like are not in the tree).
TRUE_CONDITIONS = {"PLATFORM(GTK)", "USE(THEME_ADWAITA)", "USE(SKIA)", "ENABLE(UNPREFIXED_BACKDROP_FILTER)"}


def condition_value(expression):
    """The value of a preprocessor condition: names, `!`, `&&`, `||` and parentheses."""
    text = re.sub(r"//.*", "", expression)
    text = re.sub(r"\b[A-Z_]+\(\w+\)", lambda m: " True " if m[0] in TRUE_CONDITIONS else " False ", text)
    text = re.sub(r"\bdefined\s+\w+", " False ", text)
    text = text.replace("&&", " and ").replace("||", " or ").replace("!", " not ")
    if not re.fullmatch(r"(?:\s|\(|\)|\b(?:True|False|and|or|not)\b)+", text):
        raise SystemExit("cannot evaluate the condition in Settings.cpp: %s" % expression)
    return eval(text, {"__builtins__": {}})


def default_values():
    """Setting -> its default as C++ text, for the settings that exist in Margen's build."""
    values, stack = {}, []
    for line in open(SETTINGS_CPP):
        directive = re.match(r"#\s*(if|elif|else|endif)\b(.*)", line)
        if directive:
            kind, rest = directive[1], directive[2]
            if kind == "if":
                value = condition_value(rest)
                stack.append([value, value])  # this branch is taken; some branch was taken
            elif kind == "elif":
                value = not stack[-1][1] and condition_value(rest)
                stack[-1] = [value, stack[-1][1] or value]
            elif kind == "else":
                stack[-1] = [not stack[-1][1], True]
            else:
                stack.pop()
            continue
        define = re.match(r"#define SETTING_DEFAULT_VALUE_FOR_(\w+) (.*)", line)
        if define and all(taken for taken, _ in stack):
            values[define[1]] = define[2].strip()
    return values


def readers(names):
    """Setting -> the files that ask for its value."""
    getters = {}
    for match in re.finditer(r" (\w+)\(\) const\s*\{[^}]*?return m_values\.(\w+);", open(SETTINGS_H).read()):
        getters[match[1]] = match[2]
    for name in names:
        getters.setdefault(name, name)
    use = re.compile(r"\b(?:settings\(\)|settings|settingsValues\(\)|m_settings|values|settingsValues)(?:\.|->)(\w+)")
    found = defaultdict(set)
    for top in ("crates", os.path.join("webkit", "Source")):
        for directory, _, files in os.walk(os.path.join(ROOT, top)):
            for file in files:
                path = os.path.join(directory, file)
                if not file.endswith((".cpp", ".h")) or os.path.dirname(path) == os.path.dirname(SETTINGS_H) and file.startswith("Settings."):
                    continue
                if path == PROFILE:
                    continue
                for match in use.finditer(open(path, errors="replace").read()):
                    if match[1] in getters:
                        found[getters[match[1]]].add(os.path.relpath(path, ROOT))
    return found


def reasons():
    """The settings that the section of DECISIONS.md names in the first column of its tables."""
    text = open(DECISIONS).read()
    match = re.search(r"^## [^\n]*" + re.escape(SECTION) + r".*?(?=^## |\Z)", text, re.M | re.S)
    if not match:
        raise SystemExit("docs/DECISIONS.md has no section \"%s\"" % SECTION)
    named = set()
    for row in re.finditer(r"^\| (`[^|]*)\|", match[0], re.M):
        named.update(re.findall(r"`(\w+)`", row[1]))
    return named


def main():
    defaults = default_values()
    profile = re.findall(r"^\s*settings\.(\w+) = (\w+);", open(PROFILE).read(), re.M)
    errors = []
    for name, value in profile:
        if name not in defaults:
            errors.append("the profile sets %s, which is no setting" % name)
        elif defaults[name] == value:
            errors.append("the profile sets %s to its default value" % name)
    names = [name for name, _ in profile]
    errors += ["the profile sets %s twice" % name for name in sorted({n for n in names if names.count(n) > 1})]

    values = {**defaults, **dict(profile)}
    read = readers(defaults)
    off = sorted(name for name, value in values.items() if value == "false" and name in read)
    if "--list" in sys.argv[1:]:
        for name in off:
            print("%s\t%s" % (name, " ".join(sorted(read[name]))))
        return 0

    named = reasons()
    errors += ["%s is off without a reason in docs/DECISIONS.md, \"%s\"" % (name, SECTION) for name in off if name not in named]
    errors += ["docs/DECISIONS.md, \"%s\", has a reason for %s, which is not off" % (SECTION, name) for name in sorted(named) if values.get(name) != "false"]

    for directory, _, files in os.walk(os.path.join(ROOT, "crates")):
        if os.path.basename(directory) != "shim":
            continue
        for file in sorted(files):
            text = open(os.path.join(directory, file), errors="replace").read()
            for match in re.finditer(r"\b\w*[sS]ettings(?:\(\))?(?:\.|->)(set\w+)\(", text):
                errors.append("%s/%s calls %s: a setting belongs in the profile" % (os.path.relpath(directory, ROOT), file, match[1]))

    for error in errors:
        print("check-settings-profile: " + error, file=sys.stderr)
    if not errors:
        print("check-settings-profile: %d settings differ from WebCore's defaults; the %d that are off and read all have a reason" % (len(profile), len(off)))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
