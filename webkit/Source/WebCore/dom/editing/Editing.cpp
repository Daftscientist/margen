/*
 * Copyright (C) 2004-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2015 Google Inc. All rights reserved.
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

#include "config.h"
#include "Editing.h"

#include "AXNotificationSink.h"
#include "DocumentEditing.h"
#include "EditableRootWalk.h"
#include "CachedImage.h"
#include "ContainerNodeInlines.h"
#include "EditingInlines.h"
#include "EditingLayoutInlines.h"
#include "ElementChildIteratorInlines.h"
#include "ElementInlines.h"
#include "ElementRareData.h"
#include "HTMLBodyElement.h"
#include "HTMLDListElement.h"
#include "HTMLDivElement.h"
#include "HTMLElementFactory.h"
#include "HTMLImageElement.h"
#include "HTMLInterchange.h"
#include "HTMLLIElement.h"
#include "HTMLNames.h"
#include "HTMLOListElement.h"
#include "HTMLParagraphElement.h"
#include "HTMLPictureElement.h"
#include "HTMLSpanElement.h"
#include "HTMLTableElement.h"
#include "HTMLTextFormControlElement.h"
#include "HTMLUListElement.h"
#include "ImageOverlay.h"
#include "NodeTraversal.h"
#include "SimpleRange.h"
#include "PositionIterator.h"
#include "Range.h"
#include "ShadowRoot.h"
#include "Text.h"
#include "TextControlInnerElements.h"
#include "WritingMode.h"
#include <wtf/Assertions.h>
#include <wtf/IterationStatus.h>
#include <wtf/StdLibExtras.h>
#include <wtf/text/StringBuilder.h>
#include <wtf/unicode/CharacterNames.h>

namespace WebCore {

using namespace HTMLNames;

bool canHaveChildrenForEditing(const Node& node)
{
    return !is<Text>(node) && !is<HTMLPictureElement>(node) && node.canContainRangeEndPoint();
}

// Atomic means that the node has no children, or has children which are ignored for the purposes of editing.
bool isAtomicNode(const Node* node)
{
    return node && (!node->hasChildNodes() || editingIgnoresContent(*node));
}

RefPtr<ContainerNode> highestEditableRoot(const Position& position, EditableType editableType)
{
    RefPtr<ContainerNode> highestEditableRoot = editableRootForPosition(position, editableType);
    if (!highestEditableRoot)
        return nullptr;

    for (RefPtr<ContainerNode> node = highestEditableRoot; !is<HTMLBodyElement>(*node); ) {
        node = node->parentNode();
        if (!node)
            break;
        // FIXME: Can this ever be a Document or DocumentFragment? If not, this should return Element* instead.
        if (hasEditableStyle(*node, editableType))
            highestEditableRoot = node;
    }

    return highestEditableRoot;
}

Element* lowestEditableAncestor(Node* node)
{
    for (RefPtr currentNode = node; currentNode; currentNode = currentNode->parentNode()) {
        if (currentNode->hasEditableStyle())
            return currentNode->rootEditableElement();
        if (is<HTMLBodyElement>(*currentNode))
            break;
    }
    return nullptr;
}

static bool isEditableToAccessibility(const Node& node)
{
    ASSERT(AXNotificationSink::accessibilityEnabled());
    ASSERT(node.document().axSink());

    if (CheckedPtr cache = protect(node.document())->axSink())
        return rootEditableElementIncludingTextControls(node, cache->editableRootTextControlClassifier());

    return false;
}

static bool computeEditability(const Node& node, EditableType editableType, Node::ShouldUpdateStyle shouldUpdateStyle)
{
    if (node.computeEditability(Node::UserSelectAllTreatment::NotEditable, shouldUpdateStyle) != Node::Editability::ReadOnly)
        return true;

    switch (editableType) {
    case ContentIsEditable:
        return false;
    case HasEditableAXRole:
        return isEditableToAccessibility(node);
    }
    ASSERT_NOT_REACHED();
    return false;
}

bool hasEditableStyle(const Node& node, EditableType editableType)
{
    return computeEditability(node, editableType, Node::ShouldUpdateStyle::DoNotUpdate);
}

bool isEditableNode(const Node& node)
{
    return computeEditability(node, ContentIsEditable, Node::ShouldUpdateStyle::Update);
}

bool isEditablePosition(const Position& position, EditableType editableType)
{
    RefPtr node = position.containerNode();
    return node && computeEditability(*node, editableType, Node::ShouldUpdateStyle::Update);
}

bool isAtUnsplittableElement(const Position& position)
{
    RefPtr node = position.containerNode();
    return node == editableRootForPosition(position) || node == enclosingNodeOfType(position, isTableCell);
}

bool isRichlyEditablePosition(const Position& position)
{
    RefPtr node = position.containerNode();
    return node && node->hasRichlyEditableStyle();
}

Element* editableRootForPosition(const Position& position, EditableType editableType)
{
    RefPtr node = position.containerNode();
    if (!node)
        return nullptr;

    switch (editableType) {
    case HasEditableAXRole:
        if (CheckedPtr cache = protect(node->document())->axSink())
            return const_cast<Element*>(rootEditableElementIncludingTextControls(*node, cache->editableRootTextControlClassifier()));
        [[fallthrough]];
    case ContentIsEditable:
        return node->rootEditableElement();
    }
    return nullptr;
}

// Finds the enclosing element until which the tree can be split.
// When a user hits ENTER, he/she won't expect this element to be split into two.
// You may pass it as the second argument of splitTreeToNode.
RefPtr<Element> unsplittableElementForPosition(const Position& position)
{
    // Since enclosingNodeOfType won't search beyond the highest root editable node,
    // this code works even if the closest table cell was outside of the root editable node.
    if (RefPtr enclosingCell = downcast<Element>(enclosingNodeOfType(position, &isTableCell)))
        return enclosingCell;
    return editableRootForPosition(position);
}

Position firstEditablePositionAfterPositionInRoot(const Position& position, ContainerNode* highestRoot)
{
    if (!highestRoot)
        return { };

    // position falls before highestRoot.
    if (auto result = firstPositionInNode(*highestRoot); position < result && highestRoot->hasEditableStyle())
        return result;

    Position candidate = position;

    if (&position.deprecatedNode()->treeScope() != &highestRoot->treeScope()) {
        RefPtr shadowAncestor = highestRoot->treeScope().ancestorNodeInThisScope(position.deprecatedNode());
        if (!shadowAncestor)
            return { };

        candidate = positionAfterNode(*shadowAncestor);
    }

    while (candidate.deprecatedNode() && !isEditablePosition(candidate) && candidate.deprecatedNode()->isDescendantOf(*highestRoot))
        candidate = isAtomicNode(protect(candidate.deprecatedNode())) ? positionInParentAfterNode(protect(*candidate.deprecatedNode())) : nextVisuallyDistinctCandidate(candidate);

    if (candidate.deprecatedNode() && !candidate.deprecatedNode()->isInclusiveDescendantOf(*highestRoot))
        return { };

    return candidate;
}

Position lastEditablePositionBeforePositionInRoot(const Position& position, ContainerNode* highestRoot)
{
    if (!highestRoot)
        return { };

    // When position falls after highestRoot, the result is easy to compute.
    if (auto result = lastPositionInNode(*highestRoot); position > result)
        return result;

    Position candidate = position;

    if (&position.deprecatedNode()->treeScope() != &highestRoot->treeScope()) {
        RefPtr shadowAncestor = highestRoot->treeScope().ancestorNodeInThisScope(position.deprecatedNode());
        if (!shadowAncestor)
            return { };

        candidate = firstPositionInOrBeforeNode(shadowAncestor.get());
    }

    while (candidate.deprecatedNode() && !isEditablePosition(candidate) && candidate.deprecatedNode()->isDescendantOf(*highestRoot))
        candidate = isAtomicNode(protect(candidate.deprecatedNode())) ? positionInParentBeforeNode(protect(*candidate.deprecatedNode())) : previousVisuallyDistinctCandidate(candidate);

    if (candidate.deprecatedNode() && !candidate.deprecatedNode()->isInclusiveDescendantOf(*highestRoot))
        return { };
    
    return candidate;
}

// FIXME: The function name, comment, and code say three different things here!
// Whether or not content before and after this node will collapse onto the same line as it.
bool isBlock(const Node& node)
{
    auto kinds = editingLayout().rendererKinds(node);
    return kinds.contains(EditingRendererKind::HasRenderer) && !kinds.contains(EditingRendererKind::Inline);
}

bool isInline(const Node& node)
{
    return editingLayout().rendererKinds(node).contains(EditingRendererKind::Inline);
}

// FIXME: Deploy this in all of the places where enclosingBlockFlow/enclosingBlockFlowOrTableElement are used.
// FIXME: Pass a position to this function. The enclosing block of [table, x] for example, should be the 
// block that contains the table and not the table, and this function should be the only one responsible for 
// knowing about these kinds of special cases.
RefPtr<Element> enclosingBlock(RefPtr<Node> node, EditingBoundaryCrossingRule rule)
{
    return dynamicDowncast<Element>(enclosingNodeOfType(firstPositionInOrBeforeNode(node.get()), isBlock, rule));
}

// This method is used to create positions in the DOM. It returns the maximum valid offset
// in a node. It returns 1 for some elements even though they do not have children, which
// creates technically invalid DOM Positions. Be sure to call parentAnchoredEquivalent
// on a Position before using it to create a DOM Range, or an exception will be thrown.
int lastOffsetForEditing(const Node& node)
{
    if (node.isCharacterDataNode() || node.hasChildNodes())
        return node.length();

    // FIXME: Might be more helpful to return 1 for any node where editingIgnoresContent is true, even one that happens to have child nodes, like a select element with option node children.
    return editingIgnoresContent(node) ? 1 : 0;
}

bool isAmbiguousBoundaryCharacter(char16_t character)
{
    // These are characters that can behave as word boundaries, but can appear within words.
    // If they are just typed, i.e. if they are immediately followed by a caret, we want to delay text checking until the next character has been typed.
    // FIXME: this is required until <rdar://problem/6853027> is fixed and text checking can do this for us.
    return character == '\'' || character == '@' || character == rightSingleQuotationMark || character == hebrewPunctuationGershayim;
}

String stringWithRebalancedWhitespace(const String& string, bool startIsStartOfParagraph, bool shouldEmitNBSPbeforeEnd)
{
    StringBuilder rebalancedString;

    bool previousCharacterWasSpace = false;
    unsigned length = string.length();
    for (unsigned i = 0; i < length; ++i) {
        auto character = string[i];
        if (!deprecatedIsEditingWhitespace(character)) {
            previousCharacterWasSpace = false;
            continue;
        }
        Latin1Character selectedWhitespaceCharacter;
        // We need to ensure there is no next sibling text node. See https://bugs.webkit.org/show_bug.cgi?id=123163
        if (previousCharacterWasSpace || (!i && startIsStartOfParagraph) || (i == length - 1 && shouldEmitNBSPbeforeEnd)) {
            selectedWhitespaceCharacter = noBreakSpace;
            previousCharacterWasSpace = false;
        } else {
            selectedWhitespaceCharacter = ' ';
            previousCharacterWasSpace = true;
        }
        if (character == selectedWhitespaceCharacter)
            continue;
        rebalancedString.reserveCapacity(length);
        rebalancedString.appendSubstring(string, rebalancedString.length(), i - rebalancedString.length());
        rebalancedString.append(selectedWhitespaceCharacter);
    }

    if (rebalancedString.isEmpty())
        return string;

    rebalancedString.reserveCapacity(length);
    rebalancedString.appendSubstring(string, rebalancedString.length(), length - rebalancedString.length());
    return rebalancedString.toString();
}

bool isTableStructureNode(const Node& node)
{
    return editingLayout().rendererKinds(node).containsAny({ EditingRendererKind::TableCell, EditingRendererKind::TableRow, EditingRendererKind::TableSection, EditingRendererKind::TableColumn });
}

const String& nonBreakingSpaceString()
{
    static NeverDestroyed<String> nonBreakingSpaceString(span(noBreakSpace));
    return nonBreakingSpaceString;
}

bool isListHTMLElement(Node* node)
{
    return isAnyOf<HTMLUListElement, HTMLOListElement, HTMLDListElement>(node);
}

bool isListItem(const Node& node)
{
    return isListHTMLElement(node.parentNode()) || editingLayout().rendererKinds(node).contains(EditingRendererKind::ListItem);
}

Element* enclosingElementWithTag(const Position& position, const QualifiedName& tagName)
{
    auto root = highestEditableRoot(position);
    for (RefPtr node = position.deprecatedNode(); node; node = node->parentNode()) {
        if (root && !node->hasEditableStyle())
            continue;
        auto* element = dynamicDowncast<Element>(*node);
        if (!element)
            continue;
        if (element->hasTagName(tagName))
            return element;
        if (node == root)
            return nullptr;
    }
    return nullptr;
}

RefPtr<Node> enclosingNodeOfType(const Position& position, bool (*nodeIsOfType)(const Node&), EditingBoundaryCrossingRule rule)
{
    // FIXME: support CanSkipCrossEditingBoundary
    ASSERT(rule == CanCrossEditingBoundary || rule == CannotCrossEditingBoundary);
    auto root = rule == CannotCrossEditingBoundary ? highestEditableRoot(position) : nullptr;
    for (RefPtr n = position.deprecatedNode(); n; n = n->parentNode()) {
        // Don't return a non-editable node if the input position was editable, since
        // the callers from editing will no doubt want to perform editing inside the returned node.
        if (root && !n->hasEditableStyle())
            continue;
        if (nodeIsOfType(*n))
            return n;
        if (n == root)
            return nullptr;
    }
    return nullptr;
}

RefPtr<Node> highestEnclosingNodeOfType(const Position& position, bool (*nodeIsOfType)(const Node&), EditingBoundaryCrossingRule rule, Node* stayWithin)
{
    RefPtr<Node> highest;
    RefPtr root = rule == CannotCrossEditingBoundary ? highestEditableRoot(position) : nullptr;
    for (RefPtr<Node> n = position.containerNode(); n && n != stayWithin; n = n->parentNode()) {
        if (root && !n->hasEditableStyle())
            continue;
        if (nodeIsOfType(*n))
            highest = n.get();
        if (n == root)
            break;
    }
    return highest;
}

static bool NODELETE hasARenderedDescendant(Node* node, Node* excludedNode)
{
    for (auto* n = node->firstChild(); n;) {
        if (n == excludedNode) {
            n = NodeTraversal::nextSkippingChildren(*n, node);
            continue;
        }
        if (n->renderer())
            return true;
        n = NodeTraversal::next(*n, node);
    }
    return false;
}

RefPtr<Node> highestNodeToRemoveInPruning(Node* node)
{
    RefPtr<Node> previousNode;
    RefPtr rootEditableElement = node ? node->rootEditableElement() : nullptr;
    for (RefPtr currentNode = node; currentNode; currentNode = currentNode->parentNode()) {
        if (currentNode->renderer()) {
            if (!editingLayout().rendererKinds(*currentNode).contains(EditingRendererKind::CanHaveChildren) || hasARenderedDescendant(currentNode.get(), previousNode.get()) || rootEditableElement == currentNode.get())
                return previousNode;
        }
        previousNode = currentNode.get();
    }
    return nullptr;
}

RefPtr<Element> enclosingTableCell(const Position& position)
{
    return downcast<Element>(enclosingNodeOfType(position, isTableCell));
}

RefPtr<Element> enclosingAnchorElement(const Position& p)
{
    for (auto* node = p.deprecatedNode(); node; node = node->parentNode()) {
        if (auto* element = dynamicDowncast<Element>(*node); element && element->isLink())
            return element;
    }
    return nullptr;
}

RefPtr<HTMLElement> enclosingList(Node* node)
{
    if (!node)
        return nullptr;
        
    RefPtr root = highestEditableRoot(firstPositionInOrBeforeNode(node));
    
    for (auto* ancestor = node->parentNode(); ancestor; ancestor = ancestor->parentNode()) {
        auto* htmlElement = dynamicDowncast<HTMLElement>(*ancestor);
        if (htmlElement && (isAnyOf<HTMLUListElement, HTMLOListElement>(*htmlElement)))
            return htmlElement;
        if (ancestor == root)
            return nullptr;
    }
    
    return nullptr;
}

RefPtr<Node> enclosingListChild(Node* node)
{
    if (!node)
        return nullptr;

    // Check for a list item element, or for a node whose parent is a list element. Such a node
    // will appear visually as a list item (but without a list marker)
    RefPtr root = highestEditableRoot(firstPositionInOrBeforeNode(node));
    
    // FIXME: This function is inappropriately named since it starts with node instead of node->parentNode()
    for (auto* n = node; n && n->parentNode(); n = n->parentNode()) {
        if (is<HTMLLIElement>(*n) || (isListHTMLElement(n->parentNode()) && n != root))
            return n;
        if (n == root || isTableCell(*n))
            return nullptr;
    }

    return nullptr;
}

RefPtr<HTMLElement> outermostEnclosingList(Node* node, Node* rootList)
{
    RefPtr list = enclosingList(node);
    if (!list)
        return nullptr;

    while (RefPtr nextList = enclosingList(list.get())) {
        if (nextList == rootList)
            break;
        list = WTF::move(nextList);
    }

    return list;
}

static Node* previousNodeConsideringAtomicNodes(const Node* node)
{
    if (node->previousSibling()) {
        SUPPRESS_UNCOUNTED_LOCAL auto* n = node->previousSibling();
        while (!isAtomicNode(n) && n->lastChild())
            n = n->lastChild();
        return n;
    }

    return node->parentNode();
}

static Node* nextNodeConsideringAtomicNodes(const Node* node)
{
    if (!isAtomicNode(node) && node->firstChild())
        return node->firstChild();
    if (node->nextSibling())
        return node->nextSibling();
    RefPtr<const Node> n = node;
    while (n && !n->nextSibling())
        n = n->parentNode();
    if (n)
        return n->nextSibling();
    return nullptr;
}

Node* previousLeafNode(const Node* nodeArg)
{
    SUPPRESS_UNCOUNTED_LOCAL auto* node = nodeArg;
    while ((node = previousNodeConsideringAtomicNodes(node))) {
        if (isAtomicNode(node))
            return const_cast<Node*>(node);
    }
    return nullptr;
}

Node* nextLeafNode(const Node* nodeArg)
{
    SUPPRESS_UNCOUNTED_LOCAL auto* node = nodeArg;
    while ((node = nextNodeConsideringAtomicNodes(node))) {
        if (isAtomicNode(node))
            return const_cast<Node*>(node);
    }
    return nullptr;
}

// FIXME: Do not require renderer, so that this can be used within fragments.
bool isRenderedTable(const Node* node)
{
    auto* element = dynamicDowncast<HTMLElement>(node);
    if (!element)
        return false;
    return editingLayout().rendererKinds(*element).contains(EditingRendererKind::Table);
}

bool isTableCell(const Node& node)
{
    auto kinds = editingLayout().rendererKinds(node);
    if (!kinds.contains(EditingRendererKind::HasRenderer))
        return node.hasTagName(tdTag) || node.hasTagName(thTag);
    return kinds.contains(EditingRendererKind::TableCell);
}

Ref<HTMLElement> createDefaultParagraphElement(Document& document)
{
    if (document.editing().defaultParagraphSeparatorIsDiv())
        return HTMLDivElement::create(document);
    return HTMLParagraphElement::create(document);
}

Ref<HTMLElement> createHTMLElement(Document& document, const QualifiedName& name)
{
    return HTMLElementFactory::createElement(name, document);
}

Ref<HTMLElement> createHTMLElement(Document& document, const AtomString& tagName)
{
    return createHTMLElement(document, QualifiedName(nullAtom(), tagName, xhtmlNamespaceURI));
}

HTMLSpanElement* tabSpanNode(Node* node)
{
    if (auto* span = dynamicDowncast<HTMLSpanElement>(node); span && span->attributeWithoutSynchronization(classAttr) == AppleTabSpanClass)
        return span;
    return nullptr;
}

HTMLSpanElement* parentTabSpanNode(Node* node)
{
    return is<Text>(node) ? tabSpanNode(node->parentNode()) : nullptr;
}

static Ref<Element> createTabSpanElement(Document& document, Text& tabTextNode)
{
    auto spanElement = HTMLSpanElement::create(document);

    spanElement->setAttributeWithoutSynchronization(classAttr, AppleTabSpanClass);
    spanElement->setAttribute(styleAttr, "white-space:pre"_s);

    spanElement->appendChild(tabTextNode);

    return spanElement;
}

Ref<Element> createTabSpanElement(Document& document, String&& tabText)
{
    return createTabSpanElement(document, document.createTextNode(WTF::move(tabText)));
}

Ref<Element> createTabSpanElement(Document& document)
{
    return createTabSpanElement(document, document.createEditingTextNode("\t"_s));
}

unsigned numEnclosingMailBlockquotes(const Position& position)
{
    unsigned count = 0;
    for (RefPtr node = position.deprecatedNode(); node; node = node->parentNode()) {
        if (isMailBlockquote(*node))
            ++count;
    }
    return count;
}

void updatePositionForNodeRemoval(Position& position, Node& node)
{
    if (position.isNull())
        return;
    switch (position.anchorType()) {
    case Position::PositionIsBeforeChildren:
        if (node.isShadowIncludingInclusiveAncestorOf(position.containerNode()))
            position = positionInParentBeforeNode(node);
        break;
    case Position::PositionIsAfterChildren:
        if (node.isShadowIncludingInclusiveAncestorOf(position.containerNode()))
            position = positionInParentBeforeNode(node);
        break;
    case Position::PositionIsOffsetInAnchor:
        if (position.containerNode() == node.parentNode() && static_cast<unsigned>(position.offsetInContainerNode()) > node.computeNodeIndex())
            position.moveToOffset(position.offsetInContainerNode() - 1);
        else if (node.isShadowIncludingInclusiveAncestorOf(position.containerNode()))
            position = positionInParentBeforeNode(node);
        break;
    case Position::PositionIsAfterAnchor:
        if (node.isShadowIncludingInclusiveAncestorOf(position.anchorNode()))
            position = positionInParentAfterNode(node);
        break;
    case Position::PositionIsBeforeAnchor:
        if (node.isShadowIncludingInclusiveAncestorOf(position.anchorNode()))
            position = positionInParentBeforeNode(node);
        break;
    }
}

bool isMailBlockquote(const Node& node)
{
    auto* htmlElement = dynamicDowncast<HTMLElement>(node);
    if (!htmlElement || !htmlElement->hasTagName(blockquoteTag))
        return false;
    return htmlElement->attributeWithoutSynchronization(typeAttr) == "cite"_s;
}

bool isRenderedAsNonInlineTableImageOrHR(const Node* node)
{
    if (!node)
        return false;
    auto kinds = editingLayout().rendererKinds(*node);
    return kinds.contains(EditingRendererKind::HasRenderer) && !kinds.contains(EditingRendererKind::Inline) && kinds.containsAny({ EditingRendererKind::Table, EditingRendererKind::Image, EditingRendererKind::HorizontalRule });
}

Element* elementIfEquivalent(const Element& first, Node& second)
{
    auto* secondElement = dynamicDowncast<Element>(second);
    if (secondElement && first.hasTagName(secondElement->tagQName()) && first.hasEquivalentAttributes(*secondElement))
        return secondElement;
    return nullptr;
}

bool isNonTableCellHTMLBlockElement(const Node* node)
{
    return node->hasTagName(listingTag)
        || node->hasTagName(olTag)
        || node->hasTagName(preTag)
        || is<HTMLTableElement>(*node)
        || node->hasTagName(ulTag)
        || node->hasTagName(xmpTag)
        || node->hasTagName(h1Tag)
        || node->hasTagName(h2Tag)
        || node->hasTagName(h3Tag)
        || node->hasTagName(h4Tag)
        || node->hasTagName(h5Tag);
}

// FIXME: Should this be deprecated like deprecatedEnclosingBlockFlowElement is?
static Element* NODELETE elementIfBlockFlow(Node& node)
{
    auto* element = dynamicDowncast<Element>(node);
    if (!element)
        return nullptr;
    return editingLayout().rendererKinds(*element).contains(EditingRendererKind::BlockFlow) ? element : nullptr;
}

bool isBlockFlowElement(const Node& node)
{
    return elementIfBlockFlow(const_cast<Node&>(node));
}

Element* NODELETE deprecatedEnclosingBlockFlowElement(Node* node)
{
    if (!node)
        return nullptr;
    if (auto* element = elementIfBlockFlow(*node))
        return element;
    while ((node = node->parentNode())) {
        if (auto* element = elementIfBlockFlow(*node))
            return element;
        if (auto* body = dynamicDowncast<HTMLBodyElement>(*node))
            return body;
    }
    return nullptr;
}


} // namespace WebCore
