/*
 * Copyright (C) 1999 Lars Knoll (knoll@kde.org)
 *           (C) 1999 Antti Koivisto (koivisto@kde.org)
 *           (C) 2001 Dirk Mueller (mueller@kde.org)
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2008 Nikolas Zimmermann <zimmermann@kde.org>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "config.h"
#include "ScriptElement.h"

#include "ElementInlines.h"
#include "HTMLScriptElement.h"
#include "SVGElementTypeHelpers.h"
#include "SVGScriptElement.h"
#include "TextNodeTraversal.h"

namespace WebCore {

ScriptElement::ScriptElement(Element& element, bool parserInserted, bool alreadyStarted)
    : m_element(element)
    , m_parserInserted(parserInserted ? ParserInserted::Yes : ParserInserted::No)
    , m_alreadyStarted(alreadyStarted)
{
}

String ScriptElement::scriptContent() const
{
    return TextNodeTraversal::childTextContent(protect(element()));
}

bool isScriptElement(Node& node)
{
    return isAnyOf<HTMLScriptElement, SVGScriptElement>(node);
}

ScriptElement* dynamicDowncastScriptElement(Element& element)
{
    if (auto* htmlElement = dynamicDowncast<HTMLScriptElement>(element))
        return htmlElement;
    return dynamicDowncast<SVGScriptElement>(element);
}

}
