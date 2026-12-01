// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "PasteboardContext.h"
#include "DocumentServicesProvider.h"
#include "Document.h"
#include "DocumentEditing.h"
#include "AXTextStateChangeIntent.h"
#include "CachedResourceHandle.h"
#include "AXNotificationSink.h"
#include "ResourceRequester.h"
#include "WindowServices.h"
#include "StyleEnvironment.h"
#include "VisibleSelection.h"
#include "CompositionUnderline.h"
#include "CompositionHighlight.h"
#include "CachedCSSStyleSheet.h"
#include "CachedImage.h"
#include "CachedFont.h"
#include "CachedSVGDocument.h"
#include "CachedXSLStyleSheet.h"
#include "CachedResourceRequest.h"
#include "ResourceLoaderOptions.h"
#include "Pagination.h"
#include "CommonAtomStrings.h"
#include "StyleColorOptions.h"
#include <wtf/NeverDestroyed.h>
namespace WebCore {
namespace {
void (*markupProviderInitializer)();
class NullDocumentEditing final : public DocumentEditing, public CanMakeCheckedPtr<NullDocumentEditing> {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(NullDocumentEditing);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(NullDocumentEditing);
public:
    OVERRIDE_ABSTRACT_CAN_MAKE_CHECKEDPTR(CanMakeCheckedPtr<NullDocumentEditing>);
    void didAddOrCreateRendererForNode(Node&) final { }
    bool hasTextManipulationController() const final { return false; }
    void removeTextManipulationNode(Node&) final { }
    void didUpdateTextManipulationContent(Text&) final { }
    void nodeWillBeRemoved(Node& arg0) final {  }
    void nodeWillBeMoved(Node&) final { }
    void textWasReplaced(CharacterData& arg0, unsigned arg1, unsigned arg2, unsigned arg3) final {  }
    void updateFromAssociatedLiveRange() final {  }
    void willBeRemovedFromFrame() final {  }
    void documentWillBeDestroyed() final {  }
    const VisibleSelection& selection() const final { return m_selection; }
    void setSelection(const VisibleSelection& arg0, OptionSet<SetSelectionOption> arg1, AXTextStateChangeIntent arg2, CursorAlignOnScroll arg3, TextGranularity arg4) final { m_selection = arg0; }
    void moveWithoutValidationTo(const Position& arg0, const Position& arg1, bool arg2, OptionSet<SetSelectionOption> arg3, const AXTextStateChangeIntent& arg4) final { m_selection = VisibleSelection { arg0, arg1 }; }
    bool shouldChangeSelection(const VisibleSelection& arg0) const final { return false; }
    void revealSelection(const RevealSelectionOptions& arg0) final {  }
    void setNeedsSelectionUpdate(RevealSelectionAfterUpdate arg0) final {  }
    void setCaretRectNeedsUpdate() final {  }
    void setSelection(const VisibleSelection& selection) final { m_selection = selection; }
    void clearSelection() final { m_selection = VisibleSelection(); }
    bool isFocusedAndActive() const final { return false; }
    bool selectionContains(const LayoutPoint& arg0) const final { return false; }
    RenderBlock* caretRendererWithoutUpdatingLayout() const final { return { }; }
    void paintCaret(GraphicsContext& arg0, const LayoutPoint& arg1) final {  }
    bool shouldShowBlockCursor() const final { return false; }
    CaretAnimator& caretAnimator() final { RELEASE_ASSERT_NOT_REACHED(); }
    void serviceCaretAnimation() final {  }
    RenderBlock* dragCaretRenderer() const final { return { }; }
    void paintDragCaret(GraphicsContext& arg0, const LayoutPoint& arg1) const final {  }
    bool dragCaretIsContentEditable() const final { return false; }
    bool defaultParagraphSeparatorIsDiv() const final { return true; }
    EditingBehavior behavior() const final { return EditingBehavior { EditingBehaviorType::Unix }; }
    bool markedTextMatchesAreHighlighted() const final { return false; }
    Text* compositionNode() const final { return { }; }
    unsigned compositionStart() const final { return { }; }
    unsigned compositionEnd() const final { return { }; }
    const Vector<CompositionUnderline>& customCompositionUnderlines() const final { static NeverDestroyed<Vector<CompositionUnderline>> values; return values.get(); }
    const Vector<CompositionHighlight>& customCompositionHighlights() const final { static NeverDestroyed<Vector<CompositionHighlight>> values; return values.get(); }
    RenderInline* writingSuggestionRenderer() const final { return { }; }
    void setWritingSuggestionRenderer(RenderInline& arg0) final {  }
    WritingSuggestionData* writingSuggestionData() const final { return { }; }
    Node* nodeBeforeWritingSuggestions() const final { return { }; }
    Vector<String> dictationAlternativesForMarker(const DocumentMarker& arg0) final { return { }; }
    void renderLayerDidScroll(const RenderLayer& arg0) final {  }
    bool shouldBeginEditing(const SimpleRange& arg0) final { return false; }
    void didBeginEditing() final {  }
    void didEndEditing() final {  }
    void textFieldDidBeginEditing(Element& arg0) final {  }
    void textFieldDidEndEditing(Element& arg0) final {  }
    void textDidChangeInTextField(Element& arg0) final {  }
    void textDidChangeInTextArea(Element& arg0) final {  }
    bool doTextFieldCommandFromEvent(Element& arg0, KeyboardEvent* arg1) final { return false; }
    void markMisspellingsAndBadGrammar(const VisibleSelection& arg0) final {  }
    void clearMisspellingsAndBadGrammar(const VisibleSelection& arg0) final {  }
    String selectedText() const final { return { }; }
    bool executeCommand(const String& arg0, bool arg1, const String& arg2) final { return false; }
    bool isCommandEnabled(const String& arg0) final { return false; }
    void removeTextEffects() final {  }
    bool isDocumentEditingController() const final { return false; }
private:
    VisibleSelection m_selection;
};
class NullResourceRequester final : public RefCounted<NullResourceRequester>, public ResourceRequester {
public:
    bool isCachedResourceLoader() const final { return false; }
    void ref() const final { RefCounted<NullResourceRequester>::ref(); }
    void deref() const final { RefCounted<NullResourceRequester>::deref(); }
    ResourceErrorOr<RefPtr<CachedImage>> requestImage(CachedResourceRequest&& arg0, ImageLoading arg1) final { return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); }
    ResourceErrorOr<Ref<CachedCSSStyleSheet>> requestCSSStyleSheet(CachedResourceRequest&& arg0) final { return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); }
    CachedResourceHandle<CachedCSSStyleSheet> requestUserCSSStyleSheet(CachedResourceRequest&& arg0) final { return { }; }
    ResourceErrorOr<Ref<CachedFont>> requestFont(CachedResourceRequest&& arg0, bool arg1) final { return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); }
    ResourceErrorOr<Ref<CachedSVGDocument>> requestSVGDocument(CachedResourceRequest&& arg0) final { return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); }
