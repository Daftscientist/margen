// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "margen/margen.h"
#include "Document.h"
#include "ContainerNodeInlines.h"
#include "NodeRenderStyle.h"
#include <WebCore/SVGReferencePathProvider.h>
#include "ElementInlines.h"
#include <WebCore/G4GridPositionsResolver.h>
#include "GridArea.h"
#include "HTMLNames.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "Page.h"
#include "RenderBox.h"
#include "RenderGrid.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleCounterIncrement.h"
#include "CounterDirectives.h"
#include "StyleGridPositionSide.h"
#include "StyleGridTrackSizingDirection.h"
#include "StyleGridTemplateAreas.h"
#include "StylePrimitiveNumericTypes+Serialization.h"
#include "StyleRenderValueOverloads.h"
#include "StyleTransformResolver.h"
#include "TransformOperationData.h"
#include "TransformationMatrix.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>

using namespace WebCore;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); std::exit(1); } } while (false)

static RefPtr<Element> element(Document& document, const char* id)
{
    auto result = document.getElementById(AtomString(String::fromUTF8(id)));
    CHECK(result);
    return result;
}

static void checkZoom(Document& document)
{
    auto* box = dynamicDowncast<RenderBox>(element(document, "zoom")->renderer());
    CHECK(box);
    CHECK(box->style().usedZoom() == 2.5f);
    CHECK(Style::adjustForAbsoluteZoom(14, *box) == 6);
    CHECK(Style::adjustForAbsoluteZoom(-14, *box) == -6);
    CHECK(Style::adjustForAbsoluteZoomFactor(14, 2.5) == 6);
    CHECK(Style::adjustForAbsoluteZoomFactor(-14, 2.5) == -6);
    CHECK(Style::adjustForAbsoluteZoomFactor(14, 1) == 14);
    CHECK(Style::adjustForAbsoluteZoomFactor(-14, .5) == -28);
    CHECK(Style::adjustFloatForAbsoluteZoom(43.75f, *box) == 17.5f);
    CHECK(Style::adjustLayoutUnitForAbsoluteZoom(LayoutUnit(43.75f), *box) == LayoutUnit(17.5f));
    CHECK(Style::adjustLayoutSizeForAbsoluteZoom(LayoutSize(43.75f, 81.25f), *box) == LayoutSize(17.5f, 32.5f));
    CHECK(Style::applyZoom(17.5f, box->style()) == 43.75f);
    std::puts("G4 P10 zoom: GREEN (integer signs/rounding, fractional/layout units and renderer routing)");
}

static void checkGrid(Document& document)
{
    using Direction = Style::GridTrackSizingDirection;
    using Resolver = Style::G4GridPositionsResolver;
    auto* grid = dynamicDowncast<RenderGrid>(element(document, "grid")->renderer());
    auto* named = dynamicDowncast<RenderBox>(element(document, "named")->renderer());
    auto* negative = dynamicDowncast<RenderBox>(element(document, "negative")->renderer());
    auto* implicit = dynamicDowncast<RenderBox>(element(document, "implicit")->renderer());
    auto* sub = dynamicDowncast<RenderGrid>(element(document, "sub")->renderer());
    auto* child = dynamicDowncast<RenderBox>(element(document, "child")->renderer());
    auto* span = dynamicDowncast<RenderBox>(element(document, "span")->renderer());
    CHECK(grid && named && negative && implicit && sub && child && span);
    CHECK(Resolver::explicitGridCount(*grid, Direction::Columns) == 3);
    auto namedSpan = Resolver::resolveGridPositionsFromStyle(*grid, *named, Direction::Columns);
    CHECK(namedSpan.untranslatedStartLine() == 1 && namedSpan.untranslatedEndLine() == 3);
    auto negSpan = Resolver::resolveGridPositionsFromStyle(*grid, *negative, Direction::Columns);
    CHECK(negSpan.untranslatedStartLine() == 0 && negSpan.untranslatedEndLine() == 2);
    auto implicitSpan = Resolver::resolveGridPositionsFromStyle(*grid, *implicit, Direction::Columns);
    CHECK(implicitSpan.untranslatedStartLine() == 4 && implicitSpan.untranslatedEndLine() == 6);
    CHECK(Resolver::spanSizeForAutoPlacedItem(*span, Direction::Columns) == 2);
    CHECK(sub->isSubgrid(Direction::Columns));
    CHECK(Resolver::explicitGridCount(*sub, Direction::Columns) == 2);
    auto inherited = Resolver::resolveGridPositionsFromStyle(*sub, *child, Direction::Columns);
    CHECK(inherited.untranslatedStartLine() == 0 && inherited.untranslatedEndLine() == 2);
    CHECK(Style::GridPositionsResolver::initialPositionSide(Direction::Rows) == Style::GridPositionSide::RowStartSide);
    CHECK(Style::GridPositionsResolver::finalPositionSide(Direction::Columns) == Style::GridPositionSide::ColumnEndSide);
    auto copy = grid->style().gridTemplateAreas();
    CHECK(copy == grid->style().gridTemplateAreas());
    CHECK(copy.count(Direction::Columns) == 3 && copy.count(Direction::Rows) == 1);
    CHECK(Style::serializationForCSS(CSS::defaultSerializationContext(), grid->style(), copy) == "\"left main main\""_s);
    CHECK(copy.implicitNamedGridColumnLines.map.get(Style::CustomIdent { AtomString("main-start"_s) }) == Vector<unsigned> { 1 });
    // The common value relocation preserves counter data, not a second render-specific model.
    auto* counter = dynamicDowncast<RenderBox>(element(document, "counter")->renderer());
    CHECK(counter && counter->style().usedCounterDirectives().map.get(AtomString("p10"_s)).incrementValue == 17);
    std::puts("G4 P10 grid: GREEN (named areas, negative/implicit lines, spans, inherited subgrid, value serialization, counters)");
}

