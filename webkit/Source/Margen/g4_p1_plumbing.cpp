// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// G4 P1 contract checks: the resolver family (Resolver, Adjuster, resolveForDocument) takes its renderer facts and
// box-tree actions from the document's style services (the resolution session's facts inside tree resolution), and the
// integrated engine's results are unchanged.
//
// Every "switch" check decorates the installed services, feeds the lower code a value the live box tree would never
// give, and requires the effect on the resulting style: a lower TU that still reads the renderer ignores the decorator
// and the check fails. The parity checks pin the integrated results (root/body/ICB propagation, pagination columns,
// forms) that the golden reftests also cover.
#include "config.h"
#include "RenderViewOf.h"
#include "StyleDocumentScope.h"
#include "g4_services_decorator.h"
#include "StyleableInlines.h"
#include "margen/margen.h"
#include "ContainerNodeInlines.h"
#include "DOMImplementation.h"
#include "Document.h"
#include "DocumentInlines.h"
#include "Element.h"
#include "ElementInlines.h"
#include "FontCascade.h"
#include "FontCascadeInlines.h"
#include "HTMLBodyElement.h"
#include "HTMLDocument.h"
#include "LocalFrame.h"
#include "LocalFrameInlines.h"
#include "NodeRenderStyle.h"
#include "Page.h"
#include "Pagination.h"
#include "RenderBlockFlow.h"
#include "RenderBoxInlines.h"
#include "RenderMultiColumnFlow.h"
#include "RenderView.h"
#include "Settings.h"
#include "StyleComputedStyle+GettersInlines.h"
#include "StyleComputedStyle+SettersInlines.h"
#include "StyleEnvironment.h"
#include "StylePipeline.h"
#include "StyleResolveForDocument.h"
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

Loaded load(Margen::Engine& engine, const char* name, const char* html, int width = 400, int height = 300)
{
    Loaded loaded;
    loaded.page = engine.createPage(name, width, height);
    CHECK(loaded.page);
    auto url = std::string("http://app.test/") + name;
    CHECK(loaded.page->loadHTML(html, url.c_str()));
    loaded.page->layout();
    loaded.document = documentForURL(url.c_str());
    CHECK(loaded.document);
    return loaded;
}

// Decorates a document's style services (g4_services_decorator.h). Counts every call and optionally replaces what the
// lower code is told.
using G4Test::ScopedDecorator;

void checkLiveFacts(Document& document)
{
    // The integrated services read the box tree: the same answers the old inline reads gave.
    auto& services = Style::documentStyleServices(document);
    auto viewport = services.viewportInputs(0);
    CHECK(viewport.hasActiveRenderView);
    CHECK(renderViewOf(document));
    CHECK(viewport.rootWritingMode);
    CHECK(*viewport.rootWritingMode == renderViewOf(document)->writingMode());
    CHECK(viewport.renderViewStyle == &renderViewOf(document)->style());
    CHECK(viewport.dynamicViewportSize && viewport.defaultViewportSize && viewport.smallViewportSize && viewport.largeViewportSize);
    CHECK(*viewport.dynamicViewportSize == renderViewOf(document)->sizeForCSSDynamicViewportUnits());
    CHECK(*viewport.defaultViewportSize == renderViewOf(document)->sizeForCSSDefaultViewportUnits());
    CHECK(viewport.pageZoomFactor == document.styleEnvironment()->pageZoomFactor());

    RefPtr box = element(document, "box");
    RefPtr none = element(document, "none");
    CHECK(box && none);
    auto boxFacts = services.elementFacts(Styleable::fromElement(*box), 0);
    CHECK(boxFacts.kind && *boxFacts.kind == Style::StyleBoxKind::Box);
    CHECK(boxFacts.currentStyle == &box->renderer()->style());
    CHECK(!boxFacts.isReplaced);
    // display:none has no renderer: kind is absent, not a zero-sized box.
    CHECK(!none->renderer());
    auto noneFacts = services.elementFacts(Styleable::fromElement(*none), 0);
    CHECK(!noneFacts.kind && !noneFacts.currentStyle);
    RefPtr text = element(document, "inline");
    CHECK(text);
    CHECK(services.elementFacts(Styleable::fromElement(*text), 0).kind == Style::StyleBoxKind::Inline);
}

