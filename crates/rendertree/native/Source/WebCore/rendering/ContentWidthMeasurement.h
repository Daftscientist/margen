// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors
#pragma once

#include <wtf/Noncopyable.h>

namespace WebCore {

class RenderBox;

// Lives while a container finds out how wide its content wants to be (computeIntrinsicLogicalWidths()). The container asks each box in
// it for a size (RenderBox::minContentLogicalWidthContribution() and max...), and that size has the padding of the box in it. The width
// of the container follows from the answers, so a padding in percent of that width counts as zero in them, as CSS Sizing says
// (https://drafts.csswg.org/css-sizing-3/#cyclic-percentage-contribution).
//
// WebKit resolves the padding against the width that the container had after its last layout, which is zero only in the first one. A box
// with "padding: 5%" in a float then makes the float wider at the next layout, so a page that has changed is laid out differently from
// the same page opened anew.
//
// Containers are nested, and so are their measurements. All run on the engine's thread, and the render tree keeps its boxes meanwhile.
class ContentWidthMeasurement {
    WTF_MAKE_NONCOPYABLE(ContentWidthMeasurement);
public:
    explicit ContentWidthMeasurement(const RenderBox& container);
    ~ContentWidthMeasurement();

    // To be called before the kept answer of a box is used. An answer from outside a measurement can have a resolved percentage in it,
    // so this makes the box forget it, once in each outermost measurement. When that one ends the box forgets its answer again, because
    // the layout that follows knows the width of the container and needs the padding as it is.
    static void prepareToAnswer(const RenderBox&);

    // Lives while a box finds its answer.
    class Answer {
        WTF_MAKE_NONCOPYABLE(Answer);
    public:
        explicit Answer(const RenderBox&);
        ~Answer();

    private:
        const RenderBox* m_outerAnswering;
    };

    // Whether percentages of the container's width count as zero for this box now. Not while the box measures its own content, which
    // may lay out a child with another writing mode: that one goes by the sizes of the last layout, as it always has.
    static bool isAnswering(const RenderBox&);

private:
    const RenderBox* m_outerContainer;
    const RenderBox* m_outerAnswering;
};

} // namespace WebCore
