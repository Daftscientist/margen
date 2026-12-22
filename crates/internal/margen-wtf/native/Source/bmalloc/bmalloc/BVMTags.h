/*
 * Copyright (C) 2009, 2017 Apple Inc. All rights reserved.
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

#ifdef __cplusplus

#include "BPlatform.h"

// On Mac OS X, the VM subsystem allows tagging memory requested from mmap and vm_map
// in order to aid tools that inspect system memory use.

#define VM_TAG_FOR_TCMALLOC_MEMORY -3
#define VM_TAG_FOR_GIGACAGE_MEMORY -4
#define VM_TAG_FOR_STRUCTUREALLOCATOR_MEMORY -5
#define VM_TAG_FOR_EXECUTABLEALLOCATOR_MEMORY -6
#define VM_TAG_FOR_ISOHEAP_MEMORY -7


namespace bmalloc {

enum class VMTag {
    Unknown = -1,
    Malloc = VM_TAG_FOR_TCMALLOC_MEMORY,
    IsoHeap = VM_TAG_FOR_ISOHEAP_MEMORY,
    JSJITCode = VM_TAG_FOR_EXECUTABLEALLOCATOR_MEMORY,
    JSGigacage = VM_TAG_FOR_GIGACAGE_MEMORY,
    JSStructureHeap = VM_TAG_FOR_STRUCTUREALLOCATOR_MEMORY,
};

inline const char* vmTagName(VMTag tag)
{
    switch (tag) {
    case VMTag::Malloc: return "WKFastMalloc";
    case VMTag::IsoHeap: return "WKIsoHeap";
    case VMTag::JSJITCode: return "JSJITCode";
    case VMTag::JSGigacage: return "JSGigacage";
    case VMTag::JSStructureHeap: return "JSStructureHeap";
    default:
        return nullptr;
    }
}

inline int vmTagFd(VMTag tag)
{
    BUNUSED_PARAM(tag);
    return -1;
}

} // namespace bmalloc

#endif // __cplusplus