void checkDetachedDefault(Document& living)
{
    // The detached services answer "no render tree" even for a document that has one: real absence semantics, not a
    // delegate. A renderer-free session gets exactly this.
    auto live = Style::documentScope(living).exchangeServices(nullptr);
    CHECK(live);
    auto* livePointer = live.get();
    auto& detached = Style::documentStyleServices(living);
    CHECK(&detached != livePointer);
    CHECK(renderViewOf(living));
    auto viewport = detached.viewportInputs(0);
    CHECK(!viewport.hasActiveRenderView);
    CHECK(!viewport.defaultViewportSize && !viewport.dynamicViewportSize && !viewport.rootWritingMode && !viewport.renderViewStyle);
    RefPtr box = element(living, "box");
    CHECK(box && box->renderer());
    auto facts = detached.elementFacts(Styleable::fromElement(*box), 0);
    CHECK(!facts.kind && !facts.currentStyle);
    detached.updateRenderViewFontCascade();

    // The lower document style consults no services at all: with the detached ones installed it is the same style the
    // integrated path starts from.
    auto lower = Style::resolveDocumentStyle(living);
    CHECK(lower.display() == Style::DisplayType::BlockFlow);
    CHECK(lower.writingMode().isHorizontal());
    Style::documentScope(living).exchangeServices(WTF::move(live));
    CHECK(&Style::documentStyleServices(living) == livePointer);
}

void checkHostlessDocument(Document& living)
{
    // A document without a host has no style environment and no render view. The live services answer as the old
    // inline reads did for it: absent view, neutral environment, no dereference of the missing environment.
    auto hostless = Document::create(living.settings(), URL { "http://app.test/g4-p1-hostless"_s });
    CHECK(!hostless->styleEnvironment());
    CHECK(!renderViewOf(hostless.get()));
    // A hostless document has no render state, so compose never binds live services to it: what the document answers on its
    // own are the old inline reads' absent view and neutral environment, with no dereference of the missing environment.
    auto& services = Style::documentStyleServices(hostless);
    CHECK(&services != &Style::documentStyleServices(living));
    CHECK(!services.hasRenderView());
    CHECK(services.mediaQueryViewportState() == Style::StyleMediaQueryViewportState { });
    auto viewport = services.viewportInputs(0);
    CHECK(!viewport.hasActiveRenderView);
    CHECK(!viewport.defaultViewportSize && !viewport.smallViewportSize && !viewport.largeViewportSize && !viewport.dynamicViewportSize);
    CHECK(!viewport.rootWritingMode && !viewport.renderViewStyle);
    CHECK(viewport.pageZoomFactor == 1);
    CHECK(viewport.frameScaleFactor == 1);
    CHECK(viewport.deviceScaleFactor == 1);
    CHECK(!viewport.printing);
    CHECK(!viewport.paginated);
    // The live font action has no render view to refresh on such a document.
    services.updateRenderViewFontCascade();
    std::puts("G4 P1 hostless document: GREEN (live services answer absent view and neutral environment)");
}

