// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/StyleValidity.h>
#include <wtf/AbstractCanMakeCheckedPtr.h>
#include <wtf/Forward.h>
#include <wtf/RefCounted.h>
#include <wtf/RefPtr.h>

namespace WebCore {

class CSSStyleSheet;
class StyleSheet;
class Element;
class Node;
class ProcessingInstruction;
class StyleRuleKeyframes;
class TreeScopeStyleSheets;

// G3 D3 (P0b): the weak reference to a stylesheet collection. InlineStyleSheetOwner held a WeakPtr<Style::Scope> because the
// owner can outlive the scope; a data-free interface cannot be CanMakeWeakPtr (Style::Scope already is, for itself, and two
// WeakValueType bases make WeakPtr<Style::Scope> ambiguous), so the collection owns this handle and clears it in its
// destructor, which is exactly when Style::Scope's own weak pointers were cleared.
class TreeScopeStyleSheetsHandle final : public RefCounted<TreeScopeStyleSheetsHandle> {
public:
    static Ref<TreeScopeStyleSheetsHandle> create(TreeScopeStyleSheets& sheets) { return adoptRef(*new TreeScopeStyleSheetsHandle(sheets)); }

    TreeScopeStyleSheets* get() const { return m_sheets; }
    void clear() { m_sheets = nullptr; }

private:
    explicit TreeScopeStyleSheetsHandle(TreeScopeStyleSheets& sheets)
        : m_sheets(&sheets)
    { }

    TreeScopeStyleSheets* m_sheets;
};

// G3 D7: the stylesheet-collection operations that dom, html, xml and svg call today on a Style::Scope
// (the document's or a shadow root's). Style::Scope derives from it (IS) and keeps its bodies; signatures are
// Style::Scope's. Style::Scope::forNode(node) becomes node.treeScope().styleSheets() (N2).
class TreeScopeStyleSheets : public AbstractCanMakeCheckedPtr {
public:
    virtual ~TreeScopeStyleSheets() = default;

    virtual void addStyleSheetCandidateNode(Node&, bool createdByParser) = 0;
    virtual void removeStyleSheetCandidateNode(Node&) = 0;

    virtual void establishPreferredStylesheetSetName(const Element&, const CSSStyleSheet&) = 0;

    virtual void addPendingSheet(const Element&) = 0;
    virtual void removePendingSheet(const Element&) = 0;
    virtual void addPendingSheet(const ProcessingInstruction&) = 0;
    virtual void removePendingSheet(const ProcessingInstruction&) = 0;
    virtual bool hasPendingSheets() const = 0;
    virtual bool hasPendingSheetsBeforeBody() const = 0;
    virtual bool hasPendingSheet(const Element&) const = 0;
    virtual bool hasPendingSheet(const ProcessingInstruction&) const = 0;

    virtual bool usesStyleBasedEditability() const = 0;
    virtual bool usesHasPseudoClass() const = 0;
    // P0b (D3): StyledElement::dirtyStyleAttribute/invalidateStyleAttribute ask the element's scope (through its resolver,
    // created on first use as Element::styleResolver() did) which selectors target the style attribute.
    virtual Style::SelectorsForStyleAttribute selectorsForStyleAttribute() = 0;

    // P0b (Z): what CSSStyleSheet (rule mutation) and StyleSheetList ask the collection that owns them.
    virtual bool activeStyleSheetsContains(const CSSStyleSheet&) const = 0;
    // Adds the rule to the collection's resolver when one exists (created by an earlier resolution); nothing otherwise.
    virtual void addKeyframeStyleIfResolverExists(StyleRuleKeyframes&) = 0;
    virtual const Vector<Ref<StyleSheet>>& styleSheetsForStyleSheetList() = 0;

    // P0b (Z): CSSPositionTryDescriptors: forgets the remembered last successful position-try option of every element of the
    // document (Style::DocumentScope::setLastSuccessfulPositionOptionIndexMap({})).
    virtual void clearLastSuccessfulPositionOptions() = 0;

    virtual void didChangeActiveStyleSheetCandidates() = 0;
    virtual void didChangeStyleSheetContents() = 0;
    virtual void didChangeViewportSize() = 0;
    virtual void invalidateMatchedDeclarationsCache() = 0;

    virtual bool hasPendingUpdate() const = 0;
    virtual void flushPendingUpdate() = 0;
    virtual void clearResolver() = 0;

    // Null (never a dangling pointer) once this collection is destroyed.
    virtual Ref<TreeScopeStyleSheetsHandle> handle() = 0;
};

// The operations that only the document's scope (Style::DocumentScope) has, as Document calls them today.
// Style::DocumentScope implements both interfaces.
class DocumentStyleSheets {
public:
    virtual void setPreferredStylesheetSetName(const String&) = 0;
    virtual void evaluateMediaQueriesForViewportChange() = 0;
    virtual void evaluateMediaQueriesForAppearanceChange() = 0;
    virtual void didChangeStyleSheetEnvironment() = 0;
    virtual void didChangeExtensionStyleSheets() = 0;
    virtual void clearViewTransitionStyles() = 0;
    virtual void addViewTransitionKeyframes(Ref<StyleRuleKeyframes>&&) = 0;

protected:
    ~DocumentStyleSheets() = default;
};

} // namespace WebCore
