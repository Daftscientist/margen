// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// margen/loader.hpp: Margen's loader for C++, a header-only layer over margen/loader.h (C++20).
//
//     margen::load::Hook site([](const margen::load::Request& request) {
//         if (request.url() == "https://example.com/a.css")
//             return margen::load::Response(200).header("Content-Type", "text/css").body("p { color: green }");
//         return margen::load::Response(404);
//     });
//     margen::load::Controls controls(site);
//     controls.deny(margen::load::Rule().host("*.ads.example"));
//     margen::load::Hook guarded = controls.hook();
//     auto outcome = margen::load::fetch(guarded, margen::load::Request("https://example.com/a.css", MARGEN_LOAD_KIND_STYLE));
//
// A hook that answers later takes a Reply too and keeps it: [](const Request& request, Reply reply) { ... }.
//
// Every class owns its handle and releases it once; Hook, Cache and Recording are reference counted and copyable. Any
// thread may use them. A window calls its hook on the thread that waits for the page (Window::loaded), and a Reply may be
// moved to another thread and answered there.
#ifndef MARGEN_LOADER_HPP
#define MARGEN_LOADER_HPP

#include <margen/loader.h>

#include <cstdint>
#include <exception>
#include <functional>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace margen::load {

namespace detail {

inline margen_str str(std::string_view text) { return margen_str { text.data(), text.size() }; }
inline margen_str nullableStr(const std::optional<std::string>& text) { return text ? str(*text) : margen_str { nullptr, 0 }; }

// Reads text through one of the header's copy functions: asks for the length, then copies.
template<typename Copy> std::optional<std::string> read(Copy&& copy)
{
    size_t length = copy(nullptr, 0);
    if (length == MARGEN_LOAD_ABSENT)
        return std::nullopt;
    std::string text(length, '\0');
    copy(text.data(), length);
    return text;
}

inline std::string lastError()
{
    margen_string message = margen_last_error_message();
    std::string text = message.data ? std::string(message.data, message.len) : std::string();
    margen_string_free(message);
    return text;
}

inline void check(margen_status status)
{
    if (status != MARGEN_OK)
        throw std::runtime_error(lastError());
}

} // namespace detail

// A request: borrowed when a hook is given one, owned when made here.
class Request {
public:
    Request(std::string_view url, margen_load_kind kind)
        : m_owned(margen_load_request_new(detail::str(url), kind))
        , m_request(m_owned)
    {
    }
    explicit Request(const margen_load_request* borrowed) : m_request(borrowed) { }
    Request(const Request&) = delete;
    Request& operator=(const Request&) = delete;
    ~Request() { margen_load_request_free(m_owned); }

    std::string url() const { return *detail::read([&](char* d, size_t c) { return margen_load_request_url(m_request, d, c); }); }
    std::string method() const { return *detail::read([&](char* d, size_t c) { return margen_load_request_method(m_request, d, c); }); }
    margen_load_kind kind() const { return margen_load_request_kind(m_request); }
    margen_load_mode mode() const { return margen_load_request_mode(m_request); }
    std::optional<std::string> origin() const { return detail::read([&](char* d, size_t c) { return margen_load_request_origin(m_request, d, c); }); }
    uint32_t redirects() const { return margen_load_request_redirects(m_request); }
    std::optional<std::string> header(std::string_view name) const
    {
        return detail::read([&](char* d, size_t c) { return margen_load_request_header(m_request, detail::str(name), d, c); });
    }
    std::vector<std::pair<std::string, std::string>> headers() const
    {
        std::vector<std::pair<std::string, std::string>> result;
        for (size_t i = 0, n = margen_load_request_header_count(m_request); i < n; ++i) {
            result.emplace_back(*detail::read([&](char* d, size_t c) { return margen_load_request_header_name(m_request, i, d, c); }),
                *detail::read([&](char* d, size_t c) { return margen_load_request_header_value(m_request, i, d, c); }));
        }
        return result;
    }

    // Only on a request made here.
    Request& set_mode(margen_load_mode mode) { margen_load_request_set_mode(owned(), mode); return *this; }
    Request& set_header(std::string_view name, std::string_view value) { margen_load_request_set_header(owned(), detail::str(name), detail::str(value)); return *this; }
    Request& set_origin(std::string_view origin) { margen_load_request_set_origin(owned(), detail::str(origin)); return *this; }