void checkHostedBeforeRenderState(Margen::Engine& engine)
{
    // A hosted document answers its environment facts from its first style query on, before compose has created its render
    // state and bound the live services (the process-wide live services of the old code answered them for every document).
    // Unbinding the live services puts a hosted document in exactly that state. A paginated host must report the pagination
    // to (overflow-block: paged) and the layout size, zoom and printing state to media query re-evaluation; services that
    // knew nothing of the host (the static detached ones) answer false and an empty state.
    auto loaded = load(engine, "g4-p1-prerender", "<!doctype html><body style='margin:0'><div id=box style='width:50px;height:10px'></div></body>");
    auto& document = *loaded.document;
    Page::forEachPage([&](Page& corePage) {
        auto* frame = corePage.localMainFrame();
        if (frame && frame->document() == &document)
            corePage.setPagination({ PaginationMode::LeftToRightPaginated, true, 0, 12 });
    });
    loaded.page->layout();
    CHECK(document.styleEnvironment()->viewPagination().mode == PaginationMode::LeftToRightPaginated);

    auto liveState = Style::documentStyleServices(document).mediaQueryViewportState();
    auto liveViewport = Style::documentStyleServices(document).viewportInputs(0);
    CHECK(liveViewport.hasActiveRenderView && liveViewport.paginated);
    CHECK(std::get<0>(liveState).width() > 0 && std::get<0>(liveState).height() > 0);

    auto live = Style::documentScope(document).exchangeServices(nullptr);
    CHECK(live);
    {
        auto& services = Style::documentStyleServices(document);
        CHECK(&services != live.get());
        CHECK(!services.hasRenderView());
        auto viewport = services.viewportInputs(0);
        CHECK(!viewport.hasActiveRenderView && !viewport.renderViewStyle && !viewport.rootWritingMode);
        CHECK(viewport.paginated);
        CHECK(viewport.pageZoomFactor == liveViewport.pageZoomFactor);
        CHECK(viewport.frameScaleFactor == liveViewport.frameScaleFactor);
        CHECK(viewport.deviceScaleFactor == liveViewport.deviceScaleFactor);
        CHECK(viewport.printing == liveViewport.printing);
        CHECK(Style::viewportInputsFor(document, nullptr).paginated);
        CHECK(services.mediaQueryViewportState() == liveState);
    }
    Style::documentScope(document).exchangeServices(WTF::move(live));
    CHECK(Style::documentStyleServices(document).viewportInputs(0).hasActiveRenderView);
    std::puts("G4 P1 hosted before render state: GREEN (pagination and viewport state answered from the environment)");
}

void checkScopedDecoratorUnbinds(Margen::Engine& engine)
{
    // The default ScopedDecorator decorates every document whose render state is created while it lives, and its decorating
    // services refer to its state: when it dies, the documents it decorated must have their own services back, or a later
    // style query on them reads freed memory.
    Loaded loaded;
    Style::StyleScopeInvalidationServices* inner = nullptr;
    {
        ScopedDecorator scoped;
        loaded = load(engine, "g4-p1-scoped", "<!doctype html><body style='margin:0'><div id=box style='width:50px;height:10px'></div></body>");
        CHECK(scoped.get().viewportInputsCalls > 0); // the document was decorated
        auto& services = Style::documentStyleServices(*loaded.document);
        inner = &static_cast<G4Test::DecoratingServices&>(services).inner();
        CHECK(inner != &services);
    }
    CHECK(&Style::documentStyleServices(*loaded.document) == inner);
    // The undecorated document keeps resolving style.
    RefPtr box = element(*loaded.document, "box");
    CHECK(box);
    box->setAttributeWithoutSynchronization(HTMLNames::styleAttr, AtomString("width:33px;height:10px"_s));
    loaded.page->layout();
    CHECK(box->renderer() && box->renderer()->absoluteBoundingBoxRect().width() == 33);
    std::puts("G4 P1 scoped decorator: GREEN (the documents it decorated get their own services back)");
}

