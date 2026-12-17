// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// C ABI over WebCore's graphics value types: geometry, colours, transforms, path segments, timing curves and the
// SVG aspect-ratio fitting. Every function computes with the engine's own code; the Rust side (src/) only carries
// the values. Values cross the boundary as plain structs (floats for geometry, doubles for matrices, a colour space
// number and four float components for colours). Strings come back as UTF-8 in buffers allocated with malloc, which
// the caller frees with margen_gfx_string_free().
//
// Nothing here uses atom strings or other per-thread engine state, so the functions may be called from any thread.
#include "config.h"
#include "AffineTransform.h"
#include "AnimationUtilities.h"
#include "BoxExtents.h"
#include "Color.h"
#include "ColorBlending.h"
#include "ColorConversion.h"
#include "ColorInterpolation.h"
#include "ColorInterpolationMethod.h"
#include "ColorLuminance.h"
#include "ColorSerialization.h"
#include "ColorSpace.h"
#include "FloatQuad.h"
#include "FloatRect.h"
#include "FloatRoundedRect.h"
#include "GraphicsTypes.h"
#include "IntRect.h"
#include "LayoutRect.h"
#include "LayoutUnit.h"
#include "PathSegment.h"
#include "PathSegmentData.h"
#include "PreserveAspectRatio.h"
#include "Region.h"
#include "RotateTransformOperation.h"
#include "ScaleTransformOperation.h"
#include "SkewTransformOperation.h"
#include "SpringSolver.h"
#include "TransformOperations.h"
#include "TransformationMatrix.h"
#include "TranslateTransformOperation.h"
#include "UnitBezier.h"
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <span>
#include <wtf/Threading.h>
#include <wtf/text/CString.h>
#include <wtf/text/TextStream.h>
#include <wtf/text/WTFString.h>

using namespace WebCore;

extern "C" {

struct MargenGfxPoint {
    float x;
    float y;
};

struct MargenGfxRect {
    float x;
    float y;
    float width;
    float height;
};

struct MargenGfxIntRect {
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
};

// A colour: `inline_bytes` set means an 8-bit sRGB colour (WebCore keeps those inline, and they serialize as
// rgb()/rgba()); otherwise `space` is a WebCore::ColorSpace and `components` are its four float components, the last
// one alpha.
struct MargenGfxColor {
    bool inline_bytes;
    uint8_t space;
    float components[4];
};

// a b c d e f, as AffineTransform orders them: x' = a*x + c*y + e, y' = b*x + d*y + f.
struct MargenGfxAffine {
    double values[6];
};

// m11 m12 m13 m14 m21 ... m44, as TransformationMatrix names them (row-major in its notation; points are row vectors).
struct MargenGfxMatrix {
    double values[16];
};

// One path segment. `kind` picks the PathSegment alternative; the meaning of `values` depends on it (see src/path.rs).
struct MargenGfxSegment {
    uint8_t kind;
    float values[8];
};

// One transform function of a CSS-style transform list.
struct MargenGfxTransformOperation {
    uint8_t kind;
    double values[4];
};

}

