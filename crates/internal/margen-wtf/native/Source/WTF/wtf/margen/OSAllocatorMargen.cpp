/*
 * Copyright (C) 2010-2025 Apple Inc. All rights reserved.
 * Copyright (C) 2026 Margen contributors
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

// WTF's page allocator on margen-platform's memory pages (margen/platform.h), in place of posix/OSAllocatorPOSIX.cpp
// (which the integrated CMake build still uses).
//
// The platform hands out zeroed, page-aligned allocations that are usable at once, so "reserving" and "committing"
// are the same here: commit() does nothing and decommit() discards the contents (the pages read as zero again,
// as after madvise(MADV_DONTNEED)). Guard pages are protected when the host can protect pages, and are plain
// pages otherwise. Executable memory is not offered: Margen has no JIT.

#include "config.h"
#include <wtf/OSAllocator.h>

#if USE(MARGEN_PLATFORM)

#include <margen/platform.h>
#include <wtf/Assertions.h>
#include <wtf/MathExtras.h>
#include <wtf/PageBlock.h>

namespace WTF {

void* OSAllocator::tryReserveAndCommit(size_t bytes, Usage usage, void* address, bool writable, bool executable, bool jitCageEnabled, unsigned numGuardPagesToAddOnEachEnd)
{
    return tryReserveAndCommitImpl(bytes, usage, address, writable, executable, jitCageEnabled, numGuardPagesToAddOnEachEnd, /* uncommitted */ false);
}

void* OSAllocator::tryReserveAndCommitImpl(size_t bytes, Usage, void*, bool writable, bool executable, bool, unsigned numGuardPagesToAddOnEachEnd, bool)
{
    if (executable)
        return nullptr;

    size_t guardSize = numGuardPagesToAddOnEachEnd * pageSize();
    size_t total = bytes + 2 * guardSize;
    auto* base = static_cast<uint8_t*>(margen_platform_pages_allocate(total, pageSize()));
    if (!base)
        return nullptr;

WTF_ALLOW_UNSAFE_BUFFER_USAGE_BEGIN
    if (guardSize) {
        // Best effort: a host without memory protection leaves the guard pages accessible.
        margen_platform_pages_protect(base, guardSize, false, false);
        margen_platform_pages_protect(base + guardSize + bytes, guardSize, false, false);
    }
    if (!writable)
        margen_platform_pages_protect(base + guardSize, bytes, true, false);
    return base + guardSize;
WTF_ALLOW_UNSAFE_BUFFER_USAGE_END
}

void* OSAllocator::tryReserveUncommitted(size_t bytes, Usage usage, void* address, bool writable, bool executable, bool jitCageEnabled, unsigned numGuardPagesToAddOnEachEnd)
{
    return tryReserveAndCommitImpl(bytes, usage, address, writable, executable, jitCageEnabled, numGuardPagesToAddOnEachEnd, /* uncommitted */ true);
}

void* OSAllocator::reserveUncommitted(size_t bytes, Usage usage, void* address, bool writable, bool executable, bool jitCageEnabled, unsigned numGuardPagesToAddOnEachEnd)
{
    void* result = tryReserveUncommitted(bytes, usage, address, writable, executable, jitCageEnabled, numGuardPagesToAddOnEachEnd);
    RELEASE_ASSERT(result);
    return result;
}

void* OSAllocator::tryReserveUncommittedAligned(size_t bytes, size_t alignment, Usage, void*, bool writable, bool executable, bool, unsigned numGuardPagesToAddOnEachEnd)
{
    ASSERT(hasOneBitSet(alignment) && alignment >= pageSize());
    ASSERT_UNUSED(numGuardPagesToAddOnEachEnd, !numGuardPagesToAddOnEachEnd);
    if (executable)
        return nullptr;
    // As OSAllocator.h says, memory from here is never released, so the alignment need not be remembered.
    void* result = margen_platform_pages_allocate(bytes, alignment);
    if (result && !writable)
        margen_platform_pages_protect(result, bytes, true, false);
    return result;
}

void* OSAllocator::reserveAndCommit(size_t bytes, Usage usage, void* address, bool writable, bool executable, bool jitCageEnabled, unsigned numGuardPagesToAddOnEachEnd)
{
    void* result = tryReserveAndCommit(bytes, usage, address, writable, executable, jitCageEnabled, numGuardPagesToAddOnEachEnd);
    RELEASE_ASSERT(result);
    return result;
}

void OSAllocator::commit(void*, size_t, bool, bool)
{
    // Platform pages are usable from the start.
}

void OSAllocator::decommit(void* address, size_t bytes)
{
    margen_platform_pages_discard(address, bytes);
}

void OSAllocator::hintMemoryNotNeededSoon(void*, size_t)
{
    // Only a hint, and discarding would lose the contents, which this must not do.
}

void OSAllocator::releaseDecommitted(void* address, size_t bytes, unsigned numberOfGuardPagesOnEachEnd = 0)
{
    void* base = address;
    size_t size = bytes;

    if (numberOfGuardPagesOnEachEnd) {
WTF_ALLOW_UNSAFE_BUFFER_USAGE_BEGIN
        base = reinterpret_cast<uint8_t*>(base) - numberOfGuardPagesOnEachEnd * pageSize();
WTF_ALLOW_UNSAFE_BUFFER_USAGE_END
        size += 2 * numberOfGuardPagesOnEachEnd * pageSize();
        // Make the guard pages ordinary again before the host takes them back.
        margen_platform_pages_protect(base, size, true, true);
    }

    margen_platform_pages_release(base, size, pageSize());
}

bool OSAllocator::tryProtect(void* address, size_t bytes, bool readable, bool writable)
{
    ASSERT(readable || !writable);
    return margen_platform_pages_protect(address, bytes, readable, writable);
}

void OSAllocator::protect(void* address, size_t bytes, bool readable, bool writable)
{
    // Protection is a hardening the host may not offer (margen-platform's protect_pages); without it the pages keep
    // their access, which changes no correct program's behaviour.
    tryProtect(address, bytes, readable, writable);
}

void OSAllocator::zeroFill(void* base, size_t size)
{
    ASSERT(isPageAligned(base));
    ASSERT(isPageAligned(size));
    margen_platform_pages_discard(base, size);
}

} // namespace WTF

#endif // USE(MARGEN_PLATFORM)
