/*
 * Margen web API for C++: what every generated C++ wrapper shares (docs/BINDINGS.md, section 21).
 *
 * The C++ layer is header-only and inline over the C functions of margen/abi.h and the group headers: a call through
 * it is the C call plus the conversions below. Strings go in as std::string_view and come out as std::string; a
 * failed call throws margen::DomException; handles are classes that release their reference when destroyed.
 *
 * Copied unchanged into the generated output by margen-bindgen (crates/internal/margen-bindgen/runtime).
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#ifndef MARGEN_WEB_RUNTIME_HPP
#define MARGEN_WEB_RUNTIME_HPP

#include <margen/abi.h>
#include <margen/common.h>

#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <functional>
#include <initializer_list>
#include <memory>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace margen {

/*
 * A failed call: the web's DOMException, or a TypeError or RangeError (docs/BINDINGS.md, section 9). `code()` is the
 * library's status code: the DOMException's legacy code (5 for InvalidCharacterError), or MARGEN_TYPE_ERROR and
 * MARGEN_RANGE_ERROR for the two JavaScript errors.
 */
class DomException : public std::exception {
public:
    DomException(int32_t code, std::string name, std::string message)
        : m_code(code)
        , m_name(std::move(name))
        , m_message(std::move(message))
        , m_what(m_message.empty() ? m_name : m_name + ": " + m_message)
    {
    }

    int32_t code() const noexcept { return m_code; }
    const std::string& name() const noexcept { return m_name; }
    const std::string& message() const noexcept { return m_message; }
    const char* what() const noexcept override { return m_what.c_str(); }

private:
    int32_t m_code;
    std::string m_name;
    std::string m_message;
    std::string m_what;
};

/*
 * Called with the exception when a C++ callback (an event listener, a mutation callback) throws: an exception must not
 * unwind into the engine, so the wrapper catches it, reports it here and returns to the engine, which goes on (as a
 * browser reports an error in a listener and dispatches to the next one). The default writes the exception to stderr.
 */
using CallbackErrorHandler = void (*)(std::exception_ptr);

namespace detail {

inline void writeCallbackError(std::exception_ptr error)
{
    try {
        std::rethrow_exception(error);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "margen: a callback threw: %s\n", e.what());
    } catch (...) {
        std::fprintf(stderr, "margen: a callback threw an exception that is not a std::exception\n");
    }
}

// Atomic, because a callback runs on the thread whose call caused it, which may be any thread.
inline std::atomic<CallbackErrorHandler>& callbackErrorHandler()
{
    static std::atomic<CallbackErrorHandler> handler { writeCallbackError };
    return handler;
}

} // namespace detail

/*
 * Replaces the handler of exceptions thrown by callbacks and returns the previous one, from any thread. The handler runs
 * on the thread the callback ran on.
 */
inline CallbackErrorHandler set_callback_error_handler(CallbackErrorHandler handler)
{
    return detail::callbackErrorHandler().exchange(handler ? handler : detail::writeCallbackError);
}

/* Runs the releases that release_later queued (docs/BINDINGS.md, section 18) and returns how many ran. Any thread. */
inline std::size_t drain_release_queue() { return margen_drain_release_queue(); }

/* Does the library implement the ABI this header was written for? */
inline bool abi_matches() { return margen_abi_version() == MARGEN_ABI_VERSION; }

