// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (c) 2026 Margen contributors
//
// A small C ABI over the WebCore globals this crate carries next to WTF: the main thread and its run loop,
// WebCore timers, the per-thread data, PAL's text encodings and the common atom strings. The crate's tests
// drive the crate's C++ through it. The functions are declared in margen/wtf.h ("Test support"). Text crosses the
// boundary as UTF-8 or raw bytes in buffers allocated with malloc, which the caller releases with margen_wtf_bytes_free().
#include "config.h"
#include "CommonAtomStrings.h"
#include "ThreadGlobalData.h"
#include "Timer.h"
#include "TextEncoding.h"
#include <cstdlib>
#include <cstring>
#include <margen/wtf.h>
#include <span>
#include <wtf/MainThread.h>
#include <wtf/RunLoop.h>
#include <wtf/Threading.h>
#include <wtf/text/AtomString.h>
#include <wtf/text/CString.h>
#include <wtf/text/WTFString.h>

// Every C function defined here is declared in margen/wtf.h, which the compiler checks it against.
#pragma clang diagnostic error "-Wmissing-prototypes"

namespace {

margen_wtf_bytes copyBytes(std::span<const uint8_t> bytes)
{
    if (bytes.empty())
        return { nullptr, 0 };
    auto* data = static_cast<uint8_t*>(std::malloc(bytes.size()));
    RELEASE_ASSERT(data);
    std::memcpy(data, bytes.data(), bytes.size());
    return { data, bytes.size() };
}

margen_wtf_bytes copyUTF8(const String& string)
{
    auto utf8 = string.utf8();
    return copyBytes(byteCast<uint8_t>(utf8.span()));
}

String stringFromUTF8(const char* utf8, size_t length)
{
    return String::fromUTF8(std::span { reinterpret_cast<const char8_t*>(utf8), length });
}

} // namespace

// A WebCore timer whose fired function calls back into C: the margen_wtf_timer handle of margen/wtf.h.
struct margen_wtf_timer {
    margen_wtf_timer(margen_host_callback fired, void* context)
        : timer([fired, context] { fired(context); })
    {
    }
    WebCore::Timer timer;
};

extern "C" {

// Make the calling thread WTF's main thread and give it the main run loop. Timers and atom strings belong to the
// thread that creates them; WebCore's shared timer only runs on the main thread. Only the first call has an effect.
void margen_wtf_initialize_main_thread(void)
{
    WTF::initializeMainThread();
}

bool margen_wtf_is_main_thread(void)
{
    return WTF::isMainThread();
}

// Run the current thread's pending run loop work once, as a host does (RunLoop::runPendingWork() against the
// loop's clock): due timers fire, dispatched functions run. Never blocks.
void margen_wtf_run_pending_work(void)
{
    auto& runLoop = WTF::RunLoop::currentSingleton();
    runLoop.runPendingWork(runLoop.currentTime());
}

// A one-shot or repeating WebCore::Timer on the current thread. `fired` is called with `context` on that thread,
// from run_pending_work, each time the timer fires.
margen_wtf_timer* margen_wtf_timer_create(margen_host_callback fired, void* context)
{
    return new margen_wtf_timer(fired, context);
}

void margen_wtf_timer_start_one_shot(margen_wtf_timer* timer, double seconds)
{
    timer->timer.startOneShot(Seconds { seconds });
}

void margen_wtf_timer_stop(margen_wtf_timer* timer)
{
    timer->timer.stop();
}

bool margen_wtf_timer_is_active(const margen_wtf_timer* timer)
{
    return timer->timer.isActive();
}

void margen_wtf_timer_destroy(margen_wtf_timer* timer)
{
    delete timer;
}

// The current thread's WebCore::ThreadGlobalData, created on first use. `pal` gets the same object as seen
// through PAL (its base class), so a caller can check that both layers share one instance.
uintptr_t margen_wtf_thread_global_data(uintptr_t* pal)
{
    WTF::initialize();
    auto& data = WebCore::threadGlobalDataSingleton();
    if (pal)
        *pal = reinterpret_cast<uintptr_t>(&PAL::threadGlobalDataSingleton());
    return reinterpret_cast<uintptr_t>(&data);
}

// The canonical name of a text encoding label ("latin1" is "windows-1252"), or an empty buffer when the label
// names no encoding WebKit knows.
margen_wtf_bytes margen_wtf_text_encoding_name(const char* label, size_t length)
{
    WTF::initialize();
    PAL::TextEncoding encoding { stringFromUTF8(label, length) };
    if (!encoding.isValid())
        return { nullptr, 0 };
    return copyBytes(byteCast<uint8_t>(encoding.name().span()));
}

// Encode UTF-8 text into the encoding a label names. Unencodable characters become XML character references
// ("&#1758;"). Returns false when the label names no encoding.
bool margen_wtf_text_encode(const char* label, size_t labelLength, const char* utf8, size_t length, margen_wtf_bytes* out)
{
    WTF::initialize();
    PAL::TextEncoding encoding { stringFromUTF8(label, labelLength) };
    if (!encoding.isValid())
        return false;
    auto bytes = encoding.encode(stringFromUTF8(utf8, length), PAL::UnencodableHandling::Entities, PAL::NFCNormalize::No);
    *out = copyBytes(bytes.span());
    return true;
}

// Decode bytes in the encoding a label names into UTF-8. Malformed input decodes to U+FFFD and sets *sawError.
// Returns false when the label names no encoding.
bool margen_wtf_text_decode(const char* label, size_t labelLength, const uint8_t* bytes, size_t length, margen_wtf_bytes* out, bool* sawError)
{
    WTF::initialize();
    PAL::TextEncoding encoding { stringFromUTF8(label, labelLength) };
    if (!encoding.isValid())
        return false;
    bool error = false;
    auto text = encoding.decode(std::span { bytes, length }, false, error);
    if (sawError)
        *sawError = error;
    *out = copyUTF8(text);
    return true;
}

// WebCore's common atom strings ("*", "none", "text/html", ...), created on the main thread.
void margen_wtf_initialize_common_atom_strings(void)
{
    WebCore::initializeCommonAtomStrings();
}

// The value of a common atom string by its name in CommonAtomStrings.h ("star", "textHTMLContentType"), and
// whether it is the atom the current thread's atom table holds for that text. Empty when the name is unknown.
margen_wtf_bytes margen_wtf_common_atom(const char* name, bool* isTableAtom)
{
    const AtomString* atom = nullptr;
#define MARGEN_WTF_FIND_ATOM(atomName, atomValue) \
    if (!std::strcmp(name, #atomName)) \
        atom = &WebCore::atomName##Atom();
    WEBCORE_COMMON_ATOM_STRINGS_FOR_EACH_KEYWORD(MARGEN_WTF_FIND_ATOM)
#undef MARGEN_WTF_FIND_ATOM
    if (!atom)
        return { nullptr, 0 };
    if (isTableAtom)
        *isTableAtom = atom->impl() && atom->impl()->isAtom() && AtomString { atom->string().isolatedCopy() }.impl() == atom->impl();
    return copyUTF8(atom->string());
}

void margen_wtf_bytes_free(margen_wtf_bytes bytes)
{
    std::free(bytes.data);
}

} // extern "C"
