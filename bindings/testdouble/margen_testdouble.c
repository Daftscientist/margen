/*
 * TEST DOUBLE. Not shipped.
 *
 * A tiny, fake implementation of a subset of the Margen C ABI (see include/margen/dom.h), written only so that the
 * language packages in bindings/ can be tested before, and without, the real library. It follows the rules of
 * docs/BINDINGS.md that the language layers depend on:
 *
 *   - every handle you are given is a new reference, handles you pass in are borrowed (section 2);
 *   - strings are UTF-8 with a length, owned strings end in NUL and are freed with margen_string_free (section 3);
 *   - failing calls return a status and set the per-thread last error (section 9);
 *   - callbacks run synchronously on the calling thread, and user data is freed once (section 8);
 *   - margen_release_later queues a release from any thread, margen_drain_release_queue runs it (section 18);
 *   - the signatures are the real library's for every function it has (crates/margen/include/margen/margen.h), and the
 *     counters have the real library's names too (margen_testing_*), so one language test runs against either.
 *
 * It is not a DOM: there is no parser, no style, no tree invariants beyond "a node has one parent".
 * SPDX-License-Identifier: MIT OR Apache-2.0
 */

#define _POSIX_C_SOURCE 200809L
#define MARGEN_BUILDING 1

#include <margen/dom.h>
#include <margen/testdouble.h>
#include <margen/window.h>

#include <pthread.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------------------------------------------------------
 * Bookkeeping that the tests look at
 * ---------------------------------------------------------------------------------------------------------------- */

static atomic_int g_live_objects;
static atomic_int g_live_strings;
static atomic_int g_wrong_thread_calls;
static pthread_t g_document_thread;
static atomic_int g_document_thread_set;

static int on_document_thread(void)
{
    int expected = 0;
    if (atomic_compare_exchange_strong(&g_document_thread_set, &expected, 1))
        g_document_thread = pthread_self();
    return pthread_equal(g_document_thread, pthread_self());
}

/* Any thread may call any function (docs/BINDINGS.md, section 18). The real library hands a call from another thread to
 * its document thread, which runs one call at a time; the double has no thread of its own, so it gets the same
 * observable behaviour by letting one thread at a time into the API: a recursive lock that every API function takes
 * first and gives back when it returns. A callback runs on the calling thread, inside the call, and may call the API
 * again (that is why the lock is recursive). Called first thing in every API function except release_later. */
static pthread_mutex_t g_api_lock;
static pthread_once_t g_api_lock_once = PTHREAD_ONCE_INIT;

static void make_api_lock(void)
{
    pthread_mutexattr_t attributes;
    pthread_mutexattr_init(&attributes);
    pthread_mutexattr_settype(&attributes, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&g_api_lock, &attributes);
    pthread_mutexattr_destroy(&attributes);
}

typedef struct api_guard { int unused; } api_guard;

static api_guard api_lock(void)
{
    pthread_once(&g_api_lock_once, make_api_lock);
    pthread_mutex_lock(&g_api_lock);
    return (api_guard) { 0 };
}

static void api_unlock(api_guard* guard)
{
    (void)guard;
    pthread_mutex_unlock(&g_api_lock);
}

#define check_thread() api_guard api_guard_ __attribute__((cleanup(api_unlock), unused)) = api_lock()

int32_t margen_testdouble_live_objects(void) { return atomic_load(&g_live_objects); }
int32_t margen_testdouble_live_strings(void) { return atomic_load(&g_live_strings); }
int32_t margen_testdouble_wrong_thread_calls(void) { return atomic_load(&g_wrong_thread_calls); }
int32_t margen_testdouble_on_document_thread(void) { return on_document_thread(); }

void margen_testing_enable(void) { }
int32_t margen_testing_live_objects(void) { return atomic_load(&g_live_objects); }
int32_t margen_testing_live_strings(void) { return atomic_load(&g_live_strings); }
int32_t margen_testing_wrong_thread_calls(void) { return atomic_load(&g_wrong_thread_calls); }
/* The double has no engine thread, so nothing is handed over and no callback is delivered to a waiting caller. */
int32_t margen_testing_handed_over_calls(void) { return 0; }
int32_t margen_testing_callbacks_on_caller(void) { return 0; }

bool margen_init(void) { return true; }
bool margen_init_document_thread(void) { return on_document_thread(); }
bool margen_is_document_thread(void) { return on_document_thread(); }

