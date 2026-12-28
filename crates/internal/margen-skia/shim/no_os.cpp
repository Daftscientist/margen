// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// What Skia asks of the operating system, for targets that have none: compiled there in place of Skia's
// src/ports/SkOSFile_posix.cpp, src/core/SkSemaphore.cpp and src/core/SkThreadID.cpp. Everything comes from the
// platform host (margen/platform.h).

#include "include/core/SkString.h"
#include "include/private/SkSemaphore.h"
#include "include/private/SkThreadID.h"
#include "src/core/SkOSFile.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <margen/platform.h>
#include <new>
#include <vector>

// Threads.

SkThreadID SkGetThreadID() { return static_cast<SkThreadID>(margen_platform_thread_current_id()); }

struct SkSemaphore::OSSemaphore {
    MargenMutex* mutex { margen_platform_mutex_new() };
    MargenCondvar* available { margen_platform_condvar_new() };
    int count { 0 };

    ~OSSemaphore()
    {
        margen_platform_condvar_free(available);
        margen_platform_mutex_free(mutex);
    }
};

SkSemaphore::~SkSemaphore() { delete fOSSemaphore; }

void SkSemaphore::osSignal(int n)
{
    fOSSemaphoreOnce([this] { fOSSemaphore = new OSSemaphore; });
    margen_platform_mutex_lock(fOSSemaphore->mutex);
    fOSSemaphore->count += n;
    margen_platform_condvar_notify_all(fOSSemaphore->available);
    margen_platform_mutex_unlock(fOSSemaphore->mutex);
}

void SkSemaphore::osWait()
{
    fOSSemaphoreOnce([this] { fOSSemaphore = new OSSemaphore; });
    margen_platform_mutex_lock(fOSSemaphore->mutex);
    while (!fOSSemaphore->count)
        margen_platform_condvar_wait(fOSSemaphore->available, fOSSemaphore->mutex, MARGEN_PLATFORM_NO_TIMEOUT);
    --fOSSemaphore->count;
    margen_platform_mutex_unlock(fOSSemaphore->mutex);
}

bool SkSemaphore::try_wait()
{
    int count = fCount.load(std::memory_order_relaxed);
    return count > 0 && fCount.compare_exchange_weak(count, count - 1, std::memory_order_acquire);
}

// Files. Skia opens and reads them with the C library's stdio; these are the parts stdio does not have. A C library
// for such a target has no file descriptors and maps no files, which Skia allows for: it reads the file instead.

bool sk_exists(const char* path, SkFILE_Flags)
{
    MargenFileInfo info;
    return margen_platform_file_info(path, std::strlen(path), true, &info);
}

void sk_fsync(FILE*) { }
int sk_fileno(FILE*) { return -1; }
bool sk_fidentical(FILE* a, FILE* b) { return a == b; }
void* sk_fdmmap(int, size_t*) { return nullptr; }
void* sk_fmmap(FILE*, size_t*) { return nullptr; }
// Never called: nothing was mapped.
void sk_fmunmap(const void*, size_t) { }

size_t sk_qread(FILE* file, void* buffer, size_t count, size_t offset)
{
    long before = std::ftell(file);
    if (before < 0 || std::fseek(file, static_cast<long>(offset), SEEK_SET))
        return SIZE_MAX;
    size_t read = std::fread(buffer, 1, count, file);
    bool failed = std::ferror(file);
    std::fseek(file, before, SEEK_SET);
    return failed ? SIZE_MAX : read;
}

namespace {

struct DirectoryEntry {
    SkString name;
    bool isDirectory;
};

// The state of an SkOSFile::Iter, which keeps it in storage of a fixed size.
struct Listing {
    std::vector<DirectoryEntry>* entries { nullptr };
    size_t next { 0 };
    SkString suffix;
};

Listing& listing(void* storage) { return *static_cast<Listing*>(storage); }

} // namespace

SkOSFile::Iter::Iter()
{
    static_assert(sizeof(Listing) <= kStorageSize);
    new (fSelf) Listing;
}

SkOSFile::Iter::Iter(const char path[], const char suffix[])
{
    new (fSelf) Listing;
    reset(path, suffix);
}

SkOSFile::Iter::~Iter()
{
    delete listing(fSelf).entries;
    listing(fSelf).~Listing();
}

void SkOSFile::Iter::reset(const char path[], const char suffix[])
{
    Listing& self = listing(fSelf);
    delete self.entries;
    self.entries = nullptr;
    self.next = 0;
    self.suffix.set(suffix);
    if (!path)
        return;
    self.entries = new std::vector<DirectoryEntry>;
    margen_platform_directory_list(path, std::strlen(path), [](void* entries, const char* name, size_t length, uint8_t kind) {
        static_cast<std::vector<DirectoryEntry>*>(entries)->push_back({ SkString(name, length), kind == MARGEN_FILE_KIND_DIRECTORY });
    }, self.entries);
}

bool SkOSFile::Iter::next(SkString* name, bool getDir)
{
    Listing& self = listing(fSelf);
    while (self.entries && self.next < self.entries->size()) {
        const DirectoryEntry& entry = (*self.entries)[self.next++];
        if (entry.isDirectory != getDir || (!getDir && !entry.name.endsWith(self.suffix.c_str())))
            continue;
        if (name)
            *name = entry.name;
        return true;
    }
    return false;
}
