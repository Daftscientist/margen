// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Margen contributors
//
// margen._native: the members of the web's interfaces that Python calls most, as compiled functions.
//
// The package works without this module: web.py calls the engine through ctypes, for every member. Where this module was
// built, it replaces the members whose arguments and results are plain values (strings, numbers, booleans, objects of the
// engine) with functions that do the same work without ctypes. members.h, written by margen-bindgen from the same
// definitions as web.py, lists them; this file is the hand-written part that they use.
//
// The rule that keeps the two alike: a function here handles only the plain case. For anything else (a keyword argument, a
// wrong type or number of arguments, an options dictionary, a string that is not valid Unicode) it calls the function of
// web.py that it replaced, with the same arguments, so conversions and error messages are written once, in Python.
//
// The module also owns the objects that stand for the engine's (class Handle) and the table that gives one object of the
// engine one Python object. `_runtime.py` describes the rules; it has the same class in Python for when this module is absent.
//
// Threads. All state here is guarded by the interpreter lock, so the module is not for the free-threaded build, which uses
// ctypes. The lock is released around every call that waits for the engine's thread: another thread may be running Python
// code there (Window.batch) or a listener. On the engine's own thread nothing waits, and a call that does little keeps it.
//
// It uses only Python's stable ABI (3.10 and later), so one build serves every version of CPython.

#define Py_LIMITED_API 0x030A0000
#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <margen/margen.h>

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#define THREAD_LOCAL __declspec(thread)
static void *address_of(void *library, const char *name) { return (void *)GetProcAddress((HMODULE)library, name); }
#else
#include <dlfcn.h>
#define THREAD_LOCAL __thread
static void *address_of(void *library, const char *name) { return dlsym(library, name); }
#endif

// ---------------------------------------------------------------------------------------------------------------------
// The library and the Python runtime
// ---------------------------------------------------------------------------------------------------------------------

// The library's functions that this file calls itself. Those the C test double may lack are checked before use.
static struct {
    void *handle;
    __typeof__(margen_is_document_thread) *is_document_thread;
    __typeof__(margen_run_on_document_thread) *run_on_document_thread;
    __typeof__(margen_string_free) *string_free;
    __typeof__(margen_last_error_message) *last_error_message;
    __typeof__(margen_set_last_error) *set_last_error;
    __typeof__(margen_release_later) *release_later;
    __typeof__(margen_drain_release_queue) *drain_release_queue;
    __typeof__(margen_node_node_type) *node_type;
    __typeof__(margen_element_local_name) *local_name;
    __typeof__(margen_html_element_downcast) *as_html_element;
    __typeof__(margen_svg_element_downcast) *as_svg_element;
    __typeof__(margen_event_retain) *retain_event;
} library;

// What this file uses of _runtime.py.
static struct {
    PyObject *check;             // check(status): raises the error of a failed call
    PyObject *most_specific;     // _most_specific(address, cls): the class of an object, by the library's casts
    PyObject *element_classes;   // {local name: class} of the HTML and SVG elements seen so far (see `_element_classes`)
    PyObject *callbacks;         // {number: (callable, ...)}: what the engine calls back
    PyObject *raised;            // {thread: exception} of callbacks whose result the engine waits for
    PyObject *collected;         // the queue of releases found by the cycle collector
    PyObject *release_collected; // makes them
} python;

// Whether this thread is running Python's cycle collector (see release_handle in _runtime.py).
static THREAD_LOCAL bool collecting;

static inline bool on_document_thread(void) { return library.is_document_thread(); }

// Lets other Python threads run during a call. A quick call on the document thread waits for nothing and keeps the lock.
enum { LONG = 0, QUICK = 1 };
static inline PyThreadState *leave_python(int quick) { return quick && on_document_thread() ? NULL : PyEval_SaveThread(); }
static inline void enter_python(PyThreadState *state)
{
    if (state)
        PyEval_RestoreThread(state);
}

// What follows a call that reports a status. False with an exception set when it failed, or when a callback that ran in it
// raised; the releases that the collector left are made here too, as `check` does.
static bool settle_slowly(margen_status status)
{
    PyObject *done = PyObject_CallFunction(python.check, "i", (int)status);
    Py_XDECREF(done);
    return done != NULL;
}

static inline bool settle(margen_status status)
{
    if (!status && PyObject_Size(python.collected) == 0 && PyDict_Size(python.raised) == 0)
        return true;
    return settle_slowly(status);
}

// ---------------------------------------------------------------------------------------------------------------------
// Classes and members
// ---------------------------------------------------------------------------------------------------------------------

typedef void (*release_function)(void *);

typedef struct Class {
    const char *c_name;    // the start of its functions' names, "margen_element"
    int parent;            // its place in `classes`, or -1
    bool leaf;             // no class derives from it
    PyTypeObject *type;    // the class of web.py
    release_function release;   // for the class at the top of a family: found when it is first needed
} Class;

