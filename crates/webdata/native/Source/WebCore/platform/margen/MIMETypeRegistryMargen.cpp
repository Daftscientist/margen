/*
 * Copyright (C) 2018 Sony Interactive Entertainment Inc.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * Margen: derived from WebKitGTK 2.54.3 platform/playstation/MIMETypeRegistryPlayStation.cpp on 2026-12-17. The licence
 * above applies to this file.
 *
 * The platform half of MIMETypeRegistry: the type of a file extension and the extensions of a type. WebKitGTK asks
 * the system's shared-mime-info database (platform/xdg/MIMETypeRegistryXdg.cpp, which stays in webkit/), which a crate
 * may not read. As in the PlayStation port, a fixed table answers instead. It lists the types a page commonly gets
 * from file names (file inputs, dropped files, the File constructor); a name whose extension is not in it gets the
 * empty type, which the File API reports for unknown files. MIMETypeRegistry.cpp keeps its own table of media types
 * for the media lookups.
 */

#include "config.h"
#include "MIMETypeRegistry.h"

#include <wtf/text/StringView.h>
#include <wtf/text/WTFString.h>

namespace WebCore {

// One row per extension. When a type has several extensions, its first row gives the preferred one.
static constexpr auto platformTypes = std::to_array<TypeExtensionPair>({
    // Text and documents.
    { "text/plain"_s, "txt"_s },
    { "text/plain"_s, "text"_s },
    { "text/html"_s, "html"_s },
    { "text/html"_s, "htm"_s },
    { "text/css"_s, "css"_s },
    { "text/csv"_s, "csv"_s },
    { "text/javascript"_s, "js"_s },
    { "text/javascript"_s, "mjs"_s },
    { "text/markdown"_s, "md"_s },
    { "text/xml"_s, "xml"_s },
    { "text/xsl"_s, "xsl"_s },
    { "text/vtt"_s, "vtt"_s },
    { "text/calendar"_s, "ics"_s },
    { "text/vnd.wap.wml"_s, "wml"_s },
    { "application/xhtml+xml"_s, "xhtml"_s },
    { "application/json"_s, "json"_s },
    { "application/pdf"_s, "pdf"_s },
    { "application/rss+xml"_s, "rss"_s },
    { "application/atom+xml"_s, "atom"_s },
    { "application/wasm"_s, "wasm"_s },
    { "application/vnd.wap.wmlc"_s, "wmlc"_s },

    // Images.
    { "image/png"_s, "png"_s },
    { "image/jpeg"_s, "jpg"_s },
    { "image/jpeg"_s, "jpeg"_s },
    { "image/gif"_s, "gif"_s },
    { "image/webp"_s, "webp"_s },
    { "image/avif"_s, "avif"_s },
    { "image/bmp"_s, "bmp"_s },
    { "image/svg+xml"_s, "svg"_s },
    { "image/x-icon"_s, "ico"_s },
    { "image/tiff"_s, "tiff"_s },
    { "image/tiff"_s, "tif"_s },
    { "image/x-xbitmap"_s, "xbm"_s },

    // Audio and video.
    { "audio/mpeg"_s, "mp3"_s },
    { "audio/ogg"_s, "ogg"_s },
    { "audio/ogg"_s, "oga"_s },
    { "audio/wav"_s, "wav"_s },
    { "audio/flac"_s, "flac"_s },
    { "audio/mp4"_s, "m4a"_s },
    { "video/mp4"_s, "mp4"_s },
    { "video/webm"_s, "webm"_s },
    { "video/ogg"_s, "ogv"_s },

    // Fonts.
    { "font/woff"_s, "woff"_s },
    { "font/woff2"_s, "woff2"_s },
    { "font/ttf"_s, "ttf"_s },
    { "font/otf"_s, "otf"_s },

    // Archives.
    { "application/zip"_s, "zip"_s },
    { "application/gzip"_s, "gz"_s },
});

String MIMETypeRegistry::mimeTypeForExtension(StringView extension)
{
    for (auto& entry : platformTypes) {
        if (equalIgnoringASCIICase(extension, entry.extension))
            return entry.type;
    }
    return emptyString();
}

// Margen has no plug-ins.
bool MIMETypeRegistry::isApplicationPluginMIMEType(const String&)
{
    return false;
}

String MIMETypeRegistry::preferredExtensionForMIMEType(const String& mimeType)
{
    for (auto& entry : platformTypes) {
        if (equalIgnoringASCIICase(mimeType, entry.type))
            return entry.extension;
    }
    return emptyString();
}

Vector<String> MIMETypeRegistry::extensionsForMIMEType(const String& mimeType)
{
    Vector<String> extensions;
    for (auto& entry : platformTypes) {
        if (equalIgnoringASCIICase(mimeType, entry.type))
            extensions.append(entry.extension);
    }
    return extensions;
}

} // namespace WebCore
