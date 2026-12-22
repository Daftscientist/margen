// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// margen/abi_glue.h: the C++ side of margen/abi.h, for the glue that implements Margen's C functions on top of
// WebCore. Generated glue and hand-written C entry points use it; C and other languages never see it.
//
// It converts between the ABI's types and WTF's (margen_str to WTF::String and back), records errors, turns
// reference-counted engine objects into handles and back, and keeps C callbacks with their user data. Like
// every WebKit header it must be included after "config.h".
//
// Nothing here names a WebCore type, so every crate that exports C functions can use it. The one thing each
// handle type must supply is which C++ class it stands for, with MARGEN_DECLARE_HANDLE:
//
//     MARGEN_DECLARE_HANDLE(margen_element, WebCore::Element, WebCore::EventTarget)
//     MARGEN_DEFINE_RETAIN_RELEASE(margen_element)      // margen_element_retain / _release / _release_later
//
//     margen_element* margen_node_parent_element(margen_node* self)
//     {
//         return margen::abi::adopt<margen_element>(margen::abi::unwrap(self).parentElement());
//     }
#pragma once

#include <margen/abi.h>

#include <atomic>
#include <concepts>
#include <span>
#include <type_traits>
#include <utility>
#include <wtf/Assertions.h>
#include <wtf/Function.h>
#include <wtf/Ref.h>
#include <wtf/RefCounted.h>
#include <wtf/RefPtr.h>
#include <wtf/Vector.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/WTFString.h>

// Debug builds check that the calling thread is the document thread (see "Threads" in margen/abi.h). While the test
// counters are on (margen_testing_enable), every build also counts a call made from another thread.
#define MARGEN_ASSERT_DOCUMENT_THREAD() \
    do { \
        ASSERT(margen_is_document_thread()); \
        margen::abi::noteCall(); \
    } while (0)

namespace margen::abi {

// ---- Test support (see "Test support" in margen/abi.h) ---------------------------------------------------------

// True once margen_testing_enable() has run. One relaxed load, so the glue can ask on every call.
extern std::atomic<bool> testingEnabled;
inline bool testing() { return testingEnabled.load(std::memory_order_relaxed); }

void countWrongThreadCall();

// Called by every function that takes or returns a handle: while counting, a call from a thread other than the
// document thread is counted.
inline void noteCall()
{
    if (testing() && !margen_is_document_thread()) [[unlikely]]
        countWrongThreadCall();
}

// While counting, remembers an object that a function returned: margen_testing_live_objects counts it, once per
// `key` (the object's address), for as long as `alive` returns true.
void trackObject(const void* key, WTF::Function<bool()>&& alive);

} // namespace margen::abi

namespace margen::abi {

// ---- Strings ------------------------------------------------------------------------------------------------

// A borrowed margen_str as a WTF string: the null string when data is NULL, invalid UTF-8 replaced with U+FFFD.
WTF::String toString(margen_str);
// The same, as an atom (WebCore takes names, types and tokens as AtomString).
WTF::AtomString toAtomString(margen_str);
// A borrowed list of strings as a vector. A null slice gives an empty vector.
WTF::Vector<WTF::String> toStringVector(margen_str_slice);

// A WTF string as an owned margen_string for the caller to free: null stays null, unpaired surrogates become
// U+FFFD. Allocation failure crashes, as it does everywhere else in WebKit.
margen_string toOwned(const WTF::String&);
// UTF-8 bytes (already valid) as an owned margen_string.
margen_string toOwned(std::span<const char8_t>);
// A list of strings as an owned margen_string_array.
margen_string_array toOwnedArray(std::span<const WTF::String>);

// ---- Errors -------------------------------------------------------------------------------------------------

// Record a failure as this thread's last error and return its status, so glue can `return setLastError(...)`.
margen_status setLastError(margen_status, const WTF::String& message);

// ---- Handles ------------------------------------------------------------------------------------------------
//
// A handle is the address of the object's ROOT-interface part (EventTarget for every node), whatever
// interface the handle is typed as. That makes C upcasts plain pointer casts, and turning a handle back into
// C++ is an exact static_cast from the root (see docs/BINDINGS.md, section 12).

// Which C++ class a handle type stands for, and the root of its inheritance tree. Specialised for each handle
// type by MARGEN_DECLARE_HANDLE.
template<typename Handle> struct HandleTraits;

template<typename Handle> using HandleType = typename HandleTraits<Handle>::Type;
template<typename Handle> using HandleRoot = typename HandleTraits<Handle>::Root;

// The root object a handle points at.
template<typename Handle> HandleRoot<Handle>* root(Handle* handle)
{
    return reinterpret_cast<HandleRoot<Handle>*>(handle);
}

// The object a (non-null) handle names, as its interface's C++ class. The handle stays borrowed.
template<typename Handle> HandleType<Handle>& unwrap(Handle* handle)
{
    ASSERT(handle);
    return static_cast<HandleType<Handle>&>(*root(handle));
}

// The same for a nullable handle: nullptr for NULL.
template<typename Handle> HandleType<Handle>* unwrapNullable(Handle* handle)
{
    return handle ? &unwrap(handle) : nullptr;
}

// The handle for an object whose reference the caller already owns (one reference moves to the caller).
template<typename Handle> Handle* toHandle(HandleType<Handle>& object)
{
    HandleRoot<Handle>& base = object;
    return reinterpret_cast<Handle*>(&base);
}

// Give the caller a reference: the returned handle owns the reference `object` held.
template<typename Handle, typename T> Handle* adopt(WTF::Ref<T>&& object)
{
    static_assert(std::is_base_of_v<HandleType<Handle>, T>, "the object is not of the handle's interface");
    return toHandle<Handle>(object.leakRef());
}

// The same for a nullable result: NULL for a null pointer.
template<typename Handle, typename T> Handle* adopt(WTF::RefPtr<T>&& object)
{
    static_assert(std::is_base_of_v<HandleType<Handle>, T>, "the object is not of the handle's interface");
    if (!object)
        return nullptr;
    return toHandle<Handle>(*object.leakRef());
}

// Give the caller a new reference to an object it does not own yet (a raw pointer or reference from a
// getter). NULL for a null pointer.
template<typename Handle, typename T> Handle* share(T* object)
{
    return adopt<Handle>(WTF::RefPtr<T> { object });
}

template<typename Handle, typename T> Handle* share(T& object)
{
    return adopt<Handle>(WTF::Ref<T> { object });
}

// Add a reference. Retaining NULL returns NULL.
template<typename Handle> Handle* retain(Handle* handle)
{
    if (handle)
        root(handle)->ref();
    return handle;
}

// Drop a reference. Releasing NULL does nothing.
template<typename Handle> void release(Handle* handle)
{
    if (handle)
        root(handle)->deref();
}

// Release through an untyped pointer, for margen_release_later.
template<typename Handle> void releaseUntyped(void* handle)
{
    release(static_cast<Handle*>(handle));
}

// The same object as an ancestor interface's handle. Free: handles of one tree share one address.
template<typename To, typename From> To* upcast(From* handle)
{
    static_assert(std::is_same_v<HandleRoot<To>, HandleRoot<From>>, "the interfaces are in different inheritance trees");
    static_assert(std::is_base_of_v<HandleType<To>, HandleType<From>>, "not an ancestor interface");
    return reinterpret_cast<To*>(handle);
}

// ---- Callbacks ----------------------------------------------------------------------------------------------

// A C caller's user data and the function that frees it. The function runs exactly once, when this is
// destroyed, on the document thread. Move-only.
class UserData {
    WTF_MAKE_NONCOPYABLE(UserData);
public:
    UserData(void* data, margen_free_fn free)
        : m_data(data)
        , m_free(free)
    {
    }

