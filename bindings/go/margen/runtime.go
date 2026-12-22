// Package margen gives Go the web APIs of the Margen HTML and CSS engine: the same Document, Element, EventTarget,
// Event and friends that a web page's script has, with the same names and behaviour, over the engine's C ABI
// (docs/BINDINGS.md).
//
//	window, err := margen.NewWindow()
//	document := window.Document()
//	div, err := document.CreateElement("div", nil)
//	err = div.ClassList().Add("card", "wide")
//	_, err = document.AppendChild(div)
//
// # Threads
//
// Any goroutine may call anything. The engine is single threaded, but the library hides that (docs/BINDINGS.md,
// section 18): a call from a goroutine runs on the engine's thread and the goroutine waits for it, a few microseconds,
// as it waits for any other cgo call. There is nothing to set up: no runtime.LockOSThread, no document goroutine, and
// no queue to drain. Many goroutines may use one document at once; their calls are serialised in the order they arrive,
// and each call sees the others' changes whole. A sequence of calls is not atomic: to keep others out between two
// calls, hold a sync.Mutex of your own.
//
// A listener runs on the goroutine whose call caused it (the one that called DispatchEvent, say), while that call
// waits. It may call the package again. Objects are released by Go's garbage collector, from a finalizer, in the same
// way: the finalizer's goroutine waits for the engine, so a release costs the collector a few microseconds.
//
// Go may move a goroutine to another OS thread between two cgo calls, and the library keeps the last error per thread,
// so each call that can fail pins its goroutine to its thread while it reads the error (the generated code does it;
// the cost is some ten nanoseconds).
//
// # Building
//
// The package uses cgo. Point the C compiler at the Margen headers and the linker at the library:
//
//	CGO_CFLAGS=-I/path/to/include CGO_LDFLAGS=-L/path/to/lib go build ./...
package margen

/*
#cgo LDFLAGS: -lmargen
#include <stdlib.h>
#include <margen/runtime.h>

// Calls the release function of an interface (every handle type has its own, passed as an address).
static inline void margen_go_release(void *handle, void *release) { ((void (*)(void *))release)(handle); }
*/
import "C"

import (
	"fmt"
	"os"
	"runtime"
	"runtime/cgo"
	"runtime/debug"
	"sync"
	"unsafe"
)

// ABIVersion is the version of the C ABI these bindings were written for. The library's margen_abi_version() must
// equal it; the package panics at start-up if it does not.
const ABIVersion = 1

func init() {
	if version := int(C.margen_abi_version()); version != ABIVersion {
		panic(fmt.Sprintf("margen: the library has ABI version %d, these Go bindings need %d", version, ABIVersion))
	}
}

// DrainReleaseQueue runs the releases that were queued with margen_release_later. This package never queues one (a
// finalizer releases at once, through the hand-over), so a program has no need to call it; it is here for a program
// that mixes this package with C code that queues releases of its own.
func DrainReleaseQueue() {
	C.margen_drain_release_queue()
}

// ---------------------------------------------------------------------------------------------------------------------
// Handles
// ---------------------------------------------------------------------------------------------------------------------

// object owns one reference to an engine object. Wrappers of every interface hold a *object, directly (the root
// interface) or through the struct they embed, so copying a wrapper shares the reference and the garbage collector
// drops it when the last copy is gone.
type object struct {
	ptr unsafe.Pointer
}

// newObject takes over one reference. release is the C function (any interface of the same hierarchy has one that
// works, since every handle of one object holds the same address, docs/BINDINGS.md section 12).
func newObject(ptr unsafe.Pointer, release unsafe.Pointer) *object {
	o := &object{ptr: ptr}
	runtime.SetFinalizer(o, func(o *object) {
		// A finalizer runs on a goroutine of the runtime's, not the engine's thread. The library hands the release
		// over to the engine's thread and the finalizer waits for it.
		C.margen_go_release(o.ptr, release)
	})
	return o
}

// mustHandle is for arguments that may not be nil.
func mustHandle(ptr unsafe.Pointer, name string) unsafe.Pointer {
	if ptr == nil {
		panic("margen: argument " + name + " must not be nil")
	}
	return ptr
}

// ---------------------------------------------------------------------------------------------------------------------
// Strings and memory that lives for one call
// ---------------------------------------------------------------------------------------------------------------------

// arena holds C memory that lives until the end of one call: converted strings and the structs that point to them. It
// has to be C memory because Go memory that holds a pointer to Go memory may not be handed to C.
type arena struct {
	blocks []unsafe.Pointer
	pinned bool
}

// pin locks the calling goroutine to its OS thread until free: the library keeps the last error of a failed call per
// thread, and check reads it, so the call and the check must run on one thread. Generated code calls it before every
// call that returns a status.
func (a *arena) pin() {
	runtime.LockOSThread()
	a.pinned = true
}

