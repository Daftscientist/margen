// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

// margen_reftest: batch pixel comparison for reftests.
//
// Reads one comparison per line on stdin (tab separated):
//   id  relation(match|mismatch)  testPath  refPath  fuzzy
// where paths are relative to --root and fuzzy is "-" or "maxMin,maxMax,pixelsMin,pixelsMax".
// Writes one line per comparison on stdout, flushed immediately:
//   id  PASS|FAIL|ERROR  detail
// A driver that sees the process die knows the first comparison without a result line was the culprit.
//
// Usage: margen_reftest --root DIR [--size WxH]

#include "FileProvider.h"
#include "RenderPage.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

struct Context {
    std::string root;
    int width { 800 };
    int height { 600 };
    std::unordered_map<std::string, std::shared_ptr<Margen::Bitmap>> cache;
};

std::string mimeTypeForPath(const std::string& path)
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

std::shared_ptr<Margen::Bitmap> render(Context& context, const std::string& path, std::string& error)
{
    auto cached = context.cache.find(path);
    if (cached != context.cache.end())
        return cached->second;

    std::ifstream file(context.root + "/" + path, std::ios::binary);
    if (!file) {
        error = "cannot read " + path;
        return nullptr;
    }
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    auto bitmap = std::make_shared<Margen::Bitmap>();
    // WPT tests use root-relative URLs (/fonts/Ahem.ttf), so documents live at the WPT virtual origin;
    // the provider maps that origin onto --root. The URL is only a string: nothing is fetched.
    if (!Margen::renderDocument(content, mimeTypeForPath(path), "http://web-platform.test/" + path, context.width, context.height, *bitmap, error))
        return nullptr;

    // Debugging aid: MARGEN_REFTEST_DUMP=DIR writes every rendered page as DIR/<path with / as _>.ppm (RGB).
    if (const char* dumpDir = std::getenv("MARGEN_REFTEST_DUMP")) {
        std::string name = path;
        std::replace(name.begin(), name.end(), '/', '_');
        if (std::FILE* f = std::fopen((std::string(dumpDir) + "/" + name + ".ppm").c_str(), "wb")) {
            std::fprintf(f, "P6\n%d %d\n255\n", bitmap->width, bitmap->height);
            for (size_t i = 0; i + 3 < bitmap->rgba.size(); i += 4)
                std::fwrite(&bitmap->rgba[i], 1, 3, f);
            std::fclose(f);
        }
    }

    if (context.cache.size() > 128)
        context.cache.clear();
    context.cache[path] = bitmap;
    return bitmap;
}

struct Difference {
    int maxChannelDifference { 0 };
    long differingPixels { 0 };
};

// A page whose pixels are all identical (typically all white): a blank render. Two blank pages compare
// equal, so the driver reports how many passes were blank-versus-blank and runs canary probes.
bool isUniform(const Margen::Bitmap& bitmap)
{
    for (size_t i = 4; i < bitmap.rgba.size(); i += 4) {
        if (std::memcmp(&bitmap.rgba[i], &bitmap.rgba[0], 4))
            return false;
    }
    return true;
}

Difference compare(const Margen::Bitmap& a, const Margen::Bitmap& b)
{
    Difference result;
    if (a.width != b.width || a.height != b.height || a.rgba.size() != b.rgba.size()) {
        result.maxChannelDifference = 255;
        result.differingPixels = static_cast<long>(std::max(a.rgba.size(), b.rgba.size()) / 4);
        return result;
    }
    for (size_t i = 0; i < a.rgba.size(); i += 4) {
        int pixelMax = 0;
        for (int c = 0; c < 4; ++c)
            pixelMax = std::max(pixelMax, std::abs(static_cast<int>(a.rgba[i + c]) - static_cast<int>(b.rgba[i + c])));
        if (pixelMax) {
            ++result.differingPixels;
            result.maxChannelDifference = std::max(result.maxChannelDifference, pixelMax);
        }
    }
    return result;
}

} // namespace

int main(int argc, char** argv)
{
    Context context;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--root") && i + 1 < argc)
            context.root = argv[++i];
        else if (!std::strcmp(argv[i], "--size") && i + 1 < argc) {
            if (std::sscanf(argv[++i], "%dx%d", &context.width, &context.height) != 2) {
                std::fprintf(stderr, "bad --size\n");
                return 2;
            }
        }
    }
    if (context.root.empty()) {
        std::fprintf(stderr, "usage: margen_reftest --root DIR [--size WxH]\n");
        return 2;
    }

    Margen::setResourceProvider(Margen::makeFileProvider(context.root, "http://web-platform.test"));
    Margen::toolEngine();

    std::string line;
    while (std::getline(std::cin, line)) {
        std::vector<std::string> fields;
        std::stringstream stream(line);
        std::string field;
        while (std::getline(stream, field, '\t'))
            fields.push_back(field);
        if (fields.size() == 3 && fields[0] == "probe") {
            // probe <TAB> id <TAB> path: report what a page rendered as (used for canaries).
            std::string probeError;
            auto probed = render(context, fields[2], probeError);
            if (!probed)
                std::printf("%s\tERROR\t%s\n", fields[1].c_str(), probeError.c_str());
            else {
                long nonWhite = 0;
                for (size_t i = 0; i < probed->rgba.size(); i += 4) {
                    if (probed->rgba[i] != 255 || probed->rgba[i + 1] != 255 || probed->rgba[i + 2] != 255)
                        ++nonWhite;
                }
                std::printf("%s\tPROBE\tuniform=%d nonwhite=%ld rgba=%d,%d,%d,%d\n", fields[1].c_str(), isUniform(*probed) ? 1 : 0, nonWhite,
                    probed->rgba[0], probed->rgba[1], probed->rgba[2], probed->rgba[3]);
            }
            std::fflush(stdout);
            continue;
        }
        if (fields.size() != 5)
            continue;
        const std::string& id = fields[0];
        const bool wantMatch = fields[1] == "match";

        std::string error;
        auto test = render(context, fields[2], error);
        auto reference = test ? render(context, fields[3], error) : nullptr;
        if (!test || !reference) {
            std::printf("%s\tERROR\t%s\n", id.c_str(), error.c_str());
            std::fflush(stdout);
            continue;
        }

        Difference difference = compare(*test, *reference);
        bool pass;
        if (wantMatch) {
            long fuzzy[4];
            if (fields[4] != "-" && std::sscanf(fields[4].c_str(), "%ld,%ld,%ld,%ld", &fuzzy[0], &fuzzy[1], &fuzzy[2], &fuzzy[3]) == 4)
                // As in wptrunner: equal images also pass where the range of the pixel count starts at 0.
                pass = (!difference.differingPixels && (!fuzzy[2] || !fuzzy[0]))
                    || (difference.maxChannelDifference >= fuzzy[0] && difference.maxChannelDifference <= fuzzy[1]
                    && difference.differingPixels >= fuzzy[2] && difference.differingPixels <= fuzzy[3]);
            else
                pass = !difference.differingPixels;
        } else
            pass = difference.differingPixels > 0;

        std::printf("%s\t%s\tmaxDiff=%d pixels=%ld blank=%d\n", id.c_str(), pass ? "PASS" : "FAIL", difference.maxChannelDifference,
            difference.differingPixels, (isUniform(*test) && isUniform(*reference)) ? 1 : 0);
        std::fflush(stdout);
    }
    return 0;
}
