/*
 * Copyright (C) 2018-2025 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <WebCore/LayoutElementBox.h>
#include <WebCore/SecurityOrigin.h>
#include <wtf/HashMap.h>
#include <wtf/HashSet.h>
#include <wtf/StackCheck.h>
#include <wtf/WeakPtr.h>

namespace WebCore {

namespace LayoutIntegration {
enum class LogicalWidthType : uint8_t;
enum class LogicalHeightType : uint8_t;
}

namespace Layout {

class BlockFormattingState;
class BoxGeometry;
class FormattingContext;
class FormattingState;
class InlineContentCache;
struct InlineContentLayout;
class InlineLayoutState;
class TableFormattingState;

// The page settings that layout reads, as plain data. Layout never reads page Settings itself: the integration layer
// (LayoutIntegration::boxLayoutSettings) fills this from the document's settings, and a host can fill it directly.
struct BoxLayoutSettings {
    bool textShapingAcrossInlineBoxes { false };
    bool useIFCForSVGText { false };
    bool gridFormattingContextIntegrationEnabled { false };
    bool anonymousBlockGenerationDisabled { false };
};

class LayoutState : public CanMakeWeakPtr<LayoutState>, public CanMakeThreadSafeCheckedPtr<LayoutState> {
    WTF_MAKE_NONCOPYABLE(LayoutState);
    WTF_MAKE_TZONE_ALLOCATED(LayoutState);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(LayoutState);
public:
    // Primary layout state has a direct geometry cache in layout boxes.
    enum class Type { Primary, Secondary };

    using FormattingContextLayoutFunction = Function<void(const ElementBox&, std::optional<LayoutUnit>, std::optional<LayoutUnit>, LayoutState&)>;
    using FormattingContextLogicalWidthFunction = Function<LayoutUnit(const ElementBox&, LayoutIntegration::LogicalWidthType)>;
    // inlineAxisConstraint is set only for grid items: their block size depends on the width of their grid area.
    using FormattingContextLogicalHeightFunction = Function<LayoutUnit(const ElementBox&, LayoutIntegration::LogicalHeightType, std::optional<LayoutUnit> inlineAxisConstraint, LayoutState&)>;
    using FormattingContextLayoutForBlockInInlineFunction = Function<void(const ElementBox&, LayoutPoint, InlineLayoutState&, LayoutState&)>;

    enum class QuirksMode { No, Limited, Yes };

    // The document facts layout needs (its security origin, quirks mode and settings) are passed in as data, so that the
    // layout core does not depend on Document or Settings. LayoutIntegration::layoutQuirksMode and
    // LayoutIntegration::boxLayoutSettings compute them from a Document.
    LayoutState(SecurityOrigin&, QuirksMode, const BoxLayoutSettings&, const ElementBox& rootContainer, Type, FormattingContextLayoutFunction&&, FormattingContextLogicalWidthFunction&&, FormattingContextLogicalHeightFunction&&, FormattingContextLayoutForBlockInInlineFunction&&);
    ~LayoutState();

    Type type() const { return m_type; }

    void setQuirksMode(QuirksMode quirksMode) { m_quirksMode = quirksMode; }

    // The inline content cache of an inline formatting context root, created on first use. It lives until
    // destroyInlineContentCache is called for that root (LayoutIntegration::LineLayout does so when it is destroyed).
    InlineContentCache& inlineContentCache(const ElementBox& formattingContextRoot);
    void destroyInlineContentCache(const ElementBox& formattingContextRoot);

    // What the inline formatting context of a root produced when the layout core ran it (InlineFormattingContextAdapter):
    // its lines and display boxes. The render tree integration keeps its own (LayoutIntegration::InlineContent).
    void setInlineContentLayout(const ElementBox& formattingContextRoot, std::unique_ptr<InlineContentLayout>);
    const InlineContentLayout* inlineContentLayout(const ElementBox& formattingContextRoot) const;
    // The same, for the formatting context that placed the root and moves it afterwards (a table cell's content is moved
    // down by the cell's vertical alignment once the row height is known).
    InlineContentLayout* inlineContentLayout(const ElementBox& formattingContextRoot);
    template<typename Function> void forEachInlineContentLayout(Function&&) const;

    BlockFormattingState& ensureBlockFormattingState(const ElementBox& formattingContextRoot) LIFETIME_BOUND;
    TableFormattingState& ensureTableFormattingState(const ElementBox& formattingContextRoot) LIFETIME_BOUND;

    BlockFormattingState& formattingStateForBlockFormattingContext(const ElementBox& blockFormattingContextRoot) const LIFETIME_BOUND;
    TableFormattingState& formattingStateForTableFormattingContext(const ElementBox& tableFormattingContextRoot) const LIFETIME_BOUND;

    FormattingState& formattingStateForFormattingContext(const ElementBox& formattingRoot) const LIFETIME_BOUND;

    void destroyBlockFormattingState(const ElementBox& formattingContextRoot);

    bool NODELETE hasFormattingState(const ElementBox& formattingRoot) const;

#ifndef NDEBUG
    void registerFormattingContext(const FormattingContext&);
    void deregisterFormattingContext(const FormattingContext& formattingContext) { m_formattingContextList.remove(&formattingContext); }
#endif

    BoxGeometry& geometryForRootBox() LIFETIME_BOUND;
    BoxGeometry& ensureGeometryForBox(const Box&) LIFETIME_BOUND;
    const BoxGeometry& geometryForBox(const Box&) const LIFETIME_BOUND;

    bool hasBoxGeometry(const Box&) const;

    // The layout core is not complete on its own: the engine lays some boxes out through the render tree. A program that lays out
    // a document without one must get an error for such a document and not end on it, so with this set the state keeps the
    // first box that cannot be laid out, and layout goes on with an empty geometry. The caller asks for unsupportedBox()
    // afterwards and drops the layout when there is one. Without it (in the engine) such a box is a bug, and stops the program.
    void setReportsUnsupportedBoxes();
    struct UnsupportedBox {
        CheckedRef<const Box> box;
        ASCIILiteral reason;
    };
    const std::optional<UnsupportedBox>& unsupportedBox() const LIFETIME_BOUND { return m_unsupportedBox; }
    // Whether layout may go on without the box. Only the first report is kept.
    bool reportUnsupportedBox(const Box&, ASCIILiteral reason) const;
    // Whether there is room on the stack for the layout of what is inside the box, which nests as deep as the document does.
    // False also after a box was reported, as the layout is dropped then.
    bool canLayOutContentOf(const Box&) const;

    bool inQuirksMode() const { return m_quirksMode == QuirksMode::Yes; }
    bool inLimitedQuirksMode() const { return m_quirksMode == QuirksMode::Limited; }
    bool inStandardsMode() const { return m_quirksMode == QuirksMode::No; }
    const SecurityOrigin& securityOrigin() const { return m_securityOrigin.get(); }
    const BoxLayoutSettings& settings() const LIFETIME_BOUND { return m_settings; }
    bool isTextShapingAcrossInlineBoxesEnabled() const { return m_settings.textShapingAcrossInlineBoxes; }

    const ElementBox& root() const { return m_rootContainer; }

    // A height constraint is primarily given by Grid Formatting Contexts since it is able to determine
    // one for grid items in many cases which drives the use of setOverridingBorderBoxLogicalHeight.
    void layoutWithFormattingContextForBox(const ElementBox&, std::optional<LayoutUnit> widthConstraint, std::optional<LayoutUnit> heightConstraint) const;
    LayoutUnit logicalWidthWithFormattingContextForBox(const ElementBox&, LayoutIntegration::LogicalWidthType) const;
    LayoutUnit logicalHeightWithFormattingContextForBox(const ElementBox&, LayoutIntegration::LogicalHeightType, std::optional<LayoutUnit> inlineAxisConstraint = { }) const;
    void layoutWithFormattingContextForBlockInInline(const Layout::ElementBox& block, LayoutPoint blockLineLogicalTopLeft, const InlineLayoutState&) const;

private:
    BoxGeometry& ensureGeometryForBoxSlow(const Box&) LIFETIME_BOUND;
    const BoxGeometry& geometryOfBoxWithoutOne(const Box&) const LIFETIME_BOUND;

    const Type m_type;

    HashMap<CheckedRef<const ElementBox>, std::unique_ptr<BlockFormattingState>> m_blockFormattingStates;
    HashMap<CheckedRef<const ElementBox>, std::unique_ptr<TableFormattingState>> m_tableFormattingStates;
    HashMap<CheckedRef<const ElementBox>, std::unique_ptr<InlineContentCache>> m_inlineContentCaches;
    HashMap<CheckedRef<const ElementBox>, std::unique_ptr<InlineContentLayout>> m_inlineContentLayouts;

#ifndef NDEBUG
    HashSet<const FormattingContext*> m_formattingContextList;
#endif
    HashMap<const Box*, std::unique_ptr<BoxGeometry>> m_layoutBoxToBoxGeometry;
    QuirksMode m_quirksMode { QuirksMode::No };
    const BoxLayoutSettings m_settings;

    const CheckedRef<const ElementBox> m_rootContainer;
    const Ref<SecurityOrigin> m_securityOrigin;

    FormattingContextLayoutFunction m_formattingContextLayoutFunction;
    FormattingContextLogicalWidthFunction m_formattingContextLogicalWidthFunction;
    FormattingContextLogicalHeightFunction m_formattingContextLogicalHeightFunction;
    FormattingContextLayoutForBlockInInlineFunction m_formattingContextLayoutForBlockInInlineFunction;

    // Set by setReportsUnsupportedBoxes().
    mutable std::optional<StackCheck> m_stackCheck;
    mutable std::optional<UnsupportedBox> m_unsupportedBox;
};

template<typename Function> void LayoutState::forEachInlineContentLayout(Function&& function) const
{
    for (auto& [root, contentLayout] : m_inlineContentLayouts)
        function(root.get(), *contentLayout);
}

inline bool LayoutState::hasBoxGeometry(const Box& layoutBox) const
{
    if (m_type == Type::Primary) [[likely]]
        return !!layoutBox.m_cachedGeometryForPrimaryLayoutState;

    return m_layoutBoxToBoxGeometry.contains(&layoutBox);
}

inline BoxGeometry& LayoutState::ensureGeometryForBox(const Box& layoutBox)
{
    if (m_type == Type::Primary) [[likely]] {
        if (auto* boxGeometry = layoutBox.m_cachedGeometryForPrimaryLayoutState.get()) {
            ASSERT(layoutBox.m_primaryLayoutState == this);
            return *boxGeometry;
        }
    }
    return ensureGeometryForBoxSlow(layoutBox);
}

inline const BoxGeometry& LayoutState::geometryForBox(const Box& layoutBox) const
{
    if (m_type == Type::Primary) [[likely]] {
        ASSERT(layoutBox.m_primaryLayoutState == this);
        if (auto* boxGeometry = layoutBox.m_cachedGeometryForPrimaryLayoutState.get()) [[likely]]
            return *boxGeometry;
        return geometryOfBoxWithoutOne(layoutBox);
    }

    ASSERT(layoutBox.m_primaryLayoutState != this);
    ASSERT(m_layoutBoxToBoxGeometry.contains(&layoutBox));
    return *m_layoutBoxToBoxGeometry.get(&layoutBox);
}

#ifndef NDEBUG
inline void LayoutState::registerFormattingContext(const FormattingContext& formattingContext)
{
    // Multiple formatting contexts of the same root within a layout frame indicates defective layout logic.
    ASSERT(!m_formattingContextList.contains(&formattingContext));
    m_formattingContextList.add(&formattingContext);
}
#endif

}
}
