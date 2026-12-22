// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "margen/margen.h"
#include "ComputedStyleSerializer.h"
#include "ContainerNodeInlines.h"
#include "RenderElement.h"
#include "CSSComputedStyleDeclaration.h"
#include "CSSSerializationContext.h"
#include "CSSValuePool.h"
#include "Document.h"
#include "ElementInlines.h"
#include "HTMLNames.h"
#include "MutableStyleProperties.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "Page.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "PseudoElementIdentifier.h"
#include "StyleUsedValueExtractor.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)
using namespace WebCore;
using StyleCompose::StyleUsedValueExtractor;
using Style::ExtractorState;

static void expect(const WTF::String& actual, ASCIILiteral expected)
{
    if (actual != expected) {
        std::fprintf(stderr, "FAIL value: [%s], expected [%s]\n", actual.utf8().data(), expected.characters());
        std::exit(1);
    }
}

static Ref<Element> element(Document& document, ASCIILiteral id)
{
    RefPtr result = document.getElementById(AtomString(id));
    CHECK(result);
    return result.releaseNonNull();
}

static WTF::String used(Element& element, CSSPropertyID property)
{
    // Exercise the G3 DOM CSSOM bridge, not merely the new class directly.
    return CSSComputedStyleDeclaration::create(element, CSSComputedStyleDeclaration::AllowVisited::No)->getPropertyValue(property);
}

static WTF::String computed(Element& element, CSSPropertyID property)
{
    CHECK(element.computedStyle());
    return Style::ComputedStyleSerializer::propertyValueSerialization(*element.computedStyle(), property, CSS::defaultSerializationContext(), CSSValuePool::singleton());
}

static void checkRendererFree()
{
    // No Element, Document, Page or renderer is needed by this callable root.
    auto style = Style::ComputedStyle::create();
    style.setOpacity(Style::Opacity { 0.375f });
    auto& pool = CSSValuePool::singleton();
    auto& context = CSS::defaultSerializationContext();
    expect(Style::ComputedStyleSerializer::propertyValueSerialization(style, CSSPropertyOpacity, context, pool), "0.375"_s);
    expect(Style::ComputedStyleSerializer::propertyValueSerialization(style, CSSPropertyWidth, context, pool), "auto"_s);
    expect(Style::ComputedStyleSerializer::propertyValueSerialization(style, CSSPropertyMinWidth, context, pool), "auto"_s);
    auto value = Style::ComputedStyleSerializer::propertyValue(style, CSSPropertyOpacity, pool);
    CHECK(value);
    expect(value->cssText(context), "0.375"_s);
    std::puts("G4 P5 renderer-free: GREEN");
}

static void checkBoxes(Document& document)
{
    auto box = element(document, "box"_s);
    expect(computed(box, CSSPropertyWidth), "37%"_s);
    expect(computed(box, CSSPropertyMinWidth), "auto"_s);
    expect(used(box, CSSPropertyMinWidth), "0px"_s);
    expect(used(box, CSSPropertyWidth), "148px"_s);
    expect(used(box, CSSPropertyInlineSize), "148px"_s);
    expect(used(box, CSSPropertyMarginInlineStart), "28px"_s);
    expect(computed(box, CSSPropertyMarginLeft), "7%"_s);
    expect(used(box, CSSPropertyMarginLeft), "28px"_s);
    expect(used(box, CSSPropertyMarginRight), "44px"_s);
    expect(used(box, CSSPropertyPaddingTop), "12px"_s);
    expect(used(box, CSSPropertyMargin), "13px 44px 17px 28px"_s);
    expect(used(box, CSSPropertyGap), "19px 23px"_s);
    expect(computed(box, CSSPropertyGap), "19px 23px"_s);
    expect(computed(box, CSSPropertyMargin), "13px 11% 17px 7%"_s);
    // Both entry points consume the same geometry snapshots.
    auto value = StyleUsedValueExtractor(box.ptr()).propertyValue(CSSPropertyWidth);
    CHECK(value);
    expect(value->cssText(CSS::defaultSerializationContext()), "148px"_s);
    Ref<CSSStyleDeclaration> declaration = CSSComputedStyleDeclaration::create(box, CSSComputedStyleDeclaration::AllowVisited::No);
    CHECK(declaration->cssText().isEmpty());
    CHECK(StyleUsedValueExtractor(box.ptr()).copyProperties()->asText(CSS::defaultSerializationContext()).contains("width: 148px"_s));
    expect(Style::ComputedStyleSerializer::customPropertyValueSerialization(*box->computedStyle(), AtomString("--p5"_s), CSS::defaultSerializationContext()), "41px"_s);
    auto custom = Style::ComputedStyleSerializer::customPropertyValue(*box->computedStyle(), AtomString("--p5"_s), CSSValuePool::singleton());
    CHECK(custom);
    expect(custom->cssText(CSS::defaultSerializationContext()), "41px"_s);
    expect(StyleUsedValueExtractor(box.ptr()).customPropertyValueSerialization(AtomString("--p5"_s), CSS::defaultSerializationContext()), "41px"_s);
    auto trim = element(document, "trimchild"_s);
    expect(computed(trim, CSSPropertyMarginTop), "31px"_s);
    expect(used(trim, CSSPropertyMarginTop), "0px"_s);
    expect(used(trim, CSSPropertyMarginBottom), "0px"_s);
    auto position = element(document, "position"_s);
    expect(computed(position, CSSPropertyLeft), "17%"_s);
    expect(used(position, CSSPropertyLeft), "68px"_s);
    std::puts("G4 P5 boxes: GREEN (percentages, shorthand/cssText, padding, margin-trim, inset)");
}

