// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/CSSToLengthConversionData.h>
#include "ComputedStyleHandle.h"
#include "FloatSize.h"

#include <cstdint>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/Function.h>
#include <wtf/OptionSet.h>
#include <wtf/RefPtr.h>

namespace WebCore {

namespace CSS {
enum class LengthUnit : uint8_t;
}

class AffineTransform;
class Color;
class FloatPoint;
class FloatRect;
class CachedImage;
class Document;
class Element;
class FilterEffect;
class GraphicsContext;
class ImageBuffer;
class Path;
class QualifiedName;
class RenderingResource;
class SVGPathByteStream;
class StyleRuleFontFace;

enum CSSPropertyID : uint16_t;
enum CSSValueID : uint16_t;
enum class StyleColorOptions : uint8_t;

namespace Style {
class ComputedStyle;
}

// G3 SV2 (P0b): what svgdom asks of the render layer. svg/ does not include rendering headers (decision O2: svgdom is
// above domtree and below render), so every SVG element -> renderer call that names a LegacyRenderSVG*/RenderSVG* class
// or a RenderObject member goes through this interface or through ElementRendererUpdate::SVG* values delivered with
// RendererHandle::elementStateDidChange(). Each operation takes the element whose renderer is meant and does what the
// guarded call it replaces does; with no render layer (the null implementation) or no renderer it takes the branch
// that the call site takes without a renderer. RenderDOMServices::svg() returns the implementation
// (rendering/svg/RenderSVGDOMUpdates.cpp).
class DOMSVGRenderLayer {
public:
    virtual ~DOMSVGRenderLayer() = default;

    // SVGMaskElement, layer based engine: `if (RenderSVGResourceMasker* m = dynamicDowncast(renderer())) { m->invalidateMask();
    // m->repaintClientsOfReferencedSVGResources(); return true; }`. False: the renderer is not a RenderSVGResourceMasker.
    virtual bool invalidateMaskResource(Element&) = 0;

    // SVGFilterPrimitiveStandardAttributes::markFilterEffectForRepaint: the (layer based or legacy) filter primitive
    // renderer's markFilterEffectForRepaint(effect). False: the renderer is neither (the caller keeps its ASSERT_NOT_REACHED).
    virtual bool markFilterEffectForRepaint(Element&, RenderingResource* effect) = 0;
    // SVGFilterPrimitiveStandardAttributes: the filter effect of a filter primitive element (feBlend, feFlood, ...), and the
    // update of an effect already built when one of the element's attributes, or an attribute of one of its children
    // (feFuncR, ...), changes. The render layer builds effects (svg/graphics/filters/SVGFilterEffectBuilder.cpp); an effect is
    // painting state, which the SVG DOM does not link: the element keeps its effect as a RenderingResource, a handle it only
    // passes back here. The setters answer whether the effect changed, and filterEffectTaintsOrigin whether the effect's
    // output is tainted (§16.3); the null layer builds no effect, so it is never asked about one.
    virtual RefPtr<RenderingResource> createFilterEffect(Element& primitive, const Vector<Ref<FilterEffect>>& inputs, const GraphicsContext& destination) = 0;
    virtual bool setFilterEffectAttribute(Element& primitive, RenderingResource& effect, const QualifiedName&) = 0;
    virtual bool setFilterEffectAttributeFromChild(Element& primitive, RenderingResource& effect, const Element& child, const QualifiedName&) = 0;
    virtual bool filterEffectTaintsOrigin(const RenderingResource& effect) = 0;

    // SVGImageElement::didAttachRenderers: an image renderer (layer based or legacy) without a cached image receives it.
    // Resolve the image only after the renderer/type/cache guards, preserving the caller's lazy read.
    virtual void setImageResourceCachedImage(Element&, const Function<RefPtr<CachedImage>()>&) = 0;

    // SVGImageElement::svgAttributeChanged for x and y: a RenderSVGImage answers UpdateRenderer; a LegacyRenderSVGImage
    // runs updateImageViewport() and answers UpdateRenderer if it changed and Unchanged if not; any other renderer (or
    // none): NotAnImage.
    enum class ImageViewportChange : uint8_t { NotAnImage, UpdateRenderer, Unchanged };
    virtual ImageViewportChange imageViewportAttributeChanged(Element&) = 0;

    // SVGGeometryElement: the shape renderer's (layer based or legacy) geometry queries. nullopt: the element has no
    // renderer (the caller's own result for that case).
    virtual std::optional<float> shapeTotalLength(const Element&) = 0;
    virtual std::optional<FloatPoint> shapePointAtLength(const Element&, float distance) = 0;
    virtual std::optional<bool> shapeIsPointInFill(const Element&, const FloatPoint&) = 0;
    virtual std::optional<bool> shapeIsPointInStroke(const Element&, const FloatPoint&) = 0;

