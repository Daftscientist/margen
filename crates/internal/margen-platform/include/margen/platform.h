/*
 * margen/platform.h: everything the Margen engine needs from outside, for the engine's C and C++ code.
 *
 * The engine's native code (WebKit's WTF first) calls these functions instead of the operating system. They are
 * implemented in Rust by the margen-platform crate, which forwards each one to the host the program installed
 * (margen-host-std on Linux, macOS and Windows; margen-host-test with no operating system; or the program's own).
 * The meaning of each function is that of the Rust function of the same name in margen-platform; the notes here
 * are what a C caller needs.
 *
 * Only freestanding C headers are used, so the header works on targets with no operating system.
 *
 * SPDX-License-Identifier: MIT OR Apache-2.0
 */
#ifndef MARGEN_PLATFORM_H
#define MARGEN_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Clocks. */

/* Nanoseconds on a clock that never goes backwards; its origin is the host's. */
uint64_t margen_platform_monotonic_nanos(void);
/* Nanoseconds since 1970-01-01 00:00:00 UTC; can jump when the system time is set. */
int64_t margen_platform_wall_nanos(void);
/* The calling thread has nothing to do for this long: a host with threads sleeps, a test host may move its clock. */
void margen_platform_idle(uint64_t nanos);

/* Random bytes of cryptographic quality. Returns false (and leaves the buffer unspecified) when the host has no
   such source; it never hands out weaker bytes. */
bool margen_platform_fill_random(uint8_t* buffer, size_t length);

/* Memory pages. */

/* A power of two, at most 64 KiB. */
size_t margen_platform_page_size(void);
/* Zeroed pages, `size` rounded up to whole pages, aligned to `alignment` (rounded up to a power of two of at least a
   page). Null when no memory is available. */
void* margen_platform_pages_allocate(size_t size, size_t alignment);
/* Gives back an allocation, with the same size and alignment it was allocated with. */
void margen_platform_pages_release(void* start, size_t size, size_t alignment);
/* The contents of these whole pages are no longer needed: they read as zero afterwards and stay allocated. */
void margen_platform_pages_discard(void* start, size_t size);
/* Changes access to whole pages (of an allocation above, or a page-aligned global such as WTF's configuration page)
   if the host can; false when it cannot (no memory protection). */
bool margen_platform_pages_protect(void* start, size_t size, bool readable, bool writable);

/* The calling thread's stack: from *limit (lowest usable address) up to *origin (where it starts). When the host
   cannot tell, a small range below the caller. */
void margen_platform_current_stack(void** origin, void** limit);

/* Threads. A host may have none: then spawning fails, the thread id is always 1, locks only check that nothing
   waits on itself, and a timed wait lets the time pass with margen_platform_idle. */

bool margen_platform_threads_available(void);
/* Starts a thread running entry(argument). stack_size 0 is the host's default. On success *handle is set. */
bool margen_platform_thread_spawn(void (*entry)(void*), void* argument, size_t stack_size, uint64_t* handle);
/* Waits for a started thread to end. */
bool margen_platform_thread_join(uint64_t handle);
void margen_platform_thread_detach(uint64_t handle);
/* Unique among live threads, never 0; threads the host did not start have one too. */
uint64_t margen_platform_thread_current_id(void);
void margen_platform_thread_yield(void);

/* Thread-local slots. A new slot is null on every thread. When a thread ends, the destructor of each slot whose
   value is not null is called with that value, after the slot is reset to null; values stored again during that
   run the destructors again, up to 4 rounds. */
#define MARGEN_PLATFORM_TLS_INVALID UINT32_MAX
uint32_t margen_platform_tls_create(void (*destructor)(void*));
void margen_platform_tls_delete(uint32_t key);
void* margen_platform_tls_get(uint32_t key);
void margen_platform_tls_set(uint32_t key, void* value);

/* Blocking locks (not reentrant) and condition variables. */
typedef struct MargenMutex MargenMutex;
typedef struct MargenCondvar MargenCondvar;
MargenMutex* margen_platform_mutex_new(void);
void margen_platform_mutex_free(MargenMutex*);
void margen_platform_mutex_lock(MargenMutex*);
bool margen_platform_mutex_try_lock(MargenMutex*);
void margen_platform_mutex_unlock(MargenMutex*);

#define MARGEN_PLATFORM_NO_TIMEOUT UINT64_MAX
MargenCondvar* margen_platform_condvar_new(void);
void margen_platform_condvar_free(MargenCondvar*);
/* Frees the mutex (held by the caller), waits for a notification or for timeout_nanos (MARGEN_PLATFORM_NO_TIMEOUT:
   none), and takes the mutex again. Returns false only when the timeout passed; spurious wake-ups return true. */
