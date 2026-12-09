// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <memory>
#include <pal/text/TextEncoding.h>
#include <wtf/Forward.h>

namespace WebCore {

// G2 Z (resload row 1): TextResourceDecoder lives in platform/text and finds the `<meta charset>` of an HTML byte stream
// through this interface. html/parser implements it (HTMLMetaCharsetParser) and registers the factory with the DOM layers
// (registerEngineDOMLayers); the CSS content type never reaches it.
class MetaCharsetParser {
public:
    virtual ~MetaCharsetParser() = default;

    // Returns true if done checking, regardless whether an encoding is found.
    virtual bool checkForMetaCharset(std::span<const uint8_t>) = 0;
    virtual const PAL::TextEncoding& encoding() LIFETIME_BOUND = 0;

    using Factory = std::unique_ptr<MetaCharsetParser> (*)();
    WEBCORE_EXPORT static void setFactory(Factory);
    static std::unique_ptr<MetaCharsetParser> create();
};

} // namespace WebCore
