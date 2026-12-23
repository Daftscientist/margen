/*
 * Copyright (C) 2024 Jani Hautakangas <jani@kodegood.com>
 * Copyright (C) 2026 Igalia S.L.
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

#pragma once

#include "FloatPoint.h"
#include "FloatPoint3D.h"
#include "Polygon4D.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <utility>
#include <wtf/Deque.h>
#include <wtf/Vector.h>

namespace WebCore {

// Puts the planes of a 3D rendering context (CSS Transforms 2) in the order they are painted, from back to front,
// and cuts planes that pass through each other.
//
// This is the depth sorting of WebKit's Skia compositor (SkiaCompositingLayer3DRenderingContext), with the compositor's
// layer replaced by any `Content`, so that the layer painter can use it without a compositor. Planes in the same
// place keep the order they were given in, which is the order CSS paints them in.
template<typename Content>
class DepthSortedPlanes {
public:
    // The visible part of a plane that was cut, as a polygon in the coordinates of the 3D rendering context.
    using Outline = Vector<FloatPoint>;

    struct Plane {
        enum class IsSplit : bool { No, Yes };

        Plane(Content planeContent, Polygon4D&& planeGeometry, IsSplit planeIsSplit = IsSplit::No)
            : content(planeContent)
            , geometry(WTF::move(planeGeometry))
            , isSplit(planeIsSplit)
        {
            if (isSplit == IsSplit::No)
                boundingBox = computeBoundingBox(geometry);
        }

        struct BoundingBox {
            FloatPoint3D min;
            FloatPoint3D max;
        };

        Content content;
        Polygon4D geometry;
        IsSplit isSplit { IsSplit::No };
        BoundingBox boundingBox;
    };

    // Calls `paintPlane(content, outline)` for each plane, back to front. The outline is only given for a part of a
    // plane that was cut. Every plane's geometry needs at least three vertices.
    template<typename PaintPlane>
    static void paint(Vector<Plane>&& planes, NOESCAPE const PaintPlane& paintPlane)
    {
        if (planes.isEmpty())
            return;

        // Find the planes that may pass through each other or hide each other in an order their depth alone does
        // not tell. Only those need the tree below, which may cut planes that do not touch.
        bool hasIntersections = false;
        for (const auto& pair : sweepAndPrune(planes)) {
            auto polygonA = projectPolygonToZYPlane(planes[pair.first].geometry);
            auto polygonB = projectPolygonToZYPlane(planes[pair.second].geometry);
            if (polygonsIntersect(polygonA, polygonB)) {
                hasIntersections = true;
                break;
            }
        }

        if (!hasIntersections) {
            std::ranges::stable_sort(planes, [](const Plane& a, const Plane& b) {
                return a.boundingBox.min.z() < b.boundingBox.min.z();
            });
            for (const auto& plane : planes)
                paintPlane(plane.content, std::optional<Outline> { });
            return;
        }

        Deque<Plane> remaining;
        for (auto& plane : planes)
            remaining.append(WTF::move(plane));
        Node root { remaining.takeFirst() };
        buildTree(root, remaining);
        traverseTree(root, [&](const Node& node) {
            for (const auto& plane : node.planes)
                paintPlane(plane.content, plane.isSplit == Plane::IsSplit::Yes ? std::optional { outlineOf(plane.geometry) } : std::nullopt);
        });
    }

private:
    enum class Position { InFront, Behind, Coplanar, Intersecting };

    struct Node {
        explicit Node(Plane&& plane) { planes.append(WTF::move(plane)); }

        Vector<Plane> planes;
        std::unique_ptr<Node> front;
        std::unique_ptr<Node> back;
    };

    using PolygonZY = Vector<FloatPoint, 5>;

    static PolygonZY projectPolygonToZYPlane(const Polygon4D& polygon)
    {
        PolygonZY projected;
        for (unsigned i = 0; i < polygon.numberOfVertices(); ++i) {
            const auto& vertex = polygon.vertexAt(i);
            projected.append({ static_cast<float>(vertex.z), static_cast<float>(vertex.y) });
        }
        return projected;
    }

    static std::pair<float, float> projectPolygonOnAxis(const PolygonZY& polygon, const FloatPoint& axis)
    {
        float min = std::numeric_limits<float>::max();
        float max = std::numeric_limits<float>::lowest();
        for (const auto& vertex : polygon) {
            float distance = vertex.dot(axis);
            min = std::min(min, distance);
            max = std::max(max, distance);
        }
        return { min, max };
    }

    // The separating axis theorem: two convex polygons do not meet if some edge's normal separates them.
    // See https://en.wikipedia.org/wiki/Hyperplane_separation_theorem.
    static bool polygonsIntersect(const PolygonZY& polygonA, const PolygonZY& polygonB)
    {
        auto hasSeparatingAxis = [&](const PolygonZY& polygon) {
            for (size_t i = 0; i < polygon.size(); ++i) {
                auto edge = polygon[(i + 1) % polygon.size()] - polygon[i];
                FloatPoint axis { edge.height(), -edge.width() };
                axis.normalize();
                auto [minA, maxA] = projectPolygonOnAxis(polygonA, axis);
                auto [minB, maxB] = projectPolygonOnAxis(polygonB, axis);
                if (maxA < minB || maxB < minA)
                    return true;
            }
            return false;
        };
        return !hasSeparatingAxis(polygonA) && !hasSeparatingAxis(polygonB);
    }

    static typename Plane::BoundingBox computeBoundingBox(const Polygon4D& polygon)
    {
        ASSERT(polygon.numberOfVertices() >= 3);
        auto corner = [&](unsigned index) {
            const auto& vertex = polygon.vertexAt(index);
            return FloatPoint3D(vertex.x, vertex.y, vertex.z);
        };
        auto min = corner(0);
        auto max = min;
        for (unsigned i = 1; i < polygon.numberOfVertices(); ++i) {
            auto point = corner(i);
            min.set(std::min(min.x(), point.x()), std::min(min.y(), point.y()), std::min(min.z(), point.z()));
            max.set(std::max(max.x(), point.x()), std::max(max.y(), point.y()), std::max(max.z(), point.z()));
        }
        return { min, max };
    }

    // The pairs of planes whose bounding boxes overlap on all three axes.
    static Vector<std::pair<size_t, size_t>> sweepAndPrune(const Vector<Plane>& planes)
    {
        Vector<size_t> indices(planes.size());
        std::iota(indices.begin(), indices.end(), 0);
        std::ranges::sort(indices, [&](size_t a, size_t b) {
            return planes[a].boundingBox.min.x() < planes[b].boundingBox.min.x();
        });

        Vector<std::pair<size_t, size_t>> pairs;
        for (size_t i = 0; i < indices.size(); ++i) {
            const auto& first = planes[indices[i]].boundingBox;
            for (size_t j = i + 1; j < indices.size(); ++j) {
                const auto& second = planes[indices[j]].boundingBox;
                if (second.min.x() >= first.max.x())
                    break; // Sorted from left to right: no later plane overlaps either.
                if (first.min.y() >= second.max.y() || first.max.y() <= second.min.y())
                    continue;
                if (first.min.z() >= second.max.z() || first.max.z() <= second.min.z())
                    continue;
                pairs.append({ indices[i], indices[j] });
            }
        }
        return pairs;
    }

    // A binary space partitioning tree: what is in front of a node's plane, and what is behind it.
    // See https://en.wikipedia.org/wiki/Binary_space_partitioning.
    static void buildTree(Node& root, Deque<Plane>& planes)
    {
        if (planes.isEmpty())
            return;

        const auto rootPlane = root.planes[0].geometry.plane();
        Deque<Plane> behind;
        Deque<Plane> inFront;
        for (auto& plane : planes) {
            switch (classify(plane.geometry, rootPlane)) {
            case Position::InFront:
                inFront.append(WTF::move(plane));
                break;
            case Position::Behind:
                behind.append(WTF::move(plane));
                break;
            case Position::Coplanar:
                root.planes.append(WTF::move(plane));
                break;
            case Position::Intersecting:
                auto [backGeometry, frontGeometry] = plane.geometry.split(rootPlane);
                if (backGeometry.numberOfVertices() > 2)
                    behind.append(Plane(plane.content, WTF::move(backGeometry), Plane::IsSplit::Yes));
                if (frontGeometry.numberOfVertices() > 2)
                    inFront.append(Plane(plane.content, WTF::move(frontGeometry), Plane::IsSplit::Yes));
                break;
            }
        }

        if (!inFront.isEmpty()) {
            root.front = makeUniqueWithoutFastMallocCheck<Node>(inFront.takeFirst());
            buildTree(*root.front, inFront);
        }
        if (!behind.isEmpty()) {
            root.back = makeUniqueWithoutFastMallocCheck<Node>(behind.takeFirst());
            buildTree(*root.back, behind);
        }
    }

    template<typename ProcessNode>
    static void traverseTree(const Node& node, NOESCAPE const ProcessNode& processNode)
    {
        // Seen from behind, what is in front of the plane is the farther side.
        bool facesAway = node.planes[0].geometry.plane().z < 0;
        auto* farther = facesAway ? node.front.get() : node.back.get();
        auto* nearer = facesAway ? node.back.get() : node.front.get();
        if (farther)
            traverseTree(*farther, processNode);
        processNode(node);
        if (nearer)
            traverseTree(*nearer, processNode);
    }

    static Position classify(const Polygon4D& polygon, const Point4D& plane)
    {
        bool isInFront = false;
        bool isBehind = false;
        for (unsigned i = 0; i < polygon.numberOfVertices(); ++i) {
            const auto& vertex = polygon.vertexAt(i);
            double distance = signedDistanceToPlane(plane, vertex);
            double tolerance = Polygon4D::planeTolerance * vertex.w;
            isInFront |= distance > tolerance;
            isBehind |= distance < -tolerance;
        }
        if (isInFront && isBehind)
            return Position::Intersecting;
        if (isInFront)
            return Position::InFront;
        return isBehind ? Position::Behind : Position::Coplanar;
    }

    static Outline outlineOf(const Polygon4D& polygon)
    {
        // A vertex on the camera plane has no projection. It is moved far along its direction instead: beyond any
        // canvas, and small enough to stay precise in float. minimumW is Skia's own threshold (SkPathPriv.h).
        static constexpr double minimumW = 1.0 / (1 << 14);
        static constexpr double beyondAnyCanvas = 1 << 20;
        Outline outline;
        for (unsigned i = 0; i < polygon.numberOfVertices(); ++i) {
            const auto& vertex = polygon.vertexAt(i);
            double scale = 1 / vertex.w;
            if (vertex.w <= minimumW) {
                double length = std::hypot(vertex.x, vertex.y);
                scale = length ? beyondAnyCanvas / length : 0;
            }
            outline.append({ static_cast<float>(vertex.x * scale), static_cast<float>(vertex.y * scale) });
        }
        return outline;
    }
};

} // namespace WebCore
