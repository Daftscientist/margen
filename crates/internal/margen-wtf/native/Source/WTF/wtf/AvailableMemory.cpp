/*
 * Copyright (C) 2012-2026 Apple Inc. All rights reserved.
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
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include <wtf/AvailableMemory.h>

#include <array>
#include <wtf/PageBlock.h>
#include <wtf/text/ParsingUtilities.h>
#include <wtf/text/StringToIntegerConversion.h>
#include <wtf/Threading.h>

#if USE(MARGEN_PLATFORM)
#include <margen/platform.h>
#elif OS(UNIX)
#if OS(LINUX)
#include <sys/sysinfo.h>
#endif
#if OS(LINUX)
#include <fcntl.h>
#endif
#include <unistd.h>
#endif

namespace WTF {

static constexpr size_t availableMemoryGuess = 512 * MB;

#if OS(LINUX)
struct LinuxMemory {
    static const LinuxMemory& singleton()
    {
        static LinuxMemory s_singleton;
        static OnceFlag s_onceFlag;
        callOnce(s_onceFlag,
            [] {
                s_singleton.pageSize = sysconf(_SC_PAGE_SIZE);
                s_singleton.statmFd = open("/proc/self/statm", O_RDONLY | O_CLOEXEC);
            });
        return s_singleton;
    }

    size_t footprint() const
    {
        if (statmFd == -1)
            return 0;

        std::array<char, 256> statmBuffer;
        ssize_t numBytes = pread(statmFd, statmBuffer.data(), statmBuffer.size(), 0);
        if (numBytes <= 0)
            return 0;

        auto parsingBuffer = spanReinterpretCast<const Latin1Character>(unsafeMakeSpan(statmBuffer.data(), numBytes));
        skipUntil<isASCIIWhitespace>(parsingBuffer);
        if (parsingBuffer.size() && isASCIIWhitespace(parsingBuffer[0])) {
            auto result = checkedProduct<size_t>(pageSize, parseIntegerAllowingTrailingJunk<size_t>(parsingBuffer).value_or(0));
            if (!result.hasOverflowed()) [[likely]]
                return result.value();
        }
        return 0;
    }

    long pageSize { 0 };
    int statmFd { -1 };
};
#endif

static size_t computeAvailableMemory()
{
#if USE(MARGEN_PLATFORM)
    uint64_t total = 0;
    uint64_t usedByProcess = 0;
    if (!margen_platform_memory_status(&total, &usedByProcess))
        return availableMemoryGuess;
    return static_cast<size_t>(std::min<uint64_t>(total, std::numeric_limits<size_t>::max()));
#elif OS(LINUX)
    struct sysinfo info;
    if (!sysinfo(&info))
        return info.totalram * info.mem_unit;
    return availableMemoryGuess;
#elif OS(UNIX)
    long pages = sysconf(_SC_PHYS_PAGES);
    long pageSize = sysconf(_SC_PAGE_SIZE);
    if (pages == -1 || pageSize == -1)
        return availableMemoryGuess;
    return pages * pageSize;
#else
    return availableMemoryGuess;
#endif
}

size_t availableMemory()
{
    static size_t availableMemory;
    static OnceFlag onceFlag;
    callOnce(onceFlag, [] {
        availableMemory = computeAvailableMemory();
    });
    return availableMemory;
}

#if OS(LINUX) || USE(MARGEN_PLATFORM)
MemoryStatus memoryStatus()
{
#if USE(MARGEN_PLATFORM)
    // A host that cannot tell reports nothing used, so the engine never thinks by itself that memory is short.
    uint64_t total = 0;
    uint64_t usedByProcess = 0;
    margen_platform_memory_status(&total, &usedByProcess);
    size_t memoryFootprint = static_cast<size_t>(usedByProcess);
#elif OS(LINUX)
    auto& memory = LinuxMemory::singleton();
    size_t memoryFootprint = memory.footprint();
#endif

    double percentInUse = static_cast<double>(memoryFootprint) / static_cast<double>(availableMemory());
    double percentAvailableMemoryInUse = std::min(percentInUse, 1.0);
    return MemoryStatus(memoryFootprint, percentAvailableMemoryInUse);
}
#endif

} // namespace WTF
