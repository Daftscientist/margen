// SPDX-License-Identifier: MIT OR Apache-2.0
// SPDX-FileCopyrightText: 2026 Margen contributors

#include "config.h"
#include "SVGPathData.h"

#include "FloatPoint.h"
#include "SVGPathByteStream.h"
#include "SVGPathByteStreamBuilder.h"
#include "SVGPathByteStreamSource.h"
#include "SVGPathConsumer.h"
#include "SVGPathParser.h"
#include <algorithm>
#include <cmath>
#include <wtf/ASCIICType.h>

namespace WebCore {

namespace {

// Writes down each command that the path parser reports.
class SegmentCollector final : public SVGPathConsumer {
public:
    Vector<SVGPathSegment> takeSegments() { return std::exchange(m_segments, { }); }

private:
    void incrementPathSegmentCount() final { }
    bool continueConsuming() final { return true; }

    void moveTo(const FloatPoint& target, bool, PathCoordinateMode mode) final { add('M', mode, { target.x(), target.y() }); }
    void lineTo(const FloatPoint& target, PathCoordinateMode mode) final { add('L', mode, { target.x(), target.y() }); }
    void lineToHorizontal(float x, PathCoordinateMode mode) final { add('H', mode, { x }); }
    void lineToVertical(float y, PathCoordinateMode mode) final { add('V', mode, { y }); }
    void closePath() final { add('Z', AbsoluteCoordinates, { }); }

    void curveToCubic(const FloatPoint& control1, const FloatPoint& control2, const FloatPoint& target, PathCoordinateMode mode) final
    {
        add('C', mode, { control1.x(), control1.y(), control2.x(), control2.y(), target.x(), target.y() });
    }

    void curveToCubicSmooth(const FloatPoint& control2, const FloatPoint& target, PathCoordinateMode mode) final
    {
        add('S', mode, { control2.x(), control2.y(), target.x(), target.y() });
    }

    void curveToQuadratic(const FloatPoint& control, const FloatPoint& target, PathCoordinateMode mode) final
    {
        add('Q', mode, { control.x(), control.y(), target.x(), target.y() });
    }

    void curveToQuadraticSmooth(const FloatPoint& target, PathCoordinateMode mode) final { add('T', mode, { target.x(), target.y() }); }

    void arcTo(float radiusX, float radiusY, float angle, bool largeArc, bool sweep, const FloatPoint& target, PathCoordinateMode mode) final
    {
        add('A', mode, { radiusX, radiusY, angle, largeArc ? 1.f : 0.f, sweep ? 1.f : 0.f, target.x(), target.y() });
    }

    void add(char command, PathCoordinateMode mode, std::initializer_list<double> values)
    {
        Latin1Character letter = mode == RelativeCoordinates ? toASCIILower(command) : command;
        m_segments.append({ String { singleElementSpan(letter) }, Vector<double> { values } });
    }

    Vector<SVGPathSegment> m_segments;
};

// How many numbers follow the letter of a command; nothing for a letter that is no command.
std::optional<size_t> valueCount(char command)
{
    switch (toASCIIUpper(command)) {
    case 'Z':
        return 0;
    case 'H':
    case 'V':
        return 1;
    case 'M':
    case 'L':
    case 'T':
        return 2;
    case 'S':
    case 'Q':
        return 4;
    case 'C':
        return 6;
    case 'A':
        return 7;
    default:
        return std::nullopt;
    }
}

bool isFlag(double value)
{
    return !value || value == 1;
}

bool isValid(const SVGPathSegment& segment)
{
    if (segment.type.length() != 1 || !isASCII(segment.type[0]))
        return false;
    auto count = valueCount(segment.type[0]);
    if (!count || *count != segment.values.size())
        return false;
    if (!std::ranges::all_of(segment.values, [](double value) { return std::isfinite(static_cast<float>(value)); }))
        return false;
    return toASCIIUpper(segment.type[0]) != 'A' || (isFlag(segment.values[3]) && isFlag(segment.values[4]));
}

void consume(SVGPathConsumer& consumer, const SVGPathSegment& segment)
{
    char command = segment.type[0];
    auto mode = isASCIILower(command) ? RelativeCoordinates : AbsoluteCoordinates;
    auto values = segment.values.map([](double value) { return static_cast<float>(value); });
    auto point = [&](size_t index) {
        return FloatPoint { values[index], values[index + 1] };
    };

    switch (toASCIIUpper(command)) {
    case 'M':
        return consumer.moveTo(point(0), false, mode);
    case 'L':
        return consumer.lineTo(point(0), mode);
    case 'H':
        return consumer.lineToHorizontal(values[0], mode);
    case 'V':
        return consumer.lineToVertical(values[0], mode);
    case 'C':
        return consumer.curveToCubic(point(0), point(2), point(4), mode);
    case 'S':
        return consumer.curveToCubicSmooth(point(0), point(2), mode);
    case 'Q':
        return consumer.curveToQuadratic(point(0), point(2), mode);
    case 'T':
        return consumer.curveToQuadraticSmooth(point(0), mode);
    case 'A':
        return consumer.arcTo(values[0], values[1], values[2], values[3], values[4], point(5), mode);
    default:
        return consumer.closePath();
    }
}

} // namespace

Vector<SVGPathSegment> segmentsFromPathByteStream(const SVGPathByteStream& stream, bool normalize)
{
    if (stream.isEmpty())
        return { };
    SegmentCollector collector;
    SVGPathByteStreamSource source { stream };
    // The return value says whether there was an error; the commands before it count.
    SVGPathParser::parse(source, collector, normalize ? NormalizedParsing : UnalteredParsing);
    return collector.takeSegments();
}

SVGPathByteStream pathByteStreamFromSegments(const Vector<SVGPathSegment>& segments)
{
    SVGPathByteStream stream;
    SVGPathByteStreamBuilder builder { stream };
    for (auto& segment : segments) {
        if (!isValid(segment) || (&segment == &segments.first() && toASCIIUpper(segment.type[0]) != 'M'))
            break;
        consume(builder, segment);
    }
    return stream;
}

} // namespace WebCore
