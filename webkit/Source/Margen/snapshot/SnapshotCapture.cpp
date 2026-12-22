// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "SnapshotCapture.h"

#include <WebCore/CSSComputedStyleDeclaration.h>
#include <WebCore/CSSStyleDeclaration.h>
#include <WebCore/CharacterData.h>
#include "ComposedTreeIterator.h"
#include <WebCore/Document.h>
#include <WebCore/DocumentView.h>
#include <WebCore/Element.h>
#include <WebCore/ElementInlines.h>
#include <WebCore/Font.h>
#include <WebCore/FontCascade.h>
#include <WebCore/FontCascadeInlines.h>
#include <WebCore/FontPlatformData.h>
#include <WebCore/InlineIteratorBox.h>
#include <WebCore/InlineIteratorLineBox.h>
#include <WebCore/InlineIteratorTextBox.h>
#include <WebCore/LocalFrame.h>
#include <WebCore/LocalFrameInlines.h>
#include <WebCore/RenderBlockFlow.h>
#include <WebCore/RenderElement.h>
#include <WebCore/RenderBox.h>
#include <WebCore/RenderBoxModelObjectInlines.h>
#include <WebCore/RenderInline.h>
#include <WebCore/RenderLayer.h>
#include <WebCore/RenderObject.h>
#include <WebCore/RenderText.h>
#include <WebCore/RenderView.h>
#include <WebCore/Text.h>
#include <WebCore/TransformationMatrix.h>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

namespace Margen::Snapshot {

using namespace WebCore;

namespace {

// Properties whose getComputedStyle value is a used (layout) value, not a computed one.
bool isUsedValueProperty(const std::string& name)
{
    static const char* const names[] = {
        "width", "height", "inline-size", "block-size",
        "margin-top", "margin-right", "margin-bottom", "margin-left",
        "margin-block-start", "margin-block-end", "margin-inline-start", "margin-inline-end",
        "padding-top", "padding-right", "padding-bottom", "padding-left",
        "padding-block-start", "padding-block-end", "padding-inline-start", "padding-inline-end",
        "top", "right", "bottom", "left",
        "inset-block-start", "inset-block-end", "inset-inline-start", "inset-inline-end",
        "grid-template-columns", "grid-template-rows", "perspective-origin", "transform-origin",
    };
    for (const char* candidate : names) {
        if (name == candidate)
            return true;
    }
    return false;
}

class Interner {
public:
    explicit Interner(std::vector<std::string>& strings)
        : m_strings(strings)
    {
    }

    uint32_t intern(const std::string& value)
    {
        auto it = m_index.find(value);
        if (it != m_index.end())
            return it->second;
        uint32_t index = static_cast<uint32_t>(m_strings.size());
        m_strings.push_back(value);
        m_index.emplace(value, index);
        return index;
    }

    uint32_t intern(const String& value) { return intern(std::string(value.utf8().data())); }
    uint32_t intern(StringView value) { return intern(value.toString()); }

private:
    std::vector<std::string>& m_strings;
    std::unordered_map<std::string, uint32_t> m_index;
};

RectF toRect(const FloatRect& r)
{
    return { r.x(), r.y(), r.width(), r.height() };
}

class Capture {
public:
    Capture(LocalFrame& frame, uint32_t sections, Model& model)
        : m_frame(frame)
        , m_sections(sections)
        , m_model(model)
        , m_mainStrings(model.strings)
        , m_scratchStrings(m_scratch.strings)
    {
    }

    void run(float viewportWidth, float viewportHeight, float dpr)
    {
        m_model.sections = m_sections;
        m_model.viewportWidth = viewportWidth;
        m_model.viewportHeight = viewportHeight;
        m_model.devicePixelRatio = dpr;

        // The node table is always built (boxes link to it); when the tree section was not requested it
        // goes into a scratch model so it adds nothing to the output.
        trace("nodes");
        buildNodes();
        trace("boxes");
        if (m_sections & SectionBoxes)
            buildBoxes();
        trace("lines");
        if (m_sections & SectionFragments)
            buildLines();
        trace("done");
        // When the tree section was not requested the node table lived in the scratch model and is dropped.
    }

private:
    static void trace(const char* stage)
    {
        if (getenv("MARGEN_TRACE"))
            fprintf(stderr, "snapshot: %s\n", stage);
    }

