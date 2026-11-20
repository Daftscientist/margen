/*
 * Copyright (C) 2008 Nikolas Zimmermann <zimmermann@kde.org>
 * Copyright (C) 2009-2022 Apple Inc. All rights reserved.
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
 *
 */

#pragma once

#include <WebCore/ContentSecurityPolicy.h>
#include <wtf/WeakRef.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

class Element;
class Node;
class WeakPtrImplWithEventTargetData;

// The shared part of HTMLScriptElement and SVGScriptElement. Margen runs no scripts: a script element parses
// and keeps its text, but nothing is fetched or executed and no load or error event fires.
class ScriptElement {
public:
    virtual ~ScriptElement() = default;

    Element& element() { return m_element; }
    const Element& element() const { return m_element; }

    WEBCORE_EXPORT String scriptContent() const;

protected:
    ScriptElement(Element&, bool createdByParser, bool alreadyStarted);

    ParserInserted isParserInserted() const { return m_parserInserted; }
    bool alreadyStarted() const { return m_alreadyStarted; }

private:
    WeakRef<Element, WeakPtrImplWithEventTargetData> m_element;
    ParserInserted m_parserInserted;
    bool m_alreadyStarted;
};

// FIXME: replace with is/downcast<ScriptElement>.
bool NODELETE isScriptElement(Node&);
ScriptElement* NODELETE dynamicDowncastScriptElement(Element&);

}
