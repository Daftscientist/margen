// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#include "config.h"
#include "TextManipulationController.h"
#include "DocumentEditingController.h"
#include "Document.h"
#include "DocumentPage.h"
#include "DocumentView.h"
#include "FrameSelection.h"
#include "Editor.h"
#include "Page.h"
#include "LocalFrame.h"
#include "FrameDestructionObserverInlines.h"
#include "CaretAnimator.h"
#include "RenderInline.h"
#include "Text.h"
#include "TextManipulationController.h"
#include <wtf/TZoneMallocInlines.h>
namespace WebCore {
WTF_MAKE_TZONE_ALLOCATED_IMPL(DocumentEditingController);
DocumentEditingController::DocumentEditingController(Document& document)
    : m_document(document)
    , m_selection(makeUniqueRef<FrameSelection>(&document))
{
}
DocumentEditingController::~DocumentEditingController() = default;
Editor& DocumentEditingController::editor() const
{
    if (!m_editor)
        lazyInitialize(m_editor, makeUniqueWithoutRefCountedCheck<Editor>(m_document));
    return *m_editor;
}
void DocumentEditingController::didAddOrCreateRendererForNode(Node& node)
{
    if (auto* controller = m_document.textManipulationControllerIfExists()) [[unlikely]]
        controller->didAddOrCreateRendererForNode(node);
}
void DocumentEditingController::nodeWillBeRemoved(Node& arg0)
{
    m_selection->nodeWillBeRemoved(arg0); if (RefPtr page = m_document.page()) page->dragCaretController().nodeWillBeRemoved(arg0);
}
void DocumentEditingController::nodeWillBeMoved(Node& node)
{
    m_selection->nodeWillBeRemoved(node);
}
void DocumentEditingController::textWasReplaced(CharacterData& arg0, unsigned arg1, unsigned arg2, unsigned arg3)
{
    m_selection->textWasReplaced(arg0, arg1, arg2, arg3);
}
void DocumentEditingController::updateFromAssociatedLiveRange()
{
    m_selection->updateFromAssociatedLiveRange();
}
void DocumentEditingController::willBeRemovedFromFrame()
{
    m_selection->willBeRemovedFromFrame(); if (m_editor) m_editor->clear();
}
void DocumentEditingController::documentWillBeDestroyed()
{
    if (m_editor) m_editor->clear();
}
const VisibleSelection& DocumentEditingController::selection() const
{
    return m_selection->selection();
}
void DocumentEditingController::setSelection(const VisibleSelection& arg0, OptionSet<SetSelectionOption> arg1, AXTextStateChangeIntent arg2, CursorAlignOnScroll arg3, TextGranularity arg4)
{
    m_selection->setSelection(arg0, arg1, arg2, arg3, arg4);
}
void DocumentEditingController::moveWithoutValidationTo(const Position& arg0, const Position& arg1, bool arg2, OptionSet<SetSelectionOption> arg3, const AXTextStateChangeIntent& arg4)
{
    m_selection->moveWithoutValidationTo(arg0, arg1, arg2, arg3, arg4);
}
bool DocumentEditingController::shouldChangeSelection(const VisibleSelection& arg0) const
{
    return m_selection->shouldChangeSelection(arg0);
}
void DocumentEditingController::revealSelection(const RevealSelectionOptions& arg0)
{
    m_selection->revealSelection(arg0);
}
void DocumentEditingController::setNeedsSelectionUpdate(RevealSelectionAfterUpdate arg0)
{
    m_selection->setNeedsSelectionUpdate(arg0);
}
void DocumentEditingController::setCaretRectNeedsUpdate()
{
    m_selection->setCaretRectNeedsUpdate();
}
void DocumentEditingController::setSelection(const VisibleSelection& selection)
{
    m_selection->setSelection(selection);
}

void DocumentEditingController::clearSelection()
{
    m_selection->clear();
}

bool DocumentEditingController::isFocusedAndActive() const
{
    return m_selection->isFocusedAndActive();
}
bool DocumentEditingController::selectionContains(const LayoutPoint& arg0) const
{
    return m_selection->contains(arg0);
}
RenderBlock* DocumentEditingController::caretRendererWithoutUpdatingLayout() const
{
    return m_selection->caretRendererWithoutUpdatingLayout();
}
void DocumentEditingController::paintCaret(GraphicsContext& arg0, const LayoutPoint& arg1)
{
    m_selection->paintCaret(arg0, arg1);
}
bool DocumentEditingController::shouldShowBlockCursor() const
{
    return m_selection->shouldShowBlockCursor();
}
CaretAnimator& DocumentEditingController::caretAnimator()
{
    return m_selection->caretAnimator();
}
void DocumentEditingController::serviceCaretAnimation()
{
    m_selection->caretAnimator().serviceCaretAnimation();
}
RenderBlock* DocumentEditingController::dragCaretRenderer() const
{
    RefPtr page = m_document.page(); return page ? page->dragCaretController().caretRenderer() : nullptr;
}
void DocumentEditingController::paintDragCaret(GraphicsContext& arg0, const LayoutPoint& arg1) const
{
    if (RefPtr page = m_document.page()) page->dragCaretController().paintDragCaret(m_document.frame(), arg0, arg1);
}
bool DocumentEditingController::dragCaretIsContentEditable() const
{
    RefPtr page = m_document.page(); return page && page->dragCaretController().isContentEditable();
}
EditingBehavior DocumentEditingController::behavior() const
{
    return editor().behavior();
}
bool DocumentEditingController::markedTextMatchesAreHighlighted() const
{
    return editor().markedTextMatchesAreHighlighted();
}
Text* DocumentEditingController::compositionNode() const
{
    return editor().compositionNode();
}
unsigned DocumentEditingController::compositionStart() const
{
    return editor().compositionStart();
}
unsigned DocumentEditingController::compositionEnd() const
{
    return editor().compositionEnd();
}
const Vector<CompositionUnderline>& DocumentEditingController::customCompositionUnderlines() const
{
    return editor().customCompositionUnderlines();
}
const Vector<CompositionHighlight>& DocumentEditingController::customCompositionHighlights() const
{
    return editor().customCompositionHighlights();
}
RenderInline* DocumentEditingController::writingSuggestionRenderer() const
{
    return editor().writingSuggestionRenderer();
}
void DocumentEditingController::setWritingSuggestionRenderer(RenderInline& arg0)
{
    editor().setWritingSuggestionRenderer(arg0);
}
WritingSuggestionData* DocumentEditingController::writingSuggestionData() const
{
    return editor().writingSuggestionData();
}
Node* DocumentEditingController::nodeBeforeWritingSuggestions() const
{
    return editor().nodeBeforeWritingSuggestions();
}
Vector<String> DocumentEditingController::dictationAlternativesForMarker(const DocumentMarker& arg0)
{
    return editor().dictationAlternativesForMarker(arg0);
}
void DocumentEditingController::renderLayerDidScroll(const RenderLayer& arg0)
{
    editor().renderLayerDidScroll(arg0);
}
bool DocumentEditingController::shouldBeginEditing(const SimpleRange& arg0)
{
    return editor().shouldBeginEditing(arg0);
}
void DocumentEditingController::didBeginEditing()
{
    editor().didBeginEditing();
}
void DocumentEditingController::didEndEditing()
{
    editor().didEndEditing();
}
void DocumentEditingController::textFieldDidBeginEditing(Element& arg0)
{
    editor().textFieldDidBeginEditing(arg0);
}
void DocumentEditingController::textFieldDidEndEditing(Element& arg0)
{
    editor().textFieldDidEndEditing(arg0);
}
void DocumentEditingController::textDidChangeInTextField(Element& arg0)
{
    editor().textDidChangeInTextField(arg0);
}
void DocumentEditingController::textDidChangeInTextArea(Element& arg0)
{
    editor().textDidChangeInTextArea(arg0);
}
bool DocumentEditingController::doTextFieldCommandFromEvent(Element& arg0, KeyboardEvent* arg1)
{
    return editor().doTextFieldCommandFromEvent(arg0, arg1);
}
void DocumentEditingController::markMisspellingsAndBadGrammar(const VisibleSelection& arg0)
{
    editor().markMisspellingsAndBadGrammar(arg0);
}
void DocumentEditingController::clearMisspellingsAndBadGrammar(const VisibleSelection& arg0)
{
    editor().clearMisspellingsAndBadGrammar(arg0);
}
String DocumentEditingController::selectedText() const
{
    return editor().selectedText();
}
bool DocumentEditingController::executeCommand(const String& arg0, bool arg1, const String& arg2)
{
    return editor().command(arg0, arg1 ? EditorCommandSource::DOMWithUserInterface : EditorCommandSource::DOM).execute(arg2);
}
bool DocumentEditingController::isCommandEnabled(const String& arg0)
{
    return editor().command(arg0).isEnabled();
}
void DocumentEditingController::removeTextEffects()
{
#if ENABLE(WRITING_TOOLS)
    m_document.textEffectController().removeAllTextEffects();
#endif
}

DocumentEditingController& DocumentEditingController::from(const Document& document)
{
    // A document built before the page runtime registered its provider has the null editing;
    // the page-layer accessors below cannot serve it.
    RELEASE_ASSERT(document.editing().isDocumentEditingController());
    return static_cast<DocumentEditingController&>(document.editing());
}
FrameSelection& Document::selection() { return DocumentEditingController::from(*this).frameSelection(); }
const FrameSelection& Document::selection() const { return DocumentEditingController::from(*this).frameSelection(); }
Editor& Document::editor() { return DocumentEditingController::from(*this).editor(); }
const Editor& Document::editor() const { return DocumentEditingController::from(*this).editor(); }
Editor& Document::ensureEditor() { return editor(); }

bool DocumentEditingController::defaultParagraphSeparatorIsDiv() const
{
    return editor().defaultParagraphSeparator() == EditorParagraphSeparator::div;
}
bool DocumentEditingController::hasTextManipulationController() const
{
    return m_document.textManipulationControllerIfExists();
}
void DocumentEditingController::removeTextManipulationNode(Node& node)
{
    if (CheckedPtr controller = m_document.textManipulationControllerIfExists())
        controller->removeNode(node);
}
void DocumentEditingController::didUpdateTextManipulationContent(Text& text)
{
    if (CheckedPtr controller = m_document.textManipulationControllerIfExists())
        controller->didUpdateContentForNode(text);
}

} // namespace WebCore