// A member of a class that a function here stands in for.
typedef struct Member {
    const char *function;  // the C function it calls
    void *address;
    PyObject *python;      // what web.py has for it: a property or a function
} Member;

typedef struct { int class; const char *name; getter get; setter set; const char *doc; int get_member; int set_member; } Attribute;
typedef struct { int class; int member; PyMethodDef definition; } Method;

// The classes, each after its parent, and where to find one: CLASS_Element. Written by margen-bindgen.
#include "classes.h"

// Finds the function of a member the first time it is called. False when the library does not have it.
static bool find_function(Member *member)
{
    member->address = library.handle ? address_of(library.handle, member->function) : NULL;
    return member->address != NULL;
}
static inline bool ready(Member *member) { return member->address || find_function(member); }

// ---------------------------------------------------------------------------------------------------------------------
// Objects of the engine
// ---------------------------------------------------------------------------------------------------------------------

typedef struct Handle {
    PyObject_HEAD
    void *address;
    const Class *root;     // the class at the top of its family, whose release function drops a reference
    unsigned references;   // how many references it owns (see _known_wrapper in _runtime.py)
    PyObject *weak_references;
} Handle;

// The most extra references a wrapper collects before it gives them back.
enum { MOST_REFERENCES = 64 };

static PyTypeObject *handle_type;

static inline void *address(PyObject *object) { return ((Handle *)object)->address; }

// The live wrappers by address: a hash table with linear probing, a power of two in size and at most half full. It does not
// own them; a wrapper takes itself out when it dies. Families are told apart, as an object may begin with another.
static struct { Handle **slots; size_t size, used; } wrappers;

static size_t place_of(const void *object)
{
    uint64_t bits = (uint64_t)(uintptr_t)object;
    return (size_t)((bits >> 4) * UINT64_C(0x9E3779B97F4A7C15) >> 20) & (wrappers.size - 1);
}

static Handle **slot_of(const void *object, const Class *root)
{
    size_t place = place_of(object);
    while (wrappers.slots[place] && (wrappers.slots[place]->address != object || wrappers.slots[place]->root != root))
        place = (place + 1) & (wrappers.size - 1);
    return &wrappers.slots[place];
}

static bool make_room(void)
{
    if (wrappers.size && wrappers.used * 2 < wrappers.size)
        return true;
    size_t size = wrappers.size ? wrappers.size * 2 : 1024, old_size = wrappers.size;
    Handle **slots = PyMem_Calloc(size, sizeof *slots), **old = wrappers.slots;
    if (!slots) {
        PyErr_NoMemory();
        return false;
    }
    wrappers.slots = slots;
    wrappers.size = size;
    for (size_t i = 0; i < old_size; i++) {
        if (old[i])
            *slot_of(old[i]->address, old[i]->root) = old[i];
    }
    PyMem_Free(old);
    return true;
}

static void forget(Handle *handle)
{
    Handle **slot = slot_of(handle->address, handle->root);
    if (*slot != handle)
        return;   // another wrapper took its place while it was dying
    *slot = NULL;
    wrappers.used--;
    // The wrappers after it may have been pushed there by this one: put each back.
    for (size_t place = (size_t)(slot - wrappers.slots + 1) & (wrappers.size - 1); wrappers.slots[place]; place = (place + 1) & (wrappers.size - 1)) {
        Handle *moved = wrappers.slots[place];
        wrappers.slots[place] = NULL;
        *slot_of(moved->address, moved->root) = moved;
    }
}

// Drops references of the engine's object. From another thread this waits for the engine's, unless the cycle collector is
// running, where nothing may wait: then the next call makes the release.
static void drop_references(void *object, const Class *root, unsigned count)
{
    if (collecting) {
        PyObject *release = PyObject_CallMethod((PyObject *)root->type, "_function", "s", "release");
        PyObject *done = release ? PyObject_CallMethod(python.collected, "append", "((ONI))", release, PyLong_FromVoidPtr(object), count) : NULL;
        if (!done)
            PyErr_WriteUnraisable(python.collected);
        Py_XDECREF(done);
        Py_XDECREF(release);
        return;
    }
    if (on_document_thread()) {
        while (count--)
            root->release(object);
        return;
    }
    PyThreadState *state = PyEval_SaveThread();
    // More than one in one hand-over: the library's queue takes them without waiting, and draining it is one call.
    if (count > 1) {
        for (unsigned i = 1; i < count; i++)
            library.release_later(object, root->release);
        library.drain_release_queue();
    }
    root->release(object);
    PyEval_RestoreThread(state);
}

