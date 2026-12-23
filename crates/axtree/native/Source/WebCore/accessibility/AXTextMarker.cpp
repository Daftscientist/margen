/*
 * Copyright (C) 2023-2025 Apple Inc. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "AXTextMarker.h"

#include "AXObjectCacheDocument.h"

#include "AXLogger.h"
#include "AXLoggerBase.h"
#include "AXObjectCache.h"
#include "AXTreeStore.h"
#include "AXTreeStoreInlines.h"
#include "AXUtilities.h"
#include "BoundaryPointInlines.h"
#include "HTMLInputElement.h"
#include "Logging.h"
#include "RenderObject.h"
#include "TextBoundaries.h"
#include "TextIterator.h"
#include "VisibleSelectionLayout.h"
#include "VisibleUnits.h"
#include <wtf/CheckedArithmetic.h>
#include <wtf/Scope.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/text/MakeString.h>
#include <wtf/unicode/CharacterNames.h>

namespace WebCore {

DEFINE_ALLOCATOR_WITH_HEAP_IDENTIFIER(AXTextMarker);
WTF_MAKE_TZONE_ALLOCATED_IMPL(AXTextMarkerRange);

using namespace Accessibility;

static std::optional<AXID> nodeID(AXObjectCache& cache, Node* node)
{
    if (RefPtr object = cache.getOrCreate(node))
        return object->objectID();
    return std::nullopt;
}

TextMarkerData::TextMarkerData(AXObjectCache& cache, const VisiblePosition& visiblePosition, int charStart, int charOffset, bool isRedactedParam, TextMarkerOrigin originParam)
{
    AX_ASSERT(isMainThread());

    zeroBytes(*this);
    treeID = cache.treeID().toUInt64();
    auto position = visiblePosition.deepEquivalent();
    auto optionalObjectID = nodeID(cache, protect(position.anchorNode()).get());
    objectID = optionalObjectID ? optionalObjectID->toUInt64() : 0;
    offset = !visiblePosition.isNull() ? std::max(position.deprecatedEditingOffset(), 0) : 0;
    anchorType = position.anchorType();
    affinity = visiblePosition.affinity();
    characterStart = std::max(charStart, 0);
    characterOffset = std::max(charOffset, 0);
    isRedacted = isRedactedParam;
    origin = originParam;
}

TextMarkerData::TextMarkerData(AXObjectCache& cache, const CharacterOffset& characterOffsetParam, bool isRedactedParam, TextMarkerOrigin originParam)
{
    AX_ASSERT(isMainThread());

    zeroBytes(*this);

    auto visiblePosition = cache.visiblePositionFromCharacterOffset(characterOffsetParam);

    treeID = cache.treeID().toUInt64();
    auto optionalObjectID = nodeID(cache, characterOffsetParam.node.get());
    objectID = optionalObjectID ? optionalObjectID->toUInt64() : 0;
    auto position = visiblePosition.deepEquivalent();
    offset = !visiblePosition.isNull() ? std::max(position.deprecatedEditingOffset(), 0) : 0;
    anchorType = Position::PositionIsOffsetInAnchor;
    affinity = visiblePosition.affinity();
    characterStart = std::max(characterOffsetParam.startIndex, 0);
    characterOffset = std::max(characterOffsetParam.offset, 0);
    isRedacted = isRedactedParam;
    origin = originParam;
}

AXTextMarker::AXTextMarker(const VisiblePosition& visiblePosition, TextMarkerOrigin origin)
{
    AX_ASSERT(isMainThread());

    if (visiblePosition.isNull())
        return;

    RefPtr node = visiblePosition.deepEquivalent().anchorNode();
    AX_ASSERT(node);
    if (!node)
        return;

    CheckedPtr cache = ensureAXObjectCache(protect(node->document()));
    if (!cache)
        return;

    if (auto data = cache->textMarkerDataForVisiblePosition(visiblePosition, origin))
        m_data = WTF::move(*data);
}

AXTextMarker::AXTextMarker(const CharacterOffset& characterOffset, TextMarkerOrigin origin)
{
    AX_ASSERT(isMainThread());

    if (characterOffset.isNull())
        return;

    if (CheckedPtr cache = ensureAXObjectCache(protect(characterOffset.node->document())))
        m_data = cache->textMarkerDataForCharacterOffset(characterOffset, origin);
}

AXTextMarker::operator VisiblePosition() const
{
    AX_ASSERT(isMainThread());

    WeakPtr cache = AXTreeStore<AXObjectCache>::axObjectCacheForID(treeID());
    if (!cache)
        return { };

    return cache->visiblePositionForTextMarkerData(m_data);
}

AXTextMarker::operator CharacterOffset() const
{
    AX_ASSERT(isMainThread());

    if (isRedacted() || isNull())
        return { };

    WeakPtr cache = AXTreeStore<AXObjectCache>::axObjectCacheForID(m_data.axTreeID());
    if (!cache)
        return { };

    RefPtr object = m_data.axObjectID() ? cache->objectForID(*m_data.axObjectID()) : nullptr;
    if (!object)
        return { };

    CharacterOffset result(object->node(), m_data.characterStart, m_data.characterOffset);
    // When we are at a line wrap and the VisiblePosition is upstream, it means the text marker is at the end of the previous line.
    // We use the previous CharacterOffset so that it will match the Range.
    if (m_data.affinity == Affinity::Upstream)
        return cache->previousCharacterOffset(result, false);
    return result;
}

bool AXTextMarker::hasSameObjectAndOffset(const AXTextMarker& other) const
{
    return offset() == other.offset() && objectID() == other.objectID() && treeID() == other.treeID();
}

static Node* nodeAndOffsetForReplacedNode(Node& replacedNode, int& offset, int characterCount)
{
    // Use this function to include the replaced node itself in the range we are creating.
    auto nodeRange = AXObjectCache::rangeForNodeContents(replacedNode);
    bool isInNode = static_cast<unsigned>(characterCount) <= WebCore::characterCount(nodeRange);
    offset = replacedNode.computeNodeIndex() + (isInNode ? 0 : 1);
    return replacedNode.parentNode();
}

std::optional<BoundaryPoint> AXTextMarker::boundaryPoint() const
{
    AX_ASSERT(isMainThread());

    CharacterOffset characterOffset = *this;
    if (characterOffset.isNull())
        return std::nullopt;
    // Guaranteed not to be null by checking Character::isNull().
    RefPtr node = characterOffset.node;

    int offset = characterOffset.startIndex + characterOffset.offset;
    if (AccessibilityObject::replacedNodeNeedsCharacter(*node) || WebCore::elementName(*node) == ElementName::HTML_br)
        node = nodeAndOffsetForReplacedNode(*node, offset, characterOffset.offset);
    if (!node)
        return std::nullopt;
    return { { *node, static_cast<unsigned>(offset) } };
}

RefPtr<AXCoreObject> AXTextMarker::object() const
{
    if (isNull())
        return nullptr;

    // FIXME: The isNull() check should allow us to deref *treeID() and *objectID() safely
    // in this function for a bit more performance.
    auto tree = AXTreeStore<AXObjectCache>::axObjectCacheForID(treeID());
    return tree ? tree->objectForID(*objectID()) : nullptr;
}

String AXTextMarker::description() const
{
    auto separator = ", "_s;
    RefPtr object = this->object();

    // Most text markers have the default affinity of downstream — avoid noisy output by only logging anything if
    // the value is the non-default one: upstream.
    String affinity = m_data.affinity == Affinity::Downstream ? ""_s : makeString(separator, "upstream"_s);
    String origin = m_data.origin == TextMarkerOrigin::Unknown ? ""_s : makeString(separator, originToString(m_data.origin));

    return makeString("{"_s
        , object ? makeString("role "_s, roleToString(object->role())) : "no object"_s
        , isRedacted() ? makeString(separator, "redacted"_s) : ""_s
        // Anchor type and other fields below are not used for text markers processed off the main-thread.
        , isMainThread() ? makeString(separator, "anchor "_s, m_data.anchorType) : ""_s
        , affinity
        , separator, "offset "_s, m_data.offset
        , isMainThread() ? makeString(separator, "charStart "_s, m_data.characterStart) : ""_s
        , isMainThread() ? makeString(separator, "charOffset "_s, m_data.characterOffset) : ""_s
        , origin
        , "}"_s
    );
}

String AXTextMarker::debugDescription() const
{
    String description = this->description();
    RefPtr object = this->object();
    String id = object ? makeString("ID "_s, object->objectID().loggingString()) : String("no object"_s);

    // Insert the object ID after the opening brace.
    return makeString("{"_s, id, ", "_s, StringView(description).substring(1));
}

AXTextMarkerRange::AXTextMarkerRange(const VisibleSelection& selection)
    : m_start(visibleStartOf(selection))
    , m_end(visibleEndOf(selection))
{
    AX_ASSERT(isMainThread());
}

AXTextMarkerRange::AXTextMarkerRange(const VisiblePositionRange& range)
    : m_start(range.start)
    , m_end(range.end)
{
    AX_ASSERT(isMainThread());
}

AXTextMarkerRange::AXTextMarkerRange(const std::optional<SimpleRange>& range)
{
    AX_ASSERT(isMainThread());

    if (!range)
        return;

    if (CheckedPtr cache = ensureAXObjectCache(protect(range->start.document()))) {
        m_start = AXTextMarker(cache->startOrEndCharacterOffsetForRange(*range, true));
        m_end = AXTextMarker(cache->startOrEndCharacterOffsetForRange(*range, false));
    }
}

AXTextMarkerRange::AXTextMarkerRange(const AXTextMarker& start, const AXTextMarker& end)
{
    auto order = start <=> end;
    if (order == std::partial_ordering::unordered) {
        m_start = { };
        m_end = { };
        return;
    }

    bool reverse = is_gt(order);
    m_start = reverse ? end : start;
    m_end = reverse ? start : end;
}

AXTextMarkerRange::AXTextMarkerRange(AXTextMarker&& start, AXTextMarker&& end)
{
    auto order = start <=> end;
    if (order == std::partial_ordering::unordered) {
        m_start = { };
        m_end = { };
        return;
    }

    bool reverse = is_gt(order);
    m_start = reverse ? WTF::move(end) : WTF::move(start);
    m_end = reverse ? WTF::move(start) : WTF::move(end);
}

AXTextMarkerRange::AXTextMarkerRange(std::optional<AXTreeID> treeID, std::optional<AXID> objectID, unsigned start, unsigned end)
{
    if (start > end)
        std::swap(start, end);
    m_start = AXTextMarker({ treeID, objectID, start, Position::PositionIsOffsetInAnchor, Affinity::Downstream, 0, start });
    m_end = AXTextMarker({ treeID, objectID, end, Position::PositionIsOffsetInAnchor, Affinity::Downstream, 0, end });
}

AXTextMarkerRange::operator VisiblePositionRange() const
{
    AX_ASSERT(isMainThread());
    if (!m_start || !m_end)
        return { };
    return { m_start, m_end };
}

std::optional<SimpleRange> AXTextMarkerRange::simpleRange() const
{
    AX_ASSERT(isMainThread());

    auto startBoundaryPoint = m_start.boundaryPoint();
    if (!startBoundaryPoint)
        return std::nullopt;
    auto endBoundaryPoint = m_end.boundaryPoint();
    if (!endBoundaryPoint)
        return std::nullopt;
    return { { *startBoundaryPoint, *endBoundaryPoint } };
}

std::optional<CharacterRange> AXTextMarkerRange::characterRange() const
{
    if (m_start.m_data.objectID != m_end.m_data.objectID)
        return std::nullopt;

    if (m_start.m_data.treeID != m_end.m_data.treeID) [[unlikely]]
        return std::nullopt;

    if (m_start.m_data.characterOffset > m_end.m_data.characterOffset) {
        AX_ASSERT_NOT_REACHED();
        return std::nullopt;
    }
    return { { m_start.m_data.characterOffset, m_end.m_data.characterOffset - m_start.m_data.characterOffset } };
}

std::optional<AXTextMarkerRange> AXTextMarkerRange::intersectionWith(const AXTextMarkerRange& other) const
{
    if (m_start.m_data.treeID != m_end.m_data.treeID
        || other.m_start.m_data.treeID != other.m_end.m_data.treeID
        || m_start.m_data.treeID != other.m_start.m_data.treeID) [[unlikely]]
        return std::nullopt;

    // Fast path: both ranges span one object
    if (m_start.m_data.objectID == m_end.m_data.objectID
        && other.m_start.m_data.objectID == other.m_end.m_data.objectID) {
        if (m_start.m_data.objectID != other.m_start.m_data.objectID)
            return std::nullopt;

        unsigned startOffset = std::max(m_start.m_data.characterOffset, other.m_start.m_data.characterOffset);
        unsigned endOffset = std::min(m_end.m_data.characterOffset, other.m_end.m_data.characterOffset);

        if (startOffset > endOffset)
            return std::nullopt;

        return { {
            AXTextMarker({ m_start.treeID(), m_start.objectID(), startOffset, Position::PositionIsOffsetInAnchor, Affinity::Downstream, 0, startOffset }),
            AXTextMarker({ m_start.treeID(), m_start.objectID(), endOffset, Position::PositionIsOffsetInAnchor, Affinity::Downstream, 0, endOffset })
        } };
    }

    // We handle the !isMainThread() case above.
    AX_ASSERT(isMainThread());

    auto intersection = WebCore::intersection(*this, other);
    if (intersection.isNull())
        return std::nullopt;
    return { AXTextMarkerRange(intersection) };
}

String AXTextMarkerRange::description() const
{
    return makeString("text: '"_s, toString(), "'"_s,
        ", start: {"_s, m_start.description(), '}',
        ", end: {"_s, m_end.description(), '}');
}

String AXTextMarkerRange::debugDescription() const
{
    return makeString("text: '"_s, toString(), "'"_s,
        ", start: {"_s, m_start.debugDescription(), '}',
        ", end: {"_s, m_end.debugDescription(), '}');
}

std::partial_ordering operator<=>(const AXTextMarker& marker1, const AXTextMarker& marker2)
{
    if (!marker1.isValid() || !marker2.isValid())
        return std::partial_ordering::unordered;

    if (marker1.objectID() == marker2.objectID()) {
        if (marker1.treeID() == marker2.treeID()) [[likely]] {
            if (marker1.m_data.characterOffset < marker2.m_data.characterOffset) [[likely]]
                return std::partial_ordering::less;
            if (marker1.m_data.characterOffset > marker2.m_data.characterOffset)
                return std::partial_ordering::greater;
            return std::partial_ordering::equivalent;
        }
    }

    // If one of the objects is the root web area with an offset of 0, we know
    // that it is the first possible text marker, so we can fast-path the ordering.
    RefPtr object = marker1.object();
    if (object && !marker1.offset() && object->isRootWebArea())
        return std::partial_ordering::less;

    RefPtr otherObject = marker2.object();
    if (otherObject && !marker2.offset() && otherObject->isRootWebArea())
        return std::partial_ordering::greater;

    if (!isMainThread())
        return object && otherObject ? object->partialOrder(*otherObject) : std::partial_ordering::unordered;

    std::optional startBoundaryPoint = marker1.boundaryPoint();
    if (!startBoundaryPoint)
        return std::partial_ordering::unordered;
    std::optional endBoundaryPoint = marker2.boundaryPoint();
    if (!endBoundaryPoint)
        return std::partial_ordering::unordered;
    return treeOrder<ComposedTree>(*startBoundaryPoint, *endBoundaryPoint);
}

bool AXTextMarkerRange::isConfinedTo(std::optional<AXID> objectID) const
{
    return m_start.objectID() == objectID
        && m_end.objectID() == objectID
        && m_start.treeID() == m_end.treeID();
}

String AXTextMarkerRange::toString(IncludeListMarkerText includeListMarkerText, IncludeImageAltText includeImageAltText) const
{
    UNUSED_PARAM(includeListMarkerText);

    std::optional range = simpleRange();
    if (!range)
        return { };

    OptionSet<TextIteratorBehavior> behaviors = { TextIteratorBehavior::IgnoresFullSizeKana };
    if (includeImageAltText == IncludeImageAltText::Yes)
        behaviors.add(TextIteratorBehavior::EmitsImageAltText);

    TextIterator it = TextIterator(*range, behaviors);
    if (it.atEnd())
        return { };

    StringBuilder builder;
    for (; !it.atEnd(); it.advance()) {
        RefPtr node = it.node();
        // non-zero length means textual node, zero length means replaced node (AKA "attachments" in AX)
        if (it.text().length()) {
            // If this is in a list item, we need to add the text for the list marker
            // because a RenderListMarker does not have a Node equivalent and thus does not appear
            // when iterating text.
            // Don't add list marker text for new line character.
            if (it.text().length() != 1 || !isASCIIWhitespace(it.text()[0]))
                builder.append(AccessibilityObject::listMarkerTextForNodeAndPosition(node.get(), makeDeprecatedLegacyPosition(it.range().start)));
            it.appendTextToStringBuilder(builder);
        } else {
            if (AccessibilityObject::replacedNodeNeedsCharacter(*node))
                builder.append(objectReplacementCharacter);
        }
    }
    return builder.toString().isolatedCopy();
}

} // namespace WebCore
