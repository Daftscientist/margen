// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebCore's drawing vocabulary: paths, gradients, drawable images as backend handles, the display list recorder
// (a GraphicsContext that records), the recorded display list with its text dump, and replay of a list into another
// context. Every answer comes from the engine's own code; the Rust side (src/) only carries values and handles.
//
// No rasteriser is involved. The paint backend registry starts empty; margen_paintlist_install_null_backend() installs the
// engine's null backend, which answers the few calls that need a backend (path containment, glyph run preparation) with
// nothing. A drawable image here is plain pixels behind a NativeImageBackend (PixelImageBackend below), which is what a
// host or a test hands the engine when it has decoded an image itself.
//
// The Rust side makes every call on the engine thread. Strings come back as UTF-8 in buffers allocated with malloc, which
// the caller frees with margen_paintlist_string_free().
#include "config.h"
#include "BifurcatedGraphicsContext.h"
#include "Color.h"
#include "ControlFactory.h"
#include "DestinationColorSpace.h"
#include "DisplayList.h"
#include "DisplayListItem.h"
#include "DisplayListItems.h"
#include "DisplayListRecorderImpl.h"
#include "FloatRect.h"
#include "Gradient.h"
#include "ImageTypes.h"
#include "IntSize.h"
#include "NativeImage.h"
#include "NativeImageBackend.h"
#include "NullPaintBackend.h"
#include "PagePainter.h"
#include "PaintBackend.h"
#include "PaintFont.h"
#include "Path.h"
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <span>
#include <wtf/text/CString.h>
#include <wtf/text/TextStream.h>
#include <wtf/text/WTFString.h>

// The handles of margen/paintlist.h are these engine objects.
#define MARGEN_PAINTLIST_HANDLE_TYPES
typedef WebCore::Path margen_paintlist_path;
typedef WebCore::Gradient margen_paintlist_gradient;
typedef WebCore::NativeImage margen_paintlist_image;
typedef WebCore::PaintFont margen_paintlist_font;
typedef WebCore::DisplayList::RecorderImpl margen_paintlist_recorder;
typedef WebCore::GraphicsContext margen_paintlist_context;
typedef WebCore::DisplayList::DisplayList margen_paintlist_display_list;
#define MARGEN_PAINTLIST_TARGET_TYPE
typedef WebCore::EventTarget margen_paintlist_target;
#include <margen/paintlist.h>

// Every C function defined here is declared in margen/paintlist.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

using namespace WebCore;

namespace {

char* copyString(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    *length = utf8.length();
    auto* buffer = static_cast<char*>(malloc(utf8.length() + 1));
    memcpy(buffer, utf8.data(), utf8.length() + 1);
    return buffer;
}

Color colorFromRGBA(const uint8_t rgba[4])
{
    return SRGBA<uint8_t> { rgba[0], rgba[1], rgba[2], rgba[3] };
}

// A drawable image made of plain 32-bit pixels: rows top to bottom with no padding, bytes blue, green, red, alpha, in sRGB.
// The engine's NativeImage forwards its questions (size, alpha, colour space, single colour) here; a rasterising backend
// would hold its own image object instead.
class PixelImageBackend final : public NativeImageBackend {
public:
    PixelImageBackend(IntSize size, std::span<const uint8_t> bgra, bool premultiplied)
        : m_size(size)
        , m_bgra(bgra)
        , m_premultiplied(premultiplied)
        , m_uniqueID(++s_nextUniqueID)
    {
        for (size_t at = 3; at < m_bgra.size(); at += 4) {
            if (m_bgra[at] != 255) {
                m_hasAlpha = true;
                break;
            }
        }
    }

