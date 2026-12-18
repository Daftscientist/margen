// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "AnimationRenderServices.h"

#include "Element.h"
#include "ElementInlines.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "Styleable.h"
#include <wtf/NeverDestroyed.h>

namespace WebCore {

static AnimationRenderServices* installedAnimationRenderServices;

AnimationRenderServices& AnimationRenderServices::singleton()
{
    if (installedAnimationRenderServices)
        return *installedAnimationRenderServices;
    static NeverDestroyed<AnimationRenderServices> withoutRenderTree;
    return withoutRenderTree.get();
}

bool AnimationRenderServices::isBeingRendered(const Styleable& target) const
{
    Ref element = target.element;
    if (!element->isConnected())
        return false;
    CheckedPtr style = element->computedStyle(target.pseudoElementIdentifier);
    if (!style || style->display() == Style::DisplayType::None || style->display() == Style::DisplayType::Contents)
        return false;
    // A pseudo-element's box hangs off its element's box.
    RefPtr firstAncestor = target.pseudoElementIdentifier ? element.ptr() : element->parentElementInComposedTree();
    for (RefPtr ancestor = firstAncestor; ancestor; ancestor = ancestor->parentElementInComposedTree()) {
        CheckedPtr ancestorStyle = ancestor->computedStyle();
        if (!ancestorStyle || ancestorStyle->display() == Style::DisplayType::None)
            return false;
    }
    return true;
}

void setAnimationRenderServices(AnimationRenderServices& services)
{
    ASSERT(!installedAnimationRenderServices || installedAnimationRenderServices == &services);
    installedAnimationRenderServices = &services;
}

} // namespace WebCore
