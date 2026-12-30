/*
 * Margen web API C ABI: C++ helpers shared by the generated glue.
 *
 * Part of the margen-bindgen output; copied unchanged into every generated tree. Only the generated glue includes this
 * header. The design is in docs/BINDINGS.md.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#pragma once

#include "margen/common.h"
#include <margen/abi_glue.h>

#include "Exception.h"
#include "ExceptionOr.h"
#include <concepts>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>
#include <wtf/FixedVector.h>
#include <wtf/Noncopyable.h>
#include <wtf/Ref.h>
#include <wtf/RefPtr.h>
#include <wtf/TypeCasts.h>
#include <wtf/WeakPtr.h>
#include <wtf/URL.h>
#include <wtf/ValueOrReference.h>
#include <wtf/Vector.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/CString.h>
#include <wtf/text/MakeString.h>
#include <wtf/text/WTFString.h>

namespace WebCore {
class Document;
class Node;
}

namespace margen::glue {

// ---------------------------------------------------------------------------------------------------------------------
// Errors (docs/BINDINGS.md, section 9). The last error is margen-abi's; fromException is in runtime.cpp.
// ---------------------------------------------------------------------------------------------------------------------

inline margen_status setLastError(margen_status status, const WTF::String& message)
{
    return margen::abi::setLastError(status, message);
}
margen_status fromException(const WebCore::Exception&);

inline margen_status typeError(const char* message)
{
    return setLastError(MARGEN_TYPE_ERROR, WTF::String::fromLatin1(message));
}

inline margen_status nullArgument(const char* name)
{
    return setLastError(MARGEN_TYPE_ERROR, WTF::makeString("Argument "_s, WTF::String::fromLatin1(name), " must not be null"_s));
}

inline margen_status settingOff(const char* member)
{
    return setLastError(MARGEN_NOT_SUPPORTED_ERR, WTF::makeString(WTF::String::fromLatin1(member), " is disabled by a runtime setting"_s));
}

// Geometry needs the document laid out. A generated function of a member that reads it holds one of these for the length
// of the call: it brings the document's layout up to date, and the member then reads that layout. The status is not
// MARGEN_OK when the document's window does not run the Layout engine, or the engine cannot lay the document out; the last
// error then says what to add or what is not supported. A document that is in no window (made with
// DOMImplementation.createHTMLDocument(), for example) is not displayed: its elements have no box and every size is 0, as on
// the web. Defined in domtree (native/Source/Margen/DocumentGeometry.cpp).
class LayoutForCall {
    WTF_MAKE_NONCOPYABLE(LayoutForCall);
public:
    // Whose answer the member reads: that of the layout engine the program registered, which may keep its boxes as it likes, or
    // that of the document's render tree, which the engine then has to use (boxlayout does).
    enum class Source : bool { Engine, RenderTree };
    LayoutForCall(WebCore::Document&, WTF::ASCIILiteral member, Source = Source::Engine);
    // For a member that asks the render tree what is at a point of the viewport. Outside the viewport the web's answer is nothing
    // (CSSOM View), whatever the page looks like, so the document is not laid out and the status is MARGEN_OK.
    LayoutForCall(WebCore::Document&, WTF::ASCIILiteral member, double x, double y);
    ~LayoutForCall();
    margen_status status() const { return m_status; }

private:
    void update(WebCore::Document&, WTF::ASCIILiteral member, Source);

    struct Use;
    std::unique_ptr<Use> m_use;
    margen_status m_status { MARGEN_OK };
};

// For a member that the Layout engine does not answer yet (scrolling, for example): not MARGEN_OK for a document of a window, with
// `reason` in the last error. Defined next to LayoutForCall.
margen_status needsRenderTree(const WebCore::Document&, WTF::ASCIILiteral member, WTF::ASCIILiteral reason);

// The engine returned a value whose type the C API leaves out (a union member outside the bound API set, such as a CSS
// Typed OM object for a CSSNumberish). The result is the zero value and this is the last error.
inline margen_status notBound()
{
    return setLastError(MARGEN_NOT_SUPPORTED_ERR, "the value has a type that the C API does not provide"_s);
}

// ---------------------------------------------------------------------------------------------------------------------
// Callbacks (section 8).
// ---------------------------------------------------------------------------------------------------------------------

// How many functions of the program the engine is calling right now, one inside the other. The engine is in the middle of
// a call while it is above zero, so a window does not run its waiting tasks then (margen_window_run_tasks). Only the
// document thread reads and changes it, whichever thread the functions run on.
inline unsigned programCallDepth { 0 };

inline bool isCallingProgram() { return programCallDepth; }

// Calls a function of the program (a listener, an observer's callback, the free function of its user data) on the thread
// that waits for the current call, and returns its result.
template<typename F> auto callProgram(F&& function) -> std::invoke_result_t<F&>
{
    struct Scope {
        Scope() { ++programCallDepth; }
        ~Scope() { --programCallDepth; }
    } scope;
    return margen::abi::onWaitingThread(std::forward<F>(function));
}

// Frees the user data of a callback.
inline void freeUserData(margen_free_fn free, void* data)
{
    if (free)
        callProgram([&] { free(data); });
}

// ---------------------------------------------------------------------------------------------------------------------
// Strings (section 3).
// ---------------------------------------------------------------------------------------------------------------------

inline WTF::String fromC(margen_str s)
{
    if (!s.data)
        return WTF::String();
    if (!s.len)
        return WTF::emptyString();
    return WTF::String::fromUTF8ReplacingInvalidSequences(std::span { reinterpret_cast<const char8_t*>(s.data), s.len });
}

inline WTF::String fromCNullToEmpty(margen_str s)
{
    return s.data ? fromC(s) : WTF::emptyString();
}

// The length of the string that the last toCString on this thread returned, for margen_last_string_length (common.h).
// It is margen-abi's, so that a call handed over from another thread brings it back to the caller.
using margen::abi::lastStringLength;

inline margen_string noString()
{
    lastStringLength = 0;
    return margen_string { nullptr, 0 };
}

// Null stays null; unpaired surrogates become U+FFFD (margen-abi's rule). The length is also recorded for callers that
// cannot read a struct returned by value (margen_last_string_length).
inline margen_string toCString(const WTF::String& s)
{
    auto owned = margen::abi::toOwned(s);
    lastStringLength = owned.len;
    return owned;
}
inline margen_string toCString(const WTF::AtomString& s) { return toCString(s.string()); }
inline margen_string toCString(WTF::StringView s) { return toCString(s.toString()); }
inline margen_string toCString(WTF::ASCIILiteral s) { return toCString(WTF::String(s)); }
inline margen_string toCString(const WTF::URL& url) { return toCString(url.string()); }
template<typename T> margen_string toCString(const std::optional<T>& s) { return s ? toCString(*s) : noString(); }
// A string WebCore returns either by value or by reference (HTMLInputElement::value()).
template<typename T> margen_string toCString(const WTF::ValueOrReference<T>& s) { return toCString(s.get()); }

// The result of a function whose DOMString is not nullable: a null string becomes the empty string, which is not null in
// C (section 3), as WebCore's null string (an absent attribute) is "" in JavaScript.
inline margen_string nonNull(margen_string s) { return s.data ? s : toCString(WTF::emptyString()); }

// A string lent to a callback: valid until the holder is destroyed.
class BorrowedString {
public:
    explicit BorrowedString(const WTF::String& s)
        : m_null(s.isNull())
        , m_utf8(s.utf8())
    {
    }
    margen_str c() const { return m_null ? margen_str { nullptr, 0 } : margen_str { m_utf8.data(), m_utf8.length() }; }

private:
    bool m_null;
    WTF::CString m_utf8;
};

// ---------------------------------------------------------------------------------------------------------------------
// Handles (section 2). A handle points at the object's root-interface subobject, so converting a handle to one of its
// ancestors' handles is a plain pointer cast in C. HandleTraits<H> is generated for every handle type H:
//   using Type = <the WebCore class>; using Root = <the WebCore class of the root interface>;
// ---------------------------------------------------------------------------------------------------------------------

template<typename H> struct HandleTraits;

template<typename H> using HandleType = typename HandleTraits<H>::Type;
template<typename H> using HandleRoot = typename HandleTraits<H>::Root;

// Every function that takes or returns a handle passes through these helpers, so they are where a call from the wrong
// thread is counted and where returned objects are tracked while the test counters are on (margen/abi.h, "Test
// support").
template<typename H> HandleType<H>& fromHandle(H* handle)
{
    margen::abi::noteCall();
    return static_cast<HandleType<H>&>(*reinterpret_cast<HandleRoot<H>*>(handle));
}

template<typename H> HandleType<H>* fromNullableHandle(H* handle)
{
    return handle ? &fromHandle(handle) : nullptr;
}

template<typename H, typename T> H* borrowHandle(const T& object)
{
    auto& root = static_cast<const HandleRoot<H>&>(object);
    return reinterpret_cast<H*>(const_cast<HandleRoot<H>*>(&root));
}

// Whether something still keeps an object that has not been freed yet. A node is kept by a reference or by its parent. A
// document whose last reference is gone has removed its children and waits only for the nodes that still point at it,
// so it is not kept. Other objects are freed with their last reference. (N is WebCore::Node, named through a template
// parameter so that the glue of every group can include this header before WebCore's Node.h.)
template<typename R, typename N = WebCore::Node> bool isKept(R& object)
{
    if constexpr (requires { object.isNode(); }) {
        if (object.isNode()) {
            auto& node = static_cast<N&>(object);
            return node.refCount() || node.parentNode();
        }
    }
    return true;
}

// While the test counters are on, an object handed out is counted for as long as something keeps it: a weak pointer
// tells whether it still exists, isKept() whether it is only waiting to be freed. Objects that cannot be pointed at
// weakly live inside another object (an element's DOMTokenList forwards its reference count to the element) and are not
// counted.
template<typename R> void trackReturned(R& root)
{
    if constexpr (requires { typename R::WeakPtrImplType; }) {
        if (margen::abi::testing()) [[unlikely]]
            margen::abi::trackObject(&root, [weak = WTF::WeakPtr { root }] { return weak && isKept(*weak); });
    }
}

// A new reference. ref() is not const on every WebCore class, and the engine hands out const references to objects the
// caller may keep, so the reference count is changed through a const_cast, as WebKit's bindings do.
template<typename H, typename T> requires (!std::is_pointer_v<T>) H* toHandle(const T& object)
{
    margen::abi::noteCall();
    auto& root = const_cast<HandleRoot<H>&>(static_cast<const HandleRoot<H>&>(object));
    root.ref();
    trackReturned(root);
    return reinterpret_cast<H*>(&root);
}
template<typename H, typename T> H* toHandle(const T* object) { return object ? toHandle<H>(*object) : nullptr; }
template<typename H, typename T> H* toHandle(const WTF::Ref<T>& object) { return toHandle<H>(object.get()); }
template<typename H, typename T> H* toHandle(const WTF::RefPtr<T>& object) { return toHandle<H>(object.get()); }
template<typename H, typename T> H* toHandle(std::reference_wrapper<T> object) { return toHandle<H>(object.get()); }

template<typename H> void releaseHandle(H* handle)
{
    margen::abi::noteCall();
    if (handle)
        reinterpret_cast<HandleRoot<H>*>(handle)->deref();
}

template<typename H> H* retainHandle(H* handle)
{
    margen::abi::noteCall();
    if (handle)
        reinterpret_cast<HandleRoot<H>*>(handle)->ref();
    return handle;
}

// releaseHandle with the margen_release_fn signature, for margen_release_later.
template<typename H> void releaseUntyped(void* handle)
{
    releaseHandle(static_cast<H*>(handle));
}

// ---------------------------------------------------------------------------------------------------------------------
// Values returned to C. Out<C>::from(value) converts whatever WebCore returns (by value, reference, Ref, RefPtr, pointer,
// optional) to the C type C. Handle, enum, dictionary and union conversions are generated.
// ---------------------------------------------------------------------------------------------------------------------

template<typename C> struct Out;

template<typename> constexpr bool DependentFalse = false;

template<typename T> concept IsStringLike = std::is_same_v<T, WTF::String> || std::is_same_v<T, WTF::AtomString> || std::is_same_v<T, WTF::URL>;

template<typename T> struct Pointee { using Type = void; };
template<typename T> struct Pointee<WTF::Ref<T>> { using Type = T; };
template<typename T> struct Pointee<WTF::RefPtr<T>> { using Type = T; };
template<typename T> struct Pointee<T*> { using Type = T; };
// Does a returned union member of C++ type X hold an object of class T?
template<typename X, typename T> concept PointsTo = std::derived_from<typename Pointee<X>::Type, T> || std::derived_from<X, T>;

template<typename T> concept Arithmetic = std::is_arithmetic_v<std::remove_cvref_t<T>>;

template<typename T> struct IsStdOptional : std::false_type { };
template<typename T> struct IsStdOptional<std::optional<T>> : std::true_type { };
template<typename T> struct IsVariant : std::false_type { };
template<typename... T> struct IsVariant<WTF::Variant<T...>> : std::true_type { };
template<typename T> struct IsVector : std::false_type { };
template<typename T, size_t N, typename O, size_t M, typename A> struct IsVector<WTF::Vector<T, N, O, M, A>> : std::true_type { };

// Some WebCore classes stand for a WebIDL value of another C++ type and convert to it the way WebKit's JavaScript bindings
// rely on (WebAnimationTime is a CSSNumberish). A group's hand-written glue specialises IDLForm for them, with
// `using Type = ...;`, and the conversions to C go through that type.
template<typename T> struct IDLForm { };
template<typename T> concept HasIDLForm = requires { typename IDLForm<std::remove_cvref_t<T>>::Type; };

// A number or boolean. A union holding one (a narrowed CSSNumberish) gives its number, or zero and notBound() if it holds a
// member the C API leaves out.
#define MARGEN_SCALAR_OUT(CType) \
    template<> struct Out<CType> { \
        template<typename T> static CType from(T&& v) \
        { \
            using X = std::remove_cvref_t<T>; \
            if constexpr (HasIDLForm<X>) \
                return from(static_cast<typename IDLForm<X>::Type>(v)); \
            else if constexpr (IsVariant<X>::value) { \
                return WTF::visit([](const auto& item) -> CType { \
                    if constexpr (Arithmetic<decltype(item)>) \
                        return static_cast<CType>(item); \
                    else { \
                        notBound(); \
                        return CType { }; \
                    } \
                }, v); \
            } else \
                return static_cast<CType>(v); \
        } \
    };
MARGEN_SCALAR_OUT(bool)
MARGEN_SCALAR_OUT(int8_t)
MARGEN_SCALAR_OUT(uint8_t)
MARGEN_SCALAR_OUT(int16_t)
MARGEN_SCALAR_OUT(uint16_t)
MARGEN_SCALAR_OUT(int32_t)
MARGEN_SCALAR_OUT(uint32_t)
MARGEN_SCALAR_OUT(int64_t)
MARGEN_SCALAR_OUT(uint64_t)
MARGEN_SCALAR_OUT(float)
MARGEN_SCALAR_OUT(double)
#undef MARGEN_SCALAR_OUT

template<> struct Out<margen_string> {
    template<typename T> static margen_string from(T&& v) { return toCString(v); }
};

#define MARGEN_OPTIONAL_OUT(Name, CType) \
    template<> struct Out<margen_optional_##Name> { \
        template<typename T> static margen_optional_##Name from(const std::optional<T>& v) \
        { \
            return v ? margen_optional_##Name { true, Out<CType>::from(*v) } : margen_optional_##Name { false, { } }; \
        } \
        template<typename T> static margen_optional_##Name from(const WTF::Markable<T>& v) \
        { \
            return v ? margen_optional_##Name { true, Out<CType>::from(*v) } : margen_optional_##Name { false, { } }; \
        } \
        template<Arithmetic T> static margen_optional_##Name from(T v) { return { true, Out<CType>::from(v) }; } \
        template<typename T> requires (!Arithmetic<T> && (HasIDLForm<T> || IsVariant<std::remove_cvref_t<T>>::value)) \
        static margen_optional_##Name from(const T& v) { return { true, Out<CType>::from(v) }; } \
    };
MARGEN_OPTIONAL_OUT(bool, bool)
MARGEN_OPTIONAL_OUT(i8, int8_t)
MARGEN_OPTIONAL_OUT(u8, uint8_t)
MARGEN_OPTIONAL_OUT(i16, int16_t)
MARGEN_OPTIONAL_OUT(u16, uint16_t)
MARGEN_OPTIONAL_OUT(i32, int32_t)
MARGEN_OPTIONAL_OUT(u32, uint32_t)
MARGEN_OPTIONAL_OUT(i64, int64_t)
MARGEN_OPTIONAL_OUT(u64, uint64_t)
MARGEN_OPTIONAL_OUT(f32, float)
MARGEN_OPTIONAL_OUT(f64, double)
#undef MARGEN_OPTIONAL_OUT

// Handle results: specialised per handle type through this helper.
template<typename H> struct HandleOut {
    template<typename T> static H* from(T&& v) { return toHandle<H>(v); }
};

// Arrays of owned items.
void* allocArray(size_t count, size_t itemSize);

template<typename A, typename Item> struct ArrayOut {
    template<typename V> static A from(const V& values)
    {
        A result { nullptr, 0 };
        size_t count = std::size(values);
        if (!count)
            return result;
        result.items = static_cast<decltype(result.items)>(allocArray(count, sizeof(*result.items)));
        result.len = count;
        size_t i = 0;
        for (auto& value : values)
            result.items[i++] = Out<Item>::from(value);
        return result;
    }
    // A list that may be null: an empty one has an address, which null has not (docs/BINDINGS.md, section 3).
    template<typename V> static A from(const std::optional<V>& values)
    {
        if (!values)
            return A { nullptr, 0 };
        auto result = from(*values);
        if (!result.items)
            result.items = static_cast<decltype(result.items)>(allocArray(1, sizeof(*result.items)));
        return result;
    }
};

#define MARGEN_ARRAY_OUT(Name, CType) \
    template<> struct Out<margen_##Name##_array> : ArrayOut<margen_##Name##_array, CType> { };
MARGEN_ARRAY_OUT(bool, bool)
MARGEN_ARRAY_OUT(i8, int8_t)
MARGEN_ARRAY_OUT(u8, uint8_t)
MARGEN_ARRAY_OUT(i16, int16_t)
MARGEN_ARRAY_OUT(u16, uint16_t)
MARGEN_ARRAY_OUT(i32, int32_t)
MARGEN_ARRAY_OUT(u32, uint32_t)
MARGEN_ARRAY_OUT(i64, int64_t)
MARGEN_ARRAY_OUT(u64, uint64_t)
MARGEN_ARRAY_OUT(f32, float)
MARGEN_ARRAY_OUT(f64, double)
#undef MARGEN_ARRAY_OUT
template<> struct Out<margen_string_array> : ArrayOut<margen_string_array, margen_string> { };

// Slices lent to callbacks: the handles are borrowed for the duration of the call.
template<typename S, typename H> class BorrowedHandleSlice {
public:
    template<typename V> explicit BorrowedHandleSlice(const V& values)
    {
        m_items.reserveInitialCapacity(std::size(values));
        for (auto& value : values)
            m_items.append(borrowHandle<H>(unwrap(value)));
    }
    S c() const { return S { m_items.span().data(), m_items.size() }; }

private:
    template<typename T> static const T& unwrap(const WTF::Ref<T>& v) { return v.get(); }
    template<typename T> static const T& unwrap(const WTF::RefPtr<T>& v) { return *v; }
    template<typename T> static const T& unwrap(const T& v) { return v; }
    WTF::Vector<H*> m_items;
};

// ---------------------------------------------------------------------------------------------------------------------
// Calling WebCore. The generated function body wraps the call in a lambda; these helpers handle ExceptionOr, void and the
// result out parameter.
// ---------------------------------------------------------------------------------------------------------------------

template<typename T> struct IsExceptionOr : std::false_type { };
template<typename T> struct IsExceptionOr<WebCore::ExceptionOr<T>> : std::true_type { };

// Calls f and returns MARGEN_OK, or the status of the exception it returned.
template<typename F> margen_status call(F&& f)
{
    using R = std::remove_cvref_t<decltype(f())>;
    if constexpr (IsExceptionOr<R>::value) {
        auto r = f();
        if (r.hasException())
            return fromException(r.releaseException());
        return MARGEN_OK;
    } else {
        f();
        return MARGEN_OK;
    }
}

// Calls f and stores its result, converted to C, in *result.
template<typename C, typename F> margen_status callResult(F&& f, C* result)
{
    using R = std::remove_cvref_t<decltype(f())>;
    if constexpr (IsExceptionOr<R>::value) {
        auto r = f();
        if (r.hasException())
            return fromException(r.releaseException());
        if constexpr (std::is_same_v<R, WebCore::ExceptionOr<void>>)
            static_assert(!sizeof(C), "ExceptionOr<void> has no result");
        else
            *result = Out<C>::from(r.releaseReturnValue());
        return MARGEN_OK;
    } else {
        *result = Out<C>::from(f());
        return MARGEN_OK;
    }
}

// Calls f, a getter that returns its value directly, and returns that value converted to C. Should WebCore report an
// exception anyway, the getter returns the zero or null value and records the error as the last error (section 9).
template<typename C, typename F> C callDirect(F&& f)
{
    using R = std::remove_cvref_t<decltype(f())>;
    if constexpr (IsExceptionOr<R>::value) {
        auto r = f();
        if (r.hasException()) {
            fromException(r.releaseException());
            return C { };
        }
        return Out<C>::from(r.releaseReturnValue());
    } else
        return Out<C>::from(f());
}

// ---------------------------------------------------------------------------------------------------------------------
// Arguments from C.
// ---------------------------------------------------------------------------------------------------------------------

template<typename O> auto optionalFromC(const O& o) -> std::optional<decltype(o.value)>
{
    if (!o.has_value)
        return std::nullopt;
    return o.value;
}

// convertTo<To>(value): the C++ value WebCore takes, built from the value the glue converted from C. The two differ when
// the C API narrows a WebIDL union to the members it can express: `(double or CSSNumericValue)` arrives as a double, and
// WebCore takes the whole union or a class built from it (WebAnimationTime). The rules, tried in order:
//   - the same type is moved;
//   - optional to optional and Vector to Vector convert item by item;
//   - a union converts whichever member it holds, to a union (or an optional union, or a class whose IDLForm is a union);
//     never to one of the members alone, which would be a narrowing;
//   - a type WebCore can construct from the value is constructed (explicitly, as WebKit's bindings do);
//   - a class with an IDLForm (WebAnimationTime) is constructed from the value converted to that form;
//   - a union target takes the value as its first member that the value converts to;
//   - an optional target takes the converted value.
template<typename To, typename From> constexpr bool canConvert();

template<typename To, typename... Items> constexpr bool canConvertEach(const WTF::Variant<Items...>*) { return (canConvert<To, Items>() && ...); }
template<typename From, typename... Alts> constexpr bool canConvertToSome(const WTF::Variant<Alts...>*) { return (canConvert<Alts, From>() || ...); }

template<typename To, typename From> constexpr bool canConvert()
{
    if constexpr (std::is_same_v<To, From>)
        return true;
    else if constexpr (IsStdOptional<To>::value && IsStdOptional<From>::value)
        return canConvert<typename To::value_type, typename From::value_type>();
    else if constexpr (IsVector<To>::value && IsVector<From>::value)
        return canConvert<typename To::ValueType, typename From::ValueType>();
    else if constexpr (IsVariant<From>::value) {
        if constexpr (IsVariant<To>::value)
            return canConvertEach<To>(static_cast<const From*>(nullptr));
        else if constexpr (IsStdOptional<To>::value)
            return canConvert<typename To::value_type, From>();
        else if constexpr (HasIDLForm<To>)
            return canConvert<typename IDLForm<To>::Type, From>();
        else
            return false;
    }
    else if constexpr (std::is_constructible_v<To, From&&>)
        return true;
    else if constexpr (HasIDLForm<To>)
        return canConvert<typename IDLForm<To>::Type, From>();
    else if constexpr (IsVariant<To>::value)
        return canConvertToSome<From>(static_cast<const To*>(nullptr));
    else if constexpr (IsStdOptional<To>::value)
        return canConvert<typename To::value_type, From>();
    else
        return false;
}

template<typename To, typename From> To convertTo(From&& value);

template<typename To, typename From, typename Alt, typename... Alts> To convertToFirst(From&& value)
{
    if constexpr (canConvert<Alt, std::remove_cvref_t<From>>())
        return To { WTF::InPlaceType<Alt>, convertTo<Alt>(std::forward<From>(value)) };
    else
        return convertToFirst<To, From, Alts...>(std::forward<From>(value));
}
template<typename To, typename From, typename... Alts> To convertToVariant(From&& value, const WTF::Variant<Alts...>*)
{
    return convertToFirst<To, From, Alts...>(std::forward<From>(value));
}

template<typename To, typename From> To convertTo(From&& value)
{
    using F = std::remove_cvref_t<From>;
    static_assert(canConvert<To, F>(), "WebCore takes a type the converted C value cannot become");
    if constexpr (std::is_same_v<To, F>)
        return std::forward<From>(value);
    else if constexpr (IsStdOptional<To>::value && IsStdOptional<F>::value) {
        if (!value)
            return std::nullopt;
        return convertTo<typename To::value_type>(*std::forward<From>(value));
    } else if constexpr (IsVector<To>::value && IsVector<F>::value) {
        To result;
        result.reserveInitialCapacity(value.size());
        for (auto& item : value)
            result.append(convertTo<typename To::ValueType>(item));
        return result;
    } else if constexpr (IsVariant<F>::value) {
        if constexpr (IsVariant<To>::value)
            return WTF::visit([](auto&& item) -> To { return convertTo<To>(std::forward<decltype(item)>(item)); }, std::forward<From>(value));
        else if constexpr (IsStdOptional<To>::value)
            return To { convertTo<typename To::value_type>(std::forward<From>(value)) };
        else
            return To(convertTo<typename IDLForm<To>::Type>(std::forward<From>(value)));
    }
    else if constexpr (std::is_constructible_v<To, From&&>)
        return To(std::forward<From>(value));
    else if constexpr (HasIDLForm<To>)
        return To(convertTo<typename IDLForm<To>::Type>(std::forward<From>(value)));
    else if constexpr (IsVariant<To>::value)
        return convertToVariant<To>(std::forward<From>(value), static_cast<const To*>(nullptr));
    else
        return To { convertTo<typename To::value_type>(std::forward<From>(value)) };
}

// An argument whose C form narrows what WebCore takes: converts, with convertTo, to whatever type the called function's
// parameter has. Only conversions convertTo can make are offered, so that exactly one applies.
template<typename V> struct Widen {
    V value;
    template<typename T> requires (canConvert<T, V>()) operator T() && { return convertTo<T>(WTF::move(value)); }
};
template<typename V> Widen<std::remove_cvref_t<V>> widen(V&& value) { return { std::forward<V>(value) }; }

// Assigns a converted value to a WebCore dictionary member, whatever its exact C++ type.
template<typename Field, typename Value> void assignMember(Field& field, Value&& value)
{
    if constexpr (std::is_assignable_v<Field&, Value&&>)
        field = std::forward<Value>(value);
    else
        field = convertTo<Field>(std::forward<Value>(value));
}

} // namespace margen::glue