static void handle_dealloc(PyObject *self)
{
    Handle *handle = (Handle *)self;
    PyTypeObject *type = Py_TYPE(self);
    void *object = handle->address;
    const Class *root = handle->root;
    unsigned references = handle->references;
    // Out of the table before its references go: a thread that looks the address up gets a live wrapper or none.
    if (object)
        forget(handle);
    if (handle->weak_references)
        PyObject_ClearWeakRefs(self);
    ((freefunc)PyType_GetSlot(type, Py_tp_free))(self);
    Py_DECREF(type);
    if (object) {
        PyObject *kind, *value, *trace;
        PyErr_Fetch(&kind, &value, &trace);
        drop_references(object, root, references);
        PyErr_Restore(kind, value, trace);
    }
}

static PyObject *handle_address(PyObject *self, void *unused)
{
    (void)unused;
    return PyLong_FromVoidPtr(address(self));
}

static PyGetSetDef handle_attributes[] = {
    { "_ptr", handle_address, NULL, "The address of the engine's object.", NULL },
    { NULL, NULL, NULL, NULL, NULL },
};

// PyMemberDef is declared in structmember.h before Python 3.12 and in Python.h since.
#include <structmember.h>
static PyMemberDef handle_members[] = {
    { "__weaklistoffset__", T_PYSSIZET, offsetof(Handle, weak_references), READONLY, NULL },
    { NULL, 0, 0, 0, NULL },
};

// Every wrapper is made by `adopt`, with an object in it, so the functions of members.h need not look for one that is empty.
// With this, Python refuses object.__new__(Element) as well.
static PyObject *refuse_empty(PyTypeObject *type, PyObject *arguments, PyObject *names)
{
    (void)arguments;
    (void)names;
    PyObject *name = PyObject_GetAttrString((PyObject *)type, "__name__");
    if (name)
        PyErr_Format(PyExc_TypeError, "%U cannot be created directly; get one from the API that returns it", name);
    Py_XDECREF(name);
    return NULL;
}

static PyType_Slot handle_slots[] = {
    { Py_tp_new, refuse_empty },
    { Py_tp_dealloc, handle_dealloc },
    { Py_tp_getset, handle_attributes },
    { Py_tp_members, handle_members },
    { Py_tp_doc, "What every object of the engine is in Python: its address, and the references it owns." },
    { 0, NULL },
};
static PyType_Spec handle_spec = { "margen._native.Handle", sizeof(Handle), 0, Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE, handle_slots };

// The wrapper that an object has, or NULL.
static PyObject *living_wrapper(void *object, const Class *root)
{
    PyObject *handle = wrappers.size ? (PyObject *)*slot_of(object, root) : NULL;
    if (!handle || Py_REFCNT(handle) == 0)   // it is dying: its references are on their way out
        return NULL;
    Py_INCREF(handle);
    return handle;
}

// The same, taking over one reference to the object if it has a wrapper. `here`: this is the document thread.
static PyObject *known_wrapper(void *object, const Class *root, bool here)
{
    Handle *handle = (Handle *)living_wrapper(object, root);
    if (!handle)
        return NULL;
    if (here)
        root->release(object);   // the wrapper has a reference already
    else if (++handle->references >= MOST_REFERENCES) {
        unsigned surplus = handle->references - 1;
        handle->references = 1;
        drop_references(object, root, surplus);
    }
    return (PyObject *)handle;
}

// The wrapper of an object known to be a `type`, taking over one reference.
static PyObject *adopt(void *object, const Class *root, PyTypeObject *type, bool here)
{
    // Finding the class may have let another thread run, which may have wrapped the same object.
    PyObject *known = known_wrapper(object, root, here);
    if (known)
        return known;
    Handle *handle = make_room() ? (Handle *)PyType_GenericAlloc(type, 0) : NULL;
    if (!handle) {
        drop_references(object, root, 1);
        return NULL;
    }
    handle->address = object;
    handle->root = root;
    handle->references = 1;
    Handle **slot = slot_of(object, root);
    if (!*slot)
        wrappers.used++;
    *slot = handle;
    return (PyObject *)handle;
}

// ---------------------------------------------------------------------------------------------------------------------
// The class of an object
// ---------------------------------------------------------------------------------------------------------------------

// The namespaces whose elements have classes of their own.
typedef enum { FAMILY_NONE, FAMILY_HTML, FAMILY_SVG } Family;

// What the engine says about a node (and only a node: see `is_node`), read on its thread in one go.
typedef struct {
    bool known;
    unsigned type;         // Node.nodeType
    Family family;         // of an element
    size_t name_length;
    char name[64];         // the local name of an HTML or SVG element, if it fits
} Description;