#if ENABLE(XSLT)
    ResourceErrorOr<Ref<CachedXSLStyleSheet>> requestXSLStyleSheet(CachedResourceRequest&& arg0) final { return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); }
#endif
    ResourceErrorOr<Ref<CachedResource>> requestLinkResource(CachedResourceType arg0, CachedResourceRequest&& arg1) final { return makeUnexpected(ResourceError { "Margen"_s, 1, { }, "No resource requester registered"_s }); }
    ResourceErrorOr<Ref<CachedResource>> preload(CachedResourceType type, CachedResourceRequest&& request) final { return requestLinkResource(type, WTF::move(request)); }
    RefPtr<CachedImage> createManuallyLoadedImage(CachedResourceRequest&&, Document&) final { return nullptr; }
    void printAccessDeniedMessage(const URL&) const final { }
    bool loadXMLExternalEntity(const URL&, ResourceResponse&, RefPtr<SharedBuffer>&) final { return false; }
    CachedResource* cachedResource(const URL& arg0) const final { return { }; }
    bool imagesEnabled() const final { return { }; }
    bool autoLoadImages() const final { return { }; }
    bool shouldDeferImageLoad(const URL& arg0) const final { return { }; }
    void incrementRequestCount(const CachedResource& arg0) final {  }
    void decrementRequestCount(const CachedResource& arg0) final {  }
    void notifyFinished(const CachedResource&) final { }
    void clearPreloads(ClearPreloadsMode arg0) final {  }
    void stopUnusedPreloadsTimer() final {  }
    void documentDidFinishLoadEvent() final { }
    void beginLoadFont(CachedFont&) final { }
    void fontLoadDone() final { }
    void suspendPendingRequests() final { }
    void resumePendingRequests() final { }
    Document* document() const final { return m_document.get(); }
    void setDocument(Document* arg0) final { m_document = arg0; }
