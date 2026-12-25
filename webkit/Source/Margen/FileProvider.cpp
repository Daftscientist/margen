// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include "FileProvider.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

namespace Margen {

std::string mimeTypeForPath(const std::string& path)
{
    auto dot = path.rfind('.');
    std::string ext = dot == std::string::npos ? "" : path.substr(dot + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
    if (ext == "html" || ext == "htm")
        return "text/html";
    if (ext == "xht" || ext == "xhtml")
        return "application/xhtml+xml";
    if (ext == "css")
        return "text/css";
    if (ext == "svg")
        return "image/svg+xml";
    if (ext == "png")
        return "image/png";
    if (ext == "jpg" || ext == "jpeg")
        return "image/jpeg";
    if (ext == "gif")
        return "image/gif";
    if (ext == "webp")
        return "image/webp";
    if (ext == "ico")
        return "image/x-icon";
    if (ext == "ttf")
        return "font/ttf";
    if (ext == "otf")
        return "font/otf";
    if (ext == "woff")
        return "font/woff";
    if (ext == "woff2")
        return "font/woff2";
    if (ext == "txt")
        return "text/plain";
    return "application/octet-stream";
}

namespace {

std::string percentDecode(const std::string& in)
{
    std::string out;
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '%' && i + 2 < in.size() && std::isxdigit(static_cast<unsigned char>(in[i + 1])) && std::isxdigit(static_cast<unsigned char>(in[i + 2]))) {
            out.push_back(static_cast<char>(std::stoi(in.substr(i + 1, 2), nullptr, 16)));
            i += 2;
        } else
            out.push_back(in[i]);
    }
    return out;
}

bool startsWith(const std::string& s, const std::string& prefix)
{
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

std::string trim(const std::string& s)
{
    size_t begin = s.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos)
        return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(begin, end - begin + 1);
}

// web-platform-tests keeps per-file response headers next to the file: "<name>.headers", one "Name: value"
// per line (the wpt server turns them into real headers). Apply them the way the server would, so that a
// stylesheet served as text/plain is seen as text/plain.
void applyHeadersSidecar(const std::string& path, ResourceResponseData& out)
{
    std::ifstream sidecar(path + ".headers");
    if (!sidecar)
        return;
    std::string line;
    while (std::getline(sidecar, line)) {
        auto colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        std::string name = trim(line.substr(0, colon));
        std::string value = trim(line.substr(colon + 1));
        if (name.empty())
            continue;
        std::string lowered = name;
        std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) { return std::tolower(c); });
        if (lowered == "content-type")
            out.mimeType = value;
        else
            out.headers.emplace_back(name, value);
    }
}

} // namespace

ResourceProviderFunction makeFileProvider(const std::string& root, const std::string& virtualOrigin)
{
    return [root, virtualOrigin](const ResourceRequestInfo& request, ResourceResponseData& out) {
        std::string url = request.url;
        auto cut = url.find_first_of("?#");
        if (cut != std::string::npos)
            url.resize(cut);

        std::string path;
        if (!virtualOrigin.empty() && startsWith(url, virtualOrigin + "/"))
            path = root + url.substr(virtualOrigin.size());
        else if (startsWith(url, "file://"))
            path = url.substr(7);
        else
            return false;
        path = percentDecode(path);

        // A directory opens like a file, and then throws when it is read.
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error))
            return false;
        std::ifstream file(path, std::ios::binary);
        if (!file)
            return false;
        out.data.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        out.mimeType = mimeTypeForPath(path);
        out.status = 200;
        applyHeadersSidecar(path, out);
        return true;
    };
}

} // namespace Margen