    // Geometry and renderer facts used by SVG DOM methods. No renderer answers empty/false/nullopt.
    virtual FloatRect objectBoundingBox(const Element&) = 0;
    virtual FloatRect pathBoundingBox(const Element&) = 0;
    virtual std::optional<AffineTransform> layerBasedCTM(const Element&, const Element* stopAt, bool screenScope) = 0;
    virtual bool isHiddenContainer(const Element&) = 0;
    virtual bool isFilterPrimitive(const Element&) = 0;
    virtual void setNeedsShapeUpdate(Element&) = 0;
    virtual void transformAttributeChanged(Element&) = 0;

    // P0b (Z): SVGUseElement::getBBox: the translation the <use> container renderer applies to the bounding box (layer based:
    // RenderSVGTransformableContainer::additionalContainerTranslation(); legacy: LegacyRenderSVGTransformableContainer::
    // additionalTranslation(), which asserts a valid object bounding box). The callers assert that the renderer exists.
    virtual FloatSize useContainerTranslation(const Element&) = 0;

    // P0b (G3 Z2): svg/SVGShapePath.cpp (shapeElementPath): the path of a circle, ellipse or rect element, which is the renderer's computed CSS geometry
    // (cx, cy, r, rx, ry, x, y, width, height) read through its style. Empty for another element and without a renderer, as before.
    virtual Path styledShapePath(const Element&) = 0; // an SVG element (circle, ellipse, rect); empty for any other

    // P0b (Z): the renderer-dependent halves of SVGSVGElement (the seams SV2 left to Z), each the guarded body it replaces
    // (the renderer-type guards stay in the render layer). Without a renderer none does anything.
    enum class RootUpdate : uint8_t {
        LayerBasedViewportTransformFlags, // RenderSVGRoot: viewportContainer()->updateHasSVGTransformFlags() (updateCurrentTranslate)
        LayerBasedViewBox,                // RenderSVGRoot: the same plus setNeedsLayoutIfNeededAfterIntrinsicSizeChange(); RenderSVGViewportContainer: updateHasSVGTransformFlags()
        LegacyViewBox,                    // setNeedsTransformUpdate(); LegacyRenderSVGRoot: setNeedsLayoutIfNeededAfterIntrinsicSizeChange()
        EmbeddedSizeAttribute,            // width or height of a root embedded through a frame containing an SVG document: the view and the owner renderer need layout
        EmbeddedViewBox,                  // viewBox of such a root: the owner renderer needs layout and its content logical widths invalidated
    };
    virtual void svgRootUpdate(Element&, RootUpdate) = 0;
    // SVGSVGElement::localCoordinateSpaceTransform, CTMScope::ScreenScope of an outermost <svg>: the transform that is multiplied
    // with the view box transform (the legacy root's accumulated CSS transform with page zoom undone, or the point mapping of an
    // inner svg, minus the scroll position). Identity without a renderer.
    virtual AffineTransform screenScopeTransform(const Element&, const AffineTransform& viewBoxTransform) = 0;
    // SVGSVGElement::computeCurrentViewportSizeExcludingZoom's renderer part. UnknownRenderer: the renderer is none of the four
    // root and viewport container classes (the caller returns an empty size, as the ASSERT_NOT_REACHED branch did).
    struct RootViewportSize {
        enum class Status : uint8_t { NoRenderer, Measured, UnknownRenderer };
        Status status { Status::NoRenderer };
        FloatSize size;
    };
    virtual RootViewportSize rootViewportSizeExcludingZoom(const Element&) = 0;

    // SVGGraphicsElement::animatedLocalTransform (legacy engine): the CSS transform properties of the renderer's style.
    struct CSSTransformInfo {
        bool hasStyle { false };
        bool hasSpecifiedTransform { false };      // transform or offset-path is not none
        bool hasTranslateScaleOrRotate { false };  // translate, scale or rotate is not none
    };
    virtual CSSTransformInfo cssTransformInfo(const Element&) = 0;
    // Style::TransformResolver::computeTransform(style, TransformOperationData(transformReferenceBoxRect(), renderer)),
    // flattened with toAffineTransform().
    virtual AffineTransform cssTransform(const Element&) = 0;
    // Style::TransformResolver::computeTransformOrigin(style, transformReferenceBoxRect()).xy().
    virtual FloatPoint cssTransformOrigin(const Element&) = 0;