    UserData(UserData&& other)
        : m_data(std::exchange(other.m_data, nullptr))
        , m_free(std::exchange(other.m_free, nullptr))
    {
    }

    UserData& operator=(UserData&& other)
    {
        if (this != &other) {
            reset();
            m_data = std::exchange(other.m_data, nullptr);
            m_free = std::exchange(other.m_free, nullptr);
        }
        return *this;
    }

    ~UserData() { reset(); }

    void* get() const { return m_data; }

private:
    void reset()
    {
        if (auto freeUserData = std::exchange(m_free, nullptr)) {
            MARGEN_ASSERT_DOCUMENT_THREAD();
            freeUserData(std::exchange(m_data, nullptr));
        }
        m_data = nullptr;
    }

    void* m_data;
    margen_free_fn m_free;
};

// A C callback struct of the shape { invoke, user_data, free_user_data } (see "Callbacks" in margen/abi.h).
template<typename T>
concept CallbackStruct = requires(T callback) {
    callback.invoke;
    { callback.user_data } -> std::convertible_to<void*>;
    { callback.free_user_data } -> std::convertible_to<margen_free_fn>;
};

// A C callback kept by the engine: reference counted, so several engine objects can share it, and freeing the
// user data when the last reference goes. Glue wraps it in whatever WebCore callback class the API needs.
template<CallbackStruct Struct> class Callback : public WTF::RefCounted<Callback<Struct>> {
public:
    static WTF::Ref<Callback> create(const Struct& callback)
    {
        return WTF::adoptRef(*new Callback(callback));
    }

    // Call the C function with the user data and `arguments`, on the document thread.
    template<typename... Arguments> decltype(auto) operator()(Arguments&&... arguments) const
    {
        MARGEN_ASSERT_DOCUMENT_THREAD();
        return m_invoke(m_userData.get(), std::forward<Arguments>(arguments)...);
    }

    void* userData() const { return m_userData.get(); }

private:
    explicit Callback(const Struct& callback)
        : m_invoke(callback.invoke)
        , m_userData(callback.user_data, callback.free_user_data)
    {
        ASSERT(m_invoke);
    }

    decltype(Struct::invoke) m_invoke;
    UserData m_userData;
};

} // namespace margen::abi

// Say which C++ class a handle type stands for and which class is the root of its inheritance tree. Use at
// global scope, once per handle type, where the handle's struct is declared.
#define MARGEN_DECLARE_HANDLE(HandleType_, CppType_, RootType_) \
    template<> struct margen::abi::HandleTraits<HandleType_> { \
        using Type = CppType_; \
        using Root = RootType_; \
        static_assert(std::is_base_of_v<Root, Type>, #CppType_ " does not derive from " #RootType_); \
    };

// Define <handle>_retain, <handle>_release and <handle>_release_later for a handle type declared with
// MARGEN_DECLARE_HANDLE. Each handle type of a tree gets its own names, but they all do the same thing.
#define MARGEN_DEFINE_RETAIN_RELEASE(HandleType_) \
    extern "C" MARGEN_API HandleType_* HandleType_##_retain(HandleType_* handle) \
    { \
        MARGEN_ASSERT_DOCUMENT_THREAD(); \
        return margen::abi::retain(handle); \
    } \
    extern "C" MARGEN_API void HandleType_##_release(HandleType_* handle) \
    { \
        MARGEN_ASSERT_DOCUMENT_THREAD(); \
        margen::abi::release(handle); \
    } \
    extern "C" MARGEN_API void HandleType_##_release_later(HandleType_* handle) \
    { \
        if (handle) \
            margen_release_later(handle, margen::abi::releaseUntyped<HandleType_>); \
    }