void checkPropagation(Margen::Engine& engine)
{
    // Body's writing mode and direction propagate to the initial containing block and the document element.
    {
        auto loaded = load(engine, "g4-p1-body", "<!doctype html><html><body style='writing-mode:vertical-rl;direction:rtl;margin:0'><div id=box>x</div></body></html>");
        auto& document = *loaded.document;
        CHECK(renderViewOf(document)->style().writingMode().computedWritingMode() == StyleWritingMode::VerticalRl);
        CHECK(renderViewOf(document)->style().writingMode().computedTextDirection() == TextDirection::RTL);
        CHECK(document.documentElement()->renderStyle()->writingMode().computedWritingMode() == StyleWritingMode::VerticalRl);
        CHECK(document.documentElement()->renderStyle()->writingMode().computedTextDirection() == TextDirection::RTL);
    }
    // The document element's own value wins over the body's for writing mode; direction too.
    {
        auto loaded = load(engine, "g4-p1-html", "<!doctype html><html style='writing-mode:vertical-lr;direction:rtl'><body style='writing-mode:vertical-rl;direction:ltr;margin:0'><div id=box>x</div></body></html>");
        auto& document = *loaded.document;
        // Body wins for the writing mode when it propagates; the document element wins for direction.
        CHECK(renderViewOf(document)->style().writingMode().computedWritingMode() == StyleWritingMode::VerticalRl);
        CHECK(renderViewOf(document)->style().writingMode().computedTextDirection() == TextDirection::RTL);
    }
    // Containment on the document element disables propagation from the body (css-contain-2).
    {
        auto loaded = load(engine, "g4-p1-contain", "<!doctype html><html style='contain:layout'><body style='writing-mode:vertical-rl;direction:rtl;margin:0'><div id=box>x</div></body></html>");
        auto& document = *loaded.document;
        CHECK(renderViewOf(document)->style().writingMode().computedWritingMode() == StyleWritingMode::HorizontalTb);
        CHECK(renderViewOf(document)->style().writingMode().computedTextDirection() == TextDirection::LTR);
        CHECK(document.documentElement()->renderStyle()->writingMode().computedWritingMode() == StyleWritingMode::HorizontalTb);
    }
    std::puts("G4 P1 propagation: GREEN (body, document element precedence, containment)");
}

void checkPropagationSwitch(Margen::Engine& engine)
{
    // The propagation compares the document element's writing mode with the initial containing block as the
    // services report it. Report a vertical block and a recognisably different box-tree style: a lower propagation
    // that still reads RenderView directly ignores both, and the root style never changes.
    auto loaded = load(engine, "g4-p1-switch", "<!doctype html><html><body style='margin:0'><div id=box>x</div></body></html>");
    auto& document = *loaded.document;
    CHECK(renderViewOf(document)->style().visibility() == Visibility::Visible);
    CHECK(renderViewOf(document)->style().writingMode().computedWritingMode() == StyleWritingMode::HorizontalTb);
    {
        ScopedDecorator scoped(document);
        auto& decorator = scoped.get();
        decorator.rootWritingMode = WritingMode { StyleWritingMode::VerticalRl, TextDirection::LTR, TextOrientation::Mixed };
        decorator.renderViewStyle = Style::ComputedStyle::clonePtr(renderViewOf(document)->style());
        decorator.renderViewStyle->setVisibility(Visibility::Hidden);
        unsigned before = decorator.viewportInputsCalls;
        document.documentElement()->setAttribute(HTMLNames::styleAttr, AtomString("color:rgb(4, 5, 6)"_s));
        document.updateLayout();
        CHECK(decorator.viewportInputsCalls > before);
        // The propagated (horizontal) mode differs from the reported (vertical) one: the update was built from the
        // reported style, then applied by the compose side.
        CHECK(renderViewOf(document)->style().visibility() == Visibility::Hidden);
        CHECK(renderViewOf(document)->style().writingMode().computedWritingMode() == StyleWritingMode::HorizontalTb);
    }
    std::puts("G4 P1 propagation inputs: GREEN (root writing mode and root style come from the services)");
}

