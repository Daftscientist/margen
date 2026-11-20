// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// The pasteboard strategy: copy and cut reach the host through HostClient::onClipboardWrite, paste reads
// HostClient::clipboardReadText. Margen has no system clipboard of its own and does not read one.

#include "config.h"
#include "MargenClipboard.h"

#include <WebCore/Color.h>
#include <WebCore/PasteboardItemInfo.h>
#include <WebCore/PasteboardStrategy.h>
#include <WebCore/SelectionData.h>
#include <WebCore/SharedBuffer.h>
#include <wtf/URL.h>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

namespace Margen {

using namespace WebCore;

namespace {

ClipboardBridge& bridge()
{
    static ClipboardBridge instance;
    return instance;
}

class MargenPasteboardStrategy final : public PasteboardStrategy {
public:
    String readStringFromPasteboard(size_t, const String&, const String&, const PasteboardContext*) final { return { }; }
    RefPtr<SharedBuffer> readBufferFromPasteboard(std::optional<size_t>, const String&, const String&, const PasteboardContext*) final { return nullptr; }
    URL readURLFromPasteboard(size_t, const String&, String&, const PasteboardContext*) final { return { }; }
    std::optional<PasteboardItemInfo> informationForItemAtIndex(size_t, const String&, int64_t, const PasteboardContext*) final { return std::nullopt; }
    std::optional<Vector<PasteboardItemInfo>> allPasteboardItemInfo(const String&, int64_t, const PasteboardContext*) final { return std::nullopt; }
    int getPasteboardItemsCount(const String&, const PasteboardContext*) final { return 0; }
    Vector<String> typesSafeForDOMToReadAndWrite(const String&, const String&, const PasteboardContext*) final { return { }; }
    int64_t writeCustomData(const Vector<PasteboardCustomData>&, const String&, const PasteboardContext*) final { return 0; }
    bool containsStringSafeForDOMToReadForType(const String&, const String&, const PasteboardContext*) final { return false; }

    Vector<String> types(const String&) final
    {
        std::string text;
        if (bridge().readText && bridge().readText(text) && !text.empty())
            return { "text/plain"_s };
        return { };
    }

    String readTextFromClipboard(const String&, const String&) final
    {
        std::string text;
        if (bridge().readText && bridge().readText(text))
            return String::fromUTF8(text.c_str());
        return { };
    }

    Vector<String> readFilePathsFromClipboard(const String&) final { return { }; }
    RefPtr<SharedBuffer> readBufferFromClipboard(const String&, const String&) final { return nullptr; }

    void writeToClipboard(const String&, SelectionData&& data) final
    {
        ++m_changeCount;
        if (!bridge().write)
            return;
        CString text = data.text().utf8();
        CString html = data.markup().utf8();
        bridge().write(std::string(text.data(), text.length()), std::string(html.data(), html.length()));
    }

    void clearClipboard(const String&) final { ++m_changeCount; }
    int64_t changeCount(const String&) final { return m_changeCount; }

private:
    int64_t m_changeCount { 0 };
};

} // namespace

void setClipboardBridge(ClipboardBridge value)
{
    bridge() = std::move(value);
}

PasteboardStrategy* createPasteboardStrategy()
{
    return new MargenPasteboardStrategy;
}

} // namespace Margen
