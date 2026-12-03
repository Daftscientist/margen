// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once
#include "ViewTransition.h"
#include "ImageBuffer.h"
#include "MutableStyleProperties.h"
#include "Styleable.h"
#include <wtf/OrderedHashSet.h>

namespace WebCore {
struct CapturedElement {
    WTF_MAKE_TZONE_ALLOCATED(CapturedElement);
public:
    struct State {
        LayoutRect overflowRect;
        LayoutPoint layerToLayoutOffset;
        LayoutSize size;
        LayoutSize subpixelOffset;
        RefPtr<MutableStyleProperties> properties;
        bool intersectsViewport { false };
        bool isRootElement { false };
    };

    // std::nullopt represents an non-capturable element.
    // nullptr represents an absent snapshot on an capturable element.
    std::optional<RefPtr<ImageBuffer>> oldImage;
    State oldState;

    WeakStyleable newElement;
    State newState;

    Vector<AtomString> classList;
    RefPtr<MutableStyleProperties> groupStyleProperties;
};

struct OrderedNamedElementsMap {
public:
    bool contains(const AtomString& key) const
    {
        return m_keys.contains(key);
    }

    void add(const AtomString& key, CapturedElement& value)
    {
        m_keys.add(key);
        m_map.set(key, makeUniqueRef<CapturedElement>(value));
    }

    void remove(const AtomString& key)
    {
        m_map.remove(key);
        m_keys.remove(key);
    }

    auto& keys() const
    {
        return m_keys;
    }

    auto& map() const
    {
        return m_map;
    }

    auto& map()
    {
        return m_map;
    }

    bool isEmpty() const
    {
        return m_keys.isEmpty();
    }

    size_t size() const
    {
        return m_keys.size();
    }

    CapturedElement* find(const AtomString& key)
    {
        if (auto it = m_map.find(key); it != m_map.end())
            return &it->value;
        return nullptr;
    }

    const CapturedElement* find(const AtomString& key) const
    {
        if (auto it = m_map.find(key); it != m_map.end())
            return &it->value;
        return nullptr;
    }

    void swap(OrderedNamedElementsMap& other)
    {
        m_keys.swap(other.m_keys);
        m_map.swap(other.m_map);
    }

private:
    OrderedHashSet<AtomString> m_keys;
    HashMap<AtomString, UniqueRef<CapturedElement>> m_map;
};


class RenderViewTransition {
public:
    explicit RenderViewTransition(ViewTransition&);
    static OrderedNamedElementsMap& namedElements(ViewTransition&);
    LayoutRect containingBlockRect();
    void activateViewTransition();
    void handleTransitionFrame();
    bool documentElementIsCaptured() const;
    void copyElementBaseProperties(RenderLayerModelObject&, CapturedElement::State&);
    bool updatePropertiesForGroupPseudo(CapturedElement&, const AtomString&);
    LayoutRect captureOverflowRect(RenderLayerModelObject& renderer);

    // Setup view transition sub-algorithms.
    ExceptionOr<void> captureOldState();
    ExceptionOr<void> captureNewState();
    void setupTransitionPseudoElements();
    void setupDynamicStyleSheet(const AtomString&, const CapturedElement&);


    ExceptionOr<void> updatePseudoElementStylesRead();
    void updatePseudoElementStylesWrite();
    ExceptionOr<void> updatePseudoElementRenderers();
    ExceptionOr<void> checkForViewportSizeChange();

    void clearViewTransition();


private:
    ViewTransition& m_transition;
    OrderedNamedElementsMap& m_namedElements;
};
}