private:
    WeakPtr<Document, WeakPtrImplWithEventTargetData> m_document;
};
class NullStyleEnvironment final : public StyleEnvironment {
public:
    float pageZoomFactor() const final { return 1; }
    float textZoomFactor() const final { return 1; }
    float frameScaleFactor() const final { return 1; }
    float deviceScaleFactor() const final { return 1; }
    float initialScaleIgnoringContentSize() const final { return 1; }
    bool useDarkAppearance() const final { return { }; }
    bool useElevatedUserInterfaceLevel() const final { return { }; }
    bool ownerElementAncestorsUseDarkAppearance() const final { return { }; }
    OptionSet<StyleColorOptions> styleColorOptions() const final { return { }; }
    AtomString mediaType() const final { return screenAtom(); }
    IntSize layoutSizeForMediaQueries() const final { return { }; }
    Widget* screenQueryWidget() const final { return { }; }
    FloatRect screenAvailableRect() const final { return { }; }
    unsigned screenColorDepth() const final { return 24; }
    FloatRect visualViewportRect() const final { return { }; }
    FloatRect layoutViewportRect() const final { return { }; }
    double visualViewportScale() const final { return 1; }
    std::optional<Widget*> localMainFrameScreenQueryWidget() const final { return std::nullopt; }
    FloatSize screenSize() const final { return { }; }
    std::optional<PointerCharacteristics> primaryPointingDevice() const final { return { }; }
    OptionSet<PointerCharacteristics> allPointingDevices() const final { return { }; }
    bool hoverSupportedByPrimaryPointingDevice() const final { return { }; }
    bool hoverSupportedByAnyAvailablePointingDevice() const final { return { }; }
    Headroom displayEDRHeadroom() const final { return Headroom::None; }
    bool isPrinting() const final { return { }; }
    FloatSize sizeForCSSSmallViewportUnits() const final { return { }; }
    FloatSize sizeForCSSLargeViewportUnits() const final { return { }; }
    FloatSize sizeForCSSDynamicViewportUnits() const final { return { }; }
    FloatSize sizeForCSSDefaultViewportUnits() const final { return { }; }
    const Pagination& viewPagination() const final { static NeverDestroyed<Pagination> pagination; return pagination.get(); }
    bool shouldBuildInteractionRegions() const final { return { }; }
    std::optional<FramesPerSecond> displayNominalFramesPerSecond() const final { return { }; }
    std::optional<FramesPerSecond> preferredRenderingUpdateFramesPerSecond() const final { return { }; }
    std::optional<FramesPerSecond> preferredRenderingUpdateFramesPerSecond(OptionSet<PreferredRenderingUpdateOption>) const final { return { }; }
    Seconds preferredRenderingUpdateInterval() const final { return 1_s / 60; }
    bool imageAnimationEnabled() const final { return { }; }
};
class NullPasteboardContext final : public PasteboardContext { };

class NullDocumentServicesProvider final : public DocumentServicesProvider {
public:
    DocumentHost* hostForFrame(LocalFrame*) const final { return nullptr; }
    WindowServices& servicesForWindow(LocalDOMWindow&) const final { RELEASE_ASSERT_NOT_REACHED(); }
    void allowHighPrecisionTime() final { }
    void logUserInteraction(Document&) final { }
    String decodeDocumentBytes(DocumentWriter&, std::span<const uint8_t>) final { return { }; }
    String flushDocumentBytes(DocumentWriter&) final { return { }; }
    std::unique_ptr<DocumentEditing> createEditing(Document&) final { return makeUnique<NullDocumentEditing>(); }
    std::unique_ptr<AXNotificationSink> createAXSink(Document&) final { return nullptr; }
    Ref<ResourceRequester> createResourceRequester(Document& document, DocumentHost*) final
    {
        auto requester = adoptRef(*new NullResourceRequester);
        requester->setDocument(&document);
        return requester;
    }
    std::unique_ptr<PasteboardContext> createPasteboardContext(std::optional<PageIdentifier>) final { return makeUnique<NullPasteboardContext>(); }
    RefPtr<WindowServices> createWindow(Document&) final { return nullptr; }
    void updateStyleForAllPagesAfterGlobalChangeInEnvironment() final { }
    // The standalone DOM provider has no resource cache.
    void removeRequestFromSessionCaches(ScriptExecutionContext&, const ResourceRequest&) final { }
    String sanitizeMarkup(const String& markup, Document* document, MSOListQuirks quirks, NOESCAPE const Function<void(DocumentFragment&)>& fragmentSanitizer, NOESCAPE const Function<void(Element&)>& postLayoutSanitizer) final
    {
        // A DOM-only build cannot create the staging Page. Never silently
        // discard markup when the runtime's sanitizer is unavailable.
        RELEASE_ASSERT(markupProviderInitializer);
        markupProviderInitializer();
        return DocumentServicesProvider::current().sanitizeMarkup(markup, document, quirks, fragmentSanitizer, postLayoutSanitizer);
    }
};
DocumentServicesProvider* registeredProvider;
unsigned pageCount;
} // namespace
DocumentServicesProvider& DocumentServicesProvider::current()
{
    if (registeredProvider)
        return *registeredProvider;
    static NeverDestroyed<NullDocumentServicesProvider> provider;
    return provider.get();
}
void DocumentServicesProvider::registerMarkupProviderInitializer(void (*initializer)())
{
    RELEASE_ASSERT(!markupProviderInitializer || markupProviderInitializer == initializer);
    markupProviderInitializer = initializer;
}

static bool highPrecisionTimeRequested;

void DocumentServicesProvider::requestHighPrecisionTime()
{
    highPrecisionTimeRequested = true;
    current().allowHighPrecisionTime();
}

void DocumentServicesProvider::registerProvider(DocumentServicesProvider& provider)
{
    if (highPrecisionTimeRequested)
        provider.allowHighPrecisionTime();
    RELEASE_ASSERT(!registeredProvider || registeredProvider == &provider);
    registeredProvider = &provider;
}
const StyleEnvironment& DocumentServicesProvider::nullStyleEnvironment()
{
    static NeverDestroyed<NullStyleEnvironment> environment;
    return environment.get();
}
unsigned DocumentServicesProvider::nonUtilityPageCount() { return pageCount; }
void DocumentServicesProvider::incrementNonUtilityPageCount() { ++pageCount; }
void DocumentServicesProvider::decrementNonUtilityPageCount() { ASSERT(pageCount); --pageCount; }
} // namespace WebCore
