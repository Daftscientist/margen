// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors

#include "config.h"
#include "PaintBackend.h"
#include "NullPaintBackend.h"
#include "ImageBuffer.h"
#include <wtf/TZoneMallocInlines.h>
#include <wtf/NeverDestroyed.h>
namespace WebCore {
namespace {
// Equivalent to ImageBuffer.cpp's DefaultSerializedImageBuffer, available to
// both adapters even when the integrated engine is built with GPU support.
class NeutralSerializedImageBuffer final : public SerializedImageBuffer {
    WTF_MAKE_TZONE_ALLOCATED_INLINE(NeutralSerializedImageBuffer);
public:
    explicit NeutralSerializedImageBuffer(ImageBuffer& buffer)
        : m_buffer(&buffer)
    { }
    RefPtr<ImageBuffer> sinkIntoImageBuffer() final { return m_buffer; }
    size_t memoryCost() const final { return m_buffer->memoryCost(); }
    std::unique_ptr<SerializedImageBuffer> clone() const final
    {
        return makeUnique<NeutralSerializedImageBuffer>(*m_buffer);
    }
private:
    RefPtr<ImageBuffer> m_buffer;
};
}
std::unique_ptr<SerializedImageBuffer> serializeImageBufferWithoutCopy(ImageBuffer& buffer)
{
    return makeUnique<NeutralSerializedImageBuffer>(buffer);
}
static std::unique_ptr<PaintBackend>& installedBackend()
{
    static NeverDestroyed<std::unique_ptr<PaintBackend>> backend;
    return backend.get();
}
void installPaintBackend(std::unique_ptr<PaintBackend>&& backend)
{
    RELEASE_ASSERT(backend);
    auto& installed = installedBackend();
    if (installed) {
        RELEASE_ASSERT(installed.get() == backend.get());
        backend.release(); // The installed slot already owns this same object.
        return;
    }
    installed = WTF::move(backend);
}
PaintBackend& paintBackend()
{
    if (auto& backend = installedBackend())
        return *backend;
    ASSERT_NOT_REACHED();
    static NeverDestroyed<NullPaintBackend> nullBackend;
    return nullBackend.get();
}
}
