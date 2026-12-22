/*
 * Copyright (C) Research In Motion Limited 2010. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#pragma once

#include "FloatConversion.h"
#include "Path.h"
#include "SVGPathConsumer.h"
#include <array>
#include <cmath>
#include <optional>
#include <ranges>

namespace WebCore {

class RenderSVGResourceMarker;

enum class SVGMarkerType : uint8_t {
    Start,
    Middle,
    End
};

struct MarkerPosition {
    MarkerPosition(SVGMarkerType useType, const FloatPoint& useOrigin, float useAngle)
        : type(useType)
        , origin(useOrigin)
        , angle(useAngle)
    {
    }

    SVGMarkerType type;
    FloatPoint origin;
    float angle;
};

// Collects the vertices of a shape, and gives each one the marker SVG 2 puts there with the angle of orient="auto":
// https://w3c.github.io/svgwg/svg2-draft/painting.html#RenderingMarkers
class SVGMarkerData {
public:
    SVGMarkerData(Vector<MarkerPosition>& positions, bool reverseStart)
        : m_positions(positions)
        , m_reverseStart(reverseStart)
    {
    }

    static void updateFromPathElement(SVGMarkerData& markerData, const PathElement& element)
    {
        markerData.addElement(element);
    }

    // For an element that goes on with the path command of the element before it, as the curves of one arc do. There is no
    // vertex between the two.
    void continueCommand(const PathElement& element)
    {
        if (m_segments.isEmpty()) {
            addElement(element);
            return;
        }
        auto segmentBefore = m_segments.takeLast();
        addElement(element);
        m_vertices.removeAt(m_vertices.size() - 2);
        if (segmentBefore.startDirection)
            m_segments.last().startDirection = segmentBefore.startDirection;
        if (!m_segments.last().endDirection)
            m_segments.last().endDirection = segmentBefore.endDirection;
    }

    void pathIsDone()
    {
        finishSubpath();

        for (size_t i = 0; i < m_vertices.size(); ++i) {
            auto type = i + 1 == m_vertices.size() ? SVGMarkerType::End : SVGMarkerType::Middle;
            if (!i)
                type = SVGMarkerType::Start;
            m_positions.append(MarkerPosition(type, m_vertices[i].position, angleAt(m_vertices[i], type)));
        }

        // A path of one vertex has both its start marker and its end marker there.
        if (m_vertices.size() == 1)
            m_positions.append(MarkerPosition(SVGMarkerType::End, m_vertices[0].position, angleAt(m_vertices[0], SVGMarkerType::End)));
    }

private:
    // Directions are angles in degrees. A vertex lacks one at the open end of a subpath.
    struct Vertex {
        FloatPoint position;
        std::optional<double> incoming;
        std::optional<double> outgoing;
    };

    // The segment that ends at the vertex after the one it starts from. A segment of no length has no direction itself.
    struct Segment {
        std::optional<double> startDirection;
        std::optional<double> endDirection;
    };

    static std::optional<double> direction(const FloatPoint& from, const FloatPoint& to)
    {
        if (from == to)
            return std::nullopt;
        return rad2deg(FloatPoint(to - from).slopeAngleRadians());
    }

    void addElement(const PathElement& element)
    {
        auto& points = element.points;

        if (element.type == PathElement::Type::MoveToPoint) {
            finishSubpath();
            m_vertices.append({ points[0], { }, { } });
            m_subpathStart = m_vertices.size() - 1;
            return;
        }

        if (m_vertices.isEmpty())
            return;

        auto start = m_vertices.last().position;
        switch (element.type) {
        case PathElement::Type::MoveToPoint:
            break;
        case PathElement::Type::AddLineToPoint: {
            auto lineDirection = direction(start, points[0]);
            addSegment(points[0], { lineDirection, lineDirection });
            break;
        }
        case PathElement::Type::AddQuadCurveToPoint:
            // A control point that coincides with an end point says nothing about the direction there.
            addSegment(points[1], {
                points[0] != start ? direction(start, points[0]) : direction(start, points[1]),
                points[0] != points[1] ? direction(points[0], points[1]) : direction(start, points[1]) });
            break;
        case PathElement::Type::AddCurveToPoint: {
            auto startDirection = direction(start, points[0]);
            if (!startDirection)
                startDirection = direction(start, points[1]);
            if (!startDirection)
                startDirection = direction(start, points[2]);
            auto endDirection = direction(points[1], points[2]);
            if (!endDirection)
                endDirection = direction(points[0], points[2]);
            if (!endDirection)
                endDirection = direction(start, points[2]);
            addSegment(points[2], { startDirection, endDirection });
            break;
        }
        case PathElement::Type::CloseSubpath: {
            auto subpathStart = m_vertices[m_subpathStart].position;
            m_isClosed = true;
            if (start == subpathStart && !m_segments.isEmpty()) {
                // The subpath is back at its start already, and that vertex is the closing one.
                finishSubpath();
                break;
            }
            auto closeDirection = direction(start, subpathStart);
            addSegment(subpathStart, { closeDirection, closeDirection });
            finishSubpath();
            break;
        }
        }
    }

    void addSegment(const FloatPoint& end, Segment&& segment)
    {
        m_segments.append(WTF::move(segment));
        m_vertices.append({ end, { }, { } });
    }

    // Gives the vertices of the subpath their directions. What follows without a "move to" starts at its last vertex.
    void finishSubpath()
    {
        if (m_segments.isEmpty())
            return;

        // A segment of no length takes the direction of the segment before it, else that of the one after it, else 0.
        std::optional<double> previousEnd;
        for (auto& segment : m_segments) {
            if (segment.startDirection)
                previousEnd = segment.endDirection;
            else
                segment.startDirection = segment.endDirection = previousEnd;
        }
        double nextStart = 0;
        for (auto& segment : m_segments | std::views::reverse) {
            if (segment.startDirection)
                nextStart = *segment.startDirection;
            else
                segment.startDirection = segment.endDirection = nextStart;
        }

        for (size_t i = 0; i < m_segments.size(); ++i) {
            m_vertices[m_subpathStart + i].outgoing = m_segments[i].startDirection;
            m_vertices[m_subpathStart + i + 1].incoming = m_segments[i].endDirection;
        }

        auto& last = m_vertices.last();
        if (m_isClosed) {
            m_vertices[m_subpathStart].incoming = last.incoming;
            last.outgoing = m_vertices[m_subpathStart].outgoing;
        }

        m_segments.clear();
        m_isClosed = false;
        m_subpathStart = m_vertices.size() - 1;
    }

    float angleAt(const Vertex& vertex, SVGMarkerType type) const
    {
        double angle = 0;
        if (vertex.incoming && vertex.outgoing) {
            // Half of the turn, taken the short way round. For a turn of 180 degrees SVG 2 asks for the left side.
            double turn = std::remainder(*vertex.outgoing - *vertex.incoming, 360);
            if (turn == 180)
                turn = -180;
            angle = *vertex.incoming + turn / 2;
        } else if (vertex.incoming)
            angle = *vertex.incoming;
        else if (vertex.outgoing)
            angle = *vertex.outgoing;

        if (type == SVGMarkerType::Start && m_reverseStart)
            angle -= 180;
        return narrowPrecisionToFloat(angle);
    }

    Vector<MarkerPosition>& m_positions;
    Vector<Vertex> m_vertices;
    Vector<Segment> m_segments; // Of the current subpath, whose first vertex is m_subpathStart.
    size_t m_subpathStart { 0 };
    bool m_isClosed { false };
    bool m_reverseStart;
};

// Feeds path data to SVGMarkerData. A Path does not do for a <path> element: an arc is several curves there, and it can
// leave out subpaths of no length.
class SVGMarkerPathConsumer final : public SVGPathConsumer {
public:
    explicit SVGMarkerPathConsumer(SVGMarkerData& markerData)
        : m_markerData(markerData)
    {
    }

private:
    void incrementPathSegmentCount() final { m_isInsideCommand = false; }
    bool continueConsuming() final { return true; }

    void moveTo(const FloatPoint& point, bool, PathCoordinateMode) final { add({ PathElement::Type::MoveToPoint, { point } }); }
    void lineTo(const FloatPoint& point, PathCoordinateMode) final { add({ PathElement::Type::AddLineToPoint, { point } }); }
    void curveToCubic(const FloatPoint& point1, const FloatPoint& point2, const FloatPoint& target, PathCoordinateMode) final { add({ PathElement::Type::AddCurveToPoint, { point1, point2, target } }); }
    void closePath() final { add({ PathElement::Type::CloseSubpath, { } }); }

    // Normalized parsing, which gives absolute positions, makes none of these calls.
    void lineToHorizontal(float, PathCoordinateMode) final { ASSERT_NOT_REACHED(); }
    void lineToVertical(float, PathCoordinateMode) final { ASSERT_NOT_REACHED(); }
    void curveToCubicSmooth(const FloatPoint&, const FloatPoint&, PathCoordinateMode) final { ASSERT_NOT_REACHED(); }
    void curveToQuadratic(const FloatPoint&, const FloatPoint&, PathCoordinateMode) final { ASSERT_NOT_REACHED(); }
    void curveToQuadraticSmooth(const FloatPoint&, PathCoordinateMode) final { ASSERT_NOT_REACHED(); }
    void arcTo(float, float, float, bool, bool, const FloatPoint&, PathCoordinateMode) final { ASSERT_NOT_REACHED(); }

    void add(const PathElement& element)
    {
        if (m_isInsideCommand)
            m_markerData.continueCommand(element);
        else
            SVGMarkerData::updateFromPathElement(m_markerData, element);
        m_isInsideCommand = true;
    }

    SVGMarkerData& m_markerData;
    bool m_isInsideCommand { false };
};

} // namespace WebCore
