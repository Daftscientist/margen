// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

#include <WebCore/ResourceLoaderIdentifier.h>
#include <WebCore/ResourceLoaderOptions.h>
#include <WebCore/TrustedFonts.h>
#include <optional>
#include <wtf/Forward.h>

namespace WebCore {

// G2 L (decision O2): the resource family (resload) holds the loader that serves a resource only through this interface.
// The loading runtime implements it (SubresourceLoader), so CachedResource, CachedImage and CachedFont no longer reach
// ResourceLoader, SubresourceLoader, FrameLoader, LocalFrame or the frame client. The operations are exactly the ones
// the resource family called on the loader. Their names carry a "Load" marker so that the implementing class, which also
// derives ResourceLoader, can keep its own members of the same meaning without an ambiguous lookup.
class ResourceLoadHandle {
public:
    // Reference counting belongs to the implementing loader (RefCountedAndCanMakeWeakPtr<ResourceLoader>).
    virtual void ref() const = 0;
    virtual void deref() const = 0;

    virtual std::optional<ResourceLoaderIdentifier> loadIdentifier() const = 0;
    virtual void cancelLoad() = 0;
    virtual void cancelLoadIfNotFinishing() = 0;
    virtual bool loadReachedTerminalState() const = 0;
    virtual void setLoadDataBufferingPolicy(DataBufferingPolicy) = 0;
    virtual void setLoadDefersLoading(bool) = 0;
    virtual void clearLoadedData() = 0;
#if USE(QUICK_LOOK)
    virtual bool loadIsQuickLookResource() const = 0;
#endif

    // The state of the frame that owns the load. No value when the loader has no frame (nothing to ask).
    virtual std::optional<bool> shouldPaintBrokenImageForLoad(const URL&) const = 0;
    virtual std::optional<DownloadableBinaryFontTrustedTypes> downloadableBinaryFontTrustedTypesForLoad() const = 0;
    // True when the loader has no frame, the frame has no active document loader, or that loader is stopping.
    virtual bool loadIsDetachedOrStopping() const = 0;

    // True only for the loading runtime's SubresourceLoader. SubresourceLoader::from checks it, so a handle implemented
    // elsewhere (the plumbing's recording handle) is never cast to the runtime's loader (PR #58 L2).
    virtual bool isSubresourceLoaderHandle() const { return false; }

protected:
    ~ResourceLoadHandle() = default;
};

} // namespace WebCore