static void describe(void *object, Description *description)
{
    description->known = library.node_type && library.local_name && library.as_html_element;
    if (!description->known || !object)
        return;
    description->type = library.node_type(object);
    description->family = FAMILY_NONE;
    if (description->type == MARGEN_NODE_ELEMENT_NODE) {
        if (library.as_html_element(object))
            description->family = FAMILY_HTML;
        else if (library.as_svg_element && library.as_svg_element(object))
            description->family = FAMILY_SVG;
    }
    if (description->family != FAMILY_NONE) {
        margen_string name = library.local_name(object);
        description->name_length = name.len;
        if (name.len <= sizeof description->name)
            memcpy(description->name, name.data, name.len);
        library.string_free(name);
    }
}

// The class that a node's type says without a cast, or -1. Documents and fragments have more specific classes, which are
// looked for, and so do HTML and SVG elements.
static int node_class(unsigned type)
{
    switch (type) {
    case MARGEN_NODE_ELEMENT_NODE: return CLASS_Element;
    case MARGEN_NODE_ATTRIBUTE_NODE: return CLASS_Attr;
    case MARGEN_NODE_TEXT_NODE: return CLASS_Text;
    case MARGEN_NODE_CDATA_SECTION_NODE: return CLASS_CDATASection;
    case MARGEN_NODE_PROCESSING_INSTRUCTION_NODE: return CLASS_ProcessingInstruction;
    case MARGEN_NODE_COMMENT_NODE: return CLASS_Comment;
    case MARGEN_NODE_DOCUMENT_TYPE_NODE: return CLASS_DocumentType;
    default: return -1;
    }
}

// Whether an object of the class is a node, whose type and name say more.
static bool is_node(const Class *class)
{
    for (; class->parent >= 0; class = &classes[class->parent]) {
        if (class == &classes[CLASS_Node])
            return true;
    }
    return false;
}

// The class at the top of a family, with its release function; NULL with an exception set when the library lacks that.
static const Class *root_of(const Class *class)
{
    while (class->parent >= 0)
        class = &classes[class->parent];
    if (!class->release) {
        char name[128];
        PyOS_snprintf(name, sizeof name, "%s_release", class->c_name);
        classes[class - classes].release = (release_function)address_of(library.handle, name);
        if (!class->release)
            return (const Class *)PyErr_Format(PyExc_AttributeError, "%s", name);
    }
    return class;
}

static PyTypeObject *class_by_casts(void *object, const Class *class)
{
    PyObject *found = PyObject_CallFunction(python.most_specific, "NO", PyLong_FromVoidPtr(object), (PyObject *)class->type);
    if (found && !PyType_Check(found)) {
        PyErr_SetString(PyExc_TypeError, "expected a class");
        Py_CLEAR(found);
    }
    return (PyTypeObject *)found;
}

// The most specific class of an object the engine returned as a `class`; a new reference.
static PyTypeObject *class_of(void *object, const Class *class, const Description *description)
{
    if (class->leaf)
        return (PyTypeObject *)(Py_INCREF((PyObject *)class->type), (PyObject *)class->type);
    if (description->known) {
        int found = node_class(description->type);
        if (description->family != FAMILY_NONE && description->name_length <= sizeof description->name) {
            // Which interface an HTML or SVG element has depends on its local name alone (HTML, "Elements in the DOM").
            PyObject *name = PyUnicode_DecodeUTF8(description->name, (Py_ssize_t)description->name_length, "replace");
            if (name && description->family == FAMILY_SVG) {
                PyObject *of_svg = PyUnicode_FromFormat("svg %U", name);
                Py_DECREF(name);
                name = of_svg;
            }
            PyObject *type = name ? PyDict_GetItemWithError(python.element_classes, name) : NULL;
            Py_XDECREF(name);
            if (type)
                return (PyTypeObject *)(Py_INCREF(type), type);
            if (PyErr_Occurred())
                return NULL;
        } else if (found >= 0 && description->family == FAMILY_NONE) {
            PyObject *type = (PyObject *)classes[found].type;
            return (PyTypeObject *)(Py_INCREF(type), type);
        }
    }
    return class_by_casts(object, class);
}

static void describe_job(void *context)
{
    void **both = context;
    describe(both[0], both[1]);
}

// The Python object for what the engine returned as a `class`, taking over one reference; None for NULL. `description` is
// what is known of it already, or NULL.
static PyObject *wrap(void *object, const Class *class, const Description *description, bool here)
{
    if (!object)
        Py_RETURN_NONE;
    const Class *root = root_of(class);
    PyObject *known = root ? known_wrapper(object, root, here) : NULL;
    if (!root)
        return NULL;
    if (known)
        return known;
    Description own = { 0 };
    if (!description && !class->leaf && is_node(class)) {
        if (here) {
            describe(object, &own);
        } else {
            void *both[] = { object, &own };
            PyThreadState *state = PyEval_SaveThread();
            library.run_on_document_thread(describe_job, both);
            PyEval_RestoreThread(state);
        }
    }
    PyTypeObject *type = class_of(object, class, description ? description : &own);
    if (!type) {
        drop_references(object, root, 1);
        return NULL;
    }
    PyObject *wrapper = adopt(object, root, type, here);
    Py_DECREF((PyObject *)type);
    return wrapper;
}

