// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "SVGDocument.h"
#include "SVGDOMNamespace.h"

#include "DOMLayerRegistry.h"
#include "ElementNamespaceProvider.h"
#include "LegacyRenderSVGResourceContainer.h"
#include "SVGDocumentExtensions.h"
#include "SVGDocument.h"
#include "SVGAElement.h"
#include "SVGScriptElement.h"
#include "SVGElement.h"
#include "SVGElementFactory.h"
#include "SVGElementTypeHelpers.h"
#include "SVGNames.h"
#include "SVGSVGElement.h"
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(SVGTreeScopeExtension);

SVGTreeScopeExtension::SVGTreeScopeExtension() = default;
SVGTreeScopeExtension::~SVGTreeScopeExtension() = default;

void SVGTreeScopeExtension::addSVGResource(const AtomString& id, LegacyRenderSVGResourceContainer& resource)
{
    if (id.isEmpty())
        return;

    // Replaces resource if already present, to handle potential id changes
    m_legacyResources.set(id, &resource);
}

void SVGTreeScopeExtension::removeSVGResource(const AtomString& id, LegacyRenderSVGResourceContainer& resource)
{
    if (id.isEmpty())
        return;

    auto it = m_legacyResources.find(id);
    if (it != m_legacyResources.end() && it->value == &resource)
        m_legacyResources.remove(it);
}

LegacyRenderSVGResourceContainer* SVGTreeScopeExtension::lookupLegacySVGResoureById(const AtomString& id) const
{
    if (id.isEmpty())
        return nullptr;

    if (auto resource = m_legacyResources.get(id))
        return resource;

    return nullptr;
}

void SVGTreeScopeExtension::addPendingSVGResource(const AtomString& id, SVGElement& element)
{
    if (id.isEmpty())
        return;

    auto result = m_pendingResources.add(id, WeakHashSet<SVGElement, WeakPtrImplWithEventTargetData> { });
    result.iterator->value.add(element);

    element.setHasPendingResources();
}

bool SVGTreeScopeExtension::isIdOfPendingSVGResource(const AtomString& id) const
{
    if (id.isEmpty())
        return false;

    return m_pendingResources.contains(id);
}

bool SVGTreeScopeExtension::isElementWithPendingSVGResources(SVGElement& element) const
{
    // This algorithm takes time proportional to the number of pending resources and need not.
    // If performance becomes an issue we can keep a counted set of elements and answer the question efficiently.
    return std::ranges::any_of(m_pendingResources.values(), [&] (const WeakSVGElementSet& set) {
        return set.contains(element);
    });
}

bool SVGTreeScopeExtension::isPendingSVGResource(SVGElement& element, const AtomString& id) const
{
    if (id.isEmpty())
        return false;

    auto it = m_pendingResources.find(id);
    if (it == m_pendingResources.end())
        return false;

    return it->value.contains(element);
}

void SVGTreeScopeExtension::clearHasPendingSVGResourcesIfPossible(SVGElement& element)
{
    if (!isElementWithPendingSVGResources(element))
        element.clearHasPendingResources();
}

void SVGTreeScopeExtension::removeElementFromPendingSVGResources(SVGElement& element)
{
    if (!m_pendingResources.isEmpty() && element.hasPendingResources()) {
        Vector<AtomString> toBeRemoved;
        for (auto& resource : m_pendingResources) {
            auto& elements = resource.value;
            elements.remove(element);
            if (elements.isEmptyIgnoringNullReferences())
                toBeRemoved.append(resource.key);
        }

        clearHasPendingSVGResourcesIfPossible(element);

        // We use the removePendingResource function here because it deals with set lifetime correctly.
        for (auto& resource : toBeRemoved)
            removePendingSVGResource(resource);
    }

    if (!m_pendingResourcesForRemoval.isEmpty()) {
        Vector<AtomString> toBeRemoved;
        for (auto& resource : m_pendingResourcesForRemoval) {
            auto& elements = resource.value;
            elements.remove(element);
            if (elements.isEmptyIgnoringNullReferences())
                toBeRemoved.append(resource.key);
        }

        // We use m_pendingResourcesForRemoval here because it deals with set lifetime correctly.
        for (auto& resource : toBeRemoved)
            m_pendingResourcesForRemoval.remove(resource);
    }
}

