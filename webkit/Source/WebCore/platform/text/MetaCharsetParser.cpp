// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "MetaCharsetParser.h"

namespace WebCore {

static MetaCharsetParser::Factory s_factory;

void MetaCharsetParser::setFactory(Factory factory)
{
    s_factory = factory;
}

std::unique_ptr<MetaCharsetParser> MetaCharsetParser::create()
{
    RELEASE_ASSERT(s_factory);
    return s_factory();
}

} // namespace WebCore
