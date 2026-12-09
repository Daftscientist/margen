// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <cstdint>

namespace WebCore {

// G3 Z: the value half of rendering/Pagination.h (the DocumentHost interface returns a Pagination; the function that reads
// a computed style stays in rendering/Pagination.h, which includes this header).
enum class PaginationMode : uint8_t { Unpaginated, LeftToRightPaginated, RightToLeftPaginated, TopToBottomPaginated, BottomToTopPaginated };

struct Pagination {
    using Mode = PaginationMode;

    friend bool operator==(const Pagination&, const Pagination&) = default;

    Mode mode { Pagination::Mode::Unpaginated };
    bool behavesLikeColumns { false };
    unsigned pageLength { 0 };
    unsigned gap { 0 };
};

} // namespace WebCore
