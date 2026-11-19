// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// margen_render: HTML (or XHTML, SVG) file in, PNG out, through the real WebCore pipeline.
//   Page (empty clients, scripting off) -> parser -> style -> layout -> paint (Skia) -> PNG.
// Usage: margen_render [--size WxH] input.html output.png

#include "FileProvider.h"
#include "RenderPage.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <png.h>
#include <string>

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

static std::string mimeTypeForPath(const std::string& path)
{
    auto endsWith = [&](const char* suffix) {
        size_t n = std::strlen(suffix);
        return path.size() >= n && path.compare(path.size() - n, n, suffix) == 0;
    };
    if (endsWith(".xht") || endsWith(".xhtml"))
        return "application/xhtml+xml";
    if (endsWith(".svg"))
        return "image/svg+xml";
    return "text/html";
}

int main(int argc, char** argv)
{
    int width = 800;
    int height = 600;
    const char* input = nullptr;
    const char* output = nullptr;
    const char* root = nullptr; // when set, input is relative to root and loads at the WPT virtual origin
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--size") && i + 1 < argc) {
            if (std::sscanf(argv[++i], "%dx%d", &width, &height) != 2 || width <= 0 || height <= 0) {
                std::fprintf(stderr, "bad --size\n");
                return 2;
            }
        } else if (!std::strcmp(argv[i], "--root") && i + 1 < argc)
            root = argv[++i];
        else if (!input)
            input = argv[i];
        else if (!output)
            output = argv[i];
    }
    if (!input || !output) {
        std::fprintf(stderr, "usage: margen_render [--size WxH] input.html output.png\n");
        return 2;
    }

    std::string inputPath = root ? std::string(root) + "/" + input : std::string(input);
    std::ifstream file(inputPath, std::ios::binary);
    if (!file) {
        std::fprintf(stderr, "cannot read %s\n", input);
        return 2;
    }
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    // file:// URLs resolve to files; there is no network.
    Margen::Bitmap bitmap;
    std::string error;
    std::string path(input);
    std::string url;
    if (root) {
        // Same mapping the reftest tool uses: WPT's root-relative URLs resolve under the virtual origin.
        Margen::setResourceProvider(Margen::makeFileProvider(std::filesystem::absolute(root).string(), "http://web-platform.test"));
        url = "http://web-platform.test/" + path;
    } else {
        Margen::setResourceProvider(Margen::makeFileProvider("", ""));
        url = "file://" + std::filesystem::absolute(path).string();
    }
    if (!Margen::renderDocument(content, mimeTypeForPath(path), url, width, height, bitmap, error)) {
        std::fprintf(stderr, "render failed: %s\n", error.c_str());
        return 1;
    }
    if (!writePNG(output, bitmap.rgba.data(), width, height)) {
        std::fprintf(stderr, "cannot write %s\n", output);
        return 1;
    }

    // FNV-1a over the RGBA bytes: checkable evidence that a render is byte-identical across runs.
    uint64_t hash = 1469598103934665603ULL;
    for (uint8_t byte : bitmap.rgba) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    std::printf("margen_render: wrote %s (%dx%d) fnv1a=%016llx\n", output, width, height, static_cast<unsigned long long>(hash));
    return 0;
}