    const margen_load_request* raw() const { return m_request; }

private:
    margen_load_request* owned()
    {
        if (!m_owned)
            throw std::logic_error("a request given to a hook cannot be changed");
        return m_owned;
    }

    margen_load_request* m_owned { nullptr };
    const margen_load_request* m_request;
};

// A response, built by a hook and given to Reply::send, or lent by an Outcome.
class Response {
public:
    explicit Response(uint16_t status) : m_owned(margen_load_response_new(status)), m_response(m_owned) { }
    explicit Response(const margen_load_response* borrowed) : m_response(borrowed) { }
    Response(Response&& other) noexcept : m_owned(std::exchange(other.m_owned, nullptr)), m_response(other.m_response) { }
    Response(const Response&) = delete;
    Response& operator=(const Response&) = delete;
    ~Response() { margen_load_response_free(m_owned); }

    Response& header(std::string_view name, std::string_view value) & { margen_load_response_set_header(m_owned, detail::str(name), detail::str(value)); return *this; }
    Response&& header(std::string_view name, std::string_view value) && { return std::move(header(name, value)); }
    Response& body(std::span<const uint8_t> bytes) & { margen_load_response_set_body(m_owned, bytes.data(), bytes.size()); return *this; }
    Response&& body(std::span<const uint8_t> bytes) && { return std::move(body(bytes)); }
    Response& body(std::string_view text) & { return body(std::span { reinterpret_cast<const uint8_t*>(text.data()), text.size() }); }
    Response&& body(std::string_view text) && { return std::move(body(text)); }

    uint16_t status() const { return margen_load_response_status(m_response); }
    std::optional<std::string> header(std::string_view name) const
    {
        return detail::read([&](char* d, size_t c) { return margen_load_response_header(m_response, detail::str(name), d, c); });
    }
    std::vector<uint8_t> body() const
    {
        std::vector<uint8_t> bytes(margen_load_response_body(m_response, nullptr, 0));
        margen_load_response_body(m_response, bytes.data(), bytes.size());
        return bytes;
    }
    std::string text() const
    {
        auto bytes = body();
        return std::string(bytes.begin(), bytes.end());
    }

    margen_load_response* release() { return std::exchange(m_owned, nullptr); }

private:
    margen_load_response* m_owned { nullptr };
    const margen_load_response* m_response;
};

// The answering end of one request. Answer once; a reply destroyed unanswered ends the load as cancelled.
class Reply {
public:
    explicit Reply(margen_load_reply* reply) : m_reply(reply) { }
    Reply(Reply&& other) noexcept : m_reply(std::exchange(other.m_reply, nullptr)) { }
    Reply& operator=(Reply&& other) noexcept
    {
        if (this != &other) {
            margen_load_reply_drop(m_reply);
            m_reply = std::exchange(other.m_reply, nullptr);
        }
        return *this;
    }
    Reply(const Reply&) = delete;
    Reply& operator=(const Reply&) = delete;
    ~Reply() { margen_load_reply_drop(m_reply); }

    // The first answer counts; a later one does nothing.
    void send(Response&& response) { margen_load_reply_send(std::exchange(m_reply, nullptr), response.release()); }
    void fail(margen_load_error_kind kind, std::string_view message) { margen_load_reply_fail(std::exchange(m_reply, nullptr), kind, detail::str(message)); }

private:
    margen_load_reply* m_reply;
};

// A hook: a function that returns the Response to a request, or one that takes a Reply and answers it now or later.
//
// An exception never reaches the engine. When a function that returns a Response throws, the load fails with the
// exception's message (MARGEN_LOAD_ERROR_NETWORK); when one that takes a Reply throws before answering, the load ends as
// MARGEN_LOAD_ERROR_CANCELLED.
class Hook {
public:
    using Function = std::function<void(const Request&, Reply)>;

    template<typename F>
        requires std::is_invocable_r_v<Response, F&, const Request&>
    explicit Hook(F function)
        : Hook(Function([function = std::move(function)](const Request& request, Reply reply) mutable {
            try {
                reply.send(function(request));
            } catch (const std::exception& error) {
                reply.fail(MARGEN_LOAD_ERROR_NETWORK, error.what());
            }
        }))
    {
    }

