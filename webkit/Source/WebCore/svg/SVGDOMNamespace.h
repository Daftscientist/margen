// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include "DocumentExtension.h"
#include "TreeScope.h"
#include <wtf/RobinHoodHashMap.h>
#include <wtf/WeakPtr.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/WeakHashSet.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/AtomStringHash.h>

namespace WebCore {

class LegacyRenderSVGResourceContainer;
class SVGElement;
class WeakPtrImplWithEventTargetData;

// G3 D11: the SVG namespace as an extension of the DOM. registerSVGNamespace() (declared in
// dom/DOMLayerRegistry.h) registers the provider for the SVG namespace URI; its element factory is the
// generated SVGElementFactory, its document extension is SVGDocumentExtensions and its tree-scope extension
// is SVGTreeScopeExtension. This is the only place outside svg/ and the generated factory that names them.

// The SVG resources of one tree scope (document or shadow root): the pending-resource bookkeeping and the
// legacy resource containers that TreeScope owned as `SVGResourcesMap` before G3. The operations keep the
// names, signatures and bodies of the TreeScope members they replace; N2 switches the svg callers and
// deletes the TreeScope copies (D15).
class SVGTreeScopeExtension final : public TreeScopeExtension {
    WTF_MAKE_TZONE_ALLOCATED(SVGTreeScopeExtension);
    WTF_MAKE_NONCOPYABLE(SVGTreeScopeExtension);
public:
    SVGTreeScopeExtension();
    ~SVGTreeScopeExtension() override;

    void addSVGResource(const AtomString& id, LegacyRenderSVGResourceContainer&);
    void removeSVGResource(const AtomString& id, LegacyRenderSVGResourceContainer&);
    LegacyRenderSVGResourceContainer* lookupLegacySVGResoureById(const AtomString& id) const;

    void addPendingSVGResource(const AtomString& id, SVGElement&);
    bool isIdOfPendingSVGResource(const AtomString& id) const;
    bool isPendingSVGResource(SVGElement&, const AtomString& id) const;
    void clearHasPendingSVGResourcesIfPossible(SVGElement&);
    void removeElementFromPendingSVGResources(SVGElement&);
    WeakHashSet<SVGElement, WeakPtrImplWithEventTargetData> removePendingSVGResource(const AtomString&);
    void markPendingSVGResourcesForRemoval(const AtomString&);
    RefPtr<SVGElement> takeElementFromPendingSVGResourcesForRemovalMap(const AtomString&);

private:
    bool isElementWithPendingSVGResources(SVGElement&) const;

    using WeakSVGElementSet = WeakHashSet<SVGElement, WeakPtrImplWithEventTargetData>;
    MemoryCompactRobinHoodHashMap<AtomString, WeakSVGElementSet> m_pendingResources;
    MemoryCompactRobinHoodHashMap<AtomString, WeakSVGElementSet> m_pendingResourcesForRemoval;
    MemoryCompactRobinHoodHashMap<AtomString, SingleThreadWeakPtr<LegacyRenderSVGResourceContainer>> m_legacyResources;
};

// The SVG extension of a tree scope, created on first use by the SVG namespace provider (what TreeScope::svgResourcesMap() did
// for the TreeScope members it replaces: addSVGResource, addPendingSVGResource, lookupLegacySVGResoureById, ...).
inline SVGTreeScopeExtension& svgTreeScopeExtension(const TreeScope& treeScope)
{
    return static_cast<SVGTreeScopeExtension&>(treeScope.ensureExtension(TreeScopeExtensionSlot::SVG));
}

} // namespace WebCore