void checkFontCascadeAction(Margen::Engine& engine)
{
    // Each case runs on a fresh page and observes the render view's cascade before any layout can restyle the root.
    auto stale = [&](Loaded& loaded) {
        auto& document = *loaded.document;
        CHECK(document.fontSelector());
        // The render view style's font cascade starts bound to the document's selector.
        CHECK(renderViewOf(document)->style().fontCascade().fontSelector() == document.fontSelector());
        // Make it stale: only a font-cascade refresh against the document's selector can rebind it.
        renderViewOf(document)->style().fontCascade().update(nullptr);
        CHECK(renderViewOf(document)->style().fontCascade().fontSelector() != document.fontSelector());
    };
    auto appendAuthorSheet = [&](Document& document, const char* html) {
        RefPtr body = document.body();
        CHECK(!body->setInnerHTML(WTF::String::fromUTF8(html)).hasException());
        document.updateStyleIfNeeded();
    };
    const char* page = "<!doctype html><html><body style='margin:0'><div id=box>x</div></body></html>";

    // Negative control: with the action suppressed the stale cascade stays stale, so the observation in the next two
    // cases can only come from the live refresh. The request still goes through the services, once per append.
    {
        auto loaded = load(engine, "g4-p1-fonts-suppressed", page);
        auto& document = *loaded.document;
        stale(loaded);
        ScopedDecorator scoped(document);
        auto& decorator = scoped.get();
        decorator.suppressFontCascadeUpdate = true;
        unsigned before = decorator.fontCascadeCalls;
        appendAuthorSheet(document, "<style>#box { width:33px }</style><div id=box>x</div>");
        CHECK(decorator.fontCascadeCalls > before);
        CHECK(renderViewOf(document)->style().fontCascade().fontSelector() != document.fontSelector());
        document.updateLayout();
        auto* box = dynamicDowncast<RenderBox>(element(document, "box")->renderer());
        CHECK(box && box->borderBoxRect().width().toInt() == 33);
    }
    // Pass-through decorator: the request reaches the live action, which rebinds the render view's cascade.
    {
        auto loaded = load(engine, "g4-p1-fonts-decorated", page);
        auto& document = *loaded.document;
        stale(loaded);
        ScopedDecorator scoped(document);
        auto& decorator = scoped.get();
        unsigned before = decorator.fontCascadeCalls;
        appendAuthorSheet(document, "<style>#box { width:34px }</style><div id=box>x</div>");
        CHECK(decorator.fontCascadeCalls > before);
        CHECK(renderViewOf(document)->style().fontCascade().fontSelector() == document.fontSelector());
    }
    // Live services alone: the same stale state is repaired by the integrated action.
    {
        auto loaded = load(engine, "g4-p1-fonts-live", page);
        auto& document = *loaded.document;
        stale(loaded);
        appendAuthorSheet(document, "<style>#box { width:35px }</style><div id=box>x</div>");
        CHECK(renderViewOf(document)->style().fontCascade().fontSelector() == document.fontSelector());
        document.updateLayout();
    }
    std::puts("G4 P1 render view font action: GREEN (stale render view cascade repaired only by the live action)");
}