// ---------------------------------------------------------------------------------------------------------------------
// Calls that return an object
// ---------------------------------------------------------------------------------------------------------------------

// Such a call from another thread needs a second one when the object is new, to learn its class. `Call` is the call as
// something the engine's thread can run, so that both take one hand-over.
typedef struct Call {
    void (*run)(struct Call *);
    void *result;
    margen_status status;
    margen_string message; // of the error, when it was made as a job and failed
    bool returns_node;     // only a node can be asked what `describe` asks
    Description description;
} Call;

static void run_and_describe(void *context)
{
    Call *call = context;
    call->run(call);
    if (call->status)
        call->message = library.last_error_message();
    else if (call->returns_node)
        describe(call->result, &call->description);
}

// Whether a call may run a callback. Those run on the thread that made the call, which a job on the engine's thread would
// not respect, so only a call that runs none is made as one (see margen_run_on_document_thread in margen/abi.h).
enum { WITH_CALLBACKS = 0, SILENT = 1 };

static PyObject *call_for_object(Call *call, int silent, int quick, const Class *class)
{
    bool here = on_document_thread(), described = false;
    PyThreadState *state = quick && here ? NULL : PyEval_SaveThread();
    if (silent && !here) {
        described = call->returns_node = !class->leaf && is_node(class);
        if (!library.run_on_document_thread(run_and_describe, call))
            call->status = MARGEN_INVALID_STATE_ERR;
    } else {
        call->run(call);
    }
    if (call->message.data) {
        // An error belongs to the thread it happened on: the engine's, for a job.
        library.set_last_error(call->status, (margen_str) { call->message.data, call->message.len });
        library.string_free(call->message);
    }
    enter_python(state);
    if (!settle(call->status))
        return NULL;
    return wrap(call->result, class, described ? &call->description : NULL, here);
}

typedef struct { Call call; void *function; void *self; } AttributeCall;
static void read_object(Call *call)
{
    AttributeCall *read = (AttributeCall *)call;
    call->result = ((void *(*)(void *))read->function)(read->self);
}
static void read_object_or_fail(Call *call)
{
    AttributeCall *read = (AttributeCall *)call;
    call->status = ((margen_status (*)(void *, void **))read->function)(read->self, &call->result);
}

// ---------------------------------------------------------------------------------------------------------------------
// Values
// ---------------------------------------------------------------------------------------------------------------------

// Results.
static inline PyObject *from_nullable_text(margen_string text)
{
    if (!text.data)
        Py_RETURN_NONE;
    PyObject *result = PyUnicode_DecodeUTF8(text.data, (Py_ssize_t)text.len, "replace");
    library.string_free(text);
    return result;
}
static inline PyObject *from_text(margen_string text) { return text.data ? from_nullable_text(text) : PyUnicode_FromStringAndSize("", 0); }
static inline PyObject *from_flag(bool value) { return PyBool_FromLong(value); }
static inline PyObject *from_integer(int64_t value) { return PyLong_FromLongLong(value); }
static inline PyObject *from_number(double value) { return PyFloat_FromDouble(value); }

// Arguments. Each is false, with no exception set, for a value it does not take: web.py's function decides about those.
static inline bool take_text(PyObject *value, margen_str *text)
{
    if (!PyUnicode_Check(value))
        return false;
    Py_ssize_t length;
    text->data = PyUnicode_AsUTF8AndSize(value, &length);   // kept by the string, which the caller of the member holds
    text->len = (size_t)length;
    if (text->data)
        return true;
    PyErr_Clear();
    return false;
}
static inline bool take_optional_text(PyObject *value, margen_str *text)
{
    *text = (margen_str) { NULL, 0 };
    return !value || value == Py_None || take_text(value, text);
}
static inline bool take_text_or_empty(PyObject *value, margen_str *text)
{
    *text = (margen_str) { "", 0 };
    return value == Py_None || take_text(value, text);
}
static inline bool take_flag(PyObject *value, bool *flag)
{
    *flag = value == Py_True;
    return value == Py_True || value == Py_False;
}
static inline bool take_optional_flag(PyObject *value, margen_optional_bool *flag)
{
    flag->has_value = value && value != Py_None;
    flag->value = false;
    return !flag->has_value || take_flag(value, &flag->value);
}
static inline bool take_integer(PyObject *value, int64_t *integer)
{
    int overflow;
    if (!PyLong_CheckExact(value))
        return false;
    *integer = PyLong_AsLongLongAndOverflow(value, &overflow);
    return !overflow;
}
static inline bool take_number(PyObject *value, double *number)
{
    if (PyFloat_CheckExact(value)) {
        *number = PyFloat_AsDouble(value);
        return true;
    }
    int64_t integer;
    if (!take_integer(value, &integer))
        return false;
    *number = (double)integer;
    return true;
}
static inline bool take_object(PyObject *value, int class, void **object)
{
    if (!classes[class].type || !PyObject_TypeCheck(value, classes[class].type))
        return false;
    *object = address(value);
    return true;
}
static inline bool take_optional_object(PyObject *value, int class, void **object)
{
    *object = NULL;
    return !value || value == Py_None || take_object(value, class, object);
}
static inline bool left_out(PyObject *value) { return !value || value == Py_None; }

