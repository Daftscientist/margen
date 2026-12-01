// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <WebCore/LayoutPoint.h>

#include <memory>
#include <optional>
#include <wtf/Forward.h>
#include <wtf/OptionSet.h>
#include <wtf/AbstractRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractThreadSafeRefCountedAndCanMakeWeakPtr.h>
#include <wtf/AbstractCanMakeCheckedPtr.h>
#include <wtf/CheckedPtr.h>
#include <wtf/Function.h>
#include <wtf/MonotonicTime.h>
#include <wtf/ReducedResolutionSeconds.h>
#include <wtf/Seconds.h>
#include <WebCore/EditingBehavior.h>
#include <WebCore/SetSelectionOptions.h>
#include <WebCore/TextGranularity.h>

namespace WebCore {

struct AXTextStateChangeIntent;
class Element; class WritingSuggestionData;
class CaretAnimator; class CharacterData; struct CompositionHighlight; struct CompositionUnderline; class DocumentMarker;
class GraphicsContext; class KeyboardEvent; class Node; class Position; class RenderBlock; class RenderInline;
class RenderLayer; class Text; class VisibleSelection; struct SimpleRange; class WritingSuggestionData;

class DocumentEditing : public AbstractCanMakeCheckedPtr {
public:
    virtual ~DocumentEditing() = default;
    virtual bool hasTextManipulationController() const = 0;
    virtual void removeTextManipulationNode(Node&) = 0;
    virtual void didUpdateTextManipulationContent(Text&) = 0;
    // DOM mutation notifications (Document, ContainerNode, CharacterData, Range)
    virtual void didAddOrCreateRendererForNode(Node&) = 0;
    virtual void nodeWillBeRemoved(Node&) = 0;                      // FrameSelection + DragCaretController
    virtual void nodeWillBeMoved(Node&) = 0;                        // FrameSelection only
    virtual void textWasReplaced(CharacterData&, unsigned offset, unsigned oldLength, unsigned newLength) = 0;
    virtual void updateFromAssociatedLiveRange() = 0;
    virtual void willBeRemovedFromFrame() = 0;                      // selection + editor clear
    virtual void documentWillBeDestroyed() = 0;
    // selection state (FrameSelection)
    virtual const VisibleSelection& selection() const = 0;
    virtual void setSelection(const VisibleSelection&, OptionSet<SetSelectionOption>, AXTextStateChangeIntent, CursorAlignOnScroll, TextGranularity) = 0;
    virtual void moveWithoutValidationTo(const Position&, const Position&, bool selectionHasDirection, OptionSet<SetSelectionOption>, const AXTextStateChangeIntent&) = 0;
    virtual bool shouldChangeSelection(const VisibleSelection&) const = 0;
    virtual void revealSelection(const RevealSelectionOptions&) = 0;
    virtual void setNeedsSelectionUpdate(RevealSelectionAfterUpdate) = 0;
    virtual void setCaretRectNeedsUpdate() = 0;
    virtual void setSelection(const VisibleSelection&) = 0; // FrameSelection defaults, without page-owned intent data
    virtual void clearSelection() = 0;
    virtual bool isFocusedAndActive() const = 0;
    virtual bool selectionContains(const LayoutPoint&) const = 0;
    // caret painting (rendering)
    virtual RenderBlock* caretRendererWithoutUpdatingLayout() const = 0;
    virtual void paintCaret(GraphicsContext&, const LayoutPoint&) = 0;
    virtual bool shouldShowBlockCursor() const = 0;
    virtual CaretAnimator& caretAnimator() = 0;
    virtual void serviceCaretAnimation() = 0;
    virtual RenderBlock* dragCaretRenderer() const = 0;
    virtual void paintDragCaret(GraphicsContext&, const LayoutPoint&) const = 0;
    virtual bool dragCaretIsContentEditable() const = 0;
    // editor state read by rendering (Editor)
    virtual bool defaultParagraphSeparatorIsDiv() const = 0;
    virtual EditingBehavior behavior() const = 0;
    virtual bool markedTextMatchesAreHighlighted() const = 0;
    virtual Text* compositionNode() const = 0;
    virtual unsigned compositionStart() const = 0;
    virtual unsigned compositionEnd() const = 0;
    virtual const Vector<CompositionUnderline>& customCompositionUnderlines() const = 0;
    virtual const Vector<CompositionHighlight>& customCompositionHighlights() const = 0;
    virtual RenderInline* writingSuggestionRenderer() const = 0;
    virtual void setWritingSuggestionRenderer(RenderInline&) = 0;
    virtual WritingSuggestionData* writingSuggestionData() const = 0;
    virtual Node* nodeBeforeWritingSuggestions() const = 0;
    virtual Vector<String> dictationAlternativesForMarker(const DocumentMarker&) = 0;
    virtual void renderLayerDidScroll(const RenderLayer&) = 0;
    // editing lifecycle driven by dom/html (Editor)
    virtual bool shouldBeginEditing(const SimpleRange&) = 0;
    virtual void didBeginEditing() = 0;
    virtual void didEndEditing() = 0;
    virtual void textFieldDidBeginEditing(Element&) = 0;
    virtual void textFieldDidEndEditing(Element&) = 0;
    virtual void textDidChangeInTextField(Element&) = 0;
    virtual void textDidChangeInTextArea(Element&) = 0;
    virtual bool doTextFieldCommandFromEvent(Element&, KeyboardEvent*) = 0;
    virtual void markMisspellingsAndBadGrammar(const VisibleSelection&) = 0;
    virtual void clearMisspellingsAndBadGrammar(const VisibleSelection&) = 0;
    virtual String selectedText() const = 0;
    virtual bool executeCommand(const String& name, bool userInterface, const String& value) = 0; // Document::execCommand
    virtual bool isCommandEnabled(const String& name) = 0;          // queryCommand*
    // text effects (TextEffectController); dead on GTK but compiled
    virtual void removeTextEffects() = 0;
    // Transitional (removed in Z): true for editing/DocumentEditingController, which backs the
    // page-layer accessors Document::selection()/editor(). The null editing returns false.
    virtual bool isDocumentEditingController() const = 0;
};

} // namespace WebCore
