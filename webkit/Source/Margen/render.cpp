// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// M2 tracer bullet: HTML file in, PNG out, through the real WebCore pipeline.
//   Page (empty clients, scripting off) -> HTML parser -> style -> layout -> paint (Skia) -> PNG.
// Usage: margen_render [--size WxH] input.html output.png
//
// The setup follows WebCore's own off-screen pages (svg/graphics/SVGImage.cpp, testing/TestPage.cpp).

#include "config.h"

#include <WebCore/Color.h>
#include <WebCore/DestinationColorSpace.h>
#include <WebCore/Document.h>
#include <WebCore/DocumentLoader.h>
#include <WebCore/DocumentWriter.h>
#include <WebCore/EmptyClients.h>
#include <WebCore/FloatSize.h>
#include <WebCore/FrameLoader.h>
#include <WebCore/GraphicsContext.h>
#include <WebCore/ImageBuffer.h>
#include <WebCore/IntRect.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameView.h>
#include <WebCore/Page.h>
#include <WebCore/PageConfiguration.h>
#include <WebCore/PixelBuffer.h>
#include <WebCore/PixelBufferFormat.h>
#include <WebCore/Settings.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <pal/SessionID.h>
#include <png.h>
#include <wtf/FileSystem.h>
#include <wtf/MainThread.h>
#include <wtf/text/WTFString.h>

using namespace WebCore;

static bool writePNG(const char* path, const uint8_t* rgba, int width, int height)
{
    FILE* file = std::fopen(path, "wb");
    if (!file)
        return false;
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    png_infop info = png ? png_create_info_struct(png) : nullptr;
    if (!png || !info || setjmp(png_jmpbuf(png))) {
        png_destroy_write_struct(&png, &info);
        std::fclose(file);
        return false;
    }
    png_init_io(png, file);
    png_set_IHDR(png, info, width, height, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    for (int y = 0; y < height; ++y)
        png_write_row(png, const_cast<png_bytep>(rgba + static_cast<size_t>(y) * width * 4));
    png_write_end(png, nullptr);
    png_destroy_write_struct(&png, &info);
    std::fclose(file);
    return true;
}

int main(int argc, char** argv)
{
    int width = 800;
    int height = 600;
    const char* input = nullptr;
    const char* output = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--size") && i + 1 < argc) {
            if (std::sscanf(argv[++i], "%dx%d", &width, &height) != 2 || width <= 0 || height <= 0) {
                std::fprintf(stderr, "bad --size\n");
                return 2;
            }
        } else if (!input)
            input = argv[i];
        else if (!output)
            output = argv[i];
    }
    if (!input || !output) {
        std::fprintf(stderr, "usage: margen_render [--size WxH] input.html output.png\n");
        return 2;
    }

    auto html = FileSystem::readEntireFile(String::fromUTF8(input));
    if (!html) {
        std::fprintf(stderr, "cannot read %s\n", input);
        return 2;
    }

    WTF::initializeMainThread();

    Ref page = Page::create(pageConfigurationWithEmptyClients(std::nullopt, PAL::SessionID::defaultSessionID()));
    page->settings().setScriptEnabled(false);
    page->settings().setAcceleratedCompositingEnabled(false);

    RefPtr frame = page->localMainFrame();
    if (!frame) {
        std::fprintf(stderr, "no main frame\n");
        return 1;
    }
    frame->setView(LocalFrameView::create(*frame, IntSize(width, height)));
    frame->init();

    RefPtr view = frame->view();
    view->setBaseBackgroundColor(Color::white);

    RefPtr loader = frame->loader().activeDocumentLoader();
    if (!loader) {
        std::fprintf(stderr, "no document loader\n");
        return 1;
    }
    auto& writer = loader->writer();
    writer.setMIMEType("text/html"_s);
    writer.begin();
    writer.insertDataSynchronously(String::fromUTF8(html->span()));
    writer.end();

    if (RefPtr document = frame->document())
        document->updateLayoutIgnorePendingStylesheets();
    view->updateLayoutAndStyleIfNeededRecursive();

    auto buffer = ImageBuffer::create(FloatSize(width, height), RenderingMode::Unaccelerated, RenderingPurpose::Unspecified, 1, DestinationColorSpace::SRGB(), PixelFormat::BGRA8);
    if (!buffer) {
        std::fprintf(stderr, "cannot create image buffer\n");
        return 1;
    }
    view->paint(buffer->context(), IntRect(0, 0, width, height));

    PixelBufferFormat format { AlphaPremultiplication::Unpremultiplied, PixelFormat::RGBA8, DestinationColorSpace::SRGB() };
    RefPtr pixels = buffer->getPixelBuffer(format, IntRect(0, 0, width, height));
    if (!pixels) {
        std::fprintf(stderr, "cannot read pixels\n");
        return 1;
    }
    if (!writePNG(output, pixels->bytes().data(), width, height)) {
        std::fprintf(stderr, "cannot write %s\n", output);
        return 1;
    }
    std::printf("margen_render: wrote %s (%dx%d)\n", output, width, height);
    return 0;
}
