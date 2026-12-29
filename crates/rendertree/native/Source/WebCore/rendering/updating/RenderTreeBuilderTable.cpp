/*
 * Copyright (C) 2017-2024 Apple Inc. All rights reserved.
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

#include "config.h"
#include "RenderTreeBuilderTable.h"

#include "RenderBlockFlowInlines.h"
#include "RenderBlockInlines.h"
#include "RenderElementInlines.h"
#include "RenderObjectInlines.h"
#include "RenderObjectStyle.h"
#include "RenderTableCaption.h"
#include "RenderTableCell.h"
#include "RenderTableCol.h"
#include "RenderTableRow.h"
#include "RenderTableSection.h"
#include "RenderTreeBuilder.h"
#include "StyleComputedStyle+GettersInlines.h"
#include <wtf/TZoneMallocInlines.h>

namespace WebCore {

WTF_MAKE_TZONE_ALLOCATED_IMPL(RenderTreeBuilder::Table);

RenderTreeBuilder::Table::Table(RenderTreeBuilder& builder)
    : m_builder(builder)
{
}

// The anonymous child of a table part that `beforeChild` is in, at any depth: it can hold tables of its own.
template<typename TablePart>
static TablePart* anonymousPartAround(const RenderElement& parent, RenderObject* beforeChild)
{
    if (!beforeChild || beforeChild->parent() == &parent)
        return nullptr;
    auto* ancestor = beforeChild->parent();
    while (ancestor && ancestor->parent() != &parent)
        ancestor = ancestor->parent();
    auto* part = dynamicDowncast<TablePart>(ancestor);
    return part && part->isAnonymous() && !part->isBeforeOrAfterContent() ? part : nullptr;
}

RenderElement& RenderTreeBuilder::Table::findOrCreateParentForChild(RenderTableRow& parent, const RenderObject& child, RenderObject*& beforeChild)
{
    if (is<RenderTableCell>(child))
        return parent;

    if (auto* cell = anonymousPartAround<RenderTableCell>(parent, beforeChild))
        return *cell;

    if (beforeChild && !beforeChild->isAnonymous() && beforeChild->parent() == &parent) {
        auto* previousSibling = beforeChild->previousSibling();
        if (auto* tableCell = dynamicDowncast<RenderTableCell>(previousSibling); tableCell && tableCell->isAnonymous()) {
            beforeChild = nullptr;
            return *tableCell;
        }
    }

    auto createAnonymousTableCell = [&] (auto& parent) -> RenderTableCell& {
        auto newCell = createAnonymousTableCellWithStyle(protect(parent.document()), parent.style());
        auto& cell = *newCell;
        m_builder.attach(parent, WTF::move(newCell), beforeChild);
        beforeChild = nullptr;
        return cell;
    };

    auto* lastChild = beforeChild ? beforeChild : parent.lastCell();
    if (lastChild) {
        if (auto* tableCell = dynamicDowncast<RenderTableCell>(*lastChild); tableCell && tableCell->isAnonymous() && !tableCell->isBeforeOrAfterContent()) {
            if (beforeChild == lastChild)
                beforeChild = tableCell->firstChild();
            return *tableCell;
        }

        // Try to find an anonymous container for the child.
        if (auto* lastChildParent = lastChild->parent()) {
            if (lastChildParent->isAnonymous() && !lastChildParent->isBeforeOrAfterContent()) {
                // If beforeChild is inside an anonymous COLGROUP, create a cell for the new renderer.
                if (is<RenderTableCol>(*lastChildParent))
                    return createAnonymousTableCell(parent);
                // If beforeChild is inside an anonymous cell, insert into the cell.
                if (!is<RenderTableCell>(*lastChild))
                    return *lastChildParent;
                // If beforeChild is inside an anonymous row, insert into the row.
                if (auto* tableRow = dynamicDowncast<RenderTableRow>(*lastChildParent))
                    return createAnonymousTableCell(*tableRow);
            }
        }
    }
    return createAnonymousTableCell(parent);
}

RenderElement& RenderTreeBuilder::Table::findOrCreateParentForChild(RenderTableSection& parent, const RenderObject& child, RenderObject*& beforeChild)
{
    if (is<RenderTableRow>(child))
        return parent;

    if (auto* row = anonymousPartAround<RenderTableRow>(parent, beforeChild))
        return *row;

    auto* lastChild = beforeChild ? beforeChild : parent.lastRow();
    if (auto* tableRow = dynamicDowncast<RenderTableRow>(lastChild); tableRow && tableRow->isAnonymous() && !tableRow->isBeforeOrAfterContent()) {
        if (beforeChild == lastChild)
            beforeChild = tableRow->firstCell();
        return *tableRow;
    }

    if (beforeChild && !beforeChild->isAnonymous() && beforeChild->parent() == &parent) {
        auto* row = beforeChild->previousSibling();
        if (auto* tableRow = dynamicDowncast<RenderTableRow>(row); tableRow && tableRow->isAnonymous()) {
            beforeChild = nullptr;
            return *tableRow;
        }
    }

    // If beforeChild is inside an anonymous cell/row, insert into the cell or into
    // the anonymous row containing it, if there is one.
    auto* parentCandidate = lastChild;
    while (parentCandidate && parentCandidate->parent() && parentCandidate->parent()->isAnonymous() && !is<RenderTableRow>(*parentCandidate))
        parentCandidate = parentCandidate->parent();
    if (auto* tableRow = dynamicDowncast<RenderTableRow>(parentCandidate); tableRow && tableRow->isAnonymous() && !tableRow->isBeforeOrAfterContent())
        return *tableRow;

    auto newRow = createAnonymousTableRowWithStyle(protect(parent.document()), parent.style());
    auto& row = *newRow;
    m_builder.attach(parent, WTF::move(newRow), beforeChild);
    beforeChild = nullptr;
    return row;
}

RenderElement& RenderTreeBuilder::Table::findOrCreateParentForChild(RenderTable& parent, const RenderObject& child, RenderObject*& beforeChild)
{
    if (isAnyOf<RenderTableCaption, RenderTableSection>(child))
        return parent;

    if (CheckedPtr tableColumn = dynamicDowncast<RenderTableCol>(child)) {
        if (!tableColumn->element() || tableColumn->style().display() == Style::DisplayType::TableColumnGroup) {
            // COLGROUPs and anonymous RenderTableCols (generated wrappers for COLs) are direct children of the table renderer.
            return parent;
        }
        auto newColGroup = createRenderer<RenderTableCol>(parent.document(), Style::ComputedStyle::createAnonymousStyleWithDisplay(protect(parent.style()), Style::DisplayType::TableColumnGroup));
        newColGroup->initializeStyle();
        auto& colGroup = *newColGroup;
        m_builder.attach(parent, WTF::move(newColGroup), beforeChild);
        beforeChild = nullptr;
        return colGroup;
    }

    if (auto* section = anonymousPartAround<RenderTableSection>(parent, beforeChild))
        return *section;

    auto* lastChild = parent.lastChild();
    if (auto* tableSection = dynamicDowncast<RenderTableSection>(lastChild); !beforeChild && tableSection && tableSection->isAnonymous() && !tableSection->isBeforeContent())
        return *tableSection;

    if (beforeChild && !beforeChild->isAnonymous() && beforeChild->parent() == &parent) {
        auto* section = beforeChild->previousSibling();
        if (auto* tableSection = dynamicDowncast<RenderTableSection>(section); tableSection && tableSection->isAnonymous()) {
            beforeChild = nullptr;
            return *tableSection;
        }
    }

    auto* parentCandidate = beforeChild;
    while (parentCandidate && parentCandidate->parent()->isAnonymous()
        && !is<RenderTableSection>(*parentCandidate)
        && parentCandidate->style().display() != Style::DisplayType::TableCaption
        && parentCandidate->style().display() != Style::DisplayType::TableColumnGroup)
        parentCandidate = parentCandidate->parent();

    if (parentCandidate) {
        if (beforeChild && !beforeChild->isAnonymous() && parentCandidate->parent() == &parent) {
            auto* section = parentCandidate->previousSibling();
            if (auto* tableSection = dynamicDowncast<RenderTableSection>(section); tableSection && tableSection->isAnonymous()) {
                beforeChild = nullptr;
                return *tableSection;
            }
        }

        if (auto* parentTableSection = dynamicDowncast<RenderTableSection>(*parentCandidate); parentTableSection && parentTableSection->isAnonymous() && !parent.isAfterContent(parentTableSection)) {
            if (beforeChild == parentCandidate)
                beforeChild = parentTableSection->firstRow();
            return *parentTableSection;
        }
    }

    if (beforeChild && !is<RenderTableSection>(*beforeChild)
        && beforeChild->style().display() != Style::DisplayType::TableCaption
        && beforeChild->style().display() != Style::DisplayType::TableColumnGroup)
        beforeChild = nullptr;

    auto newSection = createAnonymousTableSectionWithStyle(protect(parent.document()), parent.style());
    auto& section = *newSection;
    m_builder.attach(parent, WTF::move(newSection), beforeChild);
    beforeChild = nullptr;
    return section;
}

void RenderTreeBuilder::Table::attach(RenderTableRow& parent, RenderPtr<RenderObject> child, RenderObject* beforeChild)
{
    if (beforeChild && beforeChild->parent() != &parent)
        beforeChild = m_builder.splitAnonymousBoxesAroundChild(parent, *beforeChild);

    auto& newChild = *child.get();
    ASSERT(!beforeChild || is<RenderTableCell>(*beforeChild));
    m_builder.attachToRenderElement(parent, WTF::move(child), beforeChild);
    // FIXME: child should always be a RenderTableCell at this point.
    if (auto* renderTableCell = dynamicDowncast<RenderTableCell>(newChild))
        parent.didInsertTableCell(*renderTableCell, beforeChild);
}

void RenderTreeBuilder::Table::attach(RenderTableSection& parent, RenderPtr<RenderObject> child, RenderObject* beforeChild)
{
    if (beforeChild && beforeChild->parent() != &parent)
        beforeChild = m_builder.splitAnonymousBoxesAroundChild(parent, *beforeChild);

    // FIXME: child should always be a RenderTableRow at this point.
    if (auto* renderTableRow = dynamicDowncast<RenderTableRow>(child.get()))
        parent.willInsertTableRow(*renderTableRow, beforeChild);
    ASSERT(!beforeChild || is<RenderTableRow>(*beforeChild));
    m_builder.attachToRenderElement(parent, WTF::move(child), beforeChild);
}

void RenderTreeBuilder::Table::attach(RenderTable& parent, RenderPtr<RenderObject> child, RenderObject* beforeChild)
{
    if (beforeChild && beforeChild->parent() != &parent)
        beforeChild = m_builder.splitAnonymousBoxesAroundChild(parent, *beforeChild);

    auto& newChild = *child.get();
    if (auto* renderTableSection = dynamicDowncast<RenderTableSection>(newChild))
        parent.willInsertTableSection(*renderTableSection, beforeChild);
    else if (auto* renderTableCol = dynamicDowncast<RenderTableCol>(newChild))
        parent.willInsertTableColumn(*renderTableCol, beforeChild);

    m_builder.attachToRenderElement(parent, WTF::move(child), beforeChild);
}

bool RenderTreeBuilder::Table::childRequiresTable(const RenderElement& parent, const RenderObject& child)
{
    if (auto* newTableColumn = dynamicDowncast<RenderTableCol>(child)) {
        bool isColumnInColumnGroup = newTableColumn->isTableColumn() && is<RenderTableCol>(parent);
        return !is<RenderTable>(parent) && !isColumnInColumnGroup;
    }
    if (is<RenderTableCaption>(child))
        return !is<RenderTable>(parent);

    if (is<RenderTableSection>(child))
        return !is<RenderTable>(parent);

    if (is<RenderTableRow>(child))
        return !is<RenderTableSection>(parent);

    if (is<RenderTableCell>(child))
        return !is<RenderTableRow>(parent);

    return false;
}

// Two neighbours that a new tree would have made as one, since each table part goes into the anonymous box before it.
static bool areAnonymousTablePartsOfOneKind(const RenderObject& first, const RenderObject& second)
{
    if (!first.isAnonymous() || !second.isAnonymous())
        return false;
    if (RenderElement::isBeforeOrAfterContent(dynamicDowncast<RenderElement>(first)) || RenderElement::isBeforeOrAfterContent(dynamicDowncast<RenderElement>(second)))
        return false;
    return (is<RenderTable>(first) && is<RenderTable>(second))
        || (is<RenderTableSection>(first) && is<RenderTableSection>(second))
        || (is<RenderTableRow>(first) && is<RenderTableRow>(second))
        || (is<RenderTableCell>(first) && is<RenderTableCell>(second));
}

void RenderTreeBuilder::Table::appendContent(RenderTableCell& from, RenderTableCell& to)
{
    from.removeOutOfFlowBoxes(nullptr);
    RenderBlock::removePercentHeightDescendant(from);
    m_builder.removeFloatingObjects(from);

    // Attached one by one, so that inline content and blocks get the anonymous blocks they need beside each other.
    auto appendChildren = [&](RenderBlock& parent) {
        while (auto* child = parent.firstChild()) {
            auto* block = dynamicDowncast<RenderBlockFlow>(*child);
            if (block && block->isAnonymousBlock() && block->childrenInline()) {
                m_builder.removeFloatingObjects(*block);
                while (auto* inlineChild = block->firstChild())
                    m_builder.attach(to, m_builder.detachFromRenderElement(*block, *inlineChild, WillBeDestroyed::No));
                m_builder.destroy(*block, CanCollapseAnonymousBlock::No);
                continue;
            }
            m_builder.attach(to, m_builder.detachFromRenderElement(parent, *child, WillBeDestroyed::No));
        }
    };
    appendChildren(from);
    from.invalidateLineLayout(RenderBlockFlow::InvalidationReason::InternalMove);
}

bool RenderTreeBuilder::Table::joinAnonymousTableParts(RenderObject& first, RenderObject& second)
{
    if (!areAnonymousTablePartsOfOneKind(first, second))
        return false;

    if (auto* cell = dynamicDowncast<RenderTableCell>(first))
        appendContent(downcast<RenderTableCell>(second), *cell);
    else {
        auto& from = downcast<RenderElement>(second);
        WeakPtr lastOfFirst = downcast<RenderElement>(first).lastChild();
        WeakPtr firstOfSecond = from.firstChild();
        while (auto* child = from.firstChild()) {
            auto childToMove = m_builder.detachFromRenderElement(from, *child, WillBeDestroyed::No);
            if (auto* table = dynamicDowncast<RenderTable>(first))
                attach(*table, WTF::move(childToMove), nullptr);
            else if (auto* section = dynamicDowncast<RenderTableSection>(first))
                attach(*section, WTF::move(childToMove), nullptr);
            else
                attach(downcast<RenderTableRow>(first), WTF::move(childToMove), nullptr);
        }
        if (lastOfFirst && firstOfSecond)
            joinAnonymousTableParts(*lastOfFirst, *firstOfSecond);
    }
    markBoxForRelayoutAfterSplit(downcast<RenderBoxModelObject>(first));
    m_builder.destroy(second, CanCollapseAnonymousBlock::No);
    return true;
}

void RenderTreeBuilder::Table::joinAnonymousTablePartsAround(RenderObject& renderer)
{
    auto isAnonymousTablePart = [](const RenderObject& candidate) {
        return candidate.isAnonymous() && isAnyOf<RenderTable, RenderTableSection, RenderTableRow, RenderTableCell>(candidate);
    };
    // From the outermost part inwards: joining two parts also joins what meets inside them.
    Vector<SingleThreadWeakPtr<RenderObject>, 4> parts;
    if (isAnonymousTablePart(renderer))
        parts.append(renderer);
    for (auto* parent = renderer.parent(); parent && isAnonymousTablePart(*parent); parent = parent->parent())
        parts.append(*parent);
    while (!parts.isEmpty()) {
        auto part = parts.takeLast();
        if (!part)
            continue;
        if (auto* next = part->nextSibling())
            joinAnonymousTableParts(*part, *next);
        if (auto* previous = part->previousSibling())
            joinAnonymousTableParts(*previous, *part);
    }
}

RenderPtr<RenderTable> RenderTreeBuilder::Table::createAnonymousTableWithStyle(Document& document, const Style::ComputedStyle& style)
{
    auto table = createRenderer<RenderTable>(RenderObject::Type::Table, document, Style::ComputedStyle::createAnonymousStyleWithDisplay(style, style.display() == Style::DisplayType::InlineFlow ? Style::DisplayType::InlineTable : Style::DisplayType::BlockTable));
    table->initializeStyle();
    return table;
}

RenderPtr<RenderTableCell> RenderTreeBuilder::Table::createAnonymousTableCellWithStyle(Document& document, const Style::ComputedStyle& style)
{
    auto cell = createRenderer<RenderTableCell>(document, Style::ComputedStyle::createAnonymousStyleWithDisplay(style, Style::DisplayType::TableCell));
    cell->initializeStyle();
    return cell;
}

RenderPtr<RenderTableRow> RenderTreeBuilder::Table::createAnonymousTableRowWithStyle(Document& document, const Style::ComputedStyle& style)
{
    auto row = createRenderer<RenderTableRow>(document, Style::ComputedStyle::createAnonymousStyleWithDisplay(style, Style::DisplayType::TableRow));
    row->initializeStyle();
    return row;
}

RenderPtr<RenderTableSection> RenderTreeBuilder::Table::createAnonymousTableSectionWithStyle(Document& document, const Style::ComputedStyle& style)
{
    auto section = createRenderer<RenderTableSection>(document, Style::ComputedStyle::createAnonymousStyleWithDisplay(style, Style::DisplayType::TableRowGroup));
    section->initializeStyle();
    return section;
}

}