static void checkGrid(Document& document)
{
    auto grid = element(document, "grid"_s);
    expect(computed(grid, CSSPropertyGridTemplateColumns), "repeat(2, 37px)"_s);
    expect(used(grid, CSSPropertyGridTemplateColumns), "37px 37px"_s);
    expect(used(grid, CSSPropertyGridTemplateRows), "29px 43px"_s);
    auto subgrid = element(document, "subgrid"_s);
    expect(computed(subgrid, CSSPropertyGridTemplateColumns), "subgrid [local]"_s);
    expect(used(subgrid, CSSPropertyGridTemplateColumns), "subgrid [local] [] []"_s);
    std::puts("G4 P5 grid: GREEN (used tracks, repeat, subgrid)");
}

static void checkTransformsAndSVG(Document& document)
{
    auto transform = element(document, "transform"_s);
    expect(used(transform, CSSPropertyTransform), "matrix(1, 0, 0, 1, 37, 13)"_s);
    CHECK(computed(transform, CSSPropertyTransform).contains("25%"_s));
    expect(used(transform, CSSPropertyTransformOrigin), "37px 15px"_s);
    expect(computed(transform, CSSPropertyTransformOrigin), "25% 50%"_s);
    auto zoom = element(document, "zoom"_s);
    expect(used(zoom, CSSPropertyWidth), "148px"_s);
    expect(used(zoom, CSSPropertyTransform), "matrix(1, 0, 0, 1, 37, 13)"_s);
    auto vertical = element(document, "vertical"_s);
    expect(used(vertical, CSSPropertyInlineSize), "83px"_s);
    expect(used(vertical, CSSPropertyBlockSize), "37px"_s);
    auto inlineElement = element(document, "inline"_s);
    expect(computed(inlineElement, CSSPropertyRotate), "37deg"_s);
    expect(used(inlineElement, CSSPropertyRotate), "none"_s);
    auto rect = element(document, "rect"_s);
    expect(computed(rect, CSSPropertyWidth), "37%"_s);
    expect(used(rect, CSSPropertyWidth), "74px"_s);
    expect(used(rect, CSSPropertyHeight), "0px"_s);
    auto animated = element(document, "animated"_s);
    expect(used(animated, CSSPropertyOpacity), "0.375"_s);
    expect(used(animated, CSSPropertyWidth), "83px"_s);
    std::puts("G4 P5 transforms/SVG/animation: GREEN");
}

static void checkUpdatePolicy(Document& document)
{
    auto host = element(document, "host"_s);
    auto box = element(document, "box"_s);
    host->setAttribute(HTMLNames::styleAttr, AtomString("width:600px"_s));
    // No explicit layout: CSSOM must perform the original update/layout sequence.
    expect(used(box, CSSPropertyWidth), "222px"_s);
    expect(used(box, CSSPropertyMarginLeft), "42px"_s);
    expect(computed(box, CSSPropertyWidth), "37%"_s);
    std::puts("G4 P5 update policy: GREEN");
}

static WTF::String usedInStyle(Element& element, CSSPropertyID property, const RenderElement* renderer, ExtractorState::PropertyValueType type, const std::optional<Style::PseudoElementIdentifier>& pseudo = std::nullopt)
{
    return StyleUsedValueExtractor(&element, false, pseudo).propertyValueSerializationInStyle(*element.computedStyle(), property, CSS::defaultSerializationContext(), CSSValuePool::singleton(), renderer, type);
}

static void checkLogicalShorthands(Document& document)
{
    // collect() must resolve the direction-aware longhands to the used physical ones: the computed margin-inline is 7% 11%.
    auto box = element(document, "box"_s);
    expect(computed(box, CSSPropertyMarginInline), "7% 11%"_s);
    expect(used(box, CSSPropertyMarginInline), "28px 44px"_s);
    auto position = element(document, "position"_s);
    expect(computed(position, CSSPropertyInsetInline), "17% auto"_s);
    expect(used(position, CSSPropertyInsetInline), "68px 323px"_s);
    std::puts("G4 P5 logical shorthands: GREEN (margin-inline, inset-inline collect through used longhands)");
}