namespace detail {

/* Throws the error of the last failed call on this thread. */
[[noreturn]] inline void throwLastError(margen_status status)
{
    margen_string name = margen_last_error_name();
    margen_string message = margen_last_error_message();
    std::string nameText(name.data ? name.data : "", name.len);
    std::string messageText(message.data ? message.data : "", message.len);
    margen_string_free(name);
    margen_string_free(message);
    throw DomException(status, std::move(nameText), std::move(messageText));
}

inline void check(margen_status status)
{
    if (status != MARGEN_OK) [[unlikely]]
        throwLastError(status);
}

/* A borrowed C string for a string argument. The empty string is not null, so its data is never NULL. */
inline margen_str str(std::string_view s) noexcept
{
    return margen_str { s.data() ? s.data() : "", s.size() };
}

/* A borrowed C string for a nullable string argument: std::nullopt is null. */
inline margen_str str(const std::optional<std::string_view>& s) noexcept
{
    return s ? str(*s) : margen_str { nullptr, 0 };
}

/* A borrowed C string for a string member of a dictionary. */
inline margen_str str(const std::optional<std::string>& s) noexcept
{
    return s ? str(std::string_view(*s)) : margen_str { nullptr, 0 };
}

/* Takes an owned C string: copies it into a std::string and frees it. Null becomes the empty string. */
inline std::string take(margen_string s)
{
    std::string out(s.data ? s.data : "", s.len);
    margen_string_free(s);
    return out;
}

/* Takes an owned C string that may be null. */
inline std::optional<std::string> takeNullable(margen_string s)
{
    if (!s.data)
        return std::nullopt;
    return take(s);
}

/* Takes an owned array of strings. */
inline std::vector<std::string> take(margen_string_array a)
{
    std::vector<std::string> out;
    out.reserve(a.len);
    for (std::size_t i = 0; i < a.len; ++i)
        out.emplace_back(a.items[i].data ? a.items[i].data : "", a.items[i].len);
    margen_string_array_free(a);
    return out;
}

/* A borrowed C string (a callback argument, a member of a returned value) as a view. */
inline std::string_view view(margen_str s) noexcept { return s.data ? std::string_view(s.data, s.len) : std::string_view(); }
inline std::string_view view(margen_string s) noexcept { return s.data ? std::string_view(s.data, s.len) : std::string_view(); }
inline std::optional<std::string_view> viewNullable(margen_str s) noexcept
{
    if (!s.data)
        return std::nullopt;
    return view(s);
}

/*
 * Keeps the C forms of nested arguments (dictionary members, union values, lists) alive until the call returns.
 */
class Arena {
public:
    template<typename T> const T* keep(T value)
    {
        auto kept = std::make_shared<T>(std::move(value));
        const T* pointer = kept.get();
        m_kept.push_back(std::move(kept));
        return pointer;
    }

    template<typename T> const T* keepVector(std::vector<T> items)
    {
        if (items.empty())
            return nullptr;
        return keep(std::move(items))->data();
    }

private:
    std::vector<std::shared_ptr<const void>> m_kept;
};

/* The engine calls this when it drops a callback: the boxed C++ function is deleted. */
template<typename F> void freeBoxed(void* userData) { delete static_cast<F*>(userData); }

/* Runs a callback's body, reporting what it throws instead of letting it unwind into the engine. */
template<typename R, typename Body> R guarded(Body&& body) noexcept
{
    try {
        return body();
    } catch (...) {
        callbackErrorHandler().load()(std::current_exception());
        if constexpr (!std::is_void_v<R>)
            return R {};
    }
}

/* A handle the caller owns, or std::nullopt for null. */
template<typename T> std::optional<T> ownedOrNull(typename T::c_type* raw) noexcept
{
    if (!raw)
        return std::nullopt;
    return T::from_owned(raw);
}

/* A list's items, never NULL: a null items pointer means a null list to the engine, and an empty list is not null. */
template<typename T> T* nonNull(T* items) noexcept
{
    static std::remove_const_t<T> none {};
    return items ? items : &none;
}

/* The C forms of handles in a list argument: handle classes hold exactly one pointer. */
template<typename C, typename T> C* const* handles(std::span<const T> items) noexcept
{
    static_assert(sizeof(T) == sizeof(C*), "a handle class holds exactly one pointer");
    return reinterpret_cast<C* const*>(items.data());
}

} // namespace detail
} // namespace margen

#endif
