// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// Parity oracle: runs the engine's C++ snapshot codec (webkit/Source/Margen/snapshot/
// SnapshotSerialize.cpp, format 0.1) over snapshots the Rust codec wrote, so the Rust tests can
// compare against what the C++ code produces. Not part of the crate's build; see README.md here.
//
// usage: cpp_oracle <in.msnap> <out-stem>
//   Decodes in.msnap with fromFlatBuffer (failure exits 1) and writes
//   <out-stem>.msnap (toFlatBuffer of the decoded model), <out-stem>.json (toJSON) and
//   <out-stem>.txt (toLayoutText).
// usage: cpp_oracle --versions <in.msnap> <out-dir>
//   Re-encodes in.msnap with the header versions 0.1, 0.3 and 1.0 written by the C++ encoder:
//   <out-dir>/version-0.1.msnap, version-0.3.msnap, version-1.0.msnap.

#include "SnapshotModel.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace Margen::Snapshot;

static std::vector<uint8_t> readFile(const char* path)
{
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

static void writeFile(const std::string& path, const void* data, size_t size)
{
    std::ofstream out(path, std::ios::binary);
    out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
}

int main(int argc, char** argv)
{
    bool versions = argc == 4 && !std::strcmp(argv[1], "--versions");
    if (argc != 3 && !versions) {
        std::fprintf(stderr, "usage: cpp_oracle <in.msnap> <out-stem> | --versions <in.msnap> <out-dir>\n");
        return 2;
    }
    auto bytes = readFile(argv[versions ? 2 : 1]);
    Model model;
    if (!fromFlatBuffer(bytes.data(), bytes.size(), model)) {
        std::fprintf(stderr, "cpp_oracle: fromFlatBuffer refused %s\n", argv[versions ? 2 : 1]);
        return 1;
    }
    if (versions) {
        const uint16_t list[][2] = { { 0, 1 }, { 0, 3 }, { 1, 0 } };
        for (auto& v : list) {
            model.versionMajor = v[0];
            model.versionMinor = v[1];
            auto out = toFlatBuffer(model);
            writeFile(std::string(argv[3]) + "/version-" + std::to_string(v[0]) + "." + std::to_string(v[1]) + ".msnap", out.data(), out.size());
        }
        return 0;
    }
    std::string stem = argv[2];
    auto out = toFlatBuffer(model);
    writeFile(stem + ".msnap", out.data(), out.size());
    auto json = toJSON(model);
    writeFile(stem + ".json", json.data(), json.size());
    auto text = toLayoutText(model);
    writeFile(stem + ".txt", text.data(), text.size());
    return 0;
}