    bool wantTree() const { return m_sections & SectionTree; }
    Interner& nodeStrings() { return wantTree() ? m_mainStrings : m_scratchStrings; }
    NodeColumns& nodes() { return wantTree() ? m_model.nodes : m_scratch.nodes; }

    void buildNodes();
    void buildBoxes();
    void buildLines();
    int32_t styleFor(Element&);

    LocalFrame& m_frame;
    uint32_t m_sections;
    Model& m_model;
    Model m_scratch;
    Interner m_mainStrings;
    Interner m_scratchStrings;
    std::unordered_map<const Node*, int32_t> m_nodeIndex;
    std::unordered_map<const RenderObject*, int32_t> m_boxIndex;
    std::vector<const RenderBlockFlow*> m_blockFlows;
    std::vector<int32_t> m_blockFlowBox;
    std::unordered_map<const Element*, int32_t> m_elementStyle;
    std::unordered_map<std::string, int32_t> m_styleByKey;
};

void Capture::buildNodes()
{
    RefPtr document = m_frame.document();
    if (!document)
        return;
    Interner& strings = nodeStrings();
    NodeColumns& n = nodes();

    auto add = [&](Node& node, int32_t parent, uint8_t kind) {
        int32_t index = static_cast<int32_t>(n.parent.size());
        m_nodeIndex[&node] = index;
        n.parent.push_back(parent);
        n.kind.push_back(kind);
        n.name.push_back(strings.intern(std::string()));
        n.idAttr.push_back(-1);
        n.classAttr.push_back(-1);
        n.text.push_back(-1);
        n.attrFirst.push_back(static_cast<uint32_t>(n.attrName.size()));
        n.attrCount.push_back(0);
        n.box.push_back(-1);
        return index;
    };

    add(*document, -1, 0);

    // Composed tree: shadow trees and slot assignment resolved, parents before children.
    auto walk = [&](auto& self, ContainerNode& parent, int32_t parentIndex) -> void {
        for (auto& node : composedTreeChildren(parent)) {
            if (auto* element = dynamicDowncast<Element>(node)) {
                int32_t index = add(node, parentIndex, 1);
                n.name[index] = strings.intern(element->localName().string());
                uint32_t count = 0;
                // attributes() dereferences the element data without a null check; elements with no attributes have none.
                std::span<const Attribute> attributes;
                if (element->hasAttributes())
                    attributes = element->attributes();
                for (auto& attribute : attributes) {
                    std::string name(attribute.localName().string().utf8().data());
                    uint32_t nameIndex = strings.intern(name);
                    uint32_t valueIndex = strings.intern(attribute.value().string());
                    n.attrName.push_back(nameIndex);
                    n.attrValue.push_back(valueIndex);
                    ++count;
                    if (name == "id")
                        n.idAttr[index] = static_cast<int32_t>(valueIndex);
                    else if (name == "class")
                        n.classAttr[index] = static_cast<int32_t>(valueIndex);
                }
                n.attrCount[index] = count;
                self(self, *element, index);
            } else if (auto* text = dynamicDowncast<Text>(node)) {
                int32_t index = add(node, parentIndex, 2);
                n.text[index] = static_cast<int32_t>(strings.intern(text->data()));
            }
        }
    };
    walk(walk, *document, 0);
}

int32_t Capture::styleFor(Element& element)
{
    auto cached = m_elementStyle.find(&element);
    if (cached != m_elementStyle.end())
        return cached->second;

    Ref computed = CSSComputedStyleDeclaration::create(element, CSSComputedStyleDeclaration::AllowVisited::No);
    // length(), item() and getPropertyValue(name) are public on the base class only.
    CSSStyleDeclaration& declaration = computed.get();
    std::vector<std::pair<uint32_t, uint32_t>> properties;
    std::vector<uint8_t> used;
    std::string key;
    unsigned length = declaration.length();
    for (unsigned i = 0; i < length; ++i) {
        String name = declaration.item(i);
        String value = declaration.getPropertyValue(name);
        std::string nameText(name.utf8().data());
        std::string valueText(value.utf8().data());
        properties.emplace_back(m_mainStrings.intern(nameText), m_mainStrings.intern(valueText));
        used.push_back(isUsedValueProperty(nameText) ? 1 : 0);
        key += nameText;
        key += '\0';
        key += valueText;
        key += '\0';
    }

    int32_t row;
    auto existing = m_styleByKey.find(key);
    if (existing != m_styleByKey.end())
        row = existing->second;
    else {
        row = static_cast<int32_t>(m_model.styles.first.size());
        m_model.styles.first.push_back(static_cast<uint32_t>(m_model.styles.prop.size()));
        m_model.styles.count.push_back(static_cast<uint32_t>(properties.size()));
        for (size_t i = 0; i < properties.size(); ++i) {
            m_model.styles.prop.push_back(properties[i].first);
            m_model.styles.value.push_back(properties[i].second);
            m_model.styles.used.push_back(used[i]);
        }
        m_styleByKey.emplace(std::move(key), row);
    }
    m_elementStyle.emplace(&element, row);
    return row;
}

void Capture::buildBoxes()
{
    RefPtr document = m_frame.document();
    RenderView* view = document ? renderViewOf(*document) : nullptr;
    if (!view)
        return;
    BoxColumns& b = m_model.boxes;
    bool wantStyles = m_sections & SectionStyles;

    struct Pending {
        const RenderObject* object;
        int32_t parent;
    };
    std::vector<Pending> stack;
    stack.push_back({ view, -1 });

    while (!stack.empty()) {
        Pending pending = stack.back();
        stack.pop_back();
        const RenderObject& object = *pending.object;
        int32_t index = static_cast<int32_t>(b.parent.size());
        m_boxIndex[&object] = index;

        // Identity
        b.parent.push_back(pending.parent);
        int32_t nodeIndex = -1;
        if (wantTree()) {
            if (Node* node = object.node()) {
                auto it = m_nodeIndex.find(node);
                if (it != m_nodeIndex.end()) {
                    nodeIndex = it->second;
                    // The node's principal box is the first box that claims it.
                    if (m_model.nodes.box[nodeIndex] < 0)
                        m_model.nodes.box[nodeIndex] = index;
                }
            }
        }
        b.node.push_back(nodeIndex);
        uint8_t pseudo = 0;
        if (auto* renderElement = dynamicDowncast<RenderElement>(object)) {
            if (RenderElement::isBeforeContent(renderElement))
                pseudo = 1;
            else if (RenderElement::isAfterContent(renderElement))
                pseudo = 2;
            else if (renderElement->isFirstLetter())
                pseudo = 5;
        }
        if (object.isRenderListMarker())
            pseudo = 3;
        b.pseudo.push_back(pseudo);
        b.className.push_back(m_mainStrings.intern(String(object.renderName())));
        b.anonymous.push_back(object.isAnonymous() ? 1 : 0);

        // Style: the owning element's (a text box uses its parent element's).
        int32_t style = -1;
        if (wantStyles) {
            Node* node = object.node();
            Element* element = nullptr;
            if (node) {
                element = dynamicDowncast<Element>(node);
                if (!element)
                    element = node->parentElement();
            }
            if (element && !object.isAnonymous())
                style = styleFor(*element);
        }
        b.style.push_back(style);

        // Geometry
        RectF borderBox, bounding;
        InsetsF padding, border, margin;
        int32_t transformIndex = -1, clipIndex = -1, scrollWidth = 0, scrollHeight = 0;

        if (auto* box = dynamicDowncast<RenderBox>(object)) {
            FloatPoint origin = box->localToAbsolute(FloatPoint(), { });
            FloatSize size(box->borderBoxSize());
            borderBox = { origin.x(), origin.y(), size.width(), size.height() };
            padding = { box->paddingTop().toFloat(), box->paddingRight().toFloat(), box->paddingBottom().toFloat(), box->paddingLeft().toFloat() };
            border = { box->borderTop().toFloat(), box->borderRight().toFloat(), box->borderBottom().toFloat(), box->borderLeft().toFloat() };
            margin = { box->marginTop().toFloat(), box->marginRight().toFloat(), box->marginBottom().toFloat(), box->marginLeft().toFloat() };
            bounding = toRect(FloatRect(box->absoluteBoundingBoxRect(true)));

            if (RenderLayer* layer = box->layer()) {
                if (auto* matrix = layer->transform()) {
                    transformIndex = static_cast<int32_t>(m_model.transforms.size() / 16);
                    auto values = matrix->toColumnMajorFloatArray();
                    for (float v : values)
                        m_model.transforms.push_back(v);
                }
            }
            if (box->hasNonVisibleOverflow()) {
                clipIndex = static_cast<int32_t>(m_model.clips.size());
                m_model.clips.push_back({ borderBox.x + border.left, borderBox.y + border.top,
                    borderBox.width - border.left - border.right, borderBox.height - border.top - border.bottom });
                scrollWidth = box->scrollWidth();
                scrollHeight = box->scrollHeight();
            }
        } else {
            FloatRect rect(object.absoluteBoundingBoxRect(true));
            borderBox = toRect(rect);
            bounding = borderBox;
        }

        b.borderBox.push_back(borderBox);
        b.bounding.push_back(bounding);
        b.padding.push_back(padding);
        b.border.push_back(border);
        b.margin.push_back(margin);
        b.transform.push_back(transformIndex);
        b.clip.push_back(clipIndex);
        b.scrollWidth.push_back(scrollWidth);
        b.scrollHeight.push_back(scrollHeight);

        RectF local = borderBox;
        if (pending.parent >= 0) {
            local.x -= b.borderBox[pending.parent].x;
            local.y -= b.borderBox[pending.parent].y;
        }
        b.localBox.push_back(local);

        if (auto* flow = dynamicDowncast<RenderBlockFlow>(object)) {
            m_blockFlows.push_back(flow);
            m_blockFlowBox.push_back(index);
        }

        std::vector<const RenderObject*> children;
        for (const RenderObject* child = object.firstChildSlow(); child; child = child->nextSibling())
            children.push_back(child);
        for (auto it = children.rbegin(); it != children.rend(); ++it)
            stack.push_back({ *it, index });
    }
}

void Capture::buildLines()
{
    FragmentColumns& f = m_model.fragments;
    LineColumns& l = m_model.lines;

    for (size_t i = 0; i < m_blockFlows.size(); ++i) {
        const RenderBlockFlow& flow = *m_blockFlows[i];
        int32_t ownerBox = m_blockFlowBox[i];
        FloatPoint origin = flow.localToAbsolute(FloatPoint(), { });

        for (auto line = InlineIterator::firstLineBoxFor(flow); line; line.traverseNext()) {
            int32_t lineIndex = static_cast<int32_t>(l.ownerBox.size());
            RectF lineRect;
            if (line->isHorizontal())
                lineRect = { origin.x() + line->contentLogicalLeft(), origin.y() + line->logicalTop(), line->contentLogicalWidth(), line->logicalHeight() };
            else
                lineRect = { origin.x() + line->logicalTop(), origin.y() + line->contentLogicalLeft(), line->logicalHeight(), line->contentLogicalWidth() };

            float baseline = lineRect.y + lineRect.height;
            bool haveText = false;
            for (auto box = line->lineLeftmostLeafBox(); box; box.traverseLineRightwardOnLine()) {
                if (!box->isText())
                    continue;
                auto textBox = InlineIterator::TextBoxIterator(*box);
                auto it = m_boxIndex.find(&box->renderer());
                if (it == m_boxIndex.end())
                    continue;

                FloatRect visual = box->visualRect();
                visual.moveBy(origin);
                const FontCascade& font = textBox->fontCascade();

                f.box.push_back(static_cast<uint32_t>(it->second));
                f.line.push_back(lineIndex);
                f.rect.push_back(toRect(visual));
                f.text.push_back(m_mainStrings.intern(textBox->originalText()));
                f.start.push_back(box->minimumCaretOffset());
                f.end.push_back(box->maximumCaretOffset());
                f.fontFamily.push_back(m_mainStrings.intern(font.primaryFont().platformData().familyName()));
                f.fontSize.push_back(font.size());
                f.fontWeight.push_back(static_cast<uint16_t>(static_cast<float>(font.fontDescription().weight())));
                f.rtl.push_back(box->direction() == TextDirection::RTL ? 1 : 0);

                float ascent = font.metricsOfPrimaryFont().ascent();
                float candidate = visual.y() + ascent;
                baseline = haveText ? std::max(baseline, candidate) : candidate;
                haveText = true;
            }

            l.ownerBox.push_back(static_cast<uint32_t>(ownerBox));
            l.rect.push_back(lineRect);
            l.baseline.push_back(baseline);
        }
    }
}

} // namespace

Model capture(LocalFrame& frame, uint32_t sections, float viewportWidth, float viewportHeight, float devicePixelRatio)
{
    // Styles and fragments need the boxes they describe.
    if (sections & (SectionStyles | SectionFragments))
        sections |= SectionBoxes;
    Model model;
    Capture capture(frame, sections, model);
    capture.run(viewportWidth, viewportHeight, devicePixelRatio);
    return model;
}

} // namespace Margen::Snapshot