/* Jobs run on a thread of their own, as the real library's run on its engine thread, so that a test can tell the two
 * apart. The API lock is taken by the job's own calls, not held for the whole job. */
typedef struct posted_job { margen_job_fn job; void* context; } posted_job;

static void* run_posted_job(void* argument)
{
    posted_job* posted = argument;
    posted->job(posted->context);
    free(posted);
    return NULL;
}

bool margen_run_on_document_thread(margen_job_fn job, void* context)
{
    posted_job* posted = malloc(sizeof *posted);
    pthread_t thread;
    posted->job = job;
    posted->context = context;
    if (pthread_create(&thread, NULL, run_posted_job, posted)) {
        free(posted);
        return false;
    }
    pthread_join(thread, NULL);
    return true;
}

bool margen_post_to_document_thread(margen_job_fn job, void* context)
{
    posted_job* posted = malloc(sizeof *posted);
    pthread_t thread;
    posted->job = job;
    posted->context = context;
    if (pthread_create(&thread, NULL, run_posted_job, posted)) {
        free(posted);
        return false;
    }
    pthread_detach(thread);
    return true;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Strings and errors
 * ---------------------------------------------------------------------------------------------------------------- */

/* The length of the string most recently returned by value on this thread (margen_last_string_length). */
static __thread size_t t_last_string_length;

uint32_t margen_abi_version(void) { return MARGEN_ABI_VERSION; }

size_t margen_last_string_length(void) { return t_last_string_length; }

static margen_string make_string(const char* data, size_t len)
{
    margen_string s = { NULL, 0 };
    t_last_string_length = 0;
    if (!data)
        return s;
    t_last_string_length = len;
    s.data = malloc(len + 1);
    memcpy(s.data, data, len);
    s.data[len] = 0;
    s.len = len;
    atomic_fetch_add(&g_live_strings, 1);
    return s;
}

static margen_string make_cstring(const char* data) { return make_string(data, data ? strlen(data) : 0); }

void margen_string_free(margen_string s)
{
    if (!s.data)
        return;
    free(s.data);
    atomic_fetch_sub(&g_live_strings, 1);
}

void margen_string_copy_and_free(margen_string s, char* destination)
{
    if (s.data && s.len && destination)
        memcpy(destination, s.data, s.len);
    margen_string_free(s);
}

void margen_string_array_free(margen_string_array a)
{
    for (size_t i = 0; i < a.len; i++)
        margen_string_free(a.items[i]);
    free(a.items);
}

static char* dup_str(margen_str s)
{
    char* copy = malloc(s.len + 1);
    if (s.len)
        memcpy(copy, s.data, s.len);
    copy[s.len] = 0;
    return copy;
}

static __thread margen_status t_error_code;
static __thread char t_error_message[160];

static const struct { margen_status code; const char* name; } k_error_names[] = {
    { MARGEN_INDEX_SIZE_ERR, "IndexSizeError" },
    { MARGEN_HIERARCHY_REQUEST_ERR, "HierarchyRequestError" },
    { MARGEN_WRONG_DOCUMENT_ERR, "WrongDocumentError" },
    { MARGEN_INVALID_CHARACTER_ERR, "InvalidCharacterError" },
    { MARGEN_NO_MODIFICATION_ALLOWED_ERR, "NoModificationAllowedError" },
    { MARGEN_NOT_FOUND_ERR, "NotFoundError" },
    { MARGEN_NOT_SUPPORTED_ERR, "NotSupportedError" },
    { MARGEN_INUSE_ATTRIBUTE_ERR, "InUseAttributeError" },
    { MARGEN_INVALID_STATE_ERR, "InvalidStateError" },
    { MARGEN_SYNTAX_ERR, "SyntaxError" },
    { MARGEN_INVALID_MODIFICATION_ERR, "InvalidModificationError" },
    { MARGEN_NAMESPACE_ERR, "NamespaceError" },
    { MARGEN_INVALID_ACCESS_ERR, "InvalidAccessError" },
    { MARGEN_TYPE_MISMATCH_ERR, "TypeMismatchError" },
    { MARGEN_SECURITY_ERR, "SecurityError" },
    { MARGEN_NETWORK_ERR, "NetworkError" },
    { MARGEN_ABORT_ERR, "AbortError" },
    { MARGEN_URL_MISMATCH_ERR, "URLMismatchError" },
    { MARGEN_QUOTA_EXCEEDED_ERR, "QuotaExceededError" },
    { MARGEN_TIMEOUT_ERR, "TimeoutError" },
    { MARGEN_INVALID_NODE_TYPE_ERR, "InvalidNodeTypeError" },
    { MARGEN_DATA_CLONE_ERR, "DataCloneError" },
    { MARGEN_ENCODING_ERROR, "EncodingError" },
    { MARGEN_NOT_ALLOWED_ERROR, "NotAllowedError" },
    { MARGEN_TYPE_ERROR, "TypeError" },
    { MARGEN_RANGE_ERROR, "RangeError" },
    { MARGEN_OUT_OF_MEMORY_ERROR, "OutOfMemoryError" },
};

static margen_status fail(margen_status code, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(t_error_message, sizeof t_error_message, format, args);
    va_end(args);
    t_error_code = code;
    return code;
}

margen_status margen_last_error_code(void) { return t_error_code; }

margen_string margen_last_error_name(void)
{
    for (size_t i = 0; i < sizeof k_error_names / sizeof k_error_names[0]; i++) {
        if (k_error_names[i].code == t_error_code)
            return make_cstring(k_error_names[i].name);
    }
    return make_cstring("");
}

margen_string margen_last_error_message(void) { return make_cstring(t_error_message); }

margen_status margen_set_last_error(margen_status status, margen_str message)
{
    return fail(status, "%.*s", (int)message.len, message.data ? message.data : "");
}

/* ------------------------------------------------------------------------------------------------------------------
 * Objects
 * ---------------------------------------------------------------------------------------------------------------- */

typedef enum { KIND_DOCUMENT, KIND_ELEMENT, KIND_EVENT, KIND_LISTENER, KIND_TOKEN_LIST, KIND_WINDOW_TARGET } kind_t;

typedef struct obj obj;

typedef struct listener_entry {
    char* type;
    obj* listener;     /* owns one reference */
    bool capture;
    bool once;
} listener_entry;

typedef struct attribute {
    char* name;
    char* value;       /* NUL terminated for the C code below, but length is what counts: values may contain NUL */
    size_t value_len;
} attribute;

struct obj {
    int refcount;
    kind_t kind;

    /* EventTarget (documents and elements) */
    listener_entry* listeners;
    size_t listener_count;

    /* Node: the parent owns one reference to each child; the child's pointer to the parent is weak. */
    obj* parent;
    obj** children;
    size_t child_count;

    /* Element */
    char* local_name;
    attribute* attributes;
    size_t attribute_count;

    /* Event */
    char* event_type;
    bool bubbles;
    obj* current_target;   /* weak, set only while dispatching */

    /* EventListener */
    margen_event_listener_handle_event_fn handle_event;
    void* user_data;
    void (*free_user_data)(void*);

    /* DOMTokenList: a live view of the owner's class attribute */
    obj* owner;            /* owns one reference */
};

static obj* new_obj(kind_t kind)
{
    obj* o = calloc(1, sizeof(obj));
    o->refcount = 1;
    o->kind = kind;
    atomic_fetch_add(&g_live_objects, 1);
    return o;
}

static void release_obj(obj* o);

static obj* retain_obj(obj* o)
{
    check_thread();
    if (o)
        o->refcount++;
    return o;
}

static void destroy_obj(obj* o)
{
    for (size_t i = 0; i < o->listener_count; i++) {
        free(o->listeners[i].type);
        release_obj(o->listeners[i].listener);
    }
    free(o->listeners);
    for (size_t i = 0; i < o->child_count; i++) {
        o->children[i]->parent = NULL;
        release_obj(o->children[i]);
    }
    free(o->children);
    free(o->local_name);
    for (size_t i = 0; i < o->attribute_count; i++) {
        free(o->attributes[i].name);
        free(o->attributes[i].value);
    }
    free(o->attributes);
    free(o->event_type);
    if (o->kind == KIND_LISTENER && o->free_user_data)
        o->free_user_data(o->user_data);
    if (o->owner)
        release_obj(o->owner);
    free(o);
    atomic_fetch_sub(&g_live_objects, 1);
}

static void release_obj(obj* o)
{
    if (o && --o->refcount == 0)
        destroy_obj(o);
}

#define DEFINE_RETAIN_RELEASE(name, type) \
    type* margen_##name##_retain(type* self) { return (type*)retain_obj((obj*)self); } \
    void margen_##name##_release(type* self) { check_thread(); release_obj((obj*)self); }
DEFINE_RETAIN_RELEASE(event_target, margen_event_target)
DEFINE_RETAIN_RELEASE(node, margen_node)
DEFINE_RETAIN_RELEASE(element, margen_element)
DEFINE_RETAIN_RELEASE(document, margen_document)
DEFINE_RETAIN_RELEASE(event, margen_event)
DEFINE_RETAIN_RELEASE(event_listener, margen_event_listener)
DEFINE_RETAIN_RELEASE(dom_token_list, margen_dom_token_list)

static bool is_node(const obj* o) { return o->kind == KIND_DOCUMENT || o->kind == KIND_ELEMENT; }

margen_node* margen_node_downcast(margen_event_target* object)
{
    check_thread();
    return is_node((obj*)object) ? (margen_node*)object : NULL;
}

margen_element* margen_element_downcast(margen_event_target* object)
{
    check_thread();
    return ((obj*)object)->kind == KIND_ELEMENT ? (margen_element*)object : NULL;
}

margen_document* margen_document_downcast(margen_event_target* object)
{
    check_thread();
    return ((obj*)object)->kind == KIND_DOCUMENT ? (margen_document*)object : NULL;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Release queue (section 18)
 * ---------------------------------------------------------------------------------------------------------------- */

typedef struct pending_release {
    void* handle;
    void (*release)(void*);
} pending_release;

static pthread_mutex_t g_queue_lock = PTHREAD_MUTEX_INITIALIZER;
static pending_release* g_queue;
static size_t g_queue_count, g_queue_capacity;

void margen_release_later(void* handle, void (*release)(void* handle))
{
    pthread_mutex_lock(&g_queue_lock);
    if (g_queue_count == g_queue_capacity) {
        g_queue_capacity = g_queue_capacity ? g_queue_capacity * 2 : 16;
        g_queue = realloc(g_queue, g_queue_capacity * sizeof *g_queue);
    }
    g_queue[g_queue_count++] = (pending_release) { handle, release };
    pthread_mutex_unlock(&g_queue_lock);
}

size_t margen_drain_release_queue(void)
{
    check_thread();
    pthread_mutex_lock(&g_queue_lock);
    pending_release* batch = g_queue;
    size_t count = g_queue_count;
    g_queue = NULL;
    g_queue_count = g_queue_capacity = 0;
    pthread_mutex_unlock(&g_queue_lock);
    for (size_t i = 0; i < count; i++)
        batch[i].release(batch[i].handle);
    free(batch);
    return count;
}

int32_t margen_testdouble_pending_releases(void)
{
    pthread_mutex_lock(&g_queue_lock);
    int32_t count = (int32_t)g_queue_count;
    pthread_mutex_unlock(&g_queue_lock);
    return count;
}

int32_t margen_testing_pending_releases(void) { return margen_testdouble_pending_releases(); }

/* ------------------------------------------------------------------------------------------------------------------
 * Dictionaries
 * ---------------------------------------------------------------------------------------------------------------- */

void margen_element_creation_options_default(margen_element_creation_options* out)
{
    memset(out, 0, sizeof *out);
    out->struct_size = sizeof *out;
}

void margen_event_init_default(margen_event_init* out)
{
    memset(out, 0, sizeof *out);
    out->struct_size = sizeof *out;
}

void margen_add_event_listener_options_default(margen_add_event_listener_options* out)
{
    memset(out, 0, sizeof *out);
    out->struct_size = sizeof *out;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Event listeners and dispatch
 * ---------------------------------------------------------------------------------------------------------------- */

margen_event_listener* margen_event_listener_new(margen_event_listener_handle_event_fn handle_event, void* user_data,
                                                 void (*free_user_data)(void* user_data))
{
    check_thread();
    obj* o = new_obj(KIND_LISTENER);
    o->handle_event = handle_event;
    o->user_data = user_data;
    o->free_user_data = free_user_data;
    return (margen_event_listener*)o;
}

margen_status margen_event_target_add_event_listener(margen_event_target* self, margen_str type,
                                                     margen_event_listener* listener,
                                                     const margen_add_event_listener_options_or_bool* options)
{
    check_thread();
    obj* target = (obj*)self;
    bool capture = false, once = false;
    if (options) {
        switch (options->tag) {
        case MARGEN_ADD_EVENT_LISTENER_OPTIONS_OR_BOOL_BOOL:
            capture = options->value.bool_value;
            break;
        case MARGEN_ADD_EVENT_LISTENER_OPTIONS_OR_BOOL_ADD_EVENT_LISTENER_OPTIONS:
            if (!options->value.add_event_listener_options)
                return fail(MARGEN_TYPE_ERROR, "The options dictionary is missing.");
            capture = options->value.add_event_listener_options->capture;
            once = options->value.add_event_listener_options->once;
            break;
        default:
            return fail(MARGEN_TYPE_ERROR, "Unknown union tag %d.", (int)options->tag);
        }
    }
    if (!listener)
        return MARGEN_OK;   /* a null listener is ignored, as in the web platform */
    for (size_t i = 0; i < target->listener_count; i++) {
        listener_entry* e = &target->listeners[i];
        if (e->listener == (obj*)listener && e->capture == capture && strlen(e->type) == type.len
            && !memcmp(e->type, type.data, type.len))
            return MARGEN_OK;   /* adding twice has no effect */
    }
    target->listeners = realloc(target->listeners, (target->listener_count + 1) * sizeof(listener_entry));
    target->listeners[target->listener_count++] = (listener_entry) { dup_str(type), retain_obj((obj*)listener), capture, once };
    return MARGEN_OK;
}

margen_status margen_event_target_dispatch_event(margen_event_target* self, margen_event* event, bool* result)
{
    check_thread();
    obj* target = (obj*)self;
    obj* ev = (obj*)event;

    /* Work on a snapshot: a listener may add or remove listeners. */
    size_t count = target->listener_count;
    listener_entry* snapshot = malloc((count ? count : 1) * sizeof(listener_entry));
    size_t used = 0;
    for (size_t i = 0; i < count; i++) {
        listener_entry* e = &target->listeners[i];
        if (strcmp(e->type, ev->event_type) != 0)
            continue;
        snapshot[used] = *e;
        snapshot[used].type = NULL;
        retain_obj(e->listener);
        used++;
        if (e->once) {
            /* Remove before calling, so a re-entrant dispatch does not call it again. */
            free(e->type);
            release_obj(e->listener);
            memmove(e, e + 1, (target->listener_count - i - 1) * sizeof(listener_entry));
            target->listener_count--;
            count--;
            i--;
        }
    }

    ev->current_target = target;
    for (size_t i = 0; i < used; i++) {
        obj* l = snapshot[i].listener;
        if (l->handle_event)
            l->handle_event(l->user_data, (margen_event*)ev);
        release_obj(l);
    }
    ev->current_target = NULL;
    free(snapshot);
    *result = true;
    return MARGEN_OK;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Event
 * ---------------------------------------------------------------------------------------------------------------- */

margen_status margen_event_new(margen_str type, const margen_event_init* init, margen_event** result)
{
    check_thread();
    obj* o = new_obj(KIND_EVENT);
    o->event_type = dup_str(type);
    /* Only read members inside the caller's struct_size (section 19). */
    if (init && init->struct_size >= offsetof(margen_event_init, bubbles) + sizeof(bool))
        o->bubbles = init->bubbles;
    *result = (margen_event*)o;
    return MARGEN_OK;
}

margen_string margen_event_type(margen_event* self)
{
    check_thread();
    return make_cstring(((obj*)self)->event_type);
}

bool margen_event_bubbles(margen_event* self)
{
    check_thread();
    return ((obj*)self)->bubbles;
}

margen_event_target* margen_event_current_target(margen_event* self)
{
    check_thread();
    obj* target = ((obj*)self)->current_target;
    return target ? (margen_event_target*)retain_obj(target) : NULL;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Document, Node, Element
 * ---------------------------------------------------------------------------------------------------------------- */

margen_status margen_document_new(margen_document* document, margen_document** result)
{
    check_thread();
    (void)document;   /* the engine needs it (the document the constructor runs in); the test double does not */
    *result = (margen_document*)new_obj(KIND_DOCUMENT);
    return MARGEN_OK;
}

static bool valid_name(margen_str name)
{
    if (name.len == 0)
        return false;
    for (size_t i = 0; i < name.len; i++) {
        unsigned char c = (unsigned char)name.data[i];
        bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == ':' || c >= 0x80;
        bool other = (c >= '0' && c <= '9') || c == '-' || c == '.';
        if (!(letter || (i > 0 && other)))
            return false;
    }
    return true;
}

static char* lowercase_copy(margen_str s)
{
    char* copy = dup_str(s);
    for (char* p = copy; *p; p++)
        if (*p >= 'A' && *p <= 'Z')
            *p += 'a' - 'A';
    return copy;
}

margen_status margen_document_create_element(margen_document* self, margen_str local_name,
                                             const margen_string_or_element_creation_options* options, margen_element** result)
{
    check_thread();
    (void)self;
    if (options && options->tag != MARGEN_STRING_OR_ELEMENT_CREATION_OPTIONS_STRING
        && options->tag != MARGEN_STRING_OR_ELEMENT_CREATION_OPTIONS_ELEMENT_CREATION_OPTIONS)
        return fail(MARGEN_TYPE_ERROR, "Unknown union tag %d.", (int)options->tag);
    if (!valid_name(local_name))
        return fail(MARGEN_INVALID_CHARACTER_ERR, "The string contains invalid characters.");
    obj* o = new_obj(KIND_ELEMENT);
    o->local_name = lowercase_copy(local_name);
    *result = (margen_element*)o;
    return MARGEN_OK;
}

margen_string margen_node_node_name(margen_node* self)
{
    check_thread();
    obj* o = (obj*)self;
    if (o->kind == KIND_DOCUMENT)
        return make_cstring("#document");
    margen_string name = make_cstring(o->local_name);
    for (size_t i = 0; i < name.len; i++)
        if (name.data[i] >= 'a' && name.data[i] <= 'z')
            name.data[i] -= 'a' - 'A';
    return name;
}

margen_node* margen_node_first_child(margen_node* self)
{
    check_thread();
    obj* o = (obj*)self;
    return o->child_count ? (margen_node*)retain_obj(o->children[0]) : NULL;
}

margen_status margen_node_has_child_nodes(margen_node* self, bool* result)
{
    check_thread();
    *result = ((obj*)self)->child_count > 0;
    return MARGEN_OK;
}

static void detach(obj* child)
{
    obj* parent = child->parent;
    if (!parent)
        return;
    for (size_t i = 0; i < parent->child_count; i++) {
        if (parent->children[i] == child) {
            memmove(&parent->children[i], &parent->children[i + 1], (parent->child_count - i - 1) * sizeof(obj*));
            parent->child_count--;
            break;
        }
    }
    child->parent = NULL;
    release_obj(child);   /* the reference the parent held */
}

margen_status margen_node_append_child(margen_node* self, margen_node* node, margen_node** result)
{
    check_thread();
    obj* parent = (obj*)self;
    obj* child = (obj*)node;
    if (parent->kind != KIND_DOCUMENT && parent->kind != KIND_ELEMENT)
        return fail(MARGEN_HIERARCHY_REQUEST_ERR, "This node type cannot have children.");
    if (child->kind == KIND_DOCUMENT)
        return fail(MARGEN_HIERARCHY_REQUEST_ERR, "A document cannot be inserted into a node.");
    for (obj* ancestor = parent; ancestor; ancestor = ancestor->parent) {
        if (ancestor == child)
            return fail(MARGEN_HIERARCHY_REQUEST_ERR, "The new child element contains the parent.");
    }
    /* A document has one element child at most, as on the web (also when it is the element being appended again). */
    if (parent->kind == KIND_DOCUMENT && child->kind == KIND_ELEMENT) {
        for (size_t i = 0; i < parent->child_count; i++) {
            if (parent->children[i]->kind == KIND_ELEMENT)
                return fail(MARGEN_HIERARCHY_REQUEST_ERR, "The operation would yield an incorrect node tree.");
        }
    }
    retain_obj(child);   /* the parent's reference; taken first so detaching cannot free the child */
    detach(child);
    parent->children = realloc(parent->children, (parent->child_count + 1) * sizeof(obj*));
    parent->children[parent->child_count++] = child;
    child->parent = parent;
    *result = (margen_node*)retain_obj(child);   /* the caller's new reference */
    return MARGEN_OK;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Attributes and DOMTokenList
 * ---------------------------------------------------------------------------------------------------------------- */

static attribute* find_attribute(obj* element, const char* name)
{
    for (size_t i = 0; i < element->attribute_count; i++)
        if (!strcmp(element->attributes[i].name, name))
            return &element->attributes[i];
    return NULL;
}

static char* copy_bytes(const char* data, size_t len)
{
    char* copy = malloc(len + 1);
    if (len)
        memcpy(copy, data, len);
    copy[len] = 0;
    return copy;
}

static void put_attribute(obj* element, const char* name, const char* value, size_t value_len)
{
    attribute* a = find_attribute(element, name);
    if (a) {
        free(a->value);
        a->value = copy_bytes(value, value_len);
        a->value_len = value_len;
        return;
    }
    element->attributes = realloc(element->attributes, (element->attribute_count + 1) * sizeof(attribute));
    element->attributes[element->attribute_count++] = (attribute) { strdup(name), copy_bytes(value, value_len), value_len };
}

margen_string margen_element_tag_name(margen_element* self)
{
    return margen_node_node_name((margen_node*)self);
}

margen_string margen_element_id(margen_element* self)
{
    check_thread();
    attribute* a = find_attribute((obj*)self, "id");
    return a ? make_string(a->value, a->value_len) : make_string("", 0);
}

margen_status margen_element_set_id(margen_element* self, margen_str value)
{
    check_thread();
    put_attribute((obj*)self, "id", value.data, value.len);
    return MARGEN_OK;
}

margen_status margen_element_get_attribute(margen_element* self, margen_str name, margen_string* result)
{
    check_thread();
    /* A name with a NUL in it is no attribute's name: compare the whole length, not up to the first NUL. */
    attribute* a = NULL;
    if (!name.len || !memchr(name.data, 0, name.len)) {
        char* lower = lowercase_copy(name);
        a = find_attribute((obj*)self, lower);
        free(lower);
    }
    *result = a ? make_string(a->value, a->value_len) : (margen_string) { NULL, 0 };
    return MARGEN_OK;
}

margen_status margen_element_set_attribute(margen_element* self, margen_str name, margen_str value)
{
    check_thread();
    if (!valid_name(name))
        return fail(MARGEN_INVALID_CHARACTER_ERR, "The string contains invalid characters.");
    char* lower = lowercase_copy(name);
    put_attribute((obj*)self, lower, value.data, value.len);
    free(lower);
    return MARGEN_OK;
}

margen_dom_token_list* margen_element_class_list(margen_element* self)
{
    check_thread();
    obj* list = new_obj(KIND_TOKEN_LIST);
    list->owner = retain_obj((obj*)self);
    return (margen_dom_token_list*)list;
}

static const char* class_value(obj* list)
{
    attribute* a = find_attribute(list->owner, "class");
    return a ? a->value : "";
}

uint32_t margen_dom_token_list_length(margen_dom_token_list* self)
{
    check_thread();
    uint32_t count = 0;
    bool in_token = false;
    for (const char* p = class_value((obj*)self); *p; p++) {
        bool space = *p == ' ';
        if (!space && !in_token)
            count++;
        in_token = !space;
    }
    return count;
}

margen_string margen_dom_token_list_value(margen_dom_token_list* self)
{
    check_thread();
    return make_cstring(class_value((obj*)self));
}

static bool has_token(const char* list, const char* token, size_t len)
{
    const char* p = list;
    while (*p) {
        while (*p == ' ')
            p++;
        const char* start = p;
        while (*p && *p != ' ')
            p++;
        if ((size_t)(p - start) == len && !memcmp(start, token, len))
            return true;
    }
    return false;
}

margen_status margen_dom_token_list_add(margen_dom_token_list* self, margen_str_slice tokens)
{
    check_thread();
    obj* list = (obj*)self;
    /* Validate every token first: the call changes nothing when it fails, as in the DOM Standard. */
    for (size_t i = 0; i < tokens.len; i++) {
        if (tokens.items[i].len == 0)
            return fail(MARGEN_SYNTAX_ERR, "The token provided must not be empty.");
        for (size_t j = 0; j < tokens.items[i].len; j++)
            if (tokens.items[i].data[j] == ' ' || tokens.items[i].data[j] == '\t' || tokens.items[i].data[j] == '\n')
                return fail(MARGEN_INVALID_CHARACTER_ERR, "The token provided contains HTML space characters.");
    }
    char* value = strdup(class_value(list));
    for (size_t i = 0; i < tokens.len; i++) {
        margen_str t = tokens.items[i];
        if (has_token(value, t.data, t.len))
            continue;
        size_t old = strlen(value);
        value = realloc(value, old + t.len + 2);
        if (old)
            value[old++] = ' ';
        memcpy(value + old, t.data, t.len);
        value[old + t.len] = 0;
    }
    put_attribute(list->owner, "class", value, strlen(value));
    free(value);
    return MARGEN_OK;
}

/* ------------------------------------------------------------------------------------------------------------------
 * Window (margen/window.h): an empty document and the settings it was given
 * ---------------------------------------------------------------------------------------------------------------- */

struct margen_window {
    int refcount;
    obj* document;      /* owns one reference */
    obj* event_target;  /* owns one reference; NULL until it is asked for */
    uint32_t width;
    uint32_t height;
    double device_pixel_ratio;
    bool style;
};

void margen_window_init_default(margen_window_init* out)
{
    memset(out, 0, sizeof *out);
    out->struct_size = sizeof *out;
    out->width = 1280;
    out->height = 720;
    out->device_pixel_ratio = 1;
    out->load_cors = true;
    out->load_csp = true;
}

margen_status margen_window_new(const margen_window_init* init, margen_window** result)
{
    if (!margen_init())
        return fail(MARGEN_INVALID_STATE_ERR, "Windows belong to the document thread.");
    margen_window_init values;
    margen_window_init_default(&values);
    if (init) {
        if (init->struct_size < sizeof(size_t))
            return fail(MARGEN_TYPE_ERROR, "margen_window_init.struct_size is not set.");
        memcpy(&values, init, init->struct_size < sizeof values ? init->struct_size : sizeof values);
    }
    if (values.html.data)
        return fail(MARGEN_NOT_SUPPORTED_ERR, "The test double has no HTML parser: leave html out.");
    bool style = false;
    for (size_t i = 0; i < values.engine_count; i++) {
        if (values.engines[i] == MARGEN_ENGINE_STYLE)
            style = true;
        else if (values.engines[i] == MARGEN_ENGINE_LAYOUT)
            return fail(MARGEN_NOT_SUPPORTED_ERR, "The test double has no layout engine: leave Layout out.");
        else if (values.engines[i] == MARGEN_ENGINE_ANIMATIONS)
            return fail(MARGEN_NOT_SUPPORTED_ERR, "The test double has no animations: leave Animations out.");
        else if (values.engines[i] == MARGEN_ENGINE_LOAD)
            return fail(MARGEN_NOT_SUPPORTED_ERR, "The test double has no loader: leave Load out.");
        else
            return fail(MARGEN_TYPE_ERROR, "engines holds a value that is not a margen_engine.");
    }
    if (!values.width || !values.height)
        return fail(MARGEN_RANGE_ERROR, "width and height must be at least one CSS pixel.");
    margen_window* window = calloc(1, sizeof *window);
    window->refcount = 1;
    window->document = new_obj(KIND_DOCUMENT);
    window->width = values.width;
    window->height = values.height;
    window->device_pixel_ratio = values.device_pixel_ratio;
    window->style = style;
    *result = window;
    return MARGEN_OK;
}

margen_window* margen_window_retain(margen_window* self)
{
    check_thread();
    self->refcount++;
    return self;
}

void margen_window_release(margen_window* self)
{
    check_thread();
    if (self && --self->refcount == 0) {
        release_obj(self->document);
        if (self->event_target)
            release_obj(self->event_target);
        free(self);
    }
}

static void release_window(void* handle) { margen_window_release(handle); }

void margen_window_release_later(margen_window* self) { margen_release_later(self, release_window); }

margen_document* margen_window_document(margen_window* self)
{
    check_thread();
    return (margen_document*)retain_obj(self->document);
}

uint32_t margen_window_inner_width(margen_window* self) { check_thread(); return self->width; }
uint32_t margen_window_inner_height(margen_window* self) { check_thread(); return self->height; }
double margen_window_device_pixel_ratio(margen_window* self) { check_thread(); return self->device_pixel_ratio; }
bool margen_window_has_engine(margen_window* self, margen_engine engine) { check_thread(); return engine == MARGEN_ENGINE_STYLE && self->style; }

margen_status margen_window_loaded(margen_window* self)
{
    (void)self;
    return MARGEN_OK;
}

margen_status margen_window_poll_loaded(margen_window* self, bool* loaded)
{
    (void)self;
    *loaded = true;
    return MARGEN_OK;
}

margen_event_target* margen_window_event_target(margen_window* self)
{
    check_thread();
    if (!self->event_target)
        self->event_target = new_obj(KIND_WINDOW_TARGET);
    return (margen_event_target*)retain_obj(self->event_target);
}