void checkSVGElementFacts(Margen::Engine& engine)
{
    auto loaded = load(engine, "g4-p1-svg", "<!doctype html><body style='margin:0'></body>");
    auto& document = *loaded.document;
    Page::forEachPage([&](Page& corePage) {
        auto* frame = corePage.localMainFrame();
        if (frame && frame->document() == &document)
            corePage.settings().setLayerBasedSVGEngineEnabled(true);
    });
    CHECK(document.settings().layerBasedSVGEngineEnabled());
    CHECK(!document.body()->setInnerHTML("<svg id=s width=20 height=20 style='z-index:5'><rect width=5 height=5/></svg>"_s).hasException());
    document.updateLayout();
    RefPtr svg = element(document, "s");
    CHECK(svg && svg->renderer());
    // The first resolution runs before the <svg> has a renderer: the absent-renderer fact keeps the specified z-index.
    const Style::ZIndex specified { 5 };
    CHECK(!svg->renderStyle()->specifiedZIndex().isAuto());
    CHECK(svg->renderStyle()->usedZIndex() == specified);
    // z-index applies to an outermost <svg> only when it is positioned: once it has a renderer, that renderer's own
    // position is static, so the specified 5 is not kept (the used value is auto, or 0 for a stacking context).
    svg->setAttribute(HTMLNames::styleAttr, AtomString("z-index:5;opacity:0.95"_s));
    document.updateLayout();
    CHECK(svg->renderStyle()->usedZIndex() != specified);
    {
        ScopedDecorator scoped(document);
        auto& decorator = scoped.get();
        // Report a positioned renderer style for the <svg>: the lower adjustment must now keep z-index 5.
        auto positioned = Style::ComputedStyle::clonePtr(svg->renderer()->style());
        positioned->setPosition(PositionType::Relative);
        decorator.overrideElementFacts = [&](const Element& element) {
            Style::StyleElementRenderFacts facts;
            if (&element == svg.get()) {
                facts.kind = Style::StyleBoxKind::SVG;
                facts.currentStyle = positioned.get();
            }
            return facts;
        };
        unsigned before = decorator.elementFactsCalls;
        svg->setAttribute(HTMLNames::styleAttr, AtomString("z-index:5;opacity:0.9"_s));
        document.updateLayout();
        CHECK(decorator.elementFactsCalls > before);
        CHECK(svg->renderStyle()->usedZIndex() == specified);
    }
    // Back on the live services the renderer reports static again, so the z-index is auto again.
    svg->setAttribute(HTMLNames::styleAttr, AtomString("z-index:5;opacity:0.8"_s));
    document.updateLayout();
    CHECK(svg->renderStyle()->usedZIndex() != specified);
    std::puts("G4 P1 element facts: GREEN (outermost svg z-index follows the reported renderer style)");
}

void checkPagination(Margen::Engine& engine)
{
    auto loaded = load(engine, "g4-p1-pages", "<!doctype html><html style='direction:rtl'><body style='margin:0'><div id=box>x</div></body></html>");
    auto& document = *loaded.document;
    auto setMode = [&](PaginationMode mode) {
        Page::forEachPage([&](Page& corePage) {
            auto* frame = corePage.localMainFrame();
            if (frame && frame->document() == &document)
                corePage.setPagination({ mode, true, 0, 12 });
        });
        loaded.page->layout();
        CHECK(document.styleEnvironment()->viewPagination().mode == mode);
        CHECK(renderViewOf(document)->multiColumnFlow());
    };

    // The document style starts as ltr horizontal, so the expected progression is a constant of the mode. For every
    // mode: the lower function computes it without touching the box tree; the upper function must then apply it, which
    // the check proves by putting the flow in the opposite state first.
    struct Expectation { PaginationMode mode; ColumnAxis axis; ColumnProgression progression; };
    const Expectation expectations[] = {
        { PaginationMode::LeftToRightPaginated, ColumnAxis::Horizontal, ColumnProgression::Normal },
        { PaginationMode::RightToLeftPaginated, ColumnAxis::Horizontal, ColumnProgression::Reverse },
        { PaginationMode::TopToBottomPaginated, ColumnAxis::Vertical, ColumnProgression::Normal },
        { PaginationMode::BottomToTopPaginated, ColumnAxis::Vertical, ColumnProgression::Reverse },
    };
    for (auto& expected : expectations) {
        setMode(expected.mode);
        auto* flow = renderViewOf(document)->multiColumnFlow();
        CHECK(flow);
        const bool expectInline = expected.axis == ColumnAxis::Horizontal;
        const bool expectReversed = expected.progression == ColumnProgression::Reverse;

        // Lower: the style only; the column gap and fill come out right and nothing is applied to the box tree.
        flow->setProgressionIsInline(!expectInline);
        flow->setProgressionIsReversed(!expectReversed);
        auto lower = Style::resolveDocumentStyle(document);
        CHECK(lower.columnAxis() == expected.axis);
        CHECK(lower.columnFill() == ColumnFill::Auto);
        CHECK(lower.columnProgression() == expected.progression);
        CHECK(lower.columnGap().tryFixed());
        CHECK(lower.columnGap().tryFixed()->resolveZoom(Style::ZoomFactor::none()) == 12);
        CHECK(flow->progressionIsInline() == !expectInline);
        CHECK(flow->progressionIsReversed() == !expectReversed);

        // Upper: the same style plus the application on the multi-column flow (T-P1-document). Both the axis and the
        // direction move from their opposite state to the progressed value.
        auto upper = StyleCompose::StylePipeline::resolveDocumentStyle(document);
        CHECK(upper.columnAxis() == expected.axis);
        CHECK(upper.columnProgression() == expected.progression);
        CHECK(flow->progressionIsInline() == expectInline);
        CHECK(flow->progressionIsReversed() == expectReversed);
    }

    // The propagated root style of the rtl document carries the pagination columns too.
    setMode(PaginationMode::LeftToRightPaginated);
    CHECK(renderViewOf(document)->style().columnAxis() == ColumnAxis::Horizontal);
    CHECK(renderViewOf(document)->style().columnFill() == ColumnFill::Auto);
    // rtl text with left-to-right paging runs the columns in reverse.
    CHECK(renderViewOf(document)->style().columnProgression() == ColumnProgression::Reverse);
    std::puts("G4 P1 pagination: GREEN (columns computed below, applied above from the opposite state)");
}

