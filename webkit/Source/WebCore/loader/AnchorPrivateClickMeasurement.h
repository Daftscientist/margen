// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// The private click measurement of a link: what an <a> element's attributionsourceid, attributiondestination and
// attributionsourcenonce attributes ask the loader to measure when the link is followed. The parsing was
// HTMLAnchorElement's (dom); it moved up with its only use, the frame's changeLocationForAnchor, so the DOM crates do
// not need the measurement code, which belongs to the loader.

#pragma once

#include <WebCore/PrivateClickMeasurement.h>
#include <optional>

namespace WebCore {

class HTMLAnchorElement;

// The measurement to make for following `anchor` to `hrefURL`, or nullopt (the feature is off, there is no user
// gesture, or the attributes are missing or invalid; invalid attributes are reported on the console).
std::optional<PrivateClickMeasurement> privateClickMeasurementForAnchor(const HTMLAnchorElement& anchor, const URL& hrefURL);

} // namespace WebCore