bool margen_platform_condvar_wait(MargenCondvar*, MargenMutex*, uint64_t timeout_nanos);
void margen_platform_condvar_notify_one(MargenCondvar*);
void margen_platform_condvar_notify_all(MargenCondvar*);

/* Installed fonts. */
typedef struct MargenFontList MargenFontList;
typedef struct MargenFontData MargenFontData;

enum { MARGEN_FONT_STYLE_NORMAL = 0, MARGEN_FONT_STYLE_ITALIC = 1, MARGEN_FONT_STYLE_OBLIQUE = 2 };

typedef struct MargenFontFace {
    /* UTF-8, not NUL-terminated; valid while the list is. */
    const char* family;
    size_t family_length;
    /* 1 to 1000; 400 is regular, 700 bold. */
    uint16_t weight;
    /* Percent of normal width; 100 is normal. */
    uint16_t stretch;
    /* MARGEN_FONT_STYLE_*. */
    uint8_t style;
    /* The face's index in a collection file; 0 for a single-face file. */
    uint32_t index;
} MargenFontFace;

/* A snapshot of the installed faces (empty when the host offers no fonts). Free with margen_platform_font_list_free. */
MargenFontList* margen_platform_fonts_list(void);
size_t margen_platform_font_list_length(const MargenFontList*);
bool margen_platform_font_list_face(const MargenFontList*, size_t index, MargenFontFace* face);
/* The bytes of the file holding face `index`: *bytes and *length stay valid until the returned object is freed with
   margen_platform_font_data_free. Null if the face cannot be read. */
MargenFontData* margen_platform_font_list_load(const MargenFontList*, size_t index, const uint8_t** bytes, size_t* length);
void margen_platform_font_data_free(MargenFontData*);
void margen_platform_font_list_free(MargenFontList*);

/* Files a document may name. Paths are UTF-8 and need no terminator. A host without files answers as if every file
   were missing. */

enum { MARGEN_FILE_KIND_REGULAR = 0, MARGEN_FILE_KIND_DIRECTORY = 1, MARGEN_FILE_KIND_SYMBOLIC_LINK = 2 };

typedef struct MargenFileInfo {
    uint64_t size;
    /* Nanoseconds since 1970-01-01 00:00:00 UTC; meaningful when has_modified_nanos. */
    int64_t modified_nanos;
    /* Tells the file from others on its volume; meaningful when has_id. */
    uint64_t id;
    /* The volume that holds the file; meaningful when has_volume. */
    uint64_t volume;
    /* MARGEN_FILE_KIND_*. */
    uint8_t kind;
    bool has_modified_nanos;
    bool has_id;
    bool has_volume;
} MargenFileInfo;

/* False when there is no such file. */
bool margen_platform_file_info(const char* path, size_t path_length, bool follow_links, MargenFileInfo* info);
/* Reads a whole file: calls receive once with its bytes, which are valid during the call. False (without a call)
   when the file cannot be read. */
bool margen_platform_file_read(const char* path, size_t path_length, void (*receive)(void* context, const uint8_t* bytes, size_t length), void* context);
/* Removes a file, not a directory. */
bool margen_platform_file_remove(const char* path, size_t path_length);
/* Calls receive with the name (UTF-8, valid during the call) and MARGEN_FILE_KIND_* of each entry of a directory.
   False when the directory cannot be read. */
bool margen_platform_directory_list(const char* path, size_t path_length, void (*receive)(void* context, const char* name, size_t name_length, uint8_t kind), void* context);

/* The machine and the process. */

/* Seconds to add to UTC to get local time at unix_seconds (since 1970-01-01 00:00:00 UTC), daylight saving included;
   0 when the host does not know the time zone. *daylight_saving is set to whether daylight saving is in force. */
int32_t margen_platform_local_time_offset(int64_t unix_seconds, bool* daylight_saving);
/* The machine's memory and what this process occupies of it, in bytes. False when the host cannot tell. */
bool margen_platform_memory_status(uint64_t* total, uint64_t* used_by_process);
/* How many threads can usefully run at once; at least 1. */
size_t margen_platform_processor_count(void);
/* The number of this process, for messages. */
uint32_t margen_platform_process_id(void);

#ifdef __cplusplus
}
#endif

#endif /* MARGEN_PLATFORM_H */