enum { MOST_TEXTS = 8 };
static inline bool take_texts(PyObject *const *values, Py_ssize_t count, margen_str *texts, margen_str_slice *slice)
{
    if (count > MOST_TEXTS)
        return false;
    for (Py_ssize_t i = 0; i < count; i++) {
        if (!take_text(values[i], &texts[i]))
            return false;
    }
    *slice = (margen_str_slice) { texts, (size_t)count };
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The way back to web.py
// ---------------------------------------------------------------------------------------------------------------------

static PyObject *get_in_python(const Member *member, PyObject *self)
{
    return PyObject_CallMethod(member->python, "__get__", "OO", self, (PyObject *)Py_TYPE(self));
}

static int set_in_python(const Member *member, PyObject *self, PyObject *value)
{
    PyObject *done = value ? PyObject_CallMethod(member->python, "__set__", "OO", self, value) : PyObject_CallMethod(member->python, "__delete__", "O", self);
    Py_XDECREF(done);
    return done ? 0 : -1;
}

// `names` are the names of the keyword arguments, whose values follow the `count` positional ones.
static PyObject *call_in_python(const Member *member, PyObject *self, PyObject *const *arguments, Py_ssize_t count, PyObject *names)
{
    PyObject *result = NULL, *keywords = NULL, *positional = PyTuple_New(count + 1);
    if (!positional)
        return NULL;
    Py_INCREF(self);
    PyTuple_SetItem(positional, 0, self);
    for (Py_ssize_t i = 0; i < count; i++) {
        Py_INCREF(arguments[i]);
        PyTuple_SetItem(positional, i + 1, arguments[i]);
    }
    if (names) {
        keywords = PyDict_New();
        for (Py_ssize_t i = 0; keywords && i < PyTuple_Size(names); i++) {
            if (PyDict_SetItem(keywords, PyTuple_GetItem(names, i), arguments[count + i]) < 0)
                Py_CLEAR(keywords);
        }
        if (!keywords)
            goto done;
    }
    result = PyObject_Call(member->python, positional, keywords);
done:
    Py_XDECREF(keywords);
    Py_DECREF(positional);
    return result;
}

// ---------------------------------------------------------------------------------------------------------------------
// The shapes of an attribute, for members.h
// ---------------------------------------------------------------------------------------------------------------------

// The C function of the member with this place in `members`, with the type its header gives it.
#define FUNCTION(place, name) ((__typeof__(name) *)members[place].address)

#define GETTER(place, name, function, quick, type, convert) \
    static PyObject *name(PyObject *self, void *unused) \
    { \
        (void)unused; \
        if (!ready(&members[place])) \
            return get_in_python(&members[place], self); \
        PyThreadState *state = leave_python(quick); \
        type value = FUNCTION(place, function)(address(self)); \
        enter_python(state); \
        return convert(value); \
    }
#define GETTER_OR_ERROR(place, name, function, quick, type, convert) \
    static PyObject *name(PyObject *self, void *unused) \
    { \
        (void)unused; \
        if (!ready(&members[place])) \
            return get_in_python(&members[place], self); \
        type value = { 0 }; \
        PyThreadState *state = leave_python(quick); \
        margen_status status = FUNCTION(place, function)(address(self), &value); \
        enter_python(state); \
        return settle(status) ? convert(value) : NULL; \
    }
#define OBJECT_GETTER(place, name, function, quick, class, read) \
    static PyObject *name(PyObject *self, void *unused) \
    { \
        (void)unused; \
        if (!ready(&members[place])) \
            return get_in_python(&members[place], self); \
        AttributeCall call = { { .run = read }, members[place].address, address(self) }; \
        return call_for_object(&call.call, SILENT, quick, &classes[class]); \
    }
// `convert` is the C type of the parameter where `type` is wider than it: the value wraps around, as on the web.
#define SETTER(place, name, function, quick, type, take, convert) \
    static int name(PyObject *self, PyObject *value, void *unused) \
    { \
        (void)unused; \
        type taken; \
        if (!value || !take(value, &taken) || !ready(&members[place])) \
            return set_in_python(&members[place], self, value); \
        PyThreadState *state = leave_python(quick); \
        margen_status status = FUNCTION(place, function)(address(self), convert taken); \
        enter_python(state); \
        return settle(status) ? 0 : -1; \
    }
// An attribute that can be read here and is set by web.py.
#define SETTER_IN_PYTHON(place, name) \
    static int name(PyObject *self, PyObject *value, void *unused) \
    { \
        (void)unused; \
        return set_in_python(&members[place], self, value); \
    }

#include "members.h"

// ---------------------------------------------------------------------------------------------------------------------
// Listeners
// ---------------------------------------------------------------------------------------------------------------------

// What the engine calls for every event listener: finds the callable that `user_data` stands for and calls it with the
// event. The engine calls it on the thread whose call dispatched the event. An exception is reported, and dispatch goes on.
static void hear(void *user_data, margen_event *event)
{
    PyGILState_STATE state = PyGILState_Ensure();
    PyObject *number = PyLong_FromVoidPtr(user_data);
    PyObject *entry = number ? PyDict_GetItemWithError(python.callbacks, number) : NULL;
    PyObject *function = entry ? PyTuple_GetItem(entry, 0) : NULL;
    if (function) {
        Py_INCREF(function);
        const Class *root = root_of(&classes[CLASS_Event]);
        PyObject *wrapper = root ? living_wrapper(event, root) : NULL;
        if (root && !wrapper) {
            // The engine lends the event; a wrapper owns a reference.
            PyThreadState *thread = leave_python(QUICK);
            library.retain_event(event);
            enter_python(thread);
            wrapper = wrap(event, root, NULL, on_document_thread());
        }
        PyObject *result = wrapper ? PyObject_CallFunctionObjArgs(function, wrapper, NULL) : NULL;
        if (!result)
            PyErr_WriteUnraisable(function);
        Py_XDECREF(result);
        Py_XDECREF(wrapper);
        Py_DECREF(function);
    } else if (PyErr_Occurred()) {
        PyErr_WriteUnraisable(NULL);
    }
    Py_XDECREF(number);
    PyGILState_Release(state);
}

// ---------------------------------------------------------------------------------------------------------------------
// The module
// ---------------------------------------------------------------------------------------------------------------------

static PyObject *use_library(PyObject *module, PyObject *handle)
{
    (void)module;
    void *opened = PyLong_AsVoidPtr(handle);
    if (!opened)
        return PyErr_Occurred() ? NULL : PyErr_Format(PyExc_ValueError, "no library");
#define FIND(field, name) library.field = (__typeof__(library.field))address_of(opened, #name)
    FIND(is_document_thread, margen_is_document_thread);
    FIND(run_on_document_thread, margen_run_on_document_thread);
    FIND(string_free, margen_string_free);
    FIND(last_error_message, margen_last_error_message);
    FIND(set_last_error, margen_set_last_error);
    FIND(release_later, margen_release_later);
    FIND(drain_release_queue, margen_drain_release_queue);
    FIND(node_type, margen_node_node_type);
    FIND(local_name, margen_element_local_name);
    FIND(as_html_element, margen_html_element_downcast);
    FIND(as_svg_element, margen_svg_element_downcast);
    FIND(retain_event, margen_event_retain);
#undef FIND
    if (!library.is_document_thread || !library.run_on_document_thread || !library.string_free || !library.last_error_message
        || !library.set_last_error || !library.release_later || !library.drain_release_queue || !library.retain_event)
        return PyErr_Format(PyExc_RuntimeError, "the Margen library lacks a function of margen/abi.h");
    library.handle = opened;
    Py_RETURN_NONE;
}

static PyObject *use_runtime(PyObject *module, PyObject *runtime)
{
    (void)module;
#define TAKE(field, name) \
    if (!(python.field = PyObject_GetAttrString(runtime, name))) \
        return NULL
    TAKE(check, "check");
    TAKE(most_specific, "_most_specific");
    TAKE(element_classes, "_element_classes");
    TAKE(callbacks, "_callbacks");
    TAKE(raised, "_raised_in_callback");
    TAKE(collected, "_collected");
    TAKE(release_collected, "_release_collected");
#undef TAKE
    Py_RETURN_NONE;
}

// Puts the functions of this module in a generated class, in place of the ones written in Python.
static PyObject *install(PyObject *module, PyObject *type)
{
    (void)module;
    PyObject *name = PyObject_GetAttrString(type, "_c_name");
    const char *c_name = name ? PyUnicode_AsUTF8AndSize(name, NULL) : NULL;
    Class *class = classes;
    while (c_name && class->c_name && strcmp(class->c_name, c_name))
        class++;
    Py_XDECREF(name);   // the class still holds it
    if (!c_name)
        return NULL;
    if (!class->c_name)
        return PyErr_Format(PyExc_TypeError, "margen._native does not know the class %R: it was built from other sources than web.py", type);
    Py_INCREF(type);
    class->type = (PyTypeObject *)type;
    int place = (int)(class - classes);
    for (Attribute *attribute = attributes; attribute->name; attribute++) {
        if (attribute->class != place)
            continue;
        PyObject *old = PyObject_GetAttrString(type, attribute->name);
        if (!old)
            return NULL;
        Py_INCREF(old);
        members[attribute->get_member].python = old;
        members[attribute->set_member].python = old;
        PyGetSetDef *definition = PyMem_Calloc(1, sizeof *definition);   // lives as long as the class: for ever
        if (!definition)
            return PyErr_NoMemory();
        *definition = (PyGetSetDef) { attribute->name, attribute->get, attribute->set, attribute->doc, NULL };
        PyObject *descriptor = PyDescr_NewGetSet((PyTypeObject *)type, definition);
        int failed = !descriptor || PyObject_SetAttrString(type, attribute->name, descriptor);
        Py_XDECREF(descriptor);
        if (failed)
            return NULL;
    }
    for (Method *method = methods; method->definition.ml_name; method++) {
        if (method->class != place)
            continue;
        members[method->member].python = PyObject_GetAttrString(type, method->definition.ml_name);
        if (!members[method->member].python)
            return NULL;
        PyObject *descriptor = PyDescr_NewMethod((PyTypeObject *)type, &method->definition);
        int failed = !descriptor || PyObject_SetAttrString(type, method->definition.ml_name, descriptor);
        Py_XDECREF(descriptor);
        if (failed)
            return NULL;
    }
    Py_RETURN_NONE;
}

// wrap(address, cls): the object for an address that ctypes returned.
static PyObject *wrap_address(PyObject *module, PyObject *arguments)
{
    (void)module;
    PyObject *number, *type;
    if (!PyArg_ParseTuple(arguments, "OO!:wrap", &number, &PyType_Type, &type))
        return NULL;
    void *object = number == Py_None ? NULL : PyLong_AsVoidPtr(number);
    if (PyErr_Occurred())
        return NULL;
    const Class *class = classes;
    while (class->c_name && (PyObject *)class->type != type)
        class++;
    if (class->c_name) {
        // As `check` does for a call that reports a status: the releases that the collector left are made first.
        if (PyObject_Size(python.collected) != 0) {
            PyObject *done = PyObject_CallFunctionObjArgs(python.release_collected, NULL);
            if (!done)
                return NULL;
            Py_DECREF(done);
        }
        return wrap(object, class, NULL, on_document_thread());
    }
    // A class that the program derives from one of ours, whose constructor was called.
    if (!object)
        Py_RETURN_NONE;
    for (class = classes; class->c_name && !(class->type && class->parent < 0 && PyType_IsSubtype((PyTypeObject *)type, class->type)); class++) { }
    if (!class->c_name)
        return PyErr_Format(PyExc_TypeError, "%R is not a class of the engine", type);
    return root_of(class) ? adopt(object, class, (PyTypeObject *)type, on_document_thread()) : NULL;
}

static PyObject *note_collection(PyObject *module, PyObject *arguments)
{
    (void)module;
    const char *phase;
    PyObject *details;
    if (!PyArg_ParseTuple(arguments, "sO:note_collection", &phase, &details))
        return NULL;
    collecting = !strcmp(phase, "start");
    Py_RETURN_NONE;
}

static PyMethodDef functions[] = {
    { "use_library", use_library, METH_O, "use_library(handle): takes the C functions from the library that dlopen returned as `handle`." },
    { "use_runtime", use_runtime, METH_O, "use_runtime(module): takes what it needs of margen._runtime." },
    { "install", install, METH_O, "install(cls): replaces the plain members of a generated class with the compiled ones." },
    { "wrap", wrap_address, METH_VARARGS, "wrap(address, cls): the Python object for an object the engine returned as a `cls`." },
    { "note_collection", note_collection, METH_VARARGS, "For gc.callbacks: tells when this thread is running the cycle collector." },
    { NULL, NULL, 0, NULL },
};

static struct PyModuleDef definition = { PyModuleDef_HEAD_INIT, "margen._native", "The compiled members of margen.web.", -1, functions, NULL, NULL, NULL, NULL };

PyMODINIT_FUNC PyInit__native(void)
{
    PyObject *module = PyModule_Create(&definition);
    if (!module)
        return NULL;
    handle_type = (PyTypeObject *)PyType_FromSpec(&handle_spec);
    if (!handle_type || PyModule_AddObject(module, "Handle", (PyObject *)handle_type) < 0
        || PyModule_AddObject(module, "hear", PyLong_FromVoidPtr((void *)hear)) < 0) {
        Py_DECREF(module);
        return NULL;
    }
    return module;
}
