// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "EditableRootWalk.h"

#include "Element.h"
#include "NodeInlines.h"
#include <wtf/CheckedPtr.h>

namespace WebCore {

// The former AXObjectCache::rootAXEditableElement walk, with elementIsTextControl injected.
const Element* rootEditableElementIncludingTextControls(const Node& node, TextControlClassifier& classifier)
{
    CheckedPtr<const Element> result = node.rootEditableElement();
    CheckedPtr element = dynamicDowncast<Element>(node);
    if (!element)
        element = node.parentElement();

    for (; element; element = element->parentElement()) {
        if (classifier.isEditableRootTextControl(*element))
            result = element;
    }

    return result.unsafeGet();
}

} // namespace WebCore
