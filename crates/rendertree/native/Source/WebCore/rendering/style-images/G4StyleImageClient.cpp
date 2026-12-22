// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "G4StyleImageClient.h"
#include "RenderElement.h"
namespace WebCore {
G4StyleImageClient::G4StyleImageClient(RenderElement& renderer) : m_renderer(renderer)
{
    ++s_created;
    ++s_live;
}
G4StyleImageClient::~G4StyleImageClient()
{
    --s_live;
}
CachedImageClient& G4StyleImageClient::resourceClient() const
{
    RELEASE_ASSERT(m_renderer);
    return m_renderer->cachedImageClient();
}
void G4StyleImageClient::imageChanged(Style::StyleWrappedImagePtr image, const IntRect* rect)
{
    if (m_renderer)
        m_renderer->imageChanged(image, rect);
}
Style::StyleImageClient& RenderObject::styleImageClient() const
{
    RELEASE_ASSERT(is<RenderElement>(*this));
    cachedImageClient();
    auto& client = m_cachedImageClient->styleImageClient;
    if (!client)
        client = adoptRef(*new G4StyleImageClient(downcast<RenderElement>(*const_cast<RenderObject*>(this))));
    return *client;
}
}