namespace {

void ensureInitialized()
{
    static std::once_flag once;
    std::call_once(once, [] {
        WTF::initialize();
    });
}

char* copyOut(const String& string, size_t* length)
{
    auto utf8 = string.utf8();
    auto* out = static_cast<char*>(std::malloc(utf8.length() + 1));
    RELEASE_ASSERT(out);
    std::memcpy(out, utf8.data(), utf8.length());
    out[utf8.length()] = 0;
    *length = utf8.length();
    return out;
}

String fromUTF8(const char* utf8, size_t length)
{
    return String::fromUTF8(std::span { reinterpret_cast<const char8_t*>(utf8), length });
}

FloatRect toRect(const MargenGfxRect& rect)
{
    return { rect.x, rect.y, rect.width, rect.height };
}

MargenGfxRect fromRect(const FloatRect& rect)
{
    return { rect.x(), rect.y(), rect.width(), rect.height() };
}

MargenGfxIntRect fromIntRect(const IntRect& rect)
{
    return { rect.x(), rect.y(), rect.width(), rect.height() };
}

IntRect toIntRect(const MargenGfxIntRect& rect)
{
    return { rect.x, rect.y, rect.width, rect.height };
}

constexpr uint8_t lastColorSpace = static_cast<uint8_t>(ColorSpace::XYZ_D65);

bool validColorSpace(uint8_t space)
{
    return space <= lastColorSpace;
}

Color toColor(const MargenGfxColor& color)
{
    if (color.inline_bytes) {
        auto byte = [](float value) { return static_cast<uint8_t>(std::clamp(value, 0.0f, 255.0f)); };
        return SRGBA<uint8_t> { byte(color.components[0]), byte(color.components[1]), byte(color.components[2]), byte(color.components[3]) };
    }
    ColorComponents<float, 4> components { color.components[0], color.components[1], color.components[2], color.components[3] };
    return callWithColorType<float>(static_cast<ColorSpace>(color.space), [&]<typename ColorType>() {
        return Color { makeFromComponents<ColorType>(components) };
    });
}

MargenGfxColor fromColor(const Color& color)
{
    if (auto bytes = color.tryGetAsSRGBABytes()) {
        auto resolved = bytes->resolved();
        return { true, static_cast<uint8_t>(ColorSpace::SRGB), { float(resolved.red), float(resolved.green), float(resolved.blue), float(resolved.alpha) } };
    }
    auto [space, components] = color.colorSpaceAndResolvedColorComponents();
    return { false, static_cast<uint8_t>(space), { components[0], components[1], components[2], components[3] } };
}

AffineTransform toAffine(const MargenGfxAffine& t)
{
    return { t.values[0], t.values[1], t.values[2], t.values[3], t.values[4], t.values[5] };
}

MargenGfxAffine fromAffine(const AffineTransform& t)
{
    return { { t.a(), t.b(), t.c(), t.d(), t.e(), t.f() } };
}

TransformationMatrix toMatrix(const MargenGfxMatrix& m)
{
    auto& v = m.values;
    return { v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], v[13], v[14], v[15] };
}

MargenGfxMatrix fromMatrix(const TransformationMatrix& m)
{
    return { {
        m.m11(), m.m12(), m.m13(), m.m14(),
        m.m21(), m.m22(), m.m23(), m.m24(),
        m.m31(), m.m32(), m.m33(), m.m34(),
        m.m41(), m.m42(), m.m43(), m.m44(),
    } };
}

template<typename T> char* dump(const T& value, size_t* length)
{
    ensureInitialized();
    // Multiple-line mode, as render tree dumps write (it only matters for the 4x4 matrix, which prints one row per line).
    TextStream stream;
    stream << value;
    return copyOut(stream.release(), length);
}

// The segment kinds of src/path.rs.
enum class SegmentKind : uint8_t {
    MoveTo,
    LineTo,
    QuadCurveTo,
    BezierCurveTo,
    ArcTo,
    Arc,
    Ellipse,
    Rect,
    CloseSubpath,
};

std::optional<PathSegment> toSegment(const MargenGfxSegment& segment)
{
    auto& v = segment.values;
    switch (static_cast<SegmentKind>(segment.kind)) {
    case SegmentKind::MoveTo:
        return PathSegment { PathMoveTo { { v[0], v[1] } } };
    case SegmentKind::LineTo:
        return PathSegment { PathLineTo { { v[0], v[1] } } };
    case SegmentKind::QuadCurveTo:
        return PathSegment { PathQuadCurveTo { { v[0], v[1] }, { v[2], v[3] } } };
    case SegmentKind::BezierCurveTo:
        return PathSegment { PathBezierCurveTo { { v[0], v[1] }, { v[2], v[3] }, { v[4], v[5] } } };
    case SegmentKind::ArcTo:
        return PathSegment { PathArcTo { { v[0], v[1] }, { v[2], v[3] }, v[4] } };
    case SegmentKind::Arc:
        return PathSegment { PathArc { { v[0], v[1] }, v[2], v[3], v[4], v[5] ? RotationDirection::Counterclockwise : RotationDirection::Clockwise } };
    case SegmentKind::Ellipse:
        return PathSegment { PathEllipse { { v[0], v[1] }, v[2], v[3], v[4], v[5], v[6], v[7] ? RotationDirection::Counterclockwise : RotationDirection::Clockwise } };
    case SegmentKind::Rect:
        return PathSegment { PathRect { { v[0], v[1], v[2], v[3] } } };
    case SegmentKind::CloseSubpath:
        return PathSegment { PathCloseSubpath { } };
    }
    return std::nullopt;
}

