// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

// margen_snapshot: print a snapshot of an HTML file, for inspection and scripting.
// Usage: margen_snapshot [--size WxH] [--root DIR] [--sections tree,boxes,styles,fragments|all] [--format json|text|bin] file.html
//   --root DIR      file.html is relative to DIR and loads at http://web-platform.test (root-relative URLs work)
//   --format text   the layout text (what Page::dumpLayout() returns)
//   --format bin    FlatBuffers bytes on stdout (pipe it to a file)

#include "FileProvider.h"
#include "RenderPage.h"
#include "margen/margen.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

int main(int argc, char** argv)
{
    int width = 800, height = 600;
    std::string sections = "tree,boxes", format = "json", input, root;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--size") && i + 1 < argc)
            std::sscanf(argv[++i], "%dx%d", &width, &height);
        else if (!std::strcmp(argv[i], "--sections") && i + 1 < argc)
            sections = argv[++i];
        else if (!std::strcmp(argv[i], "--format") && i + 1 < argc)
            format = argv[++i];
        else if (!std::strcmp(argv[i], "--root") && i + 1 < argc)
            root = argv[++i];
        else
            input = argv[i];
    }
    if (input.empty()) {
        std::fprintf(stderr, "usage: margen_snapshot [--size WxH] [--sections ...] [--format json|text|bin] file.html\n");
        return 2;
    }

    unsigned mask = 0;
    if (sections == "all")
        mask = Margen::SnapshotTree | Margen::SnapshotBoxes | Margen::SnapshotStyles | Margen::SnapshotFragments;
    else {
        if (sections.find("tree") != std::string::npos)
            mask |= Margen::SnapshotTree;
        if (sections.find("boxes") != std::string::npos)
            mask |= Margen::SnapshotBoxes;
        if (sections.find("styles") != std::string::npos)
            mask |= Margen::SnapshotStyles;
        if (sections.find("fragments") != std::string::npos)
            mask |= Margen::SnapshotFragments;
    }

    // With --root the input is relative to it and loads at the WPT virtual origin, exactly as margen_render
    // and margen_reftest do (root-relative URLs such as /fonts/Ahem.ttf resolve under the root).
    std::ifstream file(root.empty() ? input : root + "/" + input, std::ios::binary);
    if (!file) {
        std::fprintf(stderr, "cannot read %s\n", input.c_str());
        return 2;
    }
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    Margen::Engine& engine = Margen::toolEngine();
    std::string url;
    if (root.empty()) {
        Margen::setResourceProvider(Margen::makeFileProvider("", ""));
        url = "file://" + std::filesystem::absolute(input).string();
    } else {
        Margen::setResourceProvider(Margen::makeFileProvider(std::filesystem::absolute(root).string(), "http://web-platform.test"));
        url = "http://web-platform.test/" + input;
    }
    auto page = engine.createPage("snapshot", width, height, 1.0f);
    if (!root.empty())
        page->setForceStandardsMode(false); // as the reftest tools: native quirks handling
    if (!page->loadHTML(content, url, Margen::mimeTypeForPath(input))) {
        std::fprintf(stderr, "cannot load document\n");
        return 1;
    }

    Margen::SnapshotOptions options;
    options.sections = mask;
    if (format == "text")
        std::fputs(page->dumpLayout().c_str(), stdout);
    else if (format == "bin") {
        std::vector<uint8_t> bytes;
        if (!page->snapshot(options, bytes))
            return 1;
        std::fwrite(bytes.data(), 1, bytes.size(), stdout);
    } else
        std::puts(page->snapshotJSON(options).c_str());
    return 0;
}