    explicit Hook(Function function)
        : m_hook(margen_load_hook_new(&call, new Function(std::move(function)), [](void* userData) { delete static_cast<Function*>(userData); }))
    {
    }
    // Takes a reference the caller owns.
    static Hook adopt(margen_load_hook* hook) { return Hook(hook); }
    Hook(const Hook& other) : m_hook(margen_load_hook_retain(other.m_hook)) { }
    Hook(Hook&& other) noexcept : m_hook(std::exchange(other.m_hook, nullptr)) { }
    Hook& operator=(Hook other) noexcept { std::swap(m_hook, other.m_hook); return *this; }
    ~Hook() { margen_load_hook_release(m_hook); }

    margen_load_hook* raw() const { return m_hook; }

private:
    explicit Hook(margen_load_hook* hook) : m_hook(hook) { }
    static void call(void* userData, const margen_load_request* request, margen_load_reply* reply)
    {
        try {
            (*static_cast<Function*>(userData))(Request(request), Reply(reply));
        } catch (...) {
            // The Reply was destroyed on the way here, which ended the load.
        }
    }

    margen_load_hook* m_hook;
};

// What a load ended with: a response, or why there was none.
class Outcome {
public:
    explicit Outcome(margen_load_outcome* outcome) : m_outcome(outcome) { }
    Outcome(Outcome&& other) noexcept : m_outcome(std::exchange(other.m_outcome, nullptr)) { }
    Outcome(const Outcome&) = delete;
    Outcome& operator=(const Outcome&) = delete;
    ~Outcome() { margen_load_outcome_free(m_outcome); }

    bool ok() const { return margen_load_outcome_ok(m_outcome); }
    // Lent by the outcome; null when no response came.
    std::optional<Response> response() const
    {
        const margen_load_response* response = margen_load_outcome_response(m_outcome);
        if (!response)
            return std::nullopt;
        return std::optional<Response>(std::in_place, response);
    }
    margen_load_error_kind error_kind() const { return margen_load_outcome_error_kind(m_outcome); }
    std::string error_message() const { return *detail::read([&](char* d, size_t c) { return margen_load_outcome_error_message(m_outcome, d, c); }); }

private:
    margen_load_outcome* m_outcome;
};

// Loads one request through a hook and waits for the answer.
inline Outcome fetch(const Hook& hook, const Request& request) { return Outcome(margen_load_fetch(hook.raw(), request.raw())); }

class Cache {
public:
    explicit Cache(uint64_t maxBytes = 0) : m_cache(margen_load_cache_new(maxBytes)) { }
    Cache(const Cache& other) : m_cache(margen_load_cache_retain(other.m_cache)) { }
    Cache& operator=(Cache other) noexcept { std::swap(m_cache, other.m_cache); return *this; }
    ~Cache() { margen_load_cache_release(m_cache); }
    size_t size() const { return margen_load_cache_count(m_cache); }
    void clear() { margen_load_cache_clear(m_cache); }
    margen_load_cache* raw() const { return m_cache; }

private:
    margen_load_cache* m_cache;
};

class Recording {
public:
    Recording() : m_recording(margen_load_recording_new()) { }
    // Reads bytes written by save(); throws std::runtime_error for bytes that are not a recording.
    static Recording load(std::span<const uint8_t> bytes)
    {
        margen_load_recording* recording = nullptr;
        detail::check(margen_load_recording_load(bytes.data(), bytes.size(), &recording));
        return Recording(recording);
    }
    Recording(const Recording& other) : m_recording(margen_load_recording_retain(other.m_recording)) { }
    Recording& operator=(Recording other) noexcept { std::swap(m_recording, other.m_recording); return *this; }
    ~Recording() { margen_load_recording_release(m_recording); }