// The kinds of src/transform.rs's TransformFunction.
enum class OperationKind : uint8_t {
    Translate,
    Scale,
    Rotate,
    Skew,
};

std::optional<TransformOperations> toOperations(const MargenGfxTransformOperation* operations, size_t count)
{
    Vector<Ref<TransformOperation>> list;
    for (auto& operation : unsafeMakeSpan(operations, count)) {
        auto& v = operation.values;
        switch (static_cast<OperationKind>(operation.kind)) {
        case OperationKind::Translate:
            list.append(TranslateTransformOperation::create(float(v[0]), float(v[1]), 0, TransformOperation::Type::Translate));
            break;
        case OperationKind::Scale:
            list.append(ScaleTransformOperation::create(v[0], v[1], 1, TransformOperation::Type::Scale));
            break;
        case OperationKind::Rotate:
            list.append(RotateTransformOperation::create(0, 0, 1, v[0], TransformOperation::Type::Rotate));
            break;
        case OperationKind::Skew:
            list.append(SkewTransformOperation::create(v[0], v[1], TransformOperation::Type::Skew));
            break;
        default:
            return std::nullopt;
        }
    }
    return TransformOperations { WTF::move(list) };
}

} // namespace

extern "C" {

void margen_gfx_string_free(char* string)
{
    std::free(string);
}

// MARK: - Geometry

MargenGfxRect margen_gfx_rect_unite(MargenGfxRect a, MargenGfxRect b)
{
    auto rect = toRect(a);
    rect.unite(toRect(b));
    return fromRect(rect);
}

MargenGfxRect margen_gfx_rect_intersect(MargenGfxRect a, MargenGfxRect b)
{
    auto rect = toRect(a);
    rect.intersect(toRect(b));
    return fromRect(rect);
}

bool margen_gfx_rect_contains_point(MargenGfxRect rect, MargenGfxPoint point)
{
    return toRect(rect).contains(FloatPoint { point.x, point.y });
}

MargenGfxRect margen_gfx_rect_inflate(MargenGfxRect rect, float amount)
{
    auto result = toRect(rect);
    result.inflate(amount);
    return fromRect(result);
}

MargenGfxIntRect margen_gfx_rect_enclosing_int_rect(MargenGfxRect rect)
{
    return fromIntRect(enclosingIntRect(toRect(rect)));
}

MargenGfxIntRect margen_gfx_rect_rounded_int_rect(MargenGfxRect rect)
{
    return fromIntRect(roundedIntRect(toRect(rect)));
}

char* margen_gfx_rect_dump(MargenGfxRect rect, size_t* length)
{
    return dump(toRect(rect), length);
}

char* margen_gfx_int_rect_dump(MargenGfxIntRect rect, size_t* length)
{
    return dump(toIntRect(rect), length);
}

// LayoutUnit is a 1/64 fixed-point number; it crosses as its raw value.
int32_t margen_gfx_layout_unit_from_float(float value)
{
    return LayoutUnit(value).rawValue();
}

int32_t margen_gfx_layout_unit_from_float_ceil(float value)
{
    return LayoutUnit::fromFloatCeil(value).rawValue();
}

int32_t margen_gfx_layout_unit_from_float_floor(float value)
{
    return LayoutUnit::fromFloatFloor(value).rawValue();
}

int32_t margen_gfx_layout_unit_from_int(int32_t value)
{
    return LayoutUnit(value).rawValue();
}

float margen_gfx_layout_unit_to_float(int32_t raw)
{
    return LayoutUnit::fromRawValue(raw).toFloat();
}

int32_t margen_gfx_layout_unit_round(int32_t raw)
{
    return LayoutUnit::fromRawValue(raw).round();
}

// A LayoutRect from raw LayoutUnit values (x, y, width, height).
MargenGfxIntRect margen_gfx_layout_rect_snapped(const int32_t raw[4])
{
    LayoutRect rect { LayoutUnit::fromRawValue(raw[0]), LayoutUnit::fromRawValue(raw[1]), LayoutUnit::fromRawValue(raw[2]), LayoutUnit::fromRawValue(raw[3]) };
    return fromIntRect(snappedIntRect(rect));
}

MargenGfxIntRect margen_gfx_layout_rect_enclosing_int_rect(const int32_t raw[4])
{
    LayoutRect rect { LayoutUnit::fromRawValue(raw[0]), LayoutUnit::fromRawValue(raw[1]), LayoutUnit::fromRawValue(raw[2]), LayoutUnit::fromRawValue(raw[3]) };
    return fromIntRect(enclosingIntRect(rect));
}

char* margen_gfx_layout_rect_dump(const int32_t raw[4], size_t* length)
{
    LayoutRect rect { LayoutUnit::fromRawValue(raw[0]), LayoutUnit::fromRawValue(raw[1]), LayoutUnit::fromRawValue(raw[2]), LayoutUnit::fromRawValue(raw[3]) };
    return dump(rect, length);
}

// Four sides, top right bottom left, as BoxExtent stores them.
char* margen_gfx_int_box_extent_dump(const int32_t sides[4], size_t* length)
{
    return dump(IntBoxExtent { sides[0], sides[1], sides[2], sides[3] }, length);
}

// A quad from four points (p1..p4).
bool margen_gfx_quad_contains_point(const MargenGfxPoint points[4], MargenGfxPoint point)
{
    FloatQuad quad { { points[0].x, points[0].y }, { points[1].x, points[1].y }, { points[2].x, points[2].y }, { points[3].x, points[3].y } };
    return quad.containsPoint({ point.x, point.y });
}

MargenGfxRect margen_gfx_quad_bounding_box(const MargenGfxPoint points[4])
{
    FloatQuad quad { { points[0].x, points[0].y }, { points[1].x, points[1].y }, { points[2].x, points[2].y }, { points[3].x, points[3].y } };
    return fromRect(quad.boundingBox());
}

// Rounded rectangle with one radius for every corner (x and y radii).
bool margen_gfx_rounded_rect_is_renderable(MargenGfxRect rect, float radiusX, float radiusY)
{
    FloatRoundedRect rounded { toRect(rect), CornerRadii { radiusX, radiusY } };
    return rounded.isRenderable();
}

// A region built from `count` rectangles, each united (`subtract` false) or subtracted (`subtract` true) in order.
// Writes up to `capacity` of the region's disjoint rectangles to `out` and returns how many it has.
size_t margen_gfx_region_rects(const MargenGfxIntRect* rects, const bool* subtract, size_t count, MargenGfxIntRect* out, size_t capacity)
{
    Region region;
    auto rectSpan = unsafeMakeSpan(rects, count);
    auto subtractSpan = unsafeMakeSpan(subtract, count);
    for (size_t i = 0; i < count; ++i) {
        Region other { toIntRect(rectSpan[i]) };
        if (subtractSpan[i])
            region.subtract(other);
        else
            region.unite(other);
    }
    auto result = region.rects();
    auto outSpan = unsafeMakeSpan(out, capacity);
    for (size_t i = 0; i < result.size() && i < capacity; ++i)
        outSpan[i] = fromIntRect(result[i]);
    return result.size();
}

// MARK: - Colours

bool margen_gfx_color_space_is_valid(uint8_t space)
{
    return validColorSpace(space);
}

char* margen_gfx_color_space_name(uint8_t space, size_t* length)
{
    ensureInitialized();
    if (!validColorSpace(space))
        return nullptr;
    return copyOut(String { serialization(static_cast<ColorSpace>(space)) }, length);
}

char* margen_gfx_color_serialize_css(MargenGfxColor color, size_t* length)
{
    ensureInitialized();
    return copyOut(serializationForCSS(toColor(color)), length);
}

char* margen_gfx_color_serialize_html(MargenGfxColor color, size_t* length)
{
    ensureInitialized();
    return copyOut(serializationForHTML(toColor(color)), length);
}

char* margen_gfx_color_dump(MargenGfxColor color, size_t* length)
{
    return dump(toColor(color), length);
}

// The colour's resolved components converted to `space` (WebCore::ColorSpace), with alpha last.
MargenGfxColor margen_gfx_color_convert(MargenGfxColor color, uint8_t space)
{
    auto components = toColor(color).toResolvedColorComponentsInColorSpace(static_cast<ColorSpace>(space));
    return { false, space, { components[0], components[1], components[2], components[3] } };
}

MargenGfxColor margen_gfx_color_with_alpha(MargenGfxColor color, float alpha)
{
    return fromColor(toColor(color).colorWithAlpha(alpha));
}

double margen_gfx_color_luminance(MargenGfxColor color)
{
    return toColor(color).luminance();
}

double margen_gfx_color_contrast_ratio(MargenGfxColor a, MargenGfxColor b)
{
    return contrastRatio(toColor(a), toColor(b));
}

MargenGfxColor margen_gfx_color_blend_source_over(MargenGfxColor backdrop, MargenGfxColor source)
{
    return fromColor(blendSourceOver(toColor(backdrop), toColor(source)));
}

// Interpolates from `a` to `b` (`progress` 0..1) the way CSS color-mix() and gradients do, in one of the
// rectangular interpolation spaces: 0 sRGB, 1 linear sRGB, 2 OKLab, 3 Lab, 4 XYZ D65; premultiplied alpha.
bool margen_gfx_color_interpolate(MargenGfxColor a, MargenGfxColor b, uint8_t method, double progress, MargenGfxColor* out)
{
    auto interpolation = [&]() -> std::optional<ColorInterpolationMethod> {
        constexpr auto premultiplied = AlphaPremultiplication::Premultiplied;
        switch (method) {
        case 0:
            return ColorInterpolationMethod { ColorInterpolationMethod::SRGB { }, premultiplied };
        case 1:
            return ColorInterpolationMethod { ColorInterpolationMethod::SRGBLinear { }, premultiplied };
        case 2:
            return ColorInterpolationMethod { ColorInterpolationMethod::OKLab { }, premultiplied };
        case 3:
            return ColorInterpolationMethod { ColorInterpolationMethod::Lab { }, premultiplied };
        case 4:
            return ColorInterpolationMethod { ColorInterpolationMethod::XYZD65 { }, premultiplied };
        }
        return std::nullopt;
    }();
    if (!interpolation)
        return false;
    *out = fromColor(interpolateColors(*interpolation, toColor(a), 1.0 - progress, toColor(b), progress));
    return true;
}

// MARK: - Graphics enums parsed from strings (canvas globalCompositeOperation)

// Parses a canvas composite/blend operator name. Returns false for an unknown name.
bool margen_gfx_parse_composite_operator(const char* name, size_t length, uint8_t* compositeOperator, uint8_t* blendMode)
{
    ensureInitialized();
    CompositeOperator op;
    BlendMode blend;
    if (!parseCompositeAndBlendOperator(fromUTF8(name, length), op, blend))
        return false;
    *compositeOperator = static_cast<uint8_t>(op);
    *blendMode = static_cast<uint8_t>(blend);
    return true;
}

char* margen_gfx_composite_operator_dump(uint8_t compositeOperator, uint8_t blendMode, size_t* length)
{
    ensureInitialized();
    TextStream stream(TextStream::LineMode::SingleLine);
    stream << static_cast<CompositeOperator>(compositeOperator) << ' ' << static_cast<BlendMode>(blendMode);
    return copyOut(stream.release(), length);
}

// MARK: - Affine transforms

MargenGfxAffine margen_gfx_affine_multiply(MargenGfxAffine a, MargenGfxAffine b)
{
    auto result = toAffine(a);
    result.multiply(toAffine(b));
    return fromAffine(result);
}

MargenGfxAffine margen_gfx_affine_translate(MargenGfxAffine t, double x, double y)
{
    auto result = toAffine(t);
    result.translate(x, y);
    return fromAffine(result);
}

MargenGfxAffine margen_gfx_affine_scale(MargenGfxAffine t, double x, double y)
{
    auto result = toAffine(t);
    result.scale(x, y);
    return fromAffine(result);
}

MargenGfxAffine margen_gfx_affine_rotate(MargenGfxAffine t, double degrees)
{
    auto result = toAffine(t);
    result.rotate(degrees);
    return fromAffine(result);
}

bool margen_gfx_affine_inverse(MargenGfxAffine t, MargenGfxAffine* out)
{
    auto inverse = toAffine(t).inverse();
    if (!inverse)
        return false;
    *out = fromAffine(*inverse);
    return true;
}

MargenGfxPoint margen_gfx_affine_map_point(MargenGfxAffine t, MargenGfxPoint point)
{
    auto mapped = toAffine(t).mapPoint(FloatPoint { point.x, point.y });
    return { mapped.x(), mapped.y() };
}

MargenGfxRect margen_gfx_affine_map_rect(MargenGfxAffine t, MargenGfxRect rect)
{
    return fromRect(toAffine(t).mapRect(toRect(rect)));
}

char* margen_gfx_affine_dump(MargenGfxAffine t, size_t* length)
{
    return dump(toAffine(t), length);
}

// MARK: - 3D transforms

MargenGfxMatrix margen_gfx_matrix_multiply(MargenGfxMatrix a, MargenGfxMatrix b)
{
    auto result = toMatrix(a);
    result.multiply(toMatrix(b));
    return fromMatrix(result);
}

MargenGfxMatrix margen_gfx_matrix_translate3d(MargenGfxMatrix m, double x, double y, double z)
{
    auto result = toMatrix(m);
    result.translate3d(x, y, z);
    return fromMatrix(result);
}

MargenGfxMatrix margen_gfx_matrix_scale3d(MargenGfxMatrix m, double x, double y, double z)
{
    auto result = toMatrix(m);
    result.scale3d(x, y, z);
    return fromMatrix(result);
}

// Rotation by `degrees` about the axis (x, y, z), without the engine's snapping of multiples of 90 degrees.
MargenGfxMatrix margen_gfx_matrix_rotate3d(MargenGfxMatrix m, double x, double y, double z, double degrees)
{
    auto result = toMatrix(m);
    result.rotate3d(x, y, z, degrees, TransformationMatrix::RotationSnapping::None);
    return fromMatrix(result);
}

MargenGfxMatrix margen_gfx_matrix_apply_perspective(MargenGfxMatrix m, double distance)
{
    auto result = toMatrix(m);
    result.applyPerspective(distance);
    return fromMatrix(result);
}

bool margen_gfx_matrix_inverse(MargenGfxMatrix m, MargenGfxMatrix* out)
{
    auto inverse = toMatrix(m).inverse();
    if (!inverse)
        return false;
    *out = fromMatrix(*inverse);
    return true;
}

bool margen_gfx_matrix_is_affine(MargenGfxMatrix m)
{
    return toMatrix(m).isAffine();
}

void margen_gfx_matrix_map_point3d(MargenGfxMatrix m, const double point[3], double out[3])
{
    auto mapped = toMatrix(m).mapPoint(FloatPoint3D { float(point[0]), float(point[1]), float(point[2]) });
    out[0] = mapped.x();
    out[1] = mapped.y();
    out[2] = mapped.z();
}

MargenGfxRect margen_gfx_matrix_map_rect(MargenGfxMatrix m, MargenGfxRect rect)
{
    return fromRect(toMatrix(m).mapRect(toRect(rect)));
}

// Interpolates from `from` to `to` (`progress` 0..1) by decomposing both, as CSS transitions do for matrices.
MargenGfxMatrix margen_gfx_matrix_blend(MargenGfxMatrix from, MargenGfxMatrix to, double progress)
{
    auto result = toMatrix(to);
    result.blend(toMatrix(from), progress);
    return fromMatrix(result);
}

char* margen_gfx_matrix_dump(MargenGfxMatrix m, size_t* length)
{
    return dump(toMatrix(m), length);
}

// The matrix of a transform list (its functions applied in order). The functions take absolute lengths only, so no
// reference box is needed.
bool margen_gfx_transform_list_apply(const MargenGfxTransformOperation* operations, size_t count, MargenGfxMatrix* out)
{
    auto list = toOperations(operations, count);
    if (!list)
        return false;
    TransformationMatrix matrix;
    list->apply(matrix);
    *out = fromMatrix(matrix);
    return true;
}

// Blends two transform lists at `progress` (0..1) as a CSS transition does, then applies the result.
bool margen_gfx_transform_list_blend(const MargenGfxTransformOperation* from, size_t fromCount, const MargenGfxTransformOperation* to, size_t toCount, double progress, MargenGfxMatrix* out)
{
    auto fromList = toOperations(from, fromCount);
    auto toList = toOperations(to, toCount);
    if (!fromList || !toList)
        return false;
    auto blended = blend(*fromList, *toList, BlendingContext { progress });
    TransformationMatrix matrix;
    blended.apply(matrix);
    *out = fromMatrix(matrix);
    return true;
}

// MARK: - Path segments

// Runs the segments the way a path stream does (each segment starts where the previous one ended) and reports the
// exact bounds (`exact` true) or the fast bounds that include control points, and the end point.
bool margen_gfx_path_bounds(const MargenGfxSegment* segments, size_t count, bool exact, MargenGfxRect* bounds, MargenGfxPoint* endPoint)
{
    FloatPoint lastMoveToPoint;
    FloatPoint currentPoint;
    FloatRect boundingRect = FloatRect::smallestRect();
    for (auto& raw : unsafeMakeSpan(segments, count)) {
        auto segment = toSegment(raw);
        if (!segment)
            return false;
        if (exact)
            segment->extendBoundingRect(currentPoint, lastMoveToPoint, boundingRect);
        else
            segment->extendFastBoundingRect(currentPoint, lastMoveToPoint, boundingRect);
        currentPoint = segment->calculateEndPoint(currentPoint, lastMoveToPoint);
    }
    if (boundingRect.isSmallest())
        boundingRect.extend(currentPoint);
    *bounds = fromRect(boundingRect);
    *endPoint = { currentPoint.x(), currentPoint.y() };
    return true;
}

char* margen_gfx_path_segment_dump(MargenGfxSegment raw, size_t* length)
{
    auto segment = toSegment(raw);
    if (!segment)
        return nullptr;
    return dump(*segment, length);
}

// MARK: - Timing

double margen_gfx_unit_bezier_solve(double p1x, double p1y, double p2x, double p2y, double x, double epsilon)
{
    return UnitBezier { p1x, p1y, p2x, p2y }.solve(x, epsilon);
}

double margen_gfx_spring_solve(double mass, double stiffness, double damping, double initialVelocity, double time)
{
    return SpringSolver { mass, stiffness, damping, initialVelocity }.solve(time);
}

// MARK: - SVG aspect-ratio fitting

// Fits `source` into `destination` as preserveAspectRatio `align` (1 none ... 10 xMaxYMax) and `meetOrSlice` (1 meet,
// 2 slice) say; both rectangles are updated in place.
void margen_gfx_preserve_aspect_ratio_transform_rect(uint8_t align, uint8_t meetOrSlice, MargenGfxRect* destination, MargenGfxRect* source)
{
    PreserveAspectRatio ratio { static_cast<PreserveAspectRatio::SVGPreserveAspectRatioType>(align), static_cast<PreserveAspectRatio::SVGMeetOrSliceType>(meetOrSlice) };
    auto dest = toRect(*destination);
    auto src = toRect(*source);
    ratio.transformRect(dest, src);
    *destination = fromRect(dest);
    *source = fromRect(src);
}

// The viewBox transform: maps the logical rectangle (the viewBox) onto a viewport of `physicalWidth` x `physicalHeight`.
MargenGfxAffine margen_gfx_preserve_aspect_ratio_ctm(uint8_t align, uint8_t meetOrSlice, MargenGfxRect logical, float physicalWidth, float physicalHeight)
{
    PreserveAspectRatio ratio { static_cast<PreserveAspectRatio::SVGPreserveAspectRatioType>(align), static_cast<PreserveAspectRatio::SVGMeetOrSliceType>(meetOrSlice) };
    return fromAffine(ratio.getCTM(logical.x, logical.y, logical.width, logical.height, physicalWidth, physicalHeight));
}

} // extern "C"