static void checkTransforms(Document& document)
{
    auto* box = dynamicDowncast<RenderBox>(element(document, "transform")->renderer());
    CHECK(box);
    // Percentages are evaluated against the supplied reference rectangle, including its nonzero origin.
    FloatRect reference(11, 13, 80, 120);
    auto origin = Style::TransformResolver::computeTransformOrigin(box->style(), reference);
    CHECK(origin.x() == 31 && origin.y() == 103);
    auto matrix = Style::TransformResolver::computeTransform(box->style(), TransformOperationData(reference));
    auto mapped = matrix.mapPoint(FloatPoint(31, 103));
    CHECK(mapped == FloatPoint(31, 103));
    CHECK(matrix.mapPoint(FloatPoint(32, 104)) == FloatPoint(33, 106));
    std::puts("G4 P10 transforms: GREEN (renderer-free operation data, nonzero reference box and percentage origin)");
}

static Document* documentForURL(const char* url)
{
    Document* result = nullptr;
    auto expected = String::fromUTF8(url);
    Page::forEachPage([&](Page& candidate) {
        if (auto* frame = candidate.localMainFrame(); frame && frame->document() && frame->document()->url().string() == expected)
            result = frame->document();
    });
    CHECK(result);
    return result;
}

static void checkNoSVGExtension(Document& document)
{
    // References to a missing id and to a non-SVG element: no geometry, and the document stays without the SVG extension
    // (whose existence other code reads as "this document has SVG").
    auto* none = dynamicDowncast<RenderBox>(element(document, "none-ref")->renderer());
    auto* plain = dynamicDowncast<RenderBox>(element(document, "plain-ref")->renderer());
    CHECK(none && plain);
    auto nonePath = none->style().offsetPath().tryReference();
    CHECK(nonePath && !nonePath->path() && nonePath->fragment() == "nowhere"_s);
    auto plainClip = plain->style().clipPath().tryReference();
    CHECK(plainClip && !plainClip->path() && plainClip->fragment() == "plain"_s);
    CHECK(!document.extension(DocumentExtensionSlot::SVG));
    std::puts("G4 P10 no-SVG references: GREEN (missing and non-SVG targets resolve to no path without creating the SVG extension)");
}

