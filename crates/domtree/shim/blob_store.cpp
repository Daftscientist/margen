// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// The store behind the engine's Blob and File objects in a program without a browser around it. The DOM makes such objects by itself: the
// values of a form with an empty file input hold an empty File. A browser keeps the bytes of a blob in its network process, for whoever
// loads the blob's URL. Nothing here can load one, so the store keeps what the DOM itself asks for, the size and the type, and drops the
// bytes. A host with a store of its own registers it with setBlobRegistryProvider() afterwards, and that one is then used.
#include "config.h"
#include "BlobDataFileReference.h"
#include "BlobPart.h"
#include "BlobRegistry.h"
#include "PolicyContainer.h"
#include "SecurityOriginData.h"
#include <wtf/CompletionHandler.h>
#include <wtf/HashMap.h>
#include <wtf/NeverDestroyed.h>
#include <wtf/TZoneMallocInlines.h>
#include <wtf/URL.h>
#include <wtf/text/StringHash.h>
#include <wtf/text/WTFString.h>

#include <margen/domtree.h>

using namespace WebCore;

namespace {

class SizeOnlyBlobStore final : public BlobRegistry {
    WTF_MAKE_TZONE_ALLOCATED_INLINE(SizeOnlyBlobStore);
    WTF_OVERRIDE_DELETE_FOR_CHECKED_PTR(SizeOnlyBlobStore);
public:
    static SizeOnlyBlobStore& singleton()
    {
        static MainThreadNeverDestroyed<SizeOnlyBlobStore> store;
        return store;
    }

    size_t blobCount() const { return m_blobs.size(); }

private:
    friend class NeverDestroyed<SizeOnlyBlobStore, MainThreadAccessTraits>;
    SizeOnlyBlobStore() = default;

    struct StoredBlob {
        unsigned long long size { 0 };
        String type;
        // The blob's own registration and one for each handle that keeps its URL alive.
        unsigned references { 1 };
    };

    static String key(const URL& url) { return url.stringWithoutFragmentIdentifier(); }

    void add(const URL& url, unsigned long long size, const String& type)
    {
        m_blobs.set(key(url), StoredBlob { size, type });
    }

    void addReference(const URL& url)
    {
        if (auto entry = m_blobs.find(key(url)); entry != m_blobs.end())
            ++entry->value.references;
    }

    void removeReference(const URL& url)
    {
        if (auto entry = m_blobs.find(key(url)); entry != m_blobs.end() && !--entry->value.references)
            m_blobs.remove(entry);
    }

    // No file is ever opened: a file the DOM names has the size of an empty one.
    void registerInternalFileBlobURL(const URL& url, Ref<BlobDataFileReference>&&, const String&, const String& contentType) final { add(url, 0, contentType); }

    void registerInternalBlobURL(const URL& url, Vector<BlobPart>&& parts, const String& contentType) final
    {
        unsigned long long size = 0;
        for (auto& part : parts)
            size += part.type() == BlobPart::Type::Blob ? blobSize(part.url()) : part.takeData().size();
        add(url, size, contentType);
    }

    void registerBlobURL(const URL& url, const URL& sourceURL, const PolicyContainer&, const std::optional<SecurityOriginData>&) final { add(url, blobSize(sourceURL), blobType(sourceURL)); }

    void registerInternalBlobURLOptionallyFileBacked(const URL& url, const URL& sourceURL, RefPtr<BlobDataFileReference>&&, const String& contentType) final { add(url, blobSize(sourceURL), contentType); }

    void registerInternalBlobURLForSlice(const URL& url, const URL& sourceURL, long long start, long long end, const String& contentType) final
    {
        long long size = blobSize(sourceURL);
        // A negative position counts from the end.
        auto position = [&](long long value) {
            return std::clamp<long long>(value < 0 ? value + size : value, 0, size);
        };
        add(url, std::max<long long>(0, position(end) - position(start)), contentType);
    }

    void unregisterBlobURL(const URL& url, const std::optional<SecurityOriginData>&) final { removeReference(url); }
    void registerBlobURLHandle(const URL& url, const std::optional<SecurityOriginData>&) final { addReference(url); }
    void unregisterBlobURLHandle(const URL& url, const std::optional<SecurityOriginData>&) final { removeReference(url); }

    String blobType(const URL& url) final
    {
        auto entry = m_blobs.find(key(url));
        return entry == m_blobs.end() ? String() : entry->value.type;
    }

    unsigned long long blobSize(const URL& url) final
    {
        auto entry = m_blobs.find(key(url));
        return entry == m_blobs.end() ? 0 : entry->value.size;
    }

    // There is no IndexedDB and there are no files here, so no blob ever gets one.
    void writeBlobsToTemporaryFilesForIndexedDB(const Vector<String>&, CompletionHandler<void(Vector<String>&&)>&& completionHandler) final { completionHandler({ }); }

    HashMap<String, StoredBlob> m_blobs;
};

} // namespace

extern "C" {

void margen_dom_install_blob_store(void)
{
    setBlobRegistryProvider([]() -> CheckedRef<BlobRegistry> {
        return SizeOnlyBlobStore::singleton();
    });
}

size_t margen_dom_blob_count(void)
{
    return SizeOnlyBlobStore::singleton().blobCount();
}

} // extern "C"