static void checkFillLayers(Document& document)
{
    auto bg = element(document, "bgbox"_s);
    auto before = std::optional<Style::PseudoElementIdentifier> { Style::PseudoElementIdentifier { PseudoElementType::Before } };
    auto resolved = ExtractorState::PropertyValueType::Resolved;
    expect(used(bg, CSSPropertyBackground), "rgb(11, 22, 33) none repeat scroll 0% 0% / auto padding-box border-box"_s);
    expect(used(bg, CSSPropertyMask), "linear-gradient(rgb(1, 2, 3), rgb(4, 5, 6)) 0% 0% / auto repeat border-box border-box add match-source"_s);
    // No pseudo-element: the layers are sampled from the element style.
    expect(usedInStyle(bg, CSSPropertyMask, nullptr, resolved), "linear-gradient(rgb(1, 2, 3), rgb(4, 5, 6)) 0% 0% / auto repeat border-box border-box add match-source"_s);
    // A ::before that does not exist is an explicitly absent style: zero mask layers (none), although the style handed in has one. The
    // background shorthand still reads the style handed in for its colour; only layer sampling consults the (absent) pseudo style.
    expect(usedInStyle(bg, CSSPropertyMask, nullptr, resolved, before), "none"_s);
    // background/mask are not accelerated properties, so the animatedStyle() branch of the sampling is not reachable from here (checked below).
    CHECK(!CSSProperty::animationIsAccelerated(CSSPropertyBackground, bg->document().settings()));
    CHECK(!CSSProperty::animationIsAccelerated(CSSPropertyMask, bg->document().settings()));
    std::puts("G4 P5 fill layers: GREEN (background/mask sampling, explicitly absent pseudo style)");
}

static void checkNoRendererAndPseudo(Document& document)
{
    auto hidden = element(document, "hidden"_s);
    CHECK(!hidden->renderer());
    expect(computed(hidden, CSSPropertyWidth), "37%"_s);
    expect(used(hidden, CSSPropertyWidth), "37%"_s);
    expect(used(hidden, CSSPropertyTransform), "none"_s);
    expect(computed(hidden, CSSPropertyTransform), "translate(53px, 19px)"_s);
    // The Computed value type with no renderer (KeyframeEffect::getKeyframes, WebAnimation::commitStyles) keeps the transform list.
    expect(usedInStyle(hidden, CSSPropertyTransform, nullptr, ExtractorState::PropertyValueType::Computed), "translate(53px, 19px)"_s);
    expect(usedInStyle(hidden, CSSPropertyTransform, nullptr, ExtractorState::PropertyValueType::Resolved), "none"_s);

    auto pbox = element(document, "pbox"_s);
    auto before = std::optional<Style::PseudoElementIdentifier> { Style::PseudoElementIdentifier { PseudoElementType::Before } };
    auto width = StyleUsedValueExtractor(pbox.ptr(), false, before).propertyValue(CSSPropertyWidth);
    CHECK(width);
    expect(width->cssText(CSS::defaultSerializationContext()), "111px"_s);
    std::puts("G4 P5 no renderer / pseudo: GREEN (display:none, Computed transform list, ::before renderer)");
}

static void checkShorthandSerializerEntry(Document& document)
{
    // PR62 L3: only the renderer-free overload sends gap/grid-area/grid-column/grid-row/grid-template through ShorthandSerializer. The
    // ...InStyle entry keeps the generated serialization, which differs for grid-template (it appends the areas and uses used tracks).
    auto grid = element(document, "gtemplate"_s);
    expect(computed(grid, CSSPropertyGridTemplate), "37px 29px / repeat(2, 41px)"_s);
    expect(usedInStyle(grid, CSSPropertyGridTemplate, nullptr, ExtractorState::PropertyValueType::Computed), "37px 29px / repeat(2, 41px) / none"_s);
    expect(usedInStyle(grid, CSSPropertyGridTemplate, grid->renderer(), ExtractorState::PropertyValueType::Resolved), "37px 29px / 41px 41px / none"_s);
    std::puts("G4 P5 ShorthandSerializer entry: GREEN (grid-template through the InStyle entry)");
}