static void checkSVG(const std::function<void()>& layout, Document& document)
{
    auto* svg = static_cast<SVGReferencePathProvider*>(document.ensureExtension(DocumentExtensionSlot::SVG));
    CHECK(svg);
    auto data = svg->resolveReferencePath("#%70ath"_s, document);
    CHECK(data && data->length() == 173);
    auto fragmentFor = [&](const String& iri) {
        return Style::referencePathFragment(iri, document.encodingParseURL(iri), document.url());
    };
    CHECK(fragmentFor(emptyString()).isEmpty());
    CHECK(fragmentFor("#%70ath"_s) == "path"_s);
    CHECK(fragmentFor("http://app.test/g4-p10#%70ath"_s) == "path"_s);
    CHECK(fragmentFor("http://app.test/g4-p10?different#path"_s).isEmpty());
    CHECK(fragmentFor("http://elsewhere.test/remote.svg#path"_s).isEmpty());
    auto* moving = dynamicDowncast<RenderBox>(element(document, "moving")->renderer());
    auto* missing = dynamicDowncast<RenderBox>(element(document, "missing")->renderer());
    auto* remote = dynamicDowncast<RenderBox>(element(document, "remote")->renderer());
    CHECK(moving && missing && remote);
    auto copied = Style::transformOperationData(FloatRect(7, 11, 37, 43), moving);
    CHECK(copied.boundingBox == FloatRect(7, 11, 37, 43) && copied.motionPathData && !copied.isSVGRenderer);
    auto absent = Style::transformOperationData(FloatRect(7, 11, 37, 43), nullptr);
    CHECK(!absent.motionPathData && !absent.isSVGRenderer);
    auto svgInputs = Style::transformOperationData(FloatRect(7, 11, 37, 43), element(document, "path")->renderer());
    CHECK(svgInputs.isSVGRenderer && !svgInputs.motionPathData);

    auto path = moving->style().offsetPath().tryReference();
    CHECK(path && path->fragment() == "path"_s && path->path() && path->path()->length() == 173);
    auto clip = moving->style().clipPath().tryReference();
    CHECK(clip && clip->path() && clip->path()->length() == 173);
    auto missingPath = missing->style().offsetPath().tryReference();
    auto remotePath = remote->style().offsetPath().tryReference();
    CHECK(missingPath && !missingPath->path() && missingPath->fragment() == "later"_s);
    CHECK(remotePath && !remotePath->path() && remotePath->fragment().isEmpty());
    auto matrix = Style::TransformResolver::computeTransform(moving->style(), TransformOperationData(FloatRect(0, 0, 10, 10)));
    CHECK(std::abs(matrix.m41() - 47) < .01 && std::abs(matrix.m42()) < .01);
    // Inserting a formerly missing reference then invalidating style must resolve through the same neutral operation.
    // (The style attribute change forces the restyle; an id change alone does not restyle the referencing element, as before.)
    element(document, "path")->setAttribute(HTMLNames::idAttr, AtomString("later"_s));
    element(document, "missing")->setAttribute(HTMLNames::styleAttr, AtomString("offset-path:url(#later);offset-distance:23px"_s));
    layout();
    missingPath = missing->style().offsetPath().tryReference();
    CHECK(missingPath && missingPath->path() && missingPath->path()->length() == 173);
    std::puts("G4 P10 SVG: GREEN (decoded local URL, copied geometry, clip/motion paths, remote/missing references and re-resolution)");
}

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    auto page = engine->createPage("g4-p10", 640, 480);
    CHECK(page && page->loadHTML(R"HTML(<!doctype html><style>
      body { margin:0 }
      #zoom { zoom:2.5; width:17px; height:19px }
      #grid { display:grid; grid-template-columns:31px 47px 59px; grid-template-areas:"left main main"; grid-auto-columns:11px }
      #named { grid-area:main }
      #negative { grid-column:-4 / -2 }
      #implicit { grid-column:5 / span 2 }
      #sub { display:grid; grid-column:2 / 4; grid-template-columns:subgrid }
      #child { grid-column:main-start / main-end }
      #span { grid-column:auto / span 2 }
      #transform { width:80px; height:120px; transform-origin:25% 75%; transform:scale(2,3) }
      #moving { width:10px; height:10px; offset-path:url(#%70ath); clip-path:url(#path); offset-distance:47px; offset-rotate:0deg; offset-anchor:0 0; transform-origin:0 0 }
      #missing { offset-path:url(#later) }
      #remote { offset-path:url(http://elsewhere.test/remote.svg#path) }
      #counter { counter-increment:p10 17 }
    </style><div id="zoom"></div><div id="grid"><div id="named"></div><div id="negative"></div><div id="implicit"></div><div id="sub"><div id="child"></div></div><div id="span"></div></div>
    <div id="transform"></div><svg width="200" height="20"><path id="path" d="M0 0H173"/></svg>
    <div id="moving"></div><div id="missing"></div><div id="remote"></div><div id="counter"></div>)HTML", "http://app.test/g4-p10"));
    page->layout();
    auto noSVGPage = engine->createPage("g4-p10-nosvg", 320, 240);
    CHECK(noSVGPage && noSVGPage->loadHTML(R"HTML(<!doctype html><style>
      #none-ref { width:10px; height:10px; offset-path:url(#nowhere) }
      #plain-ref { width:10px; height:10px; clip-path:url(#plain) }
    </style><div id="plain"></div><div id="none-ref"></div><div id="plain-ref"></div>)HTML", "http://app.test/g4-p10-nosvg"));
    noSVGPage->layout();
    checkNoSVGExtension(*documentForURL("http://app.test/g4-p10-nosvg"));

    Document* document = documentForURL("http://app.test/g4-p10");
    checkZoom(*document);
    checkGrid(*document);
    checkTransforms(*document);
    checkSVG([&] { page->layout(); }, *document);
    std::puts("G4 P10 plumbing: GREEN");
    return 0;
}
