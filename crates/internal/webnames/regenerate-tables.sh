#!/bin/bash
# SPDX-License-Identifier: MIT OR Apache-2.0
# Copyright (c) 2026 Margen contributors
#
# Regenerate the name tables in native/generated/WebCore/DerivedSources from their inputs.
#
#   crates/internal/webnames/regenerate-tables.sh            rewrite the tables
#   crates/internal/webnames/regenerate-tables.sh --check    exit 1 if a committed table differs from what the inputs give
#
# The tables are generated C++ and are committed, so building the crate needs neither Perl nor Python. Run this
# after changing a name list. The inputs and the two generators are WebKit's and still live in webkit/, because the
# same tag lists also generate the element factories that the DOM crates compile:
#
#   tag and attribute lists   webkit/Source/WebCore/{html,svg,mathml,xml}/*.in   -> HTMLNames, SVGNames, MathMLNames,
#                                                                                   XLinkNames, XMLNames, XMLNSNames,
#                                                                                   TagName, NodeName, Namespace
#   generic font families     webkit/Source/WebCore/css/WebKitFontFamilyNames.in -> WebKitFontFamilyNames
#   event types               webkit/Source/WebCore/dom/EventNames.json          -> EventNames
#
# The commands are the ones WebKit's CMake build runs (GENERATE_DOM_NAMES, GENERATE_DOM_NAME_ENUM, GENERATE_FONT_NAMES
# and GENERATE_EVENT_NAMES in webkit/Source/WebCore/WebCoreMacros.cmake). make_names.pl also writes element factories
# and type helpers for HTML, SVG and MathML; those belong to the DOM crates and are not copied here.
set -euo pipefail

crate=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$crate/../.." && pwd)
webcore="$repo/webkit/Source/WebCore"
dest="$crate/native/generated/WebCore/DerivedSources"
check=0
[ "${1:-}" = --check ] && check=1

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

names() { perl -I"$webcore/bindings/scripts" "$webcore/dom/make_names.pl" --outputDir "$work" "$@" > /dev/null; }

# One table per namespace: GENERATE_DOM_NAMES(<namespace> <attributes> [<elements>]).
names --attrs "$webcore/html/HTMLAttributeNames.in" --elements "$webcore/html/HTMLTagNames.in" --factory
names --attrs "$webcore/mathml/mathattrs.in" --elements "$webcore/mathml/mathtags.in" --factory
names --attrs "$webcore/svg/svgattrs.in" --elements "$webcore/svg/svgtags.in" --factory
names --attrs "$webcore/svg/xlinkattrs.in"
names --attrs "$webcore/xml/xmlnsattrs.in"
names --attrs "$webcore/xml/xmlattrs.in"

# The enums over every namespace at once: GENERATE_DOM_NAME_ENUM(TagName | NodeName | Namespace).
all=(--elements "$webcore/html/HTMLTagNames.in" --elements "$webcore/svg/svgtags.in" --elements "$webcore/mathml/mathtags.in"
     --attrs "$webcore/html/HTMLAttributeNames.in" --attrs "$webcore/mathml/mathattrs.in" --attrs "$webcore/svg/svgattrs.in"
     --attrs "$webcore/svg/xlinkattrs.in" --attrs "$webcore/xml/xmlattrs.in" --attrs "$webcore/xml/xmlnsattrs.in")
for enum in TagName NodeName Namespace; do
    names --enum "$enum" "${all[@]}"
done

names --fonts "$webcore/css/WebKitFontFamilyNames.in"

# make-event-names.py writes into the current directory.
(cd "$work" && python3 "$webcore/dom/make-event-names.py" --event-names "$webcore/dom/EventNames.json")

tables=(HTMLNames SVGNames MathMLNames XLinkNames XMLNames XMLNSNames TagName NodeName Namespace WebKitFontFamilyNames EventNames)
status=0
for table in "${tables[@]}"; do
    for ext in h cpp; do
        file="$table.$ext"
        if [ $check = 1 ]; then
            cmp -s "$work/$file" "$dest/$file" || { echo "out of date: native/generated/WebCore/DerivedSources/$file"; status=1; }
        else
            cp "$work/$file" "$dest/$file"
        fi
    done
done
[ $check = 1 ] && [ $status = 0 ] && echo "name tables are up to date (${#tables[@]} tables)"
exit $status
