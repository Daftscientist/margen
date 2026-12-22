// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "PathBackend.h"

#include "PathStream.h"

namespace WebCore {

static PlatformPathFactory& installedFactory()
{
    static PlatformPathFactory factory { };
    return factory;
}

void installPlatformPathFactory(PlatformPathFactory factory)
{
    RELEASE_ASSERT(!factory.create == !factory.createFromStream);
    installedFactory() = factory;
}

Ref<PathImpl> createBackendPathImpl()
{
    if (auto create = installedFactory().create)
        return create();
    return PathStream::create();
}

Ref<PathImpl> createBackendPathImpl(const PathStream& stream)
{
    if (auto create = installedFactory().createFromStream)
        return create(stream);
    return stream.copy();
}

} // namespace WebCore
