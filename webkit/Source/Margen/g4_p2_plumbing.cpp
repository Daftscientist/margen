// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// G4 P2 contract checks: the length-resolution contexts (viewport units, container units, renderer styles) and the
// media / container / if() query evaluations take their render-tree facts from Style::QueryFactsServices, and the
// integrated engine's results are unchanged.
//
// Every "switch" check decorates the installed services, feeds the lower code a value the live box tree would never
// give (distinctive sizes, a missing renderer, a different zoom), and requires the effect on the resulting boxes: a
// lower TU that still reads the render tree ignores the decorator and the check fails. The parity checks pin the live
// answers (the same numbers the old inline reads produced) with no decorator installed.
#include "config.h"
#include "margen/margen.h"
#include "CSSToLengthConversionData.h"
#include "ContainerNodeInlines.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ElementInlines.h"
#include "HTMLNames.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "NodeRenderStyle.h"
#include "Page.h"
#include "RenderBox.h"
#include "RenderBoxInlines.h"
#include "RenderLayerCompositor.h"
#include "RenderView.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleEnvironment.h"
#include "StyleLengthResolution.h"
#include "StyleResolutionContexts.h"
#include "StyleResolver.h"
#include <cstdio>
#include <cstdlib>
#include <wtf/Function.h>
#include <wtf/text/MakeString.h>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #condition); std::exit(1); } } while (false)
using namespace WebCore;

namespace {

Document* documentForURL(const char* url)
{
    Document* result = nullptr;
    Page::forEachPage([&](Page& page) {
        auto* frame = page.localMainFrame();
        if (frame && frame->document() && frame->document()->url().string() == WTF::String::fromUTF8(url))
            result = frame->document();
    });
    return result;
}

RefPtr<Element> element(Document& document, const char* id)
{
    return document.getElementById(AtomString(WTF::String::fromUTF8(id)));
}

struct Loaded {
    std::unique_ptr<Margen::Page> page;
    RefPtr<Document> document;
};

Loaded load(Margen::Engine& engine, const char* name, const WTF::String& html, int width = 400, int height = 300)
{
    Loaded loaded;
    loaded.page = engine.createPage(name, width, height);
    CHECK(loaded.page);
    auto url = std::string("http://app.test/") + name;
    auto utf8 = html.utf8();
    CHECK(loaded.page->loadHTML(utf8.data(), url.c_str()));
    loaded.page->layout();
    loaded.document = documentForURL(url.c_str());
    CHECK(loaded.document);
    return loaded;
}

Loaded load(Margen::Engine& engine, const char* name, const char* html, int width = 400, int height = 300)
{
    return load(engine, name, WTF::String::fromUTF8(html), width, height);
}

RenderBox& box(Document& document, const char* id)
{
    auto found = element(document, id);
    CHECK(found);
    auto* renderBox = dynamicDowncast<RenderBox>(found->renderer());
    CHECK(renderBox);
    return *renderBox;
}

int widthOf(Document& document, const char* id) { return box(document, id).borderBoxRect().width().toInt(); }
int heightOf(Document& document, const char* id) { return box(document, id).borderBoxRect().height().toInt(); }
int leftOf(Document& document, const char* id) { return static_cast<int>(box(document, id).localToAbsolute().x()); }

// Decorates the installed services. Counts every call and optionally replaces what the lower code is told.
class DecoratingServices final : public Style::QueryFactsServices {
public:
    explicit DecoratingServices(const Style::QueryFactsServices& inner)
        : m_inner(inner)
    {
    }

    Style::StyleViewportInputs viewportInputs(const Document& document) const final
    {
        ++viewportCalls;
        auto inputs = m_inner.viewportInputs(document);
        if (editViewport)
            editViewport(inputs);
        return inputs;
    }

    Style::ContainerQueryFacts containerFacts(const Element& element) const final
    {
        ++containerCalls;
        auto facts = m_inner.containerFacts(element);
        if (editContainer)
            editContainer(element, facts);
        return facts;
    }

    Style::QueryBoxStyles boxStyles(const Element& element) const final
    {
        ++boxStylesCalls;
        auto styles = m_inner.boxStyles(element);
        if (editBoxStyles)
            editBoxStyles(element, styles);
        return styles;
    }

    bool canRender3DTransforms(const Document& document) const final
    {
        ++canRender3DCalls;
        return can3D ? *can3D : m_inner.canRender3DTransforms(document);
    }