    IntSize size() const final { return m_size; }
    bool hasAlpha() const final { return m_hasAlpha; }
    DestinationColorSpace colorSpace() const final { return DestinationColorSpace::SRGB(); }
    std::optional<Color> singlePixelSolidColor() const final
    {
        if (m_size != IntSize(1, 1) || m_bgra.size() < 4)
            return std::nullopt;
        auto blue = m_bgra[0], green = m_bgra[1], red = m_bgra[2], alpha = m_bgra[3];
        // A premultiplied pixel is stored with its colour scaled by alpha; the colour is reported unscaled.
        if (m_premultiplied && alpha && alpha != 255) {
            auto unscale = [alpha](uint8_t channel) { return static_cast<uint8_t>(std::min(255, (channel * 255 + alpha / 2) / alpha)); };
            red = unscale(red);
            green = unscale(green);
            blue = unscale(blue);
        }
        return Color { SRGBA<uint8_t> { red, green, blue, alpha } };
    }
    size_t sizeInBytes() const final { return m_bgra.size(); }
    uint64_t uniqueID() const final { return m_uniqueID; }
    Headroom headroom() const final { return Headroom::None; }
    void clearSubimages() final { }

private:
    static inline std::atomic<uint64_t> s_nextUniqueID { 0 };

    IntSize m_size;
    Vector<uint8_t> m_bgra;
    bool m_premultiplied { false };
    bool m_hasAlpha { false };
    uint64_t m_uniqueID { 0 };
};

OptionSet<DisplayList::AsTextFlag> asTextFlags(uint32_t bits)
{
    OptionSet<DisplayList::AsTextFlag> flags;
    if (bits & 1)
        flags.add(DisplayList::AsTextFlag::IncludePlatformOperations);
    if (bits & 2)
        flags.add(DisplayList::AsTextFlag::IncludeResourceIdentifiers);
    return flags;
}

} // namespace