static void checkRoots(Document& implicitRoot, Document& explicitRoot)
{
    // body direction/writing-mode propagate to the viewport, not to the root element's resolved value.
    auto* rootA = implicitRoot.documentElement();
    CHECK(rootA);
    expect(used(*rootA, CSSPropertyDirection), "ltr"_s);
    expect(used(*rootA, CSSPropertyWritingMode), "horizontal-tb"_s);
    auto bodyA = element(implicitRoot, "body"_s);
    expect(used(bodyA, CSSPropertyDirection), "rtl"_s);
    expect(used(bodyA, CSSPropertyWritingMode), "vertical-rl"_s);
    auto* rootB = explicitRoot.documentElement();
    CHECK(rootB);
    expect(used(*rootB, CSSPropertyDirection), "rtl"_s);
    expect(used(*rootB, CSSPropertyWritingMode), "vertical-lr"_s);
    std::puts("G4 P5 root propagation: GREEN (direction, writing-mode)");
}

static RefPtr<Document> documentFor(ASCIILiteral url)
{
    RefPtr<Document> document;
    Page::forEachPage([&](Page& candidate) {
        auto* frame = candidate.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == url)
            document = frame->document();
    });
    return document;
}

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    checkRendererFree();
    auto page = engine->createPage("g4-p5", 800, 600);
    CHECK(page);
    CHECK(page->loadHTML(R"HTML(<!doctype html><style>
      body { margin:0 }
      #host { width:400px; position:relative }
      #box { --p5:41px; width:37%; height:30px; margin:13px 11% 17px 7%; padding-top:3%; gap:19px 23px }
      #position { position:absolute; left:17%; width:9px; height:7px }
      #trim { display:flex; flex-direction:column; margin-trim:block; width:100px }
      #trimchild { height:11px; margin-top:31px; margin-bottom:47px }
      #grid { display:grid; grid-template-columns:repeat(2,37px); grid-template-rows:29px 43px }
      #subgrid { display:grid; grid-column:span 2; grid-template-columns:subgrid [local] }
      #transform { width:148px; height:30px; transform:translate(25%,13px); transform-origin:25% 50% }
      #zoom { zoom:2; width:148px; height:30px; transform:translate(25%,13px) }
      #vertical { writing-mode:vertical-rl; width:37px; height:83px }
      #inline { rotate:37deg }
      @keyframes pulse { from { opacity:.25; width:61px } to { opacity:.5; width:105px } }
      #bgbox { height:9px; background:rgb(11,22,33); mask:linear-gradient(rgb(1,2,3), rgb(4,5,6)) }
      #hidden { display:none; width:37%; transform:translate(53px,19px) }
      #pbox { width:300px; height:20px }
      #pbox::before { content:""; display:block; width:37%; height:11px }
      #garea { display:grid; grid-area:2 / 3 / span 4 / 5; width:50px }
      #gtemplate { display:grid; grid-template:37px 29px / repeat(2, 41px) }
      #animated { animation:pulse 2s linear -1s paused both; height:9px }
    </style><div id="host"><div id="box"></div><div id="position"></div></div>
    <div id="trim"><div id="trimchild"></div></div>
    <div id="bgbox"></div><div id="hidden"></div><div id="pbox"></div><div id="garea"></div><div id="gtemplate"></div>
    <div id="grid"><div id="subgrid"></div></div><div id="transform"></div><div id="animated"></div><span id="inline">inline</span><div id="zoom"></div><div id="vertical"></div>
    <svg width="200" height="100"><rect id="rect" style="width:37%;height:auto"/></svg>)HTML", "http://app.test/g4-p5"));
    page->layout();
    auto document = documentFor("http://app.test/g4-p5"_s);
    CHECK(document);
    checkBoxes(*document);
    checkGrid(*document);
    checkTransformsAndSVG(*document);
    checkLogicalShorthands(*document);
    checkFillLayers(*document);
    checkNoRendererAndPseudo(*document);
    checkShorthandSerializerEntry(*document);
    checkUpdatePolicy(*document);
    auto implicitPage = engine->createPage("g4-p5-root-implicit", 800, 600);
    CHECK(implicitPage);
    CHECK(implicitPage->loadHTML(R"HTML(<!doctype html><style>body { direction:rtl; writing-mode:vertical-rl; margin:0 }</style><body id="body">x</body>)HTML", "http://app.test/g4-p5-root-implicit"));
    implicitPage->layout();
    auto explicitPage = engine->createPage("g4-p5-root-explicit", 800, 600);
    CHECK(explicitPage);
    CHECK(explicitPage->loadHTML(R"HTML(<!doctype html><style>html { direction:rtl; writing-mode:vertical-lr }</style><body>x</body>)HTML", "http://app.test/g4-p5-root-explicit"));
    explicitPage->layout();
    auto implicitRoot = documentFor("http://app.test/g4-p5-root-implicit"_s);
    auto explicitRoot = documentFor("http://app.test/g4-p5-root-explicit"_s);
    CHECK(implicitRoot);
    CHECK(explicitRoot);
    checkRoots(*implicitRoot, *explicitRoot);
    std::puts("G4 P5 plumbing: GREEN");
}
