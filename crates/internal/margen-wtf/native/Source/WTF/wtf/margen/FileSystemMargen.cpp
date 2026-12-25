/*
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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS ``AS IS''
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

// The part of WTF::FileSystem the engine uses, on margen-platform's files (margen/platform.h), in place of
// FileSystem.cpp's std::filesystem and posix/FileSystemPOSIX.cpp's system calls (which the integrated CMake build
// still uses).
//
// The rest of FileSystem.h (writing, temporary files, locks, links, volumes) is declared but has no definition
// here, because nothing in the crates calls it: a new caller is a link error, not a silent failure.
//
// Paths are the host's, split and joined with '/' on every system.

#include "config.h"
#include <wtf/FileSystem.h>

#if USE(MARGEN_PLATFORM)

#include <margen/platform.h>
#include <wtf/Function.h>
#include <wtf/MappedFileData.h>
#include <wtf/text/CString.h>
#include <wtf/text/MakeString.h>

namespace WTF::FileSystemImpl {

static std::optional<MargenFileInfo> fileInfo(const String& path, bool followLinks)
{
    auto utf8 = path.utf8();
    MargenFileInfo info;
    if (!margen_platform_file_info(utf8.data(), utf8.length(), followLinks, &info))
        return std::nullopt;
    return info;
}

static FileType toFileType(uint8_t kind)
{
    switch (kind) {
    case MARGEN_FILE_KIND_DIRECTORY:
        return FileType::Directory;
    case MARGEN_FILE_KIND_SYMBOLIC_LINK:
        return FileType::SymbolicLink;
    default:
        return FileType::Regular;
    }
}

bool fileExists(const String& path)
{
    return !!fileInfo(path, true);
}

bool deleteFile(const String& path)
{
    auto utf8 = path.utf8();
    return margen_platform_file_remove(utf8.data(), utf8.length());
}

std::optional<uint64_t> fileSize(const String& path)
{
    auto info = fileInfo(path, true);
    if (!info)
        return std::nullopt;
    return info->size;
}

std::optional<WallTime> fileModificationTime(const String& path)
{
    auto info = fileInfo(path, true);
    if (!info || !info->has_modified_nanos)
        return std::nullopt;
    // Whole seconds, as with std::filesystem: a File's lastModified has always had that precision.
    int64_t seconds = info->modified_nanos / 1'000'000'000;
    if (info->modified_nanos % 1'000'000'000 < 0)
        --seconds;
    return WallTime::fromRawSeconds(seconds);
}

std::optional<PlatformFileID> fileID(const String& path)
{
    auto info = fileInfo(path, true);
    if (!info || !info->has_id)
        return std::nullopt;
    return info->id;
}

bool fileIDsAreEqual(std::optional<PlatformFileID> a, std::optional<PlatformFileID> b)
{
    return a == b;
}

bool filesHaveSameVolume(const String& fileA, const String& fileB)
{
    if (fileA.isNull() || fileB.isNull())
        return false;
    auto a = fileInfo(fileA, true);
    auto b = fileInfo(fileB, true);
    return a && b && a->has_volume && b->has_volume && a->volume == b->volume;
}

std::optional<FileType> fileType(const String& path)
{
    auto info = fileInfo(path, false);
    if (!info)
        return std::nullopt;
    return toFileType(info->kind);
}

std::optional<FileType> fileTypeFollowingSymlinks(const String& path)
{
    auto info = fileInfo(path, true);
    if (!info)
        return std::nullopt;
    return toFileType(info->kind);
}

std::optional<Vector<uint8_t>> readEntireFile(const String& path)
{
    auto utf8 = path.utf8();
    Vector<uint8_t> contents;
    bool wasRead = margen_platform_file_read(utf8.data(), utf8.length(), [](void* context, const uint8_t* bytes, size_t length) {
        static_cast<Vector<uint8_t>*>(context)->append(unsafeMakeSpan(bytes, length));
    }, &contents);
    // An empty file is reported as unreadable, as by the FileHandle version.
    if (!wasRead || contents.isEmpty())
        return std::nullopt;
    return contents;
}

std::optional<MappedFileData> mapFile(const String& path, MappedFileMode)
{
    // The platform has no memory-mapped files: the contents are a private copy in either mode.
    if (auto contents = readEntireFile(path))
        return MappedFileData { WTF::move(*contents) };
    if (fileSize(path) == 0)
        return MappedFileData::emptyFile();
    return std::nullopt;
}

void traverseDirectory(const String& path, NOESCAPE const Function<void(const String&, FileType)>& function)
{
    auto utf8 = path.utf8();
    margen_platform_directory_list(utf8.data(), utf8.length(), [](void* context, const char* name, size_t nameLength, uint8_t kind) {
        auto& function = *static_cast<const Function<void(const String&, FileType)>*>(context);
        function(String::fromUTF8(unsafeMakeSpan(name, nameLength)), toFileType(kind));
    }, const_cast<Function<void(const String&, FileType)>*>(&function));
}

String pathFileName(const String& path)
{
    auto position = path.reverseFind(pathSeparator);
    return position == notFound ? path : path.substring(position + 1);
}

bool isHiddenFile(const String& path)
{
    return pathFileName(path).startsWith('.');
}

String pathByAppendingComponent(StringView path, StringView component)
{
    // As std::filesystem's operator/: an absolute component replaces the path.
    if (path.isEmpty() || component.startsWith(pathSeparator))
        return component.toString();
    if (path.endsWith(pathSeparator))
        return makeString(path, component);
    return makeString(path, pathSeparator, component);
}

String pathByAppendingComponents(StringView path, std::span<const StringView> components)
{
    auto result = path.toString();
    for (auto component : components)
        result = pathByAppendingComponent(result, component);
    return result;
}

} // namespace WTF::FileSystemImpl

#endif // USE(MARGEN_PLATFORM)