    size_t size() const { return margen_load_recording_count(m_recording); }
    std::vector<uint8_t> save() const
    {
        std::vector<uint8_t> bytes(margen_load_recording_save(m_recording, nullptr, 0));
        margen_load_recording_save(m_recording, bytes.data(), bytes.size());
        return bytes;
    }
    Hook replay() const { return Hook::adopt(margen_load_recording_replay(m_recording)); }
    margen_load_recording* raw() const { return m_recording; }

private:
    explicit Recording(margen_load_recording* recording) : m_recording(recording) { }
    margen_load_recording* m_recording;
};

// An allow or deny rule: each part that is set must match. Rule().host("*.example.com").kind(MARGEN_LOAD_KIND_FONT).
class Rule {
public:
    Rule& scheme(std::string scheme) { m_scheme = std::move(scheme); return *this; }
    Rule& host(std::string host) { m_host = std::move(host); return *this; }
    Rule& url(std::string pattern) { m_url = std::move(pattern); return *this; }
    Rule& kind(margen_load_kind kind) { m_kind = kind; return *this; }

private:
    friend class Controls;
    std::optional<std::string> m_scheme;
    std::optional<std::string> m_host;
    std::optional<std::string> m_url;
    std::optional<margen_load_kind> m_kind;
};

// One request of a Controls log.
struct LogEntry {
    std::string url;
    margen_load_kind kind;
    bool loaded;
    uint16_t status;
    uint64_t bytes;
    bool from_cache;
    margen_load_error_kind error_kind;
    std::string message;
};

// Rules, limits, a cache, recording and a log around a hook. Configure it, then take hook(); the settings are fixed
// from then on (changing one throws).
class Controls {
public:
    explicit Controls(const Hook& inner) : m_controls(margen_load_controls_new(inner.raw())) { }
    Controls(const Controls&) = delete;
    Controls& operator=(const Controls&) = delete;
    ~Controls() { margen_load_controls_release(m_controls); }

    Controls& allow(const Rule& rule) { detail::check(margen_load_controls_allow(m_controls, detail::nullableStr(rule.m_scheme), detail::nullableStr(rule.m_host), detail::nullableStr(rule.m_url), rule.m_kind ? int32_t(*rule.m_kind) : -1)); return *this; }
    Controls& deny(const Rule& rule) { detail::check(margen_load_controls_deny(m_controls, detail::nullableStr(rule.m_scheme), detail::nullableStr(rule.m_host), detail::nullableStr(rule.m_url), rule.m_kind ? int32_t(*rule.m_kind) : -1)); return *this; }
    Controls& allow_private_addresses(bool allow) { detail::check(margen_load_controls_allow_private_addresses(m_controls, allow)); return *this; }
    Controls& limit(margen_load_limit limit, uint64_t value) { detail::check(margen_load_controls_limit(m_controls, limit, value)); return *this; }
    Controls& cache(const Cache& cache) { detail::check(margen_load_controls_cache(m_controls, cache.raw())); return *this; }
    Controls& record(const Recording& recording) { detail::check(margen_load_controls_record(m_controls, recording.raw())); return *this; }
    Controls& header(std::string_view name, std::string_view value) { detail::check(margen_load_controls_header(m_controls, detail::str(name), detail::str(value))); return *this; }

    Hook hook() { return Hook::adopt(margen_load_controls_hook(m_controls)); }

    uint64_t request_count() const { return margen_load_controls_request_count(m_controls); }
    uint64_t byte_count() const { return margen_load_controls_byte_count(m_controls); }
    std::vector<LogEntry> log()
    {
        std::vector<LogEntry> entries;
        for (size_t i = 0, n = margen_load_controls_log_count(m_controls); i < n; ++i) {
            entries.push_back({
                *detail::read([&](char* d, size_t c) { return margen_load_controls_log_url(m_controls, i, d, c); }),
                margen_load_controls_log_kind(m_controls, i),
                margen_load_controls_log_loaded(m_controls, i),
                margen_load_controls_log_status(m_controls, i),
                margen_load_controls_log_bytes(m_controls, i),
                margen_load_controls_log_from_cache(m_controls, i),
                margen_load_controls_log_error_kind(m_controls, i),
                *detail::read([&](char* d, size_t c) { return margen_load_controls_log_message(m_controls, i, d, c); }),
            });
        }
        return entries;
    }

private:
    margen_load_controls* m_controls;
};

} // namespace margen::load

#endif // MARGEN_LOADER_HPP