    std::optional<double> evaluateAnchor(Style::BuilderState& state, std::optional<Style::ScopedName> name, Variant<CSSValueID, double> side) const final
    {
        ++anchorCalls;
        if (anchorResult)
            return *anchorResult;
        return m_inner.evaluateAnchor(state, WTF::move(name), WTF::move(side));
    }

    std::optional<double> evaluateAnchorSize(Style::BuilderState& state, std::optional<Style::ScopedName> name, std::optional<Style::AnchorSizeDimension> dimension) const final
    {
        ++anchorSizeCalls;
        return m_inner.evaluateAnchorSize(state, WTF::move(name), dimension);
    }

    mutable unsigned viewportCalls { 0 };
    mutable unsigned containerCalls { 0 };
    mutable unsigned boxStylesCalls { 0 };
    mutable unsigned canRender3DCalls { 0 };
    mutable unsigned anchorCalls { 0 };
    mutable unsigned anchorSizeCalls { 0 };
    Function<void(Style::StyleViewportInputs&)> editViewport;
    Function<void(const Element&, Style::ContainerQueryFacts&)> editContainer;
    Function<void(const Element&, Style::QueryBoxStyles&)> editBoxStyles;
    std::optional<bool> can3D;
    std::optional<double> anchorResult;

private:
    const Style::QueryFactsServices& m_inner;
};

// Installs a decorator for the scope of one check and restores the previous services.
class ScopedDecorator {
public:
    ScopedDecorator()
        : m_decorator(Style::queryFactsServices())
        , m_previous(Style::setQueryFactsServices(&m_decorator))
    {
        CHECK(m_previous); // the engine installed the integrated services, not the detached default
    }
    ~ScopedDecorator() { Style::setQueryFactsServices(m_previous); }
    DecoratingServices& get() { return m_decorator; }

private:
    DecoratingServices m_decorator;
    const Style::QueryFactsServices* m_previous;
};

bool isId(const Element& element, const char* id)
{
    return element.getIdAttribute() == AtomString(WTF::String::fromUTF8(id));
}

// The facts of a box container that answers every size query: the base every scenario edits.
Style::ContainerQueryFacts answeringContainer(LayoutSize size)
{
    Style::ContainerQueryFacts facts;
    facts.hasRenderer = true;
    facts.hasParent = true;
    facts.hasEligibleContainmentForSizeQuery = true;
    facts.contentBoxSize = size;
    facts.contentBoxLogicalWidth = size.width();
    facts.contentBoxLogicalHeight = size.height();
    facts.writingMode = WritingMode { };
    facts.absoluteZoom = 1;
    return facts;
}

// ---------------------------------------------------------------------------------------------------------------

void checkLiveFacts(Margen::Engine& engine)
{
    auto loaded = load(engine, "g4-p2-live", "<!doctype html><body style='margin:0'>"
        "<div id=sized style='container-type:size;width:300px;height:200px;padding:7px;border:3px solid'></div>"
        "<span id=inline style='container-type:inline-size'>t</span>"
        "<div id=none style='display:none'></div>"
        "<div id=zero style='container-type:size;width:0;height:0'></div>"
        "<div id=zoomed style='container-type:size;width:100px;height:60px;zoom:2'></div></body>");
    auto& document = *loaded.document;
    auto& services = Style::queryFactsServices();

    // The view facts are P1's producer's (one producer), and the page zoom is the one the render view applies.
    auto viewport = services.viewportInputs(document);
    CHECK(viewport.hasActiveRenderView && renderViewOf(document));
    CHECK(viewport.defaultViewportSize && *viewport.defaultViewportSize == renderViewOf(document)->sizeForCSSDefaultViewportUnits());
    CHECK(viewport.smallViewportSize && *viewport.smallViewportSize == renderViewOf(document)->sizeForCSSSmallViewportUnits());
    CHECK(viewport.pageZoomFactor == renderViewOf(document)->pageZoomFactor());
    CHECK(viewport.renderViewStyle == &renderViewOf(document)->style());

    // A laid-out box: content box (padding and border excluded), parent, eligible containment, writing mode, zoom.
    auto& sized = box(document, "sized");
    auto facts = services.containerFacts(*element(document, "sized"));
    CHECK(facts.hasRenderer && facts.hasParent && facts.hasEligibleContainmentForSizeQuery);
    CHECK(facts.contentBoxSize && *facts.contentBoxSize == sized.contentBoxSize());
    CHECK(facts.contentBoxSize->width().toInt() == 300 && facts.contentBoxSize->height().toInt() == 200);
    CHECK(facts.contentBoxLogicalWidth && *facts.contentBoxLogicalWidth == sized.contentBoxLogicalWidth());
    CHECK(facts.contentBoxLogicalHeight && *facts.contentBoxLogicalHeight == sized.contentBoxLogicalHeight());
    CHECK(facts.writingMode && *facts.writingMode == sized.writingMode());
    CHECK(facts.absoluteZoom == 1);

    // A laid-out zero-sized box is a box with a present size of zero, not an absent one.
    auto zero = services.containerFacts(*element(document, "zero"));
    CHECK(zero.hasRenderer && zero.contentBoxSize && zero.contentBoxSize->isZero());
    CHECK(zero.hasEligibleContainmentForSizeQuery);

    // An inline box has a renderer but no content box: the size features are Unknown for it.
    auto inlineFacts = services.containerFacts(*element(document, "inline"));
    CHECK(element(document, "inline")->renderer() && !is<RenderBox>(element(document, "inline")->renderer()));
    CHECK(inlineFacts.hasRenderer && !inlineFacts.contentBoxSize && !inlineFacts.contentBoxLogicalWidth && !inlineFacts.hasParent);
    CHECK(inlineFacts.writingMode);

    // No renderer at all (display:none) is a third distinct state.
    CHECK(!element(document, "none")->renderer());
    auto none = services.containerFacts(*element(document, "none"));
    CHECK(!none.hasRenderer && !none.contentBoxSize && !none.writingMode);

    // The zoom of the box's own style.
    auto zoomed = services.containerFacts(*element(document, "zoomed"));
    CHECK(zoomed.absoluteZoom == box(document, "zoomed").style().usedZoom());
    CHECK(zoomed.absoluteZoom == 2);

    // Renderer styles: the box's own and its parent renderer's.
    auto styles = services.boxStyles(*element(document, "sized"));
    CHECK(styles.style == &sized.style());
    CHECK(styles.parentStyle == &sized.parent()->style());
    auto noneStyles = services.boxStyles(*element(document, "none"));
    CHECK(!noneStyles.style && !noneStyles.parentStyle);
    auto rootStyles = services.boxStyles(*document.documentElement());
    CHECK(rootStyles.style == &document.documentElement()->renderer()->style());

    // The compositor fact is the compositor's.
    CHECK(services.canRender3DTransforms(document) == renderViewOf(document)->compositor().canRender3DTransforms());
    std::puts("G4 P2 live services: GREEN (view, container, renderer-style and compositor facts)");
}

void checkDetachedDefault(Margen::Engine& engine)
{
    auto loaded = load(engine, "g4-p2-detached", "<!doctype html><body style='margin:0'><div id=box style='container-type:size;width:50px;height:10px'></div></body>");
    auto& document = *loaded.document;
    CHECK(renderViewOf(document));

    auto* live = Style::setQueryFactsServices(nullptr);
    CHECK(live);
    auto& detached = Style::queryFactsServices();
    CHECK(&detached != live);

    // Real absence semantics, even over a document that has a render tree: no view, no box, no styles.
    auto viewport = detached.viewportInputs(document);
    CHECK(!viewport.hasActiveRenderView && !viewport.defaultViewportSize && !viewport.dynamicViewportSize);
    auto facts = detached.containerFacts(*element(document, "box"));
    CHECK(!facts.hasRenderer && !facts.hasParent && !facts.contentBoxSize);
    auto styles = detached.boxStyles(*element(document, "box"));
    CHECK(!styles.style && !styles.parentStyle);
    CHECK(!detached.canRender3DTransforms(document));

    // The lower contexts consult only the services: with the detached ones, the conversion data of a living box has
    // no view (viewport units resolve to zero, as with no render view), and a box context cannot be created.
    auto& rootStyle = *document.documentElement()->renderStyle();
    auto data = Style::conversionDataForStyle(rootStyle, &rootStyle, &rootStyle, &document);
    CHECK(data.context() && !data.context()->hasRenderView());
    CHECK(Style::computeNonCalcLengthDouble(10, CSS::LengthUnit::Vw, data) == 0);
    CHECK(Style::computeNonCalcLengthDouble(10, CSS::LengthUnit::Vmin, data) == 0);
    CHECK(!Style::tryCreateConversionDataForNonStyleBuildingResolution(*element(document, "box")));
    Style::setQueryFactsServices(live);
    CHECK(&Style::queryFactsServices() == live);
    CHECK(Style::tryCreateConversionDataForNonStyleBuildingResolution(*element(document, "box")));
    std::puts("G4 P2 detached default: GREEN (no view, no box, no styles; lower contexts follow)");
}

void checkViewportUnits(Margen::Engine& engine)
{
    const char* html = "<!doctype html><body style='margin:0'><div id=v style='width:10vw;height:10vh'></div>"
        "<div id=s style='width:10svw;height:10svh'></div><div id=l style='width:10lvw;height:10lvh'></div>"
        "<div id=d style='width:10dvw;height:10dvh'></div><div id=mm style='width:10vmin;height:10vmax'></div></body>";

    // Parity with the live view: 10 units of the view's own size.
    {
        auto loaded = load(engine, "g4-p2-vp-live", html);
        auto& document = *loaded.document;
        auto* view = renderViewOf(document);
        CHECK(widthOf(document, "v") == static_cast<int>(10 * view->sizeForCSSDefaultViewportUnits().width() / 100));
        CHECK(heightOf(document, "v") == static_cast<int>(10 * view->sizeForCSSDefaultViewportUnits().height() / 100));
        CHECK(widthOf(document, "d") == static_cast<int>(10 * view->sizeForCSSDynamicViewportUnits().width() / 100));
        CHECK(element(document, "v")->renderStyle()->usesViewportUnits());
    }

    // Four distinctive viewports: the box sizes follow them, never the real 400x300 view.
    {
        ScopedDecorator scoped;
        auto& decorator = scoped.get();
        decorator.editViewport = [](Style::StyleViewportInputs& inputs) {
            inputs.defaultViewportSize = FloatSize { 1200, 800 };
            inputs.smallViewportSize = FloatSize { 1000, 600 };
            inputs.largeViewportSize = FloatSize { 1400, 900 };
            inputs.dynamicViewportSize = FloatSize { 1100, 700 };
        };
        auto loaded = load(engine, "g4-p2-vp-switch", html);
        auto& document = *loaded.document;
        CHECK(decorator.viewportCalls);
        CHECK(widthOf(document, "v") == 120 && heightOf(document, "v") == 80);
        CHECK(widthOf(document, "s") == 100 && heightOf(document, "s") == 60);
        CHECK(widthOf(document, "l") == 140 && heightOf(document, "l") == 90);
        CHECK(widthOf(document, "d") == 110 && heightOf(document, "d") == 70);
        // vmin takes the smaller default dimension (800/100), vmax the larger (1200/100).
        CHECK(widthOf(document, "mm") == 80 && heightOf(document, "mm") == 120);
        // The dependency flag is set by the lower resolution context.
        CHECK(element(document, "v")->renderStyle()->usesViewportUnits());

        // Conversion data outside style building reads the same facts, for all four kinds.
        auto& rootStyle = *document.documentElement()->renderStyle();
        auto data = Style::conversionDataForStyle(rootStyle, &rootStyle, &rootStyle, &document);
        CHECK(data.context()->hasRenderView());
        CHECK(Style::computeNonCalcLengthDouble(10, CSS::LengthUnit::Vw, data) == 120);
        CHECK(Style::computeNonCalcLengthDouble(10, CSS::LengthUnit::Svh, data) == 60);
        CHECK(Style::computeNonCalcLengthDouble(10, CSS::LengthUnit::Lvw, data) == 140);
        CHECK(Style::computeNonCalcLengthDouble(10, CSS::LengthUnit::Dvh, data) == 70);
        CHECK(Style::computeNonCalcLengthDouble(10, CSS::LengthUnit::Vmin, data) == 80);
        CHECK(Style::computeNonCalcLengthDouble(10, CSS::LengthUnit::Dvmax, data) == 110);
        // The unzoomed path (font-size resolution) takes the document directly.
        CHECK(Style::computeUnzoomedNonCalcLengthDouble(10, CSS::LengthUnit::Vw, CSSPropertyFontSize, nullptr, CSS::RangeZoomOptions::Default, &document) == 120);
        CHECK(Style::computeUnzoomedNonCalcLengthDouble(10, CSS::LengthUnit::Lvh, CSSPropertyFontSize, nullptr, CSS::RangeZoomOptions::Default, &document) == 90);
        CHECK(Style::computeUnzoomedNonCalcLengthDouble(10, CSS::LengthUnit::Vw, CSSPropertyFontSize, nullptr, CSS::RangeZoomOptions::Default, nullptr) == 0);
        CHECK(Style::computeUnzoomedNonCalcLengthDouble(10, CSS::LengthUnit::Vmin, CSSPropertyFontSize, nullptr, CSS::RangeZoomOptions::Default, nullptr) == 10);
    }

    // No active view: viewport units resolve to zero (vmin/vmax to their value) and the dependency flag is still set.
    {
        ScopedDecorator scoped;
        scoped.get().editViewport = [](Style::StyleViewportInputs& inputs) {
            inputs = Style::StyleViewportInputs { };
        };
        auto loaded = load(engine, "g4-p2-vp-none", html);
        auto& document = *loaded.document;
        CHECK(widthOf(document, "v") == 0 && heightOf(document, "v") == 0);
        CHECK(widthOf(document, "d") == 0);
        CHECK(element(document, "v")->renderStyle()->usesViewportUnits());
    }

    // A vertical root style: the block axis of the viewport is its width (font-size resolution reads the root's mode).
    {
        ScopedDecorator scoped;
        scoped.get().editViewport = [](Style::StyleViewportInputs& inputs) {
            inputs.defaultViewportSize = FloatSize { 1200, 800 };
        };
        auto loaded = load(engine, "g4-p2-vp-vertical", "<!doctype html><html style='writing-mode:vertical-rl'><body style='margin:0'></body></html>");
        auto& document = *loaded.document;
        CHECK(!document.documentElement()->renderStyle()->writingMode().isHorizontal());
        CHECK(Style::computeUnzoomedNonCalcLengthDouble(10, CSS::LengthUnit::Vb, CSSPropertyFontSize, nullptr, CSS::RangeZoomOptions::Default, &document) == 120);
        CHECK(Style::computeUnzoomedNonCalcLengthDouble(10, CSS::LengthUnit::Vi, CSSPropertyFontSize, nullptr, CSS::RangeZoomOptions::Default, &document) == 80);
    }
    std::puts("G4 P2 viewport units: GREEN (four viewports, no view, flags and logical axes follow the facts)");
}

void checkContainerUnits(Margen::Engine& engine)
{
    const char* sizeHtml = "<!doctype html><body style='margin:0'><div id=c style='container-type:size;width:300px;height:200px'>"
        "<div id=u style='width:10cqw;height:10cqh'></div></div></body>";
    const char* inlineHtml = "<!doctype html><body style='margin:0'><div id=c style='container-type:inline-size;width:300px;height:200px'>"
        "<div id=u style='width:5px;height:10cqh'></div></div></body>";

    // Parity: the nearest size container's content box.
    {
        auto loaded = load(engine, "g4-p2-cq-live", sizeHtml);
        auto& document = *loaded.document;
        CHECK(widthOf(document, "u") == 30 && heightOf(document, "u") == 20);
        CHECK(element(document, "u")->renderStyle()->isContainerDependent());
    }
    // The container's reported content box wins over the real one.
    {
        ScopedDecorator scoped;
        auto& decorator = scoped.get();
        decorator.editContainer = [](const Element& element, Style::ContainerQueryFacts& facts) {
            if (isId(element, "c"))
                facts = answeringContainer(LayoutSize { 700, 500 });
        };
        auto loaded = load(engine, "g4-p2-cq-switch", sizeHtml);
        CHECK(decorator.containerCalls);
        CHECK(widthOf(*loaded.document, "u") == 70 && heightOf(*loaded.document, "u") == 50);
    }
    // A container without eligible containment, or without a box, is skipped: the units fall back to the small viewport.
    for (int variant = 0; variant < 3; ++variant) {
        ScopedDecorator scoped;
        auto& decorator = scoped.get();
        decorator.editViewport = [](Style::StyleViewportInputs& inputs) {
            inputs.smallViewportSize = FloatSize { 1000, 600 };
        };
        decorator.editContainer = [variant](const Element& element, Style::ContainerQueryFacts& facts) {
            if (!isId(element, "c"))
                return;
            facts = answeringContainer(LayoutSize { 700, 500 });
            if (variant == 0)
                facts.hasEligibleContainmentForSizeQuery = false;
            else if (variant == 1)
                facts.contentBoxSize = std::nullopt; // a renderer that is not a box
            else
                facts = Style::ContainerQueryFacts { }; // no renderer
        };
        auto loaded = load(engine, "g4-p2-cq-skip", sizeHtml);
        CHECK(widthOf(*loaded.document, "u") == 100 && heightOf(*loaded.document, "u") == 60);
        CHECK(element(*loaded.document, "u")->renderStyle()->isContainerDependent());
    }
    // An inline-size container answers only the inline axis. The reported writing mode of its box decides which
    // physical axis that is: live horizontal -> width, so 10cqh falls back to the small viewport; reported vertical ->
    // height, so the container answers.
    {
        auto loaded = load(engine, "g4-p2-cq-inline-live", inlineHtml);
        auto& document = *loaded.document;
        auto small = renderViewOf(document)->sizeForCSSSmallViewportUnits();
        CHECK(heightOf(document, "u") == static_cast<int>(10 * small.height() / 100));
    }
    {
        ScopedDecorator scoped;
        scoped.get().editContainer = [](const Element& element, Style::ContainerQueryFacts& facts) {
            if (!isId(element, "c"))
                return;
            facts = answeringContainer(LayoutSize { 100, 900 });
            facts.writingMode = WritingMode { StyleWritingMode::VerticalRl, TextDirection::LTR, TextOrientation::Mixed };
        };
        auto loaded = load(engine, "g4-p2-cq-inline-vertical", inlineHtml);
        CHECK(heightOf(*loaded.document, "u") == 90);
    }
    std::puts("G4 P2 container units: GREEN (content box, ineligible/non-box/absent containers, logical axis)");
}

void checkContainerQueries(Margen::Engine& engine)
{
    const char* html = "<!doctype html><style>"
        "#c { container-type: size; width: 300px; height: 200px }"
        ".t { width: 5px; height: 1px }"
        "@container (min-width: 600px) { #a { width: 111px } }"
        "@container not (min-width: 600px) { #b { width: 112px } }"
        "@container (orientation: portrait) { #d { width: 113px } }"
        "@container (inline-size: 555px) { #e { width: 114px } }"
        "@container (min-width: 340px) and (max-width: 360px) { #f { width: 115px } }"
        "@container (max-aspect-ratio: 1/2) { #g { width: 116px } }"
        "@container (max-width: 0px) { #h { width: 117px } }"
        "</style><body style='margin:0'><div id=c><div id=a class=t></div><div id=b class=t></div><div id=d class=t></div><div id=e class=t></div>"
        "<div id=f class=t></div><div id=g class=t></div><div id=h class=t></div></div></body>";
    struct Widths { int a, b, d, e, f, g, h; };
    auto widths = [](Document& document) {
        return Widths { widthOf(document, "a"), widthOf(document, "b"), widthOf(document, "d"), widthOf(document, "e"), widthOf(document, "f"), widthOf(document, "g"), widthOf(document, "h") };
    };
    auto scenario = [&](const char* name, Function<void(Style::ContainerQueryFacts&)> edit) {
        ScopedDecorator scoped;
        scoped.get().editContainer = [edit = WTF::move(edit)](const Element& element, Style::ContainerQueryFacts& facts) {
            if (isId(element, "c"))
                edit(facts);
        };
        auto loaded = load(engine, name, html);
        CHECK(scoped.get().containerCalls);
        return widths(*loaded.document);
    };

    // Parity: a 300x200 landscape container. not(min-width:600) is true; nothing else applies.
    {
        auto loaded = load(engine, "g4-p2-cqf-live", html);
        auto w = widths(*loaded.document);
        CHECK(w.a == 5 && w.b == 112 && w.d == 5 && w.e == 5 && w.f == 5 && w.g == 5 && w.h == 5);
    }
    // A wide box: width follows the reported content box; inline-size follows the reported LOGICAL width (555, not 700).
    {
        auto w = scenario("g4-p2-cqf-wide", [](Style::ContainerQueryFacts& facts) {
            facts = answeringContainer(LayoutSize { 700, 500 });
            facts.contentBoxLogicalWidth = LayoutUnit { 555 };
        });
        CHECK(w.a == 111 && w.b == 5 && w.d == 5 && w.e == 114 && w.f == 5 && w.g == 5 && w.h == 5);
    }
    // A tall box: portrait orientation and a small aspect ratio come from the reported size.
    {
        auto w = scenario("g4-p2-cqf-tall", [](Style::ContainerQueryFacts& facts) {
            facts = answeringContainer(LayoutSize { 100, 900 });
        });
        CHECK(w.a == 5 && w.b == 112 && w.d == 113 && w.g == 116);
    }
    // The absolute zoom of the box unzooms the compared lengths: 700 / 2 is about 350, inside [340, 360].
    {
        auto w = scenario("g4-p2-cqf-zoom", [](Style::ContainerQueryFacts& facts) {
            facts = answeringContainer(LayoutSize { 700, 500 });
            facts.absoluteZoom = 2;
        });
        CHECK(w.f == 115 && w.a == 5 && w.b == 112);
    }
    // A real zero-sized box is evaluated: max-width:0 is true and the negated query is true.
    {
        auto w = scenario("g4-p2-cqf-zero", [](Style::ContainerQueryFacts& facts) {
            facts = answeringContainer(LayoutSize { 0, 0 });
        });
        CHECK(w.h == 117 && w.b == 112 && w.a == 5);
    }
    // Every other state is Unknown, never false: the negation does not become true and nothing applies.
    {
        auto expectUnknown = [&](const char* name, Function<void(Style::ContainerQueryFacts&)> edit) {
            auto w = scenario(name, WTF::move(edit));
            CHECK(w.a == 5 && w.b == 5 && w.d == 5 && w.e == 5 && w.f == 5 && w.g == 5 && w.h == 5);
        };
        expectUnknown("g4-p2-cqf-norenderer", [](Style::ContainerQueryFacts& facts) { facts = Style::ContainerQueryFacts { }; });
        expectUnknown("g4-p2-cqf-nonbox", [](Style::ContainerQueryFacts& facts) {
            facts = answeringContainer(LayoutSize { 700, 500 });
            facts.contentBoxSize = std::nullopt;
        });
        expectUnknown("g4-p2-cqf-noparent", [](Style::ContainerQueryFacts& facts) {
            facts = answeringContainer(LayoutSize { 700, 500 });
            facts.hasParent = false;
        });
        expectUnknown("g4-p2-cqf-ineligible", [](Style::ContainerQueryFacts& facts) {
            facts = answeringContainer(LayoutSize { 700, 500 });
            facts.hasEligibleContainmentForSizeQuery = false;
        });
    }
    std::puts("G4 P2 container queries: GREEN (sizes, logical axes, zoom, zero-size box, four Unknown states)");
}

void checkMediaAndConditional(Margen::Engine& engine)
{
    // The media width at the view's page size, unzoomed by a view style of zoom 2: computed by the lower helper.
    const int zoomedWidth = Style::adjustForAbsoluteZoomFactor(400, 2.0);
    CHECK(zoomedWidth != 400);
    auto html = makeString("<!doctype html><style>"
        "div { width: 5px }"
        "@media (-webkit-transform-3d) { #m1 { width: 121px } }"
        "@media (overflow-block: paged) { #m2 { width: 122px } }"
        "@media (width: "_s, zoomedWidth, "px) { #m3 { width: 123px } }"
        "#i { width: if(media(-webkit-transform-3d): 131px; else: 31px) }"
        "</style><body style='margin:0'><div id=m1></div><div id=m2></div><div id=m3></div><div id=i></div></body>"_s);

    bool real3D = false;
    {
        auto loaded = load(engine, "g4-p2-mq-live", html);
        auto& document = *loaded.document;
        real3D = renderViewOf(document)->compositor().canRender3DTransforms();
        CHECK(widthOf(document, "m1") == (real3D ? 121 : 5));
        CHECK(widthOf(document, "m2") == 5 && widthOf(document, "m3") == 5);
        CHECK(widthOf(document, "i") == (real3D ? 131 : 31));
    }
    for (bool can3D : { true, false }) {
        ScopedDecorator scoped;
        scoped.get().can3D = can3D;
        auto loaded = load(engine, can3D ? "g4-p2-mq-3d-on" : "g4-p2-mq-3d-off", html);
        auto& document = *loaded.document;
        CHECK(scoped.get().canRender3DCalls);
        CHECK(widthOf(document, "m1") == (can3D ? 121 : 5));
        // The if() media() branch builds its own evaluation context and asks the same services.
        CHECK(widthOf(document, "i") == (can3D ? 131 : 31));
    }
    // The reported render view style's zoom and pagination reach the width and overflow-block features.
    {
        ScopedDecorator scoped;
        auto zoomedStyle = std::make_shared<std::unique_ptr<Style::ComputedStyle>>();
        scoped.get().editViewport = [zoomedStyle](Style::StyleViewportInputs& inputs) {
            CHECK(inputs.renderViewStyle);
            if (!*zoomedStyle) {
                *zoomedStyle = Style::ComputedStyle::clonePtr(*inputs.renderViewStyle);
                (*zoomedStyle)->setZoom(2.f);
            }
            inputs.renderViewStyle = zoomedStyle->get();
            inputs.paginated = true;
        };
        auto loaded = load(engine, "g4-p2-mq-zoom", html);
        auto& document = *loaded.document;
        CHECK(widthOf(document, "m3") == 123);
        CHECK(widthOf(document, "m2") == 122);
        // The two features that read nothing else keep their answer.
        CHECK(widthOf(document, "m1") == (real3D ? 121 : 5));
    }
    std::puts("G4 P2 media and conditional values: GREEN (transform-3d, zoom-adjusted width, paged overflow, if() media)");
}

void checkAnchor(Margen::Engine& engine)
{
    const char* html = "<!doctype html><body style='margin:0'><div id=area style='position:relative;width:400px;height:100px'>"
        "<div id=anchor style='anchor-name:--a;position:absolute;left:50px;top:0;width:20px;height:10px'></div>"
        "<div id=pos style='position:absolute;position-anchor:--a;left:anchor(right);top:0;width:5px;height:5px'></div></div></body>";
    {
        auto loaded = load(engine, "g4-p2-anchor-live", html);
        CHECK(leftOf(*loaded.document, "pos") == 70);
    }
    {
        ScopedDecorator scoped;
        scoped.get().anchorResult = 77;
        auto loaded = load(engine, "g4-p2-anchor-switch", html);
        CHECK(scoped.get().anchorCalls);
        CHECK(leftOf(*loaded.document, "pos") == 77);
    }
    // Counted pass-through: the live evaluation is reached through the services, with the same geometry.
    {
        ScopedDecorator scoped;
        auto loaded = load(engine, "g4-p2-anchor-through", html);
        CHECK(scoped.get().anchorCalls);
        CHECK(leftOf(*loaded.document, "pos") == 70);
    }
    std::puts("G4 P2 anchor routing: GREEN (anchor() evaluated through the services, live geometry unchanged)");
}

void checkElementContext(Margen::Engine& engine)
{
    auto loaded = load(engine, "g4-p2-element", "<!doctype html><body style='margin:0'><div id=box style='width:10px;height:10px'><span id=in>t</span></div><div id=none style='display:none'></div></body>");
    auto& document = *loaded.document;
    auto boxElement = element(document, "box");
    auto context = [](const Style::LengthResolutionContext* resolution) { CHECK(resolution); return resolution; };

    // Parity: the element's renderer style, its parent renderer's style and the document element's renderer style.
    {
        auto data = Style::tryCreateConversionDataForNonStyleBuildingResolution(*boxElement);
        CHECK(data);
        auto* resolution = context(static_cast<const Style::LengthResolutionContext*>(data->context()));
        CHECK(resolution->style() == &boxElement->renderer()->style());
        CHECK(resolution->parentStyle() == &boxElement->renderer()->parent()->style());
        CHECK(resolution->rootStyle() == &document.documentElement()->renderer()->style());
        CHECK(resolution->hasRenderView() && resolution->viewportDocument() == &document);
        CHECK(resolution->elementForContainerUnitResolution() == nullptr); // owned for the copies, not for container units
        CHECK(!Style::tryCreateConversionDataForNonStyleBuildingResolution(*element(document, "none")));
    }
    // The styles come from the services, not from the element's renderer.
    {
        ScopedDecorator scoped;
        auto& decorator = scoped.get();
        auto rootClone = Style::ComputedStyle::clonePtr(*document.documentElement()->renderStyle());
        auto parentClone = Style::ComputedStyle::clonePtr(*document.documentElement()->renderStyle());
        auto elementClone = Style::ComputedStyle::clonePtr(*document.documentElement()->renderStyle());
        decorator.editBoxStyles = [&](const Element& target, Style::QueryBoxStyles& styles) {
            if (&target == document.documentElement())
                styles.style = rootClone.get();
            else if (isId(target, "box")) {
                styles.style = elementClone.get();
                styles.parentStyle = parentClone.get();
            }
        };
        auto data = Style::tryCreateConversionDataForNonStyleBuildingResolution(*boxElement);
        CHECK(data && decorator.boxStylesCalls >= 2);
        auto* resolution = context(static_cast<const Style::LengthResolutionContext*>(data->context()));
        CHECK(resolution->style() == elementClone.get());
        CHECK(resolution->parentStyle() == parentClone.get());
        CHECK(resolution->rootStyle() == rootClone.get());
        // No reported style for the element: no context, whatever the box tree holds.
        decorator.editBoxStyles = [&](const Element& target, Style::QueryBoxStyles& styles) {
            if (isId(target, "box"))
                styles = { };
        };
        CHECK(!Style::tryCreateConversionDataForNonStyleBuildingResolution(*boxElement));
    }
    std::puts("G4 P2 element contexts: GREEN (renderer styles come from the services)");
}

} // namespace

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    checkLiveFacts(*engine);
    checkDetachedDefault(*engine);
    checkViewportUnits(*engine);
    checkContainerUnits(*engine);
    checkContainerQueries(*engine);
    checkMediaAndConditional(*engine);
    checkAnchor(*engine);
    checkElementContext(*engine);
    std::puts("G4 P2 plumbing: GREEN");
    return 0;
}