// alloc returns zeroed C memory.
func (a *arena) alloc(size C.size_t) unsafe.Pointer {
	if size == 0 {
		size = 1
	}
	block := C.calloc(1, size)
	if block == nil {
		panic("margen: out of memory")
	}
	a.blocks = append(a.blocks, block)
	return block
}

func (a *arena) free() {
	for _, block := range a.blocks {
		C.free(block)
	}
	a.blocks = nil
	if a.pinned {
		a.pinned = false
		runtime.UnlockOSThread()
	}
}

// str copies a Go string (UTF-8 with its length: it may contain NUL bytes). The copy is one byte longer than the text so
// that the empty string has an address, because a NULL address means null.
func (a *arena) str(s string) C.margen_str {
	block := a.alloc(C.size_t(len(s)) + 1)
	copy(unsafe.Slice((*byte)(block), len(s)), s)
	return C.margen_str{data: (*C.char)(block), len: C.size_t(len(s))}
}

// nullableStr is like str, and nil is null.
func (a *arena) nullableStr(s *string) C.margen_str {
	if s == nil {
		return C.margen_str{}
	}
	return a.str(*s)
}

func (a *arena) strSlice(values []string) C.margen_str_slice {
	items := (*C.margen_str)(a.alloc(C.size_t(len(values)) * C.size_t(unsafe.Sizeof(C.margen_str{}))))
	view := unsafe.Slice(items, len(values))
	for i, value := range values {
		view[i] = a.str(value)
	}
	return C.margen_str_slice{items: items, len: C.size_t(len(values))}
}

// takeString converts an owned string to a Go string and frees it. A null string is "".
func takeString(s C.margen_string) string {
	if s.data == nil {
		return ""
	}
	result := C.GoStringN(s.data, C.int(s.len))
	C.margen_string_free(s)
	return result
}

// takeNullableString is like takeString, and a null string is nil.
func takeNullableString(s C.margen_string) *string {
	if s.data == nil {
		return nil
	}
	result := takeString(s)
	return &result
}

// ---------------------------------------------------------------------------------------------------------------------
// Errors
// ---------------------------------------------------------------------------------------------------------------------

// check turns a failed status into an error. Call it straight after the failing call, on the same thread (arena.pin):
// the message is that thread's last error.
func check(status C.margen_status) error {
	if status == 0 {
		return nil
	}
	name := takeString(C.margen_last_error_name())
	message := takeString(C.margen_last_error_message())
	return newError(int(status), name, message)
}

// ---------------------------------------------------------------------------------------------------------------------
// Callbacks (docs/BINDINGS.md section 8)
// ---------------------------------------------------------------------------------------------------------------------

// The user data given to the engine is a cgo.Handle that names a Go function. The engine calls goMargenFreeUserData
// when the object holding the callback dies, which drops the handle.

//export goMargenFreeUserData
func goMargenFreeUserData(userData C.uintptr_t) {
	cgo.Handle(userData).Delete()
}

func registerCallback(function any) C.uintptr_t {
	return C.uintptr_t(cgo.NewHandle(function))
}

// callbackOf returns the Go function that userData names, as the type the caller registered it with.
func callbackOf[T any](userData C.uintptr_t) T {
	return cgo.Handle(userData).Value().(T)
}

// unexpectedUnionMember is the panic for a value that is not one of a union's types (the Go type system cannot rule
// it out for an interface type that others may implement).
func unexpectedUnionMember(value any, union string) {
	panic(fmt.Sprintf("margen: %T is not one of the types of %s", value, union))
}

func printPanic(value any) {
	fmt.Fprintf(os.Stderr, "margen: panic in a callback: %v\n%s", value, debug.Stack())
}

var (
	panicHandlerLock sync.Mutex
	panicHandler     = printPanic
)

// SetCallbackPanicHandler chooses what happens when a callback panics. A panic must not unwind into the engine. As on
// the web, where an exception in a listener is reported and the other listeners still run, it is reported here and
// dispatch goes on. The default prints the panic and a stack trace to standard error; pass nil to go back to it.
func SetCallbackPanicHandler(handler func(value any)) {
	if handler == nil {
		handler = printPanic
	}
	panicHandlerLock.Lock()
	defer panicHandlerLock.Unlock()
	panicHandler = handler
}

// callGuarded runs a callback and reports a panic instead of letting it escape.
func callGuarded(function func()) {
	defer func() {
		if value := recover(); value != nil {
			panicHandlerLock.Lock()
			handler := panicHandler
			panicHandlerLock.Unlock()
			handler(value)
		}
	}()
	function()
}
