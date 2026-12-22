/*
 * Copyright (C) 2003-2025 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once
#include <WebCore/AXNotificationSink.h>
#include <WebCore/AccessibilityLayer.h>
#include <WebCore/EditableRootWalk.h>

#include <WebCore/AXAnnouncementTypes.h>
#include <WebCore/AXObjectTypes.h>
#include <WebCore/AXTextStateChangeIntent.h>
#include <WebCore/AXTreeStore.h>
#include <WebCore/AccessibilityObject.h>
#include <WebCore/AccessibilityRemoteToken.h>
#include <WebCore/SimpleRange.h>
#include <WebCore/StyleChange.h>
#include <WebCore/Timer.h>
#include <WebCore/VisibleUnits.h>
#include <wtf/CheckedRef.h>
#include <wtf/Deque.h>
#include <wtf/HashMap.h>
#include <wtf/HashSet.h>
#include <wtf/ListHashSet.h>
#include <wtf/WeakHashMap.h>
#include <wtf/WeakHashSet.h>
#include <wtf/WeakListHashSet.h>

OBJC_CLASS NSMutableArray;
OBJC_CLASS NSString;

namespace WTF {
class TextStream;
}

namespace WebCore {

class AXComputedObjectAttributeCache;
class AXRemoteFrame;
class AccessibilityNodeObject;
class AccessibilityObject;
class AccessibilityRenderObject;
class AccessibilitySpinButton;
class Document;
class HTMLAreaElement;
class HTMLDetailsElement;
class HTMLSelectElement;
class HTMLTableElement;
class HTMLTextFormControlElement;
class Node;
class Page;
class RemoteFrame;
class RenderBlock;
class RenderBlockFlow;
class RenderImage;

class AXTextMarker;

namespace Style {
class ComputedStyle;
struct Difference;
}

class RenderObject;
class RenderText;
class RenderWidget;
class Scrollbar;
class ScrollView;
class SpinButtonElement;
class VisiblePosition;
class Widget;

struct AXTextStateChangeIntent;
struct AriaNotifyOptions;
struct TextMarkerData;

enum class AXNotification : uint8_t;
enum class AXStreamOptions : uint16_t;
enum class AXProperty : uint16_t;
enum class LiveRegionStatus: uint8_t;


struct AXTreeData {
    String liveTree;
    String isolatedTree;
    // Captures warnings about the tree state that could result in poor user-facing
    // behavior. These are gathered while capturing the structural tree data stored
    // in the other member variables.
    Vector<String> warnings;

    void dumpToStderr() const
    {
        for (const String& warning : warnings)
            SAFE_FPRINTF(stderr, "WARNING: %s\n", warning.utf8());
        SAFE_FPRINTF(stderr, "==AX Trees (PID %d)==\n%s\n%s\n", getpid(), liveTree.utf8(), isolatedTree.utf8());
    }
};

// When this is updated, WebCoreArgumentCoders.serialization.in must be updated as well.
struct AXDebugInfo {
    AccessibilityMode accessibilityMode;
    String liveTree;
    String isolatedTree;
    Vector<String> warnings;
    uint64_t remoteTokenHash;
    uint64_t webProcessLocalTokenHash;
};

// When this is updated, WebCoreArgumentCoders.serialization.in must be updated as well.
struct AriaNotifyData {
    String message;
    NotifyPriority priority { NotifyPriority::Normal };
    InterruptBehavior interrupt { InterruptBehavior::None };
    String language;

    String debugDescription() const
    {
        auto priorityString = [&] {
            switch (priority) {
            case NotifyPriority::Normal:
                return "normal"_s;
            case NotifyPriority::High:
                return "high"_s;
            }
            return "unknown"_s;
        };
        auto interruptString = [&] {
            switch (interrupt) {
            case InterruptBehavior::None:
                return "none"_s;
            case InterruptBehavior::All:
                return "all"_s;
            case InterruptBehavior::Pending:
                return "pending"_s;
            }
            return "unknown"_s;
        };
        return makeString("AriaNotifyData { message: \""_s, message, "\", priority: "_s, priorityString(), ", interrupt: "_s, interruptString(), ", language: \""_s, language, "\" }"_s);
    }
};

struct AXNotificationWithData {
    using DataVariant = Variant<std::monostate, AriaNotifyData
    >;

    AXNotification notification;
    DataVariant data;

    AXNotificationWithData(AXNotification notification)
        : notification(notification)
        , data(std::monostate { }) { }

    AXNotificationWithData(AXNotification notification, const AriaNotifyData& data)
        : notification(notification), data(data) { }

    String debugDescription() const;
};

class AccessibilityReplacedText {
public:
    AccessibilityReplacedText() = default;
    AccessibilityReplacedText(const VisibleSelection&);
    void postTextStateChangeNotification(AXObjectCache*, AXTextEditType, const String&, const VisibleSelection&);
    const VisiblePositionIndexRange& replacedRange() LIFETIME_BOUND { return m_replacedRange; }
protected:
    String m_replacedText;
    VisiblePositionIndexRange m_replacedRange;
};

enum class AXTextChange : uint8_t { Inserted, Deleted, Replaced, AttributesChanged };

// PostTarget moved to dom/AXNotificationSink.h.

struct DeferredNotificationData {
    // The renderer or element to post a notification for.
    SingleThreadWeakPtr<RenderObject> renderer { nullptr };
    WeakPtr<Element, WeakPtrImplWithEventTargetData> element { nullptr };
    // The notification to post.
    AXNotification notification;

    DeferredNotificationData() = delete;

    explicit DeferredNotificationData(RenderObject& renderer, AXNotification notification)
        : renderer(renderer)
        , notification(notification)
    { }
};

DECLARE_ALLOCATOR_WITH_HEAP_IDENTIFIER(AXObjectCache);
class AXObjectCache final : public AXNotificationSink, public TextControlClassifier, public CanMakeCheckedPtr<AXObjectCache>
    , public AXTreeStore<AXObjectCache> {
    WTF_MAKE_NONCOPYABLE(AXObjectCache);
    WTF_MAKE_TZONE_ALLOCATED(AXObjectCache);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(AXObjectCache);
    friend class AXTextMarker;
    friend WTF::TextStream& operator<<(WTF::TextStream&, AXObjectCache&);
public:
    OVERRIDE_ABSTRACT_CAN_MAKE_CHECKEDPTR(CanMakeCheckedPtr<AXObjectCache>);
    // A cache for one document; it needs no frame. frameID identifies its tree (see frameID()).
    AXObjectCache(Document&, FrameIdentifier frameID);
    ~AXObjectCache();

    String debugDescription() const;

    // The root object of a document's tree: the scroll view of the document's frame view when it has one, as before;
    // without a frame view, the document's own object (its web area). Null when accessibility is off.
    WEBCORE_EXPORT AXCoreObject* rootObjectForDocument(Document&);
    AccessibilityObject* rootWebArea();

    // Creation/retrieval of AX objects associated with a DOM or RenderTree object.
    inline AccessibilityObject* getOrCreate(RenderObject* renderer)
    {
        return renderer ? getOrCreate(*renderer) : nullptr;
    }
    AccessibilityObject* getOrCreate(RenderObject&);

    inline AccessibilityObject* getOrCreate(Widget* widget)
    {
        return widget ? getOrCreate(*widget) : nullptr;
    }
    AccessibilityObject* getOrCreate(Widget&);

    enum class IsPartOfRelation : bool { No, Yes };
    inline AccessibilityObject* getOrCreate(Node* node, IsPartOfRelation isPartOfRelation = IsPartOfRelation::No)
    {
        return node ? getOrCreate(*node, isPartOfRelation) : nullptr;
    }
    AccessibilityObject* getOrCreate(Node&, IsPartOfRelation = IsPartOfRelation::No);
    AccessibilityObject* getOrCreate(Element&, IsPartOfRelation = IsPartOfRelation::No);
    // Out-of-line implementations (necessary for use outside of WebCore). Our inlined
    // implementations (important for performance inside WebCore) cannot be exported.
    WEBCORE_EXPORT AccessibilityObject* exportedGetOrCreate(Node&);
    WEBCORE_EXPORT AccessibilityObject* exportedGetOrCreate(Node*);

    // used for objects without backing elements
    AccessibilityObject* create(AccessibilityRole);
    Ref<AccessibilitySpinButton> createSpinButton(SpinButtonElement&);

    // Will only return the AccessibilityObject if it already exists.
    inline AccessibilityObject* get(RenderObject* renderer) const
    {
        return renderer ? get(*renderer) : nullptr;
    }
    inline AccessibilityObject* get(RenderObject& renderer) const
    {
        std::optional axID = getAXID(renderer);
        return axID ? m_objects.get(*axID) : nullptr;
    }

    inline AccessibilityObject* get(Widget* widget) const
    {
        return widget ? get(*widget) : nullptr;
    }
    inline AccessibilityObject* get(Widget& widget) const
    {
        auto axID = m_widgetIdMapping.getOptional(widget);
        return axID ? m_objects.get(*axID) : nullptr;
    }

    inline AccessibilityObject* get(Node* node) const
    {
        return node ? get(*node) : nullptr;
    }
    AccessibilityObject* get(Node&) const;
    inline AccessibilityObject* get(Element& element) const
    {
        return m_nodeObjectMapping.get(element);
    }
    std::optional<AXID> getAXID(RenderObject&) const;

    void remove(RenderObject&) final;
    void remove(Node&) final;
    void remove(Widget&) final;
    void remove(std::optional<AXID> axID)
    {
        if (axID)
            remove(*axID);
    }
    void remove(AXID);

private:
    using DOMObjectVariant = Variant<std::nullptr_t, RenderObject*, Node*, Widget*>;
    void cacheAndInitializeWrapper(AccessibilityObject&, DOMObjectVariant = nullptr);
    void attachWrapper(AccessibilityObject&);

    AccessibilityObject* getOrCreateSlow(Node&, IsPartOfRelation);
    AccessibilityObject* getOrCreateSlow(Widget&);

public:
    void onPageActivityStateChange(OptionSet<ActivityState>) final;
    void setPageActivityState(OptionSet<ActivityState> state) { m_pageActivityState = state; }
    OptionSet<ActivityState> pageActivityState() const { return m_pageActivityState; }

    inline void childrenChanged(Node& node) final
    {
        if (!node.renderer()) {
            // We only need to handle DOM changes for things that don't have renderers.
            // If something does have a renderer, we would already get children-changed notifications
            // from the render tree.
            childrenChanged(RefPtr { get(node) }.get());
        }
    }
    void childrenChanged(RenderObject&, RenderObject* newChild = nullptr) final;
    void childrenChanged(AccessibilityObject*);
    void onDetailsSummarySlotChange(const HTMLDetailsElement&) final;
    void onDragElementChanged(Element* oldElement, Element* newElement) final;
    void onDraggingStarted(Element&);
    void onDraggingEnded(Element&);
    void onDraggingEnteredDropZone(Element&);
    void onDraggingExitedDropZone(Element&);
    void onDraggingDropped(Element&);
    void onEventListenerAdded(Node&, const AtomString& eventType) final;
    void onEventListenerRemoved(Node&, const AtomString& eventType) final;
    void onFocusChange(Element* oldElement, Element* newElement) final;
    void onFrameSelectionFocusedOrActiveStateChanged(Document&) final;
    void onInertOrVisibilityChange(RenderElement&) final;
    void onPopoverToggle(const HTMLElement&) final;
    void onRadioGroupMembershipChanged(HTMLElement&) final;
    void onRemoteFrameGainedFocus(RemoteFrame&) final;
    void onScrollbarFrameRectChange(const Scrollbar&) final;
    void onSelectedOptionChanged(Element&) final;
    void onSelectedOptionChanged(HTMLSelectElement&, int optionIndex) final;
    void onSelectedTextChanged(const VisiblePositionRange&, AccessibilityObject* = nullptr);
    void onSlottedContentChange(const HTMLSlotElement&) final;
    void onStyleChange(Element&, OptionSet<Style::Change>, const Style::ComputedStyle* oldStyle, const Style::ComputedStyle* newStyle) final;
    void onStyleChange(RenderText&, Style::Difference, const Style::ComputedStyle* oldStyle, const Style::ComputedStyle& newStyle) final;
    void onTextSecurityChanged(HTMLInputElement&) final;
    void onTitleChange(Document&) final;
    void onValidityChange(Element&) final;
    void onTextCompositionChange(Node&, CompositionState, bool, const String&, size_t, bool);
    void onTextCompositionChange(Node&, TextCompositionState, bool, const String&, size_t, bool) final;
    void onWidgetVisibilityChanged(RenderWidget&) final;
    void onPostRenderingUpdate() final;
    void valueChanged(Element&) final;
    void checkedStateChanged(Element&) final;
    void autofillTypeChanged(HTMLInputElement&) final;
    void handleRoleChanged(AccessibilityObject&, AccessibilityRole previousRole);
    void handleReferenceTargetChanged() final;

    void onRendererCreated(Node&) final;

    void onLaidOutInlineContent(const RenderBlockFlow&) final;
    const Vector<AXStitchGroup>* stitchGroupsOwnedBy(AccessibilityObject&);

    void updateLoadingProgress(double);
    void loadingFinished() { updateLoadingProgress(1); }
    double loadingProgress() const { return m_loadingProgress; }

    // G7 P0A: AXNotificationSink operations that forward to the methods above and below (design S2, S4).
    void onPageLoadProgress(double estimatedProgress) final { updateLoadingProgress(estimatedProgress); }
    void onPageLoadComplete() final { loadingFinished(); }
    void onDragEvent(Element&, const AtomString& eventType) final;
    void postTextStateChange(const Position&, const AXTextStateChangeIntent&, const VisibleSelection&) final;
    void postTextStateChange(Node*, AXTextEditType, const String&, const VisiblePosition&) final;
    void postTextReplacement(Node*, AXTextEditType deletionType, const String& deletedText, AXTextEditType insertionType, const String& insertedText, const VisiblePosition&) final;
    void postTextReplacement(const AXTextReplacement&, const String& insertedText) final;
    String accessibilityText(const VisiblePositionRange&) final;
    void onAccessibilityPaintStarted() final { }
    void onAccessibilityPaintFinished() final { }
    void scheduleObjectRegionsUpdate(bool = false) final { }
    // The interaction runtime this cache reaches (G7 S3). Set by AXAccessibilityLayer::createSink, which is the only way a cache
    // is built since AXN1 (PageRuntimeServicesProvider::createAXSink goes through accessibilityLayer()), so a null host is a bug.
    // The host is process-lifetime (installed once, never torn down). The two page-free operations
    // (selectionExtendedToLineBoundary, scrollRectToVisible) are NOT reached through here: use accessibilityPageFreeOperations().
    static constexpr bool runtimeHostIsAlwaysSet { true };
    AccessibilityRuntimeHost* runtimeHost() const
    {
        ASSERT(!runtimeHostIsAlwaysSet || m_runtimeHost);
        return m_runtimeHost.get();
    }
    // Also takes the loading progress and the activity state that the page has when the cache is created, which the host knows.
    void setRuntimeHost(AccessibilityRuntimeHost&);
    // The construction PageRuntimeServicesProvider::createAXSink performed, plus the runtime host (G7 S1). Null when accessibility is off or the document has no frame.
    static std::unique_ptr<AXObjectCache> create(Document&, AccessibilityRuntimeHost&);

    void onTopDocumentLoaded(RenderObject&);
    void onNonTopDocumentLoaded(RenderObject&);
    void onTopDocumentLoaded(RenderView&) final;
    void onNonTopDocumentLoaded(RenderView&) final;
    void handlePageEditibilityChanged(Document&) final;
    void onAutocorrectionOccured(Element&) final;
    void onEditableTextValueChanged(Node&) final;
    void onDocumentInitialFocus(Node&) final;
    void onLayoutComplete(RenderObject&) final;

    struct AttributeChange {
        WeakPtr<Element, WeakPtrImplWithEventTargetData> element { nullptr };
        QualifiedName attrName;
        AtomString oldValue;
        AtomString newValue;
    };
    struct DeferredRemoteFrameFocus {
        // The view of the remote frame that gained focus (the cache knows a remote frame only by its view).
        SingleThreadWeakPtr<Widget> remoteFrameView;
        WeakPtr<Element, WeakPtrImplWithEventTargetData> oldFocusedElement;
    };

    using DeferredCollection = Variant<HashMap<Element*, String>
        , HashSet<AXID>
        , ListHashSet<Node*>
        , ListHashSet<Ref<AccessibilityObject>>
        , Vector<AttributeChange>
        , Vector<std::pair<Node*, Node*>>
        , WeakHashSet<Element, WeakPtrImplWithEventTargetData>
        , WeakHashSet<HTMLTableElement, WeakPtrImplWithEventTargetData>
        , WeakHashSet<AccessibilityObject>
        , WeakHashSet<AccessibilityNodeObject>
        , WeakListHashSet<Node, WeakPtrImplWithEventTargetData>
        , WeakListHashSet<Element, WeakPtrImplWithEventTargetData>
        , WeakHashMap<Element, String, WeakPtrImplWithEventTargetData>>;
    void deferFocusedUIElementChangeIfNeeded(Node* oldFocusedNode, Node* newFocusedNode);
    void deferModalChange(Element&);
    void deferMenuListValueChange(Element*);
    void deferElementAddedOrRemoved(Element*);
    void NODELETE handleScrolledToAnchor(const Node& anchorNode) final;
    void onScrollbarUpdate(ScrollView&) final;
    void onRemoteFrameInitialized(AXRemoteFrame&);

    bool isRetrievingCurrentModalNode() { return m_isRetrievingCurrentModalNode; }
    Node* modalNode();

    void deferAttributeChangeIfNeeded(Element&, const QualifiedName&, const AtomString&, const AtomString&) final;

    // True for the attributes in relationAttributes() (aria-labelledby, aria-owns, etc.).
    static bool isRelationAttribute(const QualifiedName&);
    // Records that an element carries a relation attribute so the next relations rebuild includes it.
    void trackRelationAttributeElement(Element&) final;

    void recomputeIsIgnored(RenderObject&);
    void recomputeIsIgnored(Node*);

    enum class ForceAXThreadMode : bool { No, Yes };
    static void enableAccessibility(ForceAXThreadMode = ForceAXThreadMode::No);
    // Resets mode to Off without notifying the UI process, so the change
    // stays local to this web process. Used by Internals::resetToConsistentState
    // to avoid interfering with other web content processes running tests.
    WEBCORE_EXPORT static void disableAccessibilityForTesting();
    WEBCORE_EXPORT static std::optional<AccessibilityMode> attemptMainThreadModeTransition();
    WEBCORE_EXPORT static std::atomic<AccessibilityMode> gAccessibilityMode;
    static AccessibilityMode accessibilityMode() { return gAccessibilityMode.load(std::memory_order_relaxed); }

    using SyncModeToOtherProcessesCallback = Function<void(AccessibilityMode)>;
    WEBCORE_EXPORT static void setSyncModeToOtherProcessesCallback(SyncModeToOtherProcessesCallback&&);

    static bool forceDeferredSpellChecking();
    static void setForceDeferredSpellChecking(bool);
    static bool shouldSpellCheck() { return true; }

    // The object that has focus on the page of the given document, wherever on the page the focus is.
    WEBCORE_EXPORT AccessibilityObject* focusedObjectForPage(const Document&);
    WEBCORE_EXPORT AccessibilityObject* focusedObjectForLocalFrame();

    // Enhanced user interface accessibility can be toggled by the assistive technology.
    WEBCORE_EXPORT static void setEnhancedUserInterfaceAccessibility(bool flag);

    static bool accessibilityEnabled();
    WEBCORE_EXPORT static bool NODELETE accessibilityEnhancedUserInterfaceEnabled();
    static bool isAXTextStitchingEnabled() { return gAccessibilityTextStitchingEnabled; }
    WEBCORE_EXPORT static bool NODELETE isAXThreadHitTestingEnabled();

    static bool forceInitialFrameCaching() { return gForceInitialFrameCaching; }
    WEBCORE_EXPORT static void NODELETE setForceInitialFrameCaching(bool);

    const Element* rootAXEditableElement(const Node*);
    TextControlClassifier& editableRootTextControlClassifier() final { return *this; }
    bool isEditableRootTextControl(const Element& element) final { return elementIsTextControl(element); }
    bool elementIsTextControl(const Element&);

    AccessibilityObject* objectForID(const AXID id) const { return m_objects.get(id); }
    template<typename U> Vector<Ref<AXCoreObject>> objectsForIDs(const U&) const;
    Node* nodeForID(std::optional<AXID>) const;

    NO_RETURN_DUE_TO_ASSERT void onPaint(const RenderObject&, IntRect&&) const final { ASSERT_NOT_REACHED(); }
    NO_RETURN_DUE_TO_ASSERT void onPaint(const Widget&, IntRect&&) const final { ASSERT_NOT_REACHED(); }
    NO_RETURN_DUE_TO_ASSERT void onPaint(const RenderText&, size_t) final { ASSERT_NOT_REACHED(); }

    // Text marker utilities.
    std::optional<TextMarkerData> textMarkerDataForVisiblePosition(const VisiblePosition&, TextMarkerOrigin = static_cast<TextMarkerOrigin>(0));
    TextMarkerData textMarkerDataForCharacterOffset(const CharacterOffset&, TextMarkerOrigin = static_cast<TextMarkerOrigin>(0));
    TextMarkerData textMarkerDataForNextCharacterOffset(const CharacterOffset&);
    AXTextMarker nextTextMarker(const AXTextMarker&);
    TextMarkerData textMarkerDataForPreviousCharacterOffset(const CharacterOffset&);
    AXTextMarker previousTextMarker(const AXTextMarker&);
    VisiblePosition visiblePositionForTextMarkerData(const TextMarkerData&);
    CharacterOffset characterOffsetForTextMarkerData(const TextMarkerData&);
    // Use ignoreNextNodeStart/ignorePreviousNodeEnd to determine the behavior when we are at node boundary.
    CharacterOffset nextCharacterOffset(const CharacterOffset&, bool ignoreNextNodeStart = true);
    CharacterOffset previousCharacterOffset(const CharacterOffset&, bool ignorePreviousNodeEnd = true);
    TextMarkerData startOrEndTextMarkerDataForRange(const SimpleRange&, bool);
    CharacterOffset startOrEndCharacterOffsetForRange(const SimpleRange&, bool, bool enterTextControls = false);
    AccessibilityObject* objectForTextMarkerData(const TextMarkerData&);
    std::optional<SimpleRange> rangeForUnorderedCharacterOffsets(const CharacterOffset&, const CharacterOffset&);
    static SimpleRange rangeForNodeContents(Node&);
    static unsigned lengthForRange(const SimpleRange&);

    // Word boundary
    CharacterOffset nextWordEndCharacterOffset(const CharacterOffset&);
    CharacterOffset previousWordStartCharacterOffset(const CharacterOffset&);
    std::optional<SimpleRange> leftWordRange(const CharacterOffset&);
    std::optional<SimpleRange> rightWordRange(const CharacterOffset&);

    // Paragraph
    std::optional<SimpleRange> paragraphForCharacterOffset(const CharacterOffset&);
    CharacterOffset nextParagraphEndCharacterOffset(const CharacterOffset&);
    CharacterOffset previousParagraphStartCharacterOffset(const CharacterOffset&);

    // Sentence
    std::optional<SimpleRange> sentenceForCharacterOffset(const CharacterOffset&);
    CharacterOffset nextSentenceEndCharacterOffset(const CharacterOffset&);
    CharacterOffset previousSentenceStartCharacterOffset(const CharacterOffset&);

    // Bounds
    CharacterOffset characterOffsetForPoint(const IntPoint&, AXCoreObject*);
    IntRect absoluteCaretBoundsForCharacterOffset(const CharacterOffset&);
    CharacterOffset characterOffsetForBounds(const IntRect&, bool);

    // Lines
    CharacterOffset endCharacterOffsetOfLine(const CharacterOffset&);
    CharacterOffset startCharacterOffsetOfLine(const CharacterOffset&);

    // Index
    CharacterOffset characterOffsetForIndex(int, const AXCoreObject*);

    void postNotification(RenderObject*, AXNotification, PostTarget = PostTarget::Element) final;
    void postNotification(Node*, AXNotification, PostTarget = PostTarget::Element) final;
    void postNotification(AccessibilityObject*, Document*, AXNotification, PostTarget = PostTarget::Element);
    void postNotification(AccessibilityObject* object, AXNotification notification)
    {
        if (object)
            postNotification(*object, notification);
    }
    void postNotification(AccessibilityObject&, AXNotification);
    void postDeferredNotification(RenderObject&, AXNotification);
    void postARIANotifyNotification(Node&, const String&, const AriaNotifyOptions&) final;
    // Requests clients to announce to the user the given message in the way they deem appropriate.
    WEBCORE_EXPORT void announce(const String&);

    void NODELETE setTextSelectionIntent(const AXTextStateChangeIntent&) final;
    void NODELETE setIsSynchronizingSelection(bool);

    // While non-std::nullopt, a focus change onto the given element will not be surfaced to assistive
    // technology. A null target suppresses a *clearing* of focus instead.
    void beginSuppressingFocusChange(Element* target) { m_suppressedFocusChange = WeakPtr { target }; }
    void endSuppressingFocusChange() { m_suppressedFocusChange = std::nullopt; }

    void postTextStateChangeNotification(Node*, AXTextEditType, const String&, const VisiblePosition&);
    void postTextReplacementNotification(Node*, AXTextEditType deletionType, const String& deletedText, AXTextEditType insertionType, const String& insertedText, const VisiblePosition&);
    void postTextReplacementNotificationForTextControl(HTMLTextFormControlElement&, const String& deletedText, const String& insertedText);
    void postTextStateChangeNotification(Node*, const AXTextStateChangeIntent&, const VisibleSelection&);
    void postTextStateChangeNotification(const Position&, const AXTextStateChangeIntent&, const VisibleSelection&);
    void postLiveRegionChangeNotification(AccessibilityObject&);

    // Testing-only: number of times a live region snapshot has been (re)computed since the last reset.
    WEBCORE_EXPORT unsigned liveRegionSnapshotBuildCount() const;
    WEBCORE_EXPORT void resetLiveRegionSnapshotBuildCount();

    void frameLoadingEventNotification(LocalFrame*, AXLoadingEvent) final;

    void prepareForDocumentDestruction(const Document&) final;

    void startCachingComputedObjectAttributesUntilTreeMutates();
    void stopCachingComputedObjectAttributes();

    AXComputedObjectAttributeCache* computedObjectAttributeCache() LIFETIME_BOUND { return m_computedObjectAttributeCache.get(); }

    Document* document() const;
    // The identifier the isolated tree and the frame geometry are keyed by: the frame's, or, for a document without a
    // frame, one generated for the cache (AXObjectCache::create).
    FrameIdentifier frameID() const { return m_frameID; }

    IntPoint mapScreenPointToPagePoint(const IntPoint&) const;

    void objectBecameIgnored(const AccessibilityObject&);
    void objectBecameUnignored(const AccessibilityObject&);
    static bool isMockObjectOrWebAreaRole(AccessibilityRole role)
    {
        switch (role) {
        case AccessibilityRole::WebArea:
        case AccessibilityRole::ScrollArea:
        case AccessibilityRole::ScrollBar:
        case AccessibilityRole::LocalFrame:
        case AccessibilityRole::FrameHost:
        case AccessibilityRole::RemoteFrame:
        case AccessibilityRole::SliderThumb:
        case AccessibilityRole::SpinButton:
        case AccessibilityRole::SpinButtonPart:
        case AccessibilityRole::MenuListPopup:
        case AccessibilityRole::Column:
        case AccessibilityRole::TableHeaderContainer:
            return true;
        default:
            return false;
        }
    }
    void incrementUnignoredContentObjectCount(AccessibilityRole role)
    {
        if (!isMockObjectOrWebAreaRole(role))
            ++m_unignoredContentObjectCount;
    }
    void decrementUnignoredContentObjectCount(AccessibilityRole role)
    {
        if (isMockObjectOrWebAreaRole(role))
            return;
        AX_ASSERT(m_unignoredContentObjectCount);
        if (m_unignoredContentObjectCount)
            --m_unignoredContentObjectCount;
    }

    void deferRecomputeIsIgnoredIfNeeded(Element*) final;
    void deferRecomputeIsIgnored(Element*) final;
    void deferRecomputeTableIsExposed(Element*);
    void deferRecomputeTableCellSlots(AccessibilityNodeObject&);
    void deferTextChangedIfNeeded(Node*) final;
    void deferSelectedChildrenChangedIfNeeded(Element&) final;
    WEBCORE_EXPORT void performDeferredCacheUpdate(ForceLayout) final;
    void deferTextReplacementNotificationForTextControl(HTMLTextFormControlElement&, const String& previousValue) final;

    std::optional<SimpleRange> rangeMatchesTextNearRange(const SimpleRange&, const String&);

    static ASCIILiteral notificationPlatformName(AXNotification);

    WEBCORE_EXPORT AXTreeData treeData(std::optional<OptionSet<AXStreamOptions>> = std::nullopt) final;

    enum class UpdateRelations : bool { No, Yes };
    // Returns the IDs of the objects that relate to the given object with the specified relationship.
    std::optional<ListHashSet<AXID>> relatedObjectIDsFor(const AXCoreObject&, AXRelation, UpdateRelations = UpdateRelations::Yes);
    void updateRelations(Element&, const QualifiedName&) final;
    bool hasAriaOwnsRelations() const { return m_relationsNeedUpdate || m_hasAriaOwnsRelations; }

    void setWillPresentDatePopover(bool) final { }

    void willUpdateObjectRegions() final { }
    void updateCachedTextOfAssociatedObjects(AccessibilityObject&);

protected:
    void postPlatformNotification(AccessibilityObject&, AXNotification);
    void platformHandleFocusedUIElementChanged(AccessibilityObject* oldFocus, AccessibilityObject* newFocus);

    void platformPerformDeferredCacheUpdate();

    void postTextSelectionChangePlatformNotification(AccessibilityObject*, const AXTextStateChangeIntent&, const VisibleSelection&);
    void postTextStateChangePlatformNotification(AccessibilityObject*, AXTextEditType, const String&, const VisiblePosition&);
    void postTextReplacementPlatformNotification(AccessibilityObject*, AXTextEditType, const String&, AXTextEditType, const String&, const VisiblePosition&);
    void postTextReplacementPlatformNotificationForTextControl(AccessibilityObject*, const String& deletedText, const String& insertedText);

    void postPlatformAnnouncementNotification(const String&) { }
    void postPlatformARIANotifyNotification(AccessibilityObject&, const AriaNotifyData&) { }

    void frameLoadingEventPlatformNotification(RenderView*, AXLoadingEvent);
    void handleLabelChanged(AccessibilityObject*);

    // CharacterOffset functions.
    enum TraverseOption { TraverseOptionDefault = 1 << 0, TraverseOptionToNodeEnd = 1 << 1, TraverseOptionIncludeStart = 1 << 2, TraverseOptionValidateOffset = 1 << 3, TraverseOptionDoNotEnterTextControls = 1 << 4 };
    Node* NODELETE nextNode(Node*) const;
    Node* NODELETE previousNode(Node*) const;
    CharacterOffset traverseToOffsetInRange(const SimpleRange&, int, TraverseOption = TraverseOptionDefault, bool stayWithinRange = false);
public:
    VisiblePosition visiblePositionFromCharacterOffset(const CharacterOffset&);
protected:
    CharacterOffset characterOffsetFromVisiblePosition(const VisiblePosition&);
    char32_t characterAfter(const CharacterOffset&);
    char32_t characterBefore(const CharacterOffset&);
    CharacterOffset characterOffsetForNodeAndOffset(Node&, int, TraverseOption = TraverseOptionDefault);

    enum class NeedsContextAtParagraphStart : bool { No, Yes };
    CharacterOffset previousBoundary(const CharacterOffset&, BoundarySearchFunction, NeedsContextAtParagraphStart = NeedsContextAtParagraphStart::No);
    CharacterOffset nextBoundary(const CharacterOffset&, BoundarySearchFunction);
    CharacterOffset startCharacterOffsetOfWord(const CharacterOffset&, WordSide = WordSide::RightWordIfOnBoundary);
    CharacterOffset endCharacterOffsetOfWord(const CharacterOffset&, WordSide = WordSide::RightWordIfOnBoundary);
    CharacterOffset startCharacterOffsetOfParagraph(const CharacterOffset&, EditingBoundaryCrossingRule = CannotCrossEditingBoundary);
    CharacterOffset endCharacterOffsetOfParagraph(const CharacterOffset&, EditingBoundaryCrossingRule = CannotCrossEditingBoundary);
    CharacterOffset startCharacterOffsetOfSentence(const CharacterOffset&);
    CharacterOffset endCharacterOffsetOfSentence(const CharacterOffset&);
    CharacterOffset characterOffsetForPoint(const IntPoint&);
    LayoutRect localCaretRectForCharacterOffset(RenderObject*&, const CharacterOffset&);
    bool shouldSkipBoundary(const CharacterOffset&, const CharacterOffset&);
private:
    // Returns the object or nearest render-tree ancestor object that is already created (i.e.
    // retrievable by |get|, not |getOrCreate|).
    AccessibilityObject* getIncludingAncestors(RenderObject&) const;

    // The AX focus is more finegrained than the notion of focused Node. This method handles those cases where the focused AX object is a descendant or a sub-part of the focused Node.
    AccessibilityObject* focusedObjectForNode(Node*);
    static AccessibilityObject* focusedImageMapUIElement(HTMLAreaElement&);

    void notificationPostTimerFired();
    void enqueueNotificationToPost(Ref<AccessibilityObject>&&, AXNotificationWithData&&);

    void liveRegionChangedNotificationPostTimerFired();

    void performCacheUpdateTimerFired() { performDeferredCacheUpdate(ForceLayout::No); }

    void postTextStateChangeNotification(AccessibilityObject*, const AXTextStateChangeIntent&, const VisibleSelection&);

    void deferRowspanChange(AccessibilityObject*);
    void handleChildrenChanged(AccessibilityObject&);
    void handleAllDeferredChildrenChanged();
    void handleInputTypeChanged(Element&);
    void handleRoleChanged(Element&, const AtomString&, const AtomString&);
    void handleARIARoleDescriptionChanged(Element&);
    void handleMenuOpened(Element&);
    void handleLiveRegionCreated(Element&);
    void handleMenuItemSelected(Element*);
    void handleTabPanelSelected(Element*, Element*);
    void handleRowCountChanged(AccessibilityObject*, Document*);
    void handleAttributeChange(Element*, const QualifiedName&, const AtomString&, const AtomString&);
    void handleClickHandlerChanged(Node&, const AtomString& eventType);
    bool shouldProcessAttributeChange(Element*, const QualifiedName&);
    void selectedChildrenChanged(Node*);
    void selectedChildrenChanged(RenderObject*);
    void handleScrollbarUpdate(ScrollView&);
    void handleActiveDescendantChange(Element&, const AtomString&, const AtomString&);
    void handleAriaExpandedChange(Element&);
    void handleAriaHiddenChange(Element&);
    enum class UpdateModal : bool { No, Yes };
    void handleFocusedUIElementChanged(Element* oldFocus, Element* newFocus, UpdateModal = UpdateModal::Yes);
    void handleRemoteFrameGainedFocus(Widget& remoteFrameView, Element* oldFocusedElement);
    // The root of a document's live (main-thread) tree, as rootObjectForDocument describes it.
    AccessibilityObject* liveTreeRootObject(Document&);
    void handleMenuListValueChanged(Element&);
    void handleTextChanged(AccessibilityObject*);
    void handleRecomputeCellSlots(AccessibilityNodeObject&);
    void handleDeferredNotification(const DeferredNotificationData&);
    void handleDeferredPopoverToggle(AccessibilityObject&);

    // aria-modal or modal <dialog> related
    bool isModalElement(Element&) const;
    void findModalNodes();
    void updateCurrentModalNode();
    bool modalElementHasAccessibleContent(Element&);

    void setDirtyStitchGroups(const RenderBlock&);

    // Relationships between objects.
    static Vector<QualifiedName>& relationAttributes();
    AXRelation NODELETE attributeToRelationType(const QualifiedName&);
    enum class AddSymmetricRelation : bool { No, Yes };
    static AXRelation NODELETE symmetricRelation(AXRelation);
    bool addRelation(Element&, Element&, AXRelation);
    bool addRelation(AccessibilityObject*, AccessibilityObject*, AXRelation, AddSymmetricRelation = AddSymmetricRelation::Yes);
    bool addRelation(Element&, const QualifiedName&);
    void addLabelForRelation(Element&);
    bool removeRelation(Element&, AXRelation);
    void removeAllRelations(AXID);
    void removeRelationByID(AXID originID, AXID targetID, AXRelation);
    bool updateLabelFor(HTMLLabelElement&);
    void updateLabeledBy(Element*);
    void updateRelationsIfNeeded();
    void updateRelationsForTree(ContainerNode&);
    bool idChangeCanAffectRelations(Element*, const AtomString& oldID, const AtomString& newID) const;
    void relationsNeedUpdate(bool);
    void dirtyIsolatedTreeRelations();
    HashMap<AXID, AXRelations> relations();
    HashMap<AXID, LineRange> mostRecentlyPaintedText();
    const HashSet<AXID>& relationTargetIDs();
    bool isDescendantOfRelatedNode(Node&);

    // Object creation.
    Ref<AccessibilityRenderObject> createObjectFromRenderer(RenderObject&);
    Ref<AccessibilityNodeObject> createFromNode(Node&);

    const WeakPtr<Document, WeakPtrImplWithEventTargetData> m_document;
    CheckedPtr<AccessibilityRuntimeHost> m_runtimeHost;
    const FrameIdentifier m_frameID; // constant for object's lifetime.
    OptionSet<ActivityState> m_pageActivityState;
    HashMap<AXID, Ref<AccessibilityObject>> m_objects;

    // Should be used only for renderer-only (i.e. no DOM node) accessibility objects.
    WeakHashMap<RenderObject, AXID, SingleThreadWeakPtrImpl> m_renderObjectIdMapping;
    WeakHashMap<Widget, AXID, SingleThreadWeakPtrImpl> m_widgetIdMapping;
    // FIXME: The type for m_nodeIdMapping really should be:
    // HashMap<WeakRef<Node, WeakPtrImplWithEventTargetData>, AXID>
    // As this guarantees that we've called AXObjectCache::remove(Node&) for every node we store.
    // However, in rare circumstances, we can add a node to this map, then later the document associated
    // with the node loses its m_frame via detachFromFrame(). Then the node gets destroyed, but we can't
    // clean it up from this map, since existingAXObjectCache fails due to the nullptr m_frame.
    // This scenario seems extremely rare, and may only happen when the webpage is about to be destroyed anyways,
    // so, go with WeakHashMap now until we find a completely safe solution based on document / frame lifecycles.
    WeakHashMap<Node, AXID, WeakPtrImplWithEventTargetData> m_nodeIdMapping;
    // This map exists as an optimization, reducing the number of HashMap lookups that AXObjectCache::get
    // has to do to 1 (vs. a m_nodeIdMapping lookup, plus a m_objects lookup). Since this is one of
    // our hottest functions, the extra memory cost is worth it.
    WeakHashMap<Node, Ref<AccessibilityObject>, WeakPtrImplWithEventTargetData> m_nodeObjectMapping;

    WeakHashMap<RenderText, LineRange, SingleThreadWeakPtrImpl> m_mostRecentlyPaintedText;

    std::unique_ptr<AXComputedObjectAttributeCache> m_computedObjectAttributeCache;

    static bool gAccessibilityEnhancedUserInterfaceEnabled;
    WEBCORE_EXPORT static std::atomic<bool> gForceDeferredSpellChecking;

    // FIXME: since the following only affects the behavior of isolated objects, we should move it into AXIsolatedTree in order to keep this class main thread only.
    static std::atomic<bool> gForceInitialFrameCaching;

    // Accessed on and off the main thread.
    static std::atomic<bool> gAccessibilityTextStitchingEnabled;
    // Accessed on and off the main thread.
    static std::atomic<bool> gAccessibilityThreadHitTestingEnabled;

    Timer m_notificationPostTimer;
    Vector<std::pair<Ref<AccessibilityObject>, AXNotificationWithData>> m_notificationsToPost;
    HashSet<AXID> m_pendingLayoutCompleteObjectIDs;

    Timer m_liveRegionChangedPostTimer;
    ListHashSet<Ref<AccessibilityObject>> m_changedLiveRegions;

    WeakPtr<Element, WeakPtrImplWithEventTargetData> m_currentModalElement;
    // Multiple aria-modals behavior is undefined by spec. We keep them sorted based on DOM order here.
    Vector<WeakPtr<Element, WeakPtrImplWithEventTargetData>> m_modalElements;
    bool m_modalNodesInitialized { false };
    bool m_isRetrievingCurrentModalNode { false };
    bool m_needsAriaHiddenModalOverrideCheck { false };

    // "Unignored content object count" and not "unignored object count"
    // because we exclude certain roles from this count (e.g. web-areas, mock objects)
    // on the basis of them not being meaningful content.
    unsigned m_unignoredContentObjectCount { 0 };

    Timer m_performCacheUpdateTimer;

    AXTextStateChangeIntent m_textSelectionIntent;
    WeakHashSet<AccessibilityObject> m_deferredRendererChangedList;
    WeakHashSet<AccessibilityObject> m_deferredRecomputeActiveSummaryList;
    WeakHashSet<Element, WeakPtrImplWithEventTargetData> m_deferredRecomputeIsIgnoredList;
    WeakHashSet<Element, WeakPtrImplWithEventTargetData> m_deferredRecomputeTableIsExposedList;
    WeakHashSet<AccessibilityNodeObject> m_deferredRecomputeTableCellSlotsList;
    WeakHashSet<AccessibilityNodeObject> m_deferredRowspanChanges;
    WeakListHashSet<Node, WeakPtrImplWithEventTargetData> m_deferredTextChangedList;
    WeakHashSet<Element, WeakPtrImplWithEventTargetData> m_deferredSelectedChildredChangedList;
    ListHashSet<Ref<AccessibilityObject>> m_deferredChildrenChangedList;
    WeakListHashSet<Element, WeakPtrImplWithEventTargetData> m_deferredElementAddedOrRemovedList;
    WeakHashSet<Element, WeakPtrImplWithEventTargetData> m_deferredModalChangedList;
    WeakHashSet<Element, WeakPtrImplWithEventTargetData> m_deferredMenuListChange;
    SingleThreadWeakHashSet<ScrollView> m_deferredScrollbarUpdateChangeList;
    WeakHashMap<Element, String, WeakPtrImplWithEventTargetData> m_deferredTextFormControlValue;
    Vector<AttributeChange> m_deferredAttributeChange;
    std::optional<std::pair<WeakPtr<Element, WeakPtrImplWithEventTargetData>, WeakPtr<Element, WeakPtrImplWithEventTargetData>>> m_deferredFocusedNodeChange;
    std::optional<DeferredRemoteFrameFocus> m_deferredRemoteFrameFocus;
    // A std::nullopt means no focus change is set up for suppression.
    // A non-std::nullopt value of nullptr means to suppress the next focus clear.
    // A non-std::nullopt value of an element means to suppress the focus change to that element.
    //
    // In all three cases, the term "suppression" refers to the act of not surfacing a focus
    // change notification to assistive technologies.
    std::optional<WeakPtr<Element, WeakPtrImplWithEventTargetData>> m_suppressedFocusChange;
    WeakHashSet<AccessibilityObject> m_deferredUnconnectedObjects;
    Vector<DeferredNotificationData> m_deferredNotifications;
    Vector<Ref<AccessibilityObject>> m_deferredToggledPopovers;

    bool m_isSynchronizingSelection { false };
    bool m_performingDeferredCacheUpdate { false };
    // True while remove(AXID) is tearing down an object.
    bool m_isRemovingNode { false };
    double m_loadingProgress { 0 };

    // Tracks focus landing inside an aria-hidden region. After one rendering update
    // (giving web developers a chance to move focus in a rAF callback), if focus is
    // still inside the aria-hidden region, the aria-hidden is permanently overridden.
    WeakPtr<Element, WeakPtrImplWithEventTargetData> m_pendingAriaHiddenFocusTarget;
    bool m_needsAriaHiddenFocusCheck { false };

    unsigned m_cacheUpdateDeferredCount { 0 };

    // Relationships between objects.
    HashMap<AXID, AXRelations> m_relations;
    bool m_relationsNeedUpdate { true };
    bool m_hasAriaOwnsRelations { false };
    bool m_doneInitialRelationsBuild { false };
    HashSet<AXID> m_relationTargets;
    HashMap<AXID, AXRelations> m_recentlyRemovedRelations;
    WeakHashSet<Element, WeakPtrImplWithEventTargetData> m_elementsWithRelationAttributes;
    // Ids referenced by a relation attribute (e.g. aria-labelledby) whose target didn't exist when
    // relations were last built. If an element with one of these ids is later inserted, we must
    // re-resolve relations.
    HashSet<AtomString> m_unresolvedRelationTargetIds;
    // All ids referenced by a relation attribute (resolved or not) as of the last relations build.
    // Used to decide whether an id-attribute change can affect any relation.
    HashSet<AtomString> m_referencedRelationTargetIds;

    ListHashSet<RefPtr<AccessibilityObject>> m_deferredParentChangedList;

    WeakHashMap<RenderObject, Vector<AXStitchGroup>, SingleThreadWeakPtrImpl> m_stitchGroups;
};

inline bool AXObjectCache::accessibilityEnabled()
{
    return !isAccessibilityModeOff(accessibilityMode());
}

inline void AXObjectCache::enableAccessibility([[maybe_unused]] ForceAXThreadMode forceAXThread)
{
    if (accessibilityMode() == AccessibilityMode::AXThread) {
        // If we're in AXThread mode, there's nothing more to do.
        AX_ASSERT_NOT_REACHED();
        return;
    }

    // We may not always be allowed to transition to AXThread-mode based on
    // various factors (e.g. feature flags, system defaults), so make sure
    // we move to MainThread mode at a minimum.
    std::ignore = attemptMainThreadModeTransition();
}

inline bool AXObjectCache::forceDeferredSpellChecking()
{
    return gForceDeferredSpellChecking;
}

inline void AXObjectCache::setForceDeferredSpellChecking(bool shouldForce)
{
    gForceDeferredSpellChecking = shouldForce;
}

} // namespace WebCore
