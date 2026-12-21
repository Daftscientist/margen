// SPDX-License-Identifier: MIT OR Apache-2.0
// Prints what FreeType (the font reader behind Skia on Linux) reads from a font, in the format of
// examples/font_dump.rs (Fontations), so the two outputs can be diffed.
//
//   g++ -O1 -std=c++17 freetype_dump.cpp -o freetype_dump $(pkg-config --cflags --libs freetype2)
//   ./freetype_dump <font file> [face index] [axis=value ...]
//
// One `face` line (units per em, hhea metrics, glyph count, character map size and hash), then one line per glyph:
// glyph id, horizontal advance, contour count, segment count and a hash of the outline's segments. Everything is in
// font units, unhinted. A segment is written with its start point, so the hash does not depend on where a contour
// starts or in what order the contours come; coordinates are integers (a point halfway between two off-curve points,
// which TrueType leaves implied, is rounded toward zero, as FreeType's integer arithmetic does).
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_TRUETYPE_TABLES_H
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static uint64_t fnv(const std::string& s, uint64_t h = 0xcbf29ce484222325ULL)
{
    for (unsigned char c : s) {
        h ^= c;
        h *= 0x100000001b3ULL;
    }
    return h;
}

struct Collector {
    std::vector<std::string> segments;
    FT_Vector current { 0, 0 };
    FT_Vector start { 0, 0 };
};

static std::string pt(const FT_Vector& v)
{
    return std::to_string(v.x) + " " + std::to_string(v.y);
}

static int moveTo(const FT_Vector* to, void* user)
{
    auto* c = static_cast<Collector*>(user);
    c->current = c->start = *to;
    return 0;
}

static int lineTo(const FT_Vector* to, void* user)
{
    auto* c = static_cast<Collector*>(user);
    if (to->x != c->current.x || to->y != c->current.y)
        c->segments.push_back("L " + pt(c->current) + " " + pt(*to));
    c->current = *to;
    return 0;
}

static int conicTo(const FT_Vector* control, const FT_Vector* to, void* user)
{
    auto* c = static_cast<Collector*>(user);
    c->segments.push_back("Q " + pt(c->current) + " " + pt(*control) + " " + pt(*to));
    c->current = *to;
    return 0;
}

static int cubicTo(const FT_Vector* c1, const FT_Vector* c2, const FT_Vector* to, void* user)
{
    auto* c = static_cast<Collector*>(user);
    c->segments.push_back("C " + pt(c->current) + " " + pt(*c1) + " " + pt(*c2) + " " + pt(*to));
    c->current = *to;
    return 0;
}

int main(int argc, char** argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s font [face index] [axis=value ...]\n", argv[0]);
        return 2;
    }
    FT_Library library;
    FT_Init_FreeType(&library);
    int index = argc > 2 && !strchr(argv[2], '=') ? atoi(argv[2]) : 0;
    FT_Face face;
    if (FT_New_Face(library, argv[1], index, &face)) {
        fprintf(stderr, "cannot open %s\n", argv[1]);
        return 1;
    }
    FT_MM_Var* variations = nullptr;
    if (FT_HAS_MULTIPLE_MASTERS(face) && !FT_Get_MM_Var(face, &variations)) {
        std::vector<FT_Fixed> coords(variations->num_axis);
        for (FT_UInt i = 0; i < variations->num_axis; ++i)
            coords[i] = variations->axis[i].def;
        for (int a = 2; a < argc; ++a) {
            const char* eq = strchr(argv[a], '=');
            if (!eq)
                continue;
            std::string name(argv[a], eq - argv[a]);
            for (FT_UInt i = 0; i < variations->num_axis; ++i) {
                unsigned long tag = variations->axis[i].tag;
                char t[5] = { char(tag >> 24), char(tag >> 16), char(tag >> 8), char(tag), 0 };
                if (name == t)
                    coords[i] = FT_Fixed(atof(eq + 1) * 65536.0);
            }
        }
        FT_Set_Var_Design_Coordinates(face, variations->num_axis, coords.data());
    }
    // The character map: every (code point, glyph) pair of the Unicode map, hashed in code point order.
    FT_Select_Charmap(face, FT_ENCODING_UNICODE);
    uint64_t cmapHash = 0xcbf29ce484222325ULL;
    unsigned long pairs = 0;
    if (face->charmap) {
        FT_UInt gid;
        for (FT_ULong c = FT_Get_First_Char(face, &gid); gid; c = FT_Get_Next_Char(face, c, &gid)) {
            cmapHash = fnv(std::to_string(c) + ":" + std::to_string(gid) + ";", cmapHash);
            ++pairs;
        }
    }
    auto* hhea = static_cast<TT_HoriHeader*>(FT_Get_Sfnt_Table(face, FT_SFNT_HHEA));
    printf("face upem %d hhea %d %d %d glyphs %ld cmap %lu %016llx\n", face->units_per_EM, hhea ? hhea->Ascender : 0,
        hhea ? hhea->Descender : 0, hhea ? hhea->Line_Gap : 0, face->num_glyphs, pairs, (unsigned long long)cmapHash);

    FT_Outline_Funcs funcs = { moveTo, lineTo, conicTo, cubicTo, 0, 0 };
    for (FT_Long g = 0; g < face->num_glyphs; ++g) {
        if (FT_Load_Glyph(face, FT_UInt(g), FT_LOAD_NO_SCALE | FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP | FT_LOAD_IGNORE_TRANSFORM)) {
            printf("%ld error\n", g);
            continue;
        }
        long advance = face->glyph->metrics.horiAdvance;
        Collector collector;
        int contours = 0;
        if (face->glyph->format == FT_GLYPH_FORMAT_OUTLINE) {
            contours = face->glyph->outline.n_contours;
            FT_Outline_Decompose(&face->glyph->outline, &funcs, &collector);
        }
        std::sort(collector.segments.begin(), collector.segments.end());
        uint64_t h = 0xcbf29ce484222325ULL;
        for (auto& s : collector.segments)
            h = fnv(s + "\n", h);
        printf("%ld %ld %d %zu %016llx\n", g, advance, contours, collector.segments.size(), (unsigned long long)h);
    }
    return 0;
}