    // SVGFEImageElement::imageBufferForEffect: renders `target`'s renderer into a scaled image buffer of the destination
    // context (SVGRenderingContext::calculateTransformationToOutermostCoordinateSystem, repaintRectInLocalCoordinates,
    // createScaledImageBuffer, renderSubtreeToContext). `completion` runs with the buffer and its rect only when there is
    // something to render (a callback, so that dom names no ImageBuffer member: the null layer never touches the type).
    virtual void renderElementToImageBuffer(Element& target, const GraphicsContext& destination, const Function<void(RefPtr<ImageBuffer>&&, const FloatRect&)>& completion) = 0;
};

// G3 SV2 (P0b): what svgdom asks of the style layer: computed-style reads for SVG elements' DOM semantics and the
// style services the SVG DOM calls. Implemented in style/StyleSVGDOMServices.cpp, returned by DOMStyleLayer::svg().
// The style-reading operations take the style of the renderer (RendererHandle::computedStyle()) or of the element
// (Element::computedStyle()), as the call sites read it today, and are the getter and comparison they replace.
// The computed-style getters below must not run callbacks or mutate/destroy the element, renderer or style.
// The implementation keeps a CheckedRef on the style during every read; callers retain checked renderer handles.
// Returned path byte streams borrow the style and are consumed synchronously under this same rule.
// Operations taking Element& keep their original style/layout update behavior.
class DOMSVGStyleLayer {
public:
    virtual ~DOMSVGStyleLayer() = default;

    // Filter and gradient colours (feFlood, feDropShadow, feDiffuseLighting, feSpecularLighting, stop).
    virtual Color floodColorResolvingCurrentColor(const Style::ComputedStyle&) const = 0;
    virtual Color floodColorResolvingCurrentColorApplyingColorFilter(const Style::ComputedStyle&) const = 0;
    virtual float floodOpacity(const Style::ComputedStyle&) const = 0;                                  // Style::evaluate<float>(floodOpacity())
    virtual bool floodColorContainsCurrentColor(const Style::ComputedStyle&) const = 0;
    virtual Color lightingColorResolvingCurrentColorApplyingColorFilter(const Style::ComputedStyle&) const = 0;
    virtual bool lightingColorContainsCurrentColor(const Style::ComputedStyle&) const = 0;
    virtual Color stopColorIncludingOpacity(const Style::ComputedStyle&) const = 0;                    // stopColorResolvingCurrentColor() * stopOpacity()
    virtual Color visitedDependentColor(const Style::ComputedStyle&) const = 0;

    // SVGPathElement, CSS `d`: the path of style.d() (nullopt when d is not a path function), its byte stream (null
    // likewise; points into the style) and Style::path(parameters, FloatRect { }, usedZoomForLength()).
    virtual std::optional<Path> pathFromCSSD(const Style::ComputedStyle&) const = 0;
    virtual const SVGPathByteStream* pathByteStreamFromCSSD(const Style::ComputedStyle&) const = 0;

    // SVGPropertyAnimator: Style::Extractor(&element).propertyValueSerialization(id, CSS::defaultSerializationContext()).
    virtual String propertyValueSerialization(Element&, CSSPropertyID) = 0;

    // SVGPropertyTraits<Color>: Style::colorFromKeyword, the system colour resolver of the colour parser.
    virtual Color systemColorFromKeyword(CSSValueID, OptionSet<StyleColorOptions>) = 0;

    // SVGFontFaceElement::removingSteps: removes the document's CSS font face that was built from `rule`
    // (document.fontSelector().cssFontFaceSet()->lookUpByCSSConnection(rule) and remove()).
    virtual void removeFontFaceForRule(Document&, StyleRuleFontFace&) = 0;

    // SVGLengthContext (G2 Z): the length-resolution reads of the element's style. The conversion data of the element's renderer style, the root
    // style and the parent style, with the element's document as the viewport document, is Style::conversionDataForStyle(...).
    virtual CSSToLengthConversionData lengthConversionData(const Style::ComputedStyle& current, const Style::ComputedStyle* root, const Style::ComputedStyle* parent, const Element&) const = 0;
    // Style::computeNonCalcLengthDouble(value, unit, conversionData); a default constructed conversion data resolves the absolute units.
    virtual double computeNonCalcLength(double value, CSS::LengthUnit, const CSSToLengthConversionData&) const = 0;
    // style.metricsOfPrimaryFont().xHeight().value_or(0): the x-height of the primary font in CSS px.
    virtual float xHeightOfPrimaryFont(const Style::ComputedStyle&) const = 0;
    // P0b (Z): SVGElementRareData::overrideComputedStyle: the style of the element resolved without CSS animations, transitions
    // or SMIL rules (RuleMatchingBehavior::MatchAllRulesExcludingSMIL), the "base value" of the SMIL animation sandwich.
    virtual ComputedStyleHandle overrideComputedStyle(Element&, const Style::ComputedStyle* parentStyle) = 0;
};

} // namespace WebCore
