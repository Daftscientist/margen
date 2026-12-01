// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once
#include <WebCore/DocumentEditing.h>
#include <wtf/TZoneMalloc.h>
#include <wtf/UniqueRef.h>
namespace WebCore {
class Document; class Editor; class FrameSelection;
class DocumentEditingController final : public DocumentEditing, public CanMakeCheckedPtr<DocumentEditingController> {
    WTF_MAKE_TZONE_ALLOCATED(DocumentEditingController);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(DocumentEditingController);
public:
    OVERRIDE_ABSTRACT_CAN_MAKE_CHECKEDPTR(CanMakeCheckedPtr<DocumentEditingController>);
    explicit DocumentEditingController(Document&);
    ~DocumentEditingController();
    Editor& editor() const;
    Editor* existingEditor() const { return m_editor.get(); }
    FrameSelection& frameSelection() const { return m_selection; }
    void didAddOrCreateRendererForNode(Node&) final;
    bool hasTextManipulationController() const final;
    void removeTextManipulationNode(Node&) final;
    void didUpdateTextManipulationContent(Text&) final;
    void nodeWillBeRemoved(Node& arg0) final;
    void nodeWillBeMoved(Node&) final;
    void textWasReplaced(CharacterData& arg0, unsigned arg1, unsigned arg2, unsigned arg3) final;
    void updateFromAssociatedLiveRange() final;
    void willBeRemovedFromFrame() final;
    void documentWillBeDestroyed() final;
    const VisibleSelection& selection() const final;
    void setSelection(const VisibleSelection& arg0, OptionSet<SetSelectionOption> arg1, AXTextStateChangeIntent arg2, CursorAlignOnScroll arg3, TextGranularity arg4) final;
    void moveWithoutValidationTo(const Position& arg0, const Position& arg1, bool arg2, OptionSet<SetSelectionOption> arg3, const AXTextStateChangeIntent& arg4) final;
    bool shouldChangeSelection(const VisibleSelection& arg0) const final;
    void revealSelection(const RevealSelectionOptions& arg0) final;
    void setNeedsSelectionUpdate(RevealSelectionAfterUpdate arg0) final;
    void setCaretRectNeedsUpdate() final;
    void setSelection(const VisibleSelection&) final;
    void clearSelection() final;
    bool isFocusedAndActive() const final;
    bool selectionContains(const LayoutPoint& arg0) const final;
    RenderBlock* caretRendererWithoutUpdatingLayout() const final;
    void paintCaret(GraphicsContext& arg0, const LayoutPoint& arg1) final;
    bool shouldShowBlockCursor() const final;
    CaretAnimator& caretAnimator() final;
    void serviceCaretAnimation() final;
    RenderBlock* dragCaretRenderer() const final;
    void paintDragCaret(GraphicsContext& arg0, const LayoutPoint& arg1) const final;
    bool dragCaretIsContentEditable() const final;
    bool defaultParagraphSeparatorIsDiv() const final;
    EditingBehavior behavior() const final;
    bool markedTextMatchesAreHighlighted() const final;
    Text* compositionNode() const final;
    unsigned compositionStart() const final;
    unsigned compositionEnd() const final;
    const Vector<CompositionUnderline>& customCompositionUnderlines() const final;
    const Vector<CompositionHighlight>& customCompositionHighlights() const final;
    RenderInline* writingSuggestionRenderer() const final;
    void setWritingSuggestionRenderer(RenderInline& arg0) final;
    WritingSuggestionData* writingSuggestionData() const final;
    Node* nodeBeforeWritingSuggestions() const final;
    Vector<String> dictationAlternativesForMarker(const DocumentMarker& arg0) final;
    void renderLayerDidScroll(const RenderLayer& arg0) final;
    bool shouldBeginEditing(const SimpleRange& arg0) final;
    void didBeginEditing() final;
    void didEndEditing() final;
    void textFieldDidBeginEditing(Element& arg0) final;
    void textFieldDidEndEditing(Element& arg0) final;
    void textDidChangeInTextField(Element& arg0) final;
    void textDidChangeInTextArea(Element& arg0) final;
    bool doTextFieldCommandFromEvent(Element& arg0, KeyboardEvent* arg1) final;
    void markMisspellingsAndBadGrammar(const VisibleSelection& arg0) final;
    void clearMisspellingsAndBadGrammar(const VisibleSelection& arg0) final;
    String selectedText() const final;
    bool executeCommand(const String& arg0, bool arg1, const String& arg2) final;
    bool isCommandEnabled(const String& arg0) final;
    void removeTextEffects() final;
    bool isDocumentEditingController() const final { return true; }
    static DocumentEditingController& from(const Document&);
private:
    Document& m_document;
    const std::unique_ptr<Editor> m_editor;
    const UniqueRef<FrameSelection> m_selection;
};
}
