// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// libFuzzer harnesses (PHASE1-GOAL D9). Built only with -DMARGEN_FUZZ=ON in a sanitizer tree.
//   margen_fuzz_html: arbitrary bytes as an HTML document through parse, style, layout and paint (raster).
//   margen_fuzz_css:  arbitrary bytes as the text of a <style> element in a fixed page with a variety of elements,
//                     so selectors, at-rules, values, cascade, layout and paint all see the fuzzed rules.
// The page has no network and no resources: the provider answers "not found" for everything.

#include "MargenResources.h"
#include "RenderPage.h"
#include <cstddef>
#include <cstdint>
#include <string>

namespace {

void initializeOnce()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    Margen::setResourceProvider([](const Margen::ResourceRequestInfo&, Margen::ResourceResponseData&) { return false; });
}

constexpr size_t maxInput = 64 * 1024;

void render(const std::string& html)
{
    Margen::Bitmap bitmap;
    std::string error;
    Margen::renderDocument(html, "text/html", "file:///fuzz/index.html", 320, 240, bitmap, error);
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    initializeOnce();
    if (size > maxInput)
        return 0;
#if defined(MARGEN_FUZZ_CSS)
    std::string html = "<!DOCTYPE html><html><head><style>";
    html.append(reinterpret_cast<const char*>(data), size);
    html += "</style></head><body class=a id=b>"
            "<div class='a b' style='width:100px;height:80px'><p>text <b>bold</b> <i>it</i> <a href=#>link</a></p>"
            "<ul><li>one<li>two</ul><table><tr><td>c1<td>c2</table>"
            "<input type=text value=v><button>b</button><select><option>o</select>"
            "<img alt=x width=10 height=10><span>s</span><svg width=20 height=20><rect width=10 height=10 /></svg></div>"
            "<section><h1>h</h1><article><p>q</p></article></section></body></html>";
    render(html);
#else
    render(std::string(reinterpret_cast<const char*>(data), size));
#endif
    return 0;
}
