/*
 * Copyright (C) 2025 Apple Inc. All rights reserved.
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

#pragma once

#include <cstdint>
#include <span>
#include <wtf/Forward.h>
#include <wtf/Platform.h>

#if USE(MARGEN_PLATFORM)
#include <wtf/Vector.h>
#elif HAVE(MMAP)
#include <wtf/MallocSpan.h>
#include <wtf/MmapSpan.h>
#endif

namespace WTF {

namespace FileSystemImpl {

enum class MappedFileMode : bool {
    Shared,
    Private,
};

class MappedFileData {
    WTF_DEPRECATED_MAKE_FAST_ALLOCATED(MappedFileData);
public:
    MappedFileData() = default;
#if USE(MARGEN_PLATFORM)
    ~MappedFileData() = default;
#else
    WTF_EXPORT_PRIVATE ~MappedFileData();
#endif

    MappedFileData(MappedFileData&&) = default;
    MappedFileData& operator=(MappedFileData&&) = default;

    static MappedFileData emptyFile()
    {
        MappedFileData result;
        result.m_isValid = true;
        return result;
    }

    explicit operator bool() const { return m_isValid; }

#if USE(MARGEN_PLATFORM)
    // Margen: margen-platform has no memory-mapped files, so this owns a copy of the file's contents.
    explicit MappedFileData(Vector<uint8_t>&& contents)
        : m_fileData(WTF::move(contents))
        , m_isValid(true)
    {
    }

    size_t size() const { return m_fileData.size(); }
    std::span<const uint8_t> span() const LIFETIME_BOUND { return m_fileData.span(); }
    std::span<uint8_t> mutableSpan() LIFETIME_BOUND { return m_fileData.mutableSpan(); }
#elif HAVE(MMAP)
    explicit MappedFileData(MmapSpan<uint8_t>&&);

    [[nodiscard]] std::span<uint8_t> leakHandle() { return m_fileData.leakSpan(); }
    size_t size() const { return m_fileData.span().size(); }
    std::span<const uint8_t> span() const LIFETIME_BOUND { return m_fileData.span(); }
    std::span<uint8_t> mutableSpan() LIFETIME_BOUND { return m_fileData.mutableSpan(); }
#endif

private:
#if USE(MARGEN_PLATFORM)
    Vector<uint8_t> m_fileData;
#elif HAVE(MMAP)
    MmapSpan<uint8_t> m_fileData;
#endif
    bool m_isValid { false };
};

} // namespace FileSystemImpl

} // namespace WTF

namespace FileSystem = WTF::FileSystemImpl;