WeakHashSet<SVGElement, WeakPtrImplWithEventTargetData> SVGTreeScopeExtension::removePendingSVGResource(const AtomString& id)
{
    return m_pendingResources.take(id);
}

void SVGTreeScopeExtension::markPendingSVGResourcesForRemoval(const AtomString& id)
{
    if (id.isEmpty())
        return;

    ASSERT(!m_pendingResourcesForRemoval.contains(id));

    auto existing = m_pendingResources.take(id);
    if (!existing.isEmptyIgnoringNullReferences())
        m_pendingResourcesForRemoval.add(id, WTF::move(existing));
}

RefPtr<SVGElement> SVGTreeScopeExtension::takeElementFromPendingSVGResourcesForRemovalMap(const AtomString& id)
{
    if (id.isEmpty())
        return nullptr;

    auto it = m_pendingResourcesForRemoval.find(id);
    if (it == m_pendingResourcesForRemoval.end())
        return nullptr;

    auto& resourceSet = it->value;
    RefPtr firstElement = resourceSet.begin().get();
    if (!firstElement)
        return nullptr;

    resourceSet.remove(*firstElement);

    if (resourceSet.isEmptyIgnoringNullReferences())
        m_pendingResourcesForRemoval.remove(id);

    return firstElement;
}

namespace {

// The provider of the SVG namespace (D11): the only caller of the generated SVGElementFactory from the DOM's
// point of view. Document::createElement/createElementNS ask the registry for it by namespace URI.
class SVGNamespaceProvider final : public ElementNamespaceProvider {
public:
    Ref<XMLDocument> createNamespaceDocument(const Settings& settings, const URL& url) final
    {
        return SVGDocument::create(SVGDocument::HostConstruction { }, nullptr, settings, url);
    }

    std::optional<SharedStringHash> visitedLinkHashFor(const Element& element) final
    {
        if (auto* anchor = dynamicDowncast<SVGAElement>(element))
            return anchor->visitedLinkHash();
        return std::nullopt;
    }

    ScriptElement* scriptElementFor(Element& element) final
    {
        return dynamicDowncast<SVGScriptElement>(element);
    }

    Ref<Element> createElement(const QualifiedName& name, Document& document, bool createdByParser) final
    {
        return SVGElementFactory::createElement(name, document, createdByParser);
    }

    RefPtr<Element> createKnownElement(const QualifiedName& name, Document& document, bool createdByParser) final
    {
        return SVGElementFactory::createKnownElement(name, document, createdByParser);
    }

    std::unique_ptr<DocumentExtension> createDocumentExtension(Document& document) final
    {
        return makeUnique<SVGDocumentExtensions>(document);
    }

    std::unique_ptr<TreeScopeExtension> createTreeScopeExtension(TreeScope&) final
    {
        return makeUnique<SVGTreeScopeExtension>();
    }

    // Element::childShouldCreateRenderer's clause for an SVG child under a parent of another namespace.
    bool childShouldCreateRendererUnderForeignParent(const Element& child) final
    {
        auto& childElement = downcast<SVGElement>(child);
        return is<SVGSVGElement>(childElement) && childElement.isValid();
    }

    // ContainerNode::rebuildSVGExtensionsElementsIfNecessary's body after its guards.
    void rebuildElements(Document& document) final
    {
        if (CheckedPtr extensions = document.svgExtensionsIfExists())
            extensions->rebuildElements();
    }

    // SelectorQuery's guard against attributes that SVG elements synchronise lazily.
    QualifiedName animatableAttributeForName(const AtomString& localName) final
    {
        return SVGElement::animatableAttributeForName(localName);
    }
};

} // namespace

// Called by registerEngineDOMLayers() (G3 O6; no static initialiser) and by svgdom's C ABI, which uses the SVG DOM without the rest of
// the engine. Registering again installs the same provider.
void registerSVGNamespace()
{
    static NeverDestroyed<SVGNamespaceProvider> provider;
    DOMLayerRegistry::registerNamespaceProvider(SVGNames::svgNamespaceURI, provider.get());
}

} // namespace WebCore
