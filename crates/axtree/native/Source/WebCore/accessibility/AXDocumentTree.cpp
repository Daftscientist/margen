// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "AXDocumentTree.h"

#include "AXDetachedRuntimeHost.h"
#include "AXObjectCacheDocument.h"
#include "AXObjectCacheInlines.h"
#include "AccessibilityObject.h"
#include "AccessibilityObjectInlines.h"
#include "ContainerNodeInlines.h"
#include "LocalFrameViewBase.h"
#include "RenderView.h"
#include "RenderViewOf.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(AXDocumentTree);

std::unique_ptr<AXDocumentTree> AXDocumentTree::build(Document& document, Status& status)
{
    status = [&] {
        if (document.hasFrame())
            return Status::HasPage;
        if (existingAXObjectCache(document))
            return Status::HasTree;
        return renderViewOf(document) && document.frameView() ? Status::Ok : Status::NoRenderTree;
    }();
    if (status != Status::Ok)
        return nullptr;

    // Asking for a tree is what turns accessibility on, as the first question of a screen reader does in a browser.
    if (!AXObjectCache::accessibilityEnabled())
        AXObjectCache::enableAccessibility();
    attachDetachedAccessibility(document);
    std::unique_ptr<AXDocumentTree> tree { new AXDocumentTree(document) };
    tree->update();
    return tree;
}

AXDocumentTree::AXDocumentTree(Document& document)
    : m_document(document)
{
}

AXDocumentTree::~AXDocumentTree()
{
    protect(document())->clearAXObjectCache();
}

AXObjectCache* AXDocumentTree::cache() const
{
    return existingAXObjectCache(m_document);
}

void AXDocumentTree::update()
{
    if (CheckedPtr cache = this->cache())
        cache->performAllDeferredCacheUpdates();
}

RefPtr<AccessibilityObject> AXDocumentTree::root() const
{
    CheckedPtr cache = this->cache();
    return cache ? dynamicDowncast<AccessibilityObject>(cache->rootObjectForDocument(m_document)) : nullptr;
}

RefPtr<AccessibilityObject> AXDocumentTree::objectForNode(Node& node) const
{
    CheckedPtr cache = this->cache();
    if (!cache || &node.document() != m_document.ptr() || !node.isConnected())
        return nullptr;
    RefPtr object = cache->getOrCreate(node);
    return object && contains(*object) ? object : nullptr;
}

bool AXDocumentTree::contains(const AccessibilityObject& object)
{
    if (object.isDetached())
        return false;
    RefPtr document = object.document();
    if (!document || !renderViewOf(*document))
        return false;
    if (!object.isIgnored())
        return true;

    // An object that is left out has its children in its place, and nobody asks them again whether they are left out too. The
    // two halves of a number field's spin button are such children: they have no node or renderer, and answer what the spin
    // button answers. So what the parent lists decides for them.
    if (!object.isMockObject())
        return false;
    RefPtr parent = AXDocumentTree::parent(object);
    return parent && children(*parent).containsIf([&](auto& child) {
        return child.ptr() == &object;
    });
}

RefPtr<AccessibilityObject> AXDocumentTree::parent(const AccessibilityObject& object)
{
    return object.parentObjectUnignored();
}

Vector<Ref<AccessibilityObject>> AXDocumentTree::children(AccessibilityObject& object)
{
    Vector<Ref<AccessibilityObject>> result;
    for (auto& child : object.unignoredChildren()) {
        if (RefPtr liveChild = dynamicDowncast<AccessibilityObject>(child.get()))
            result.append(liveChild.releaseNonNull());
    }
    return result;
}

std::optional<FloatRect> AXDocumentTree::bounds(const AccessibilityObject& object)
{
    RefPtr document = object.document();
    CheckedPtr view = document ? renderViewOf(*document) : nullptr;
    if (!view || view->needsLayout())
        return std::nullopt;
    return FloatRect { object.elementRect() };
}

} // namespace WebCore
