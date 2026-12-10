// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#pragma once
#include <WebCore/StyleImageInputs.h>
#include <wtf/WeakPtr.h>
namespace WebCore {
class RenderElement;
class G4StyleImageClient final : public Style::StyleImageClient {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(G4StyleImageClient);
public:
    explicit G4StyleImageClient(RenderElement&);
    Style::StyleImageClientIdentifier identifier() const final { return m_identifier; }
    CachedImageClient& resourceClient() const final;
    void imageChanged(Style::StyleWrappedImagePtr, const IntRect*) final;
private:
    Style::StyleImageClientIdentifier m_identifier { Style::StyleImageClientIdentifier::generate() };
    SingleThreadWeakPtr<RenderElement> m_renderer;
};
}
