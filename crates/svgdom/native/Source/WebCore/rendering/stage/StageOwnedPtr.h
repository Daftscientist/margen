// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
#pragma once

// Owning pointers to objects that belong to a stage above the render tree (an ImageBuffer a painter cached for an SVG
// resource, the backing of a composited layer, the track sizing algorithm of a grid).
//
// A renderer keeps such an object alive and drops it when its own state changes, but it never looks inside: the class
// is only declared in the tree's headers. std::unique_ptr and RefPtr need the complete class wherever they are
// destroyed or cleared, which would pull the drawing or layout classes into the render tree. These pointers take the
// function that releases the object when they are filled, in the stage's code, where the class is complete.

#include <memory>
#include <utility>
#include <wtf/Forward.h>
#include <wtf/Noncopyable.h>
#include <wtf/Ref.h>
#include <wtf/RefPtr.h>

namespace WebCore {

template<typename T>
class StageOwnedPtr {
    WTF_MAKE_NONCOPYABLE(StageOwnedPtr);
public:
    StageOwnedPtr() = default;
    StageOwnedPtr(std::nullptr_t) { }

    // Filling the pointer: only from code that sees the complete class.
    StageOwnedPtr(std::unique_ptr<T>&& object)
        : m_object(object.release())
        , m_release([](T* object) { delete object; })
    {
    }
    StageOwnedPtr(RefPtr<T>&& object)
        : m_object(object.leakRef())
        , m_release([](T* object) { object->deref(); })
    {
    }
    StageOwnedPtr(Ref<T>&& object)
        : StageOwnedPtr(RefPtr<T> { WTF::move(object) })
    {
    }

    StageOwnedPtr(StageOwnedPtr&& other)
        : m_object(std::exchange(other.m_object, nullptr))
        , m_release(std::exchange(other.m_release, nullptr))
    {
    }
    StageOwnedPtr& operator=(StageOwnedPtr&& other)
    {
        StageOwnedPtr moved { WTF::move(other) };
        std::swap(m_object, moved.m_object);
        std::swap(m_release, moved.m_release);
        return *this;
    }

    ~StageOwnedPtr()
    {
        if (auto* object = std::exchange(m_object, nullptr))
            m_release(object);
    }

    // Takes the object back out, leaving null. Only for a pointer filled from a std::unique_ptr.
    std::unique_ptr<T> takeUnique()
    {
        m_release = nullptr;
        return std::unique_ptr<T> { std::exchange(m_object, nullptr) };
    }

    T* get() const { return m_object; }
    T& operator*() const { return *m_object; }
    T* operator->() const { return m_object; }
    explicit operator bool() const { return m_object; }
    bool operator!() const { return !m_object; }
    friend bool operator==(const StageOwnedPtr& pointer, std::nullptr_t) { return !pointer.m_object; }

private:
    T* m_object { nullptr };
    void (*m_release)(T*) { nullptr };
};

} // namespace WebCore