void checkForms(Margen::Engine& engine)
{
    auto loaded = load(engine, "g4-p1-forms", "<!doctype html><body style='margin:0'>"
        "<input id=cb type=checkbox><input id=tx type=text><button id=btn>b</button>"
        "<button id=styled style='background:rgb(200, 0, 0)'>b</button>"
        "<input id=range type=range><meter id=meter value=1></meter><progress id=prog value=1></progress></body>");
    auto& document = *loaded.document;
    auto style = [&](const char* id) -> const Style::ComputedStyle& {
        auto found = element(document, id);
        CHECK(found && found->renderStyle());
        return *found->renderStyle();
    };
    // Control style adjustment through the style theme keeps the native appearance of the unstyled controls...
    CHECK(style("cb").usedAppearance() == StyleAppearance::Checkbox);
    CHECK(style("btn").usedAppearance() == StyleAppearance::Button);
    CHECK(!style("btn").nativeAppearanceDisabled());
    CHECK(style("range").usedAppearance() == StyleAppearance::SliderHorizontal);
    // ...and an author background disables it (BuilderState::disableNativeAppearanceIfNeeded via the theme).
    CHECK(style("styled").nativeAppearanceDisabled());
    CHECK(style("styled").usedAppearance() == StyleAppearance::None);
    // The platform extra UA sheet and the checkbox size come from the theme as before.
    auto* checkbox = dynamicDowncast<RenderBox>(element(document, "cb")->renderer());
    CHECK(checkbox && checkbox->borderBoxRect().width().toInt() > 0);
    std::puts("G4 P1 forms/theme: GREEN (appearance adjustment and native appearance disable)");
}

} // namespace

int main()
{
    auto engine = Margen::Engine::create();
    CHECK(engine);
    auto live = load(*engine, "g4-p1-live", "<!doctype html><body style='margin:0'><div id=box style='width:50px;height:10px'></div><div id=none style='display:none'></div><span id=inline>t</span></body>");
    checkLiveFacts(*live.document);
    std::puts("G4 P1 live services: GREEN (view, box and absent-renderer facts)");
    checkHostlessDocument(*live.document);
    checkDetachedDefault(*live.document);
    checkHostedBeforeRenderState(*engine);
    checkScopedDecoratorUnbinds(*engine);
    std::puts("G4 P1 detached default: GREEN (absent view and box; lower document style without a render view)");
    checkPropagation(*engine);
    checkPropagationSwitch(*engine);
    checkFontCascadeAction(*engine);
    checkSVGElementFacts(*engine);
    checkPagination(*engine);
    checkForms(*engine);
    std::puts("G4 P1 plumbing: GREEN");
    return 0;
}
