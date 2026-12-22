// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// margen_render: HTML (or XHTML, SVG) file in, PNG out, through the real WebCore pipeline.
//   Page (empty clients, scripting off) -> parser -> style -> layout -> paint (Skia) -> PNG.
// Usage: margen_render [--size WxH] [--root DIR] [--repeat N] input.html output.png

#include "FileProvider.h"
#include "PngWriter.h"
#include "RenderPage.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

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
    int repeat = 1; // --repeat N renders the page N times in one process (shared caches), writing output.<n>.png
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--repeat") && i + 1 < argc) {
            repeat = std::max(1, std::atoi(argv[++i]));
        } else if (!std::strcmp(argv[i], "--size") && i + 1 < argc) {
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
    for (int round = 0; round < repeat; ++round) {
        if (!Margen::renderDocument(content, mimeTypeForPath(path), url, width, height, bitmap, error)) {
            std::fprintf(stderr, "render failed: %s\n", error.c_str());
            return 1;
        }
        std::string target = output;
        if (repeat > 1) {
            auto dot = target.rfind('.');
            target = (dot == std::string::npos ? target : target.substr(0, dot)) + "." + std::to_string(round + 1) + (dot == std::string::npos ? "" : target.substr(dot));
        }
        if (!Margen::writePNG(target.c_str(), bitmap.rgba.data(), width, height)) {
            std::fprintf(stderr, "cannot write %s\n", target.c_str());
            return 1;
        }

        // FNV-1a over the RGBA bytes: checkable evidence that a render is byte-identical across runs.
        uint64_t hash = Margen::fnv1a(bitmap.rgba.data(), bitmap.rgba.size());
        std::printf("margen_render: wrote %s (%dx%d) fnv1a=%016llx\n", target.c_str(), width, height, static_cast<unsigned long long>(hash));
    }
    return 0;
}