extern "C" {

static FloatRect toRect(const margen_paintlist_rect& rect) { return { rect.x, rect.y, rect.width, rect.height }; }
static margen_paintlist_rect fromRect(const FloatRect& rect) { return { rect.x(), rect.y(), rect.width(), rect.height() }; }

void margen_paintlist_string_free(char* string)
{
    free(string);
}

// Installs the null backend unless a backend is installed already (the registry accepts one backend per process).
void margen_paintlist_install_null_backend()
{
    if (!hasPaintBackend())
        installNullPaintBackend();
}

bool margen_paintlist_has_backend()
{
    return hasPaintBackend();
}

// Paths.

Path* margen_paintlist_path_new()
{
    return new Path;
}

Path* margen_paintlist_path_clone(const Path* path)
{
    return new Path(*path);
}

void margen_paintlist_path_free(Path* path)
{
    delete path;
}

// kind: 0 move to, 1 line to, 2 quadratic curve to (control, end), 3 cubic curve to (control 1, control 2, end), 4 close,
// 5 rectangle (points[0] origin, points[1] size), 6 ellipse in rectangle (same).
void margen_paintlist_path_add(Path* path, uint32_t kind, const margen_paintlist_point* points)
{
    auto point = [points](size_t index) { return FloatPoint { points[index].x, points[index].y }; };
    switch (kind) {
    case 0:
        path->moveTo(point(0));
        break;
    case 1:
        path->addLineTo(point(0));
        break;
    case 2:
        path->addQuadCurveTo(point(0), point(1));
        break;
    case 3:
        path->addBezierCurveTo(point(0), point(1), point(2));
        break;
    case 4:
        path->closeSubpath();
        break;
    case 5:
        path->addRect({ point(0), FloatSize { points[1].x, points[1].y } });
        break;
    case 6:
        path->addEllipseInRect({ point(0), FloatSize { points[1].x, points[1].y } });
        break;
    }
}

void margen_paintlist_path_transform(Path* path, const double matrix[6])
{
    path->transform(AffineTransform(matrix[0], matrix[1], matrix[2], matrix[3], matrix[4], matrix[5]));
}

bool margen_paintlist_path_is_empty(const Path* path)
{
    return path->isEmpty();
}

margen_paintlist_rect margen_paintlist_path_bounding_rect(const Path* path)
{
    return fromRect(path->boundingRect());
}

margen_paintlist_rect margen_paintlist_path_fast_bounding_rect(const Path* path)
{
    return fromRect(path->fastBoundingRect());
}

bool margen_paintlist_path_contains(const Path* path, margen_paintlist_point point, bool evenOdd)
{
    return path->contains({ point.x, point.y }, evenOdd ? WindRule::EvenOdd : WindRule::NonZero);
}

// Visits the path's elements in order: kind 0 move to (1 point), 1 line to (1), 2 quadratic curve to (2), 3 cubic curve
// to (3), 4 close (0).
void margen_paintlist_path_elements(const Path* path, margen_paintlist_path_element_visitor visit, void* context)
{
    path->applyElements([&](const PathElement& element) {
        margen_paintlist_point points[3];
        for (size_t i = 0; i < 3; ++i)
            points[i] = { element.points[i].x(), element.points[i].y() };
        visit(context, static_cast<uint32_t>(element.type), points);
    });
}

char* margen_paintlist_path_text(const Path* path, size_t* length)
{
    TextStream stream(TextStream::LineMode::SingleLine);
    stream << *path;
    return copyString(stream.release(), length);
}

// Gradients. kind: 0 linear (points[0] to points[1]), 1 radial (points[0] radius radii[0] to points[1] radius radii[1]),
// 2 conic (centre points[0], start angle radii[0] in radians). Colours are interpolated in sRGB, premultiplied, as CSS does
// by default. spread: 0 pad, 1 reflect, 2 repeat.
Gradient* margen_paintlist_gradient_new(uint32_t kind, const margen_paintlist_point* points, const float* radii, uint32_t spread)
{
    Gradient::Data data = Gradient::LinearData { { points[0].x, points[0].y }, { points[1].x, points[1].y } };
    if (kind == 1)
        data = Gradient::RadialData { { points[0].x, points[0].y }, { points[1].x, points[1].y }, radii[0], radii[1], 1 };
    else if (kind == 2)
        data = Gradient::ConicData { { points[0].x, points[0].y }, radii[0] };
    auto spreadMethod = spread == 1 ? GradientSpreadMethod::Reflect : spread == 2 ? GradientSpreadMethod::Repeat : GradientSpreadMethod::Pad;
    return &Gradient::create(WTF::move(data), { ColorInterpolationMethod::SRGB { }, AlphaPremultiplication::Premultiplied }, spreadMethod).leakRef();
}

void margen_paintlist_gradient_add_stop(Gradient* gradient, float offset, const uint8_t rgba[4])
{
    gradient->addColorStop({ offset, colorFromRGBA(rgba) });
}

size_t margen_paintlist_gradient_stop_count(const Gradient* gradient)
{
    return gradient->stops().size();
}

void margen_paintlist_gradient_free(Gradient* gradient)
{
    gradient->deref();
}

// Drawable images.

// `bgra` holds width * height pixels as described for PixelImageBackend. The image starts with one reference, which
// margen_paintlist_image_free() drops; a display list that draws it holds its own.
NativeImage* margen_paintlist_image_new(uint32_t width, uint32_t height, const uint8_t* bgra, size_t length, bool premultiplied)
{
    if (length != static_cast<size_t>(width) * height * 4)
        return nullptr;
    auto backend = std::make_unique<PixelImageBackend>(IntSize(width, height), std::span { bgra, length }, premultiplied);
    return &NativeImage::create(WTF::move(backend)).leakRef();
}

void margen_paintlist_image_free(NativeImage* image)
{
    image->deref();
}

void margen_paintlist_image_size(const NativeImage* image, uint32_t* width, uint32_t* height)
{
    auto size = image->size();
    *width = size.width();
    *height = size.height();
}

bool margen_paintlist_image_has_alpha(const NativeImage* image)
{
    return image->hasAlpha();
}

// Fills `rgba` and answers true when the image is a single pixel of one colour.
bool margen_paintlist_image_single_color(const NativeImage* image, uint8_t rgba[4])
{
    auto color = image->singlePixelSolidColor();
    if (!color)
        return false;
    auto [red, green, blue, alpha] = color->toColorTypeLossy<SRGBA<uint8_t>>().resolved();
    rgba[0] = red;
    rgba[1] = green;
    rgba[2] = blue;
    rgba[3] = alpha;
    return true;
}

// Fonts. A font comes from the font layer above this crate (textshape), which hands out a PaintFont with a reference taken.

void margen_paintlist_font_ref(const PaintFont* font)
{
    font->ref();
}

void margen_paintlist_font_deref(const PaintFont* font)
{
    font->deref();
}

// Recorders: a GraphicsContext that records what is drawn into a display list.

DisplayList::RecorderImpl* margen_paintlist_recorder_new(float width, float height)
{
    return new DisplayList::RecorderImpl(FloatSize { width, height });
}

void margen_paintlist_recorder_free(DisplayList::RecorderImpl* recorder)
{
    delete recorder;
}

void margen_paintlist_save(GraphicsContext* context)
{
    context->save();
}

// Answers false, and does nothing, when there is no saved state to go back to.
bool margen_paintlist_restore(GraphicsContext* context)
{
    if (!context->stackSize())
        return false;
    context->restore();
    return true;
}

void margen_paintlist_translate(GraphicsContext* context, float x, float y)
{
    context->translate(x, y);
}

void margen_paintlist_scale(GraphicsContext* context, float x, float y)
{
    context->scale(FloatSize { x, y });
}

void margen_paintlist_rotate(GraphicsContext* context, float radians)
{
    context->rotate(radians);
}

void margen_paintlist_set_fill_color(GraphicsContext* context, const uint8_t rgba[4])
{
    context->setFillColor(colorFromRGBA(rgba));
}

void margen_paintlist_set_fill_gradient(GraphicsContext* context, Gradient* gradient)
{
    context->setFillGradient(Ref { *gradient });
}

void margen_paintlist_set_stroke_color(GraphicsContext* context, const uint8_t rgba[4])
{
    context->setStrokeColor(colorFromRGBA(rgba));
}

void margen_paintlist_set_stroke_thickness(GraphicsContext* context, float thickness)
{
    context->setStrokeThickness(thickness);
}

void margen_paintlist_set_alpha(GraphicsContext* context, float alpha)
{
    context->setAlpha(alpha);
}

void margen_paintlist_fill_rect(GraphicsContext* context, margen_paintlist_rect rect)
{
    context->fillRect(toRect(rect));
}

void margen_paintlist_fill_rect_with_color(GraphicsContext* context, margen_paintlist_rect rect, const uint8_t rgba[4])
{
    context->fillRect(toRect(rect), colorFromRGBA(rgba));
}

void margen_paintlist_fill_rect_with_gradient(GraphicsContext* context, margen_paintlist_rect rect, Gradient* gradient)
{
    context->fillRect(toRect(rect), *gradient);
}

void margen_paintlist_stroke_rect(GraphicsContext* context, margen_paintlist_rect rect, float lineWidth)
{
    context->strokeRect(toRect(rect), lineWidth);
}

void margen_paintlist_clear_rect(GraphicsContext* context, margen_paintlist_rect rect)
{
    context->clearRect(toRect(rect));
}

void margen_paintlist_fill_path(GraphicsContext* context, const Path* path)
{
    context->fillPath(*path);
}

void margen_paintlist_stroke_path(GraphicsContext* context, const Path* path)
{
    context->strokePath(*path);
}

void margen_paintlist_clip_rect(GraphicsContext* context, margen_paintlist_rect rect)
{
    context->clip(toRect(rect));
}

void margen_paintlist_clip_path(GraphicsContext* context, const Path* path, bool evenOdd)
{
    context->clipPath(*path, evenOdd ? WindRule::EvenOdd : WindRule::NonZero);
}

void margen_paintlist_draw_image(GraphicsContext* context, const NativeImage* image, margen_paintlist_rect destination, margen_paintlist_rect source)
{
    context->drawNativeImage(*image, toRect(destination), toRect(source));
}

// Draws `count` glyphs of `font` with their advances (x, y pairs), the first glyph's origin at `anchor`.
void margen_paintlist_draw_glyphs(GraphicsContext* context, const PaintFont* font, const uint16_t* glyphs, const float* advances, size_t count, margen_paintlist_point anchor)
{
    Vector<GlyphBufferGlyph> glyphBuffer(count, [&](size_t index) { return glyphs[index]; });
    Vector<GlyphBufferAdvance> advanceBuffer(count, [&](size_t index) { return makeGlyphBufferAdvance(advances[2 * index], advances[2 * index + 1]); });
    context->drawGlyphs(*font, glyphBuffer.span(), advanceBuffer.span(), { anchor.x, anchor.y }, FontSmoothingMode::Auto);
}

// Ends the recording and answers the display list made so far (with one reference); the recorder starts a new list.
const DisplayList::DisplayList* margen_paintlist_recorder_take(DisplayList::RecorderImpl* recorder)
{
    return &recorder->takeDisplayList().leakRef();
}

// The recorder as the GraphicsContext the drawing calls above take.
GraphicsContext* margen_paintlist_recorder_context(DisplayList::RecorderImpl* recorder)
{
    return recorder;
}

// A context that sends every call to both `primary` and `secondary`. It does not own them.
GraphicsContext* margen_paintlist_bifurcated_new(GraphicsContext* primary, GraphicsContext* secondary)
{
    return new BifurcatedGraphicsContext(*primary, *secondary);
}

void margen_paintlist_bifurcated_free(GraphicsContext* context)
{
    delete static_cast<BifurcatedGraphicsContext*>(context);
}

// Display lists.

void margen_paintlist_display_list_free(const DisplayList::DisplayList* list)
{
    list->deref();
}

size_t margen_paintlist_display_list_size(const DisplayList::DisplayList* list)
{
    return list->items().size();
}

// The engine's name for item `index` ("fill-rect", "draw-glyphs" and so on).
char* margen_paintlist_display_list_item_name(const DisplayList::DisplayList* list, size_t index, size_t* length)
{
    const auto& item = list->items()[index];
    const char* name = WTF::visit([](const auto& item) -> const char* { return std::remove_cvref_t<decltype(item)>::name; }, item);
    return copyString(String::fromLatin1(name), length);
}

// Item `index` as the engine dumps it, on one line.
char* margen_paintlist_display_list_item_text(const DisplayList::DisplayList* list, size_t index, uint32_t flags, size_t* length)
{
    TextStream stream(TextStream::LineMode::SingleLine, TextStream::Formatting::SVGStyleRect);
    DisplayList::dumpItem(stream, list->items()[index], asTextFlags(flags));
    return copyString(stream.release(), length);
}

// flags: 1 include platform operations, 2 include resource identifiers (addresses; for debugging only).
char* margen_paintlist_display_list_text(const DisplayList::DisplayList* list, uint32_t flags, size_t* length)
{
    return copyString(list->asText(asTextFlags(flags)), length);
}

// Draws `list` into `context` as the engine does (GraphicsContext::drawDisplayList): a context that draws applies each item,
// a recorder records one draw-display-list item that refers to the list.
void margen_paintlist_draw_display_list(const DisplayList::DisplayList* list, GraphicsContext* context)
{
    context->drawDisplayList(*list);
}

// Applies each item of `list` to `context` in turn, relative to its current transform: the loop of the engine's
// GraphicsContext::drawDisplayList, so that a recorder records the items themselves.
void margen_paintlist_replay(const DisplayList::DisplayList* list, GraphicsContext* context)
{
    auto baseTransform = context->getCTM();
    auto& controlFactory = ControlFactory::singleton();
    for (auto& item : list->items())
        DisplayList::applyItem(*context, baseTransform, controlFactory, item);
}

// Recording a page.

bool margen_paintlist_has_page_painter()
{
    return hasPagePainter();
}

// Records a window or an element with the installed page painter (PagePainter.h). Without a painter the target is
// not read, so a caller can ask what is missing before it has a page. This is the bindings' public surface, so a
// null pointer is answered, never followed: no target, or nowhere to put the list, is nothing to paint.
int32_t margen_paintlist_record(EventTarget* target, const DisplayList::DisplayList** list, float* width, float* height)
{
    if (!hasPagePainter())
        return MARGEN_PAINTLIST_RECORD_NO_PAGE_PAINTER;
    if (!target || !list)
        return MARGEN_PAINTLIST_RECORD_NOT_PAINTABLE;
    auto recording = recordPage(*target);
    if (!recording)
        return recording.error() == PageRecordingError::NoPagePainter ? MARGEN_PAINTLIST_RECORD_NO_PAGE_PAINTER : MARGEN_PAINTLIST_RECORD_NOT_PAINTABLE;
    if (width)
        *width = recording->size.width();
    if (height)
        *height = recording->size.height();
    *list = &recording->list.leakRef();
    return MARGEN_PAINTLIST_RECORD_OK;
}

} // extern "C"
