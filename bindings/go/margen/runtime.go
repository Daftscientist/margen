// Package margen gives Go the web APIs of the Margen HTML and CSS engine: the same Document, Element, EventTarget,
// Event and friends that a web page's script has, with the same names and behaviour, over the engine's C ABI
// (docs/BINDINGS.md).
//
//	document, err := margen.NewDocument(nil)
//	div, err := document.CreateElement("div", nil)
//	err = div.ClassList().Add("card", "wide")
//	_, err = document.AppendChild(div)
//
// # Threads
//
// The engine is single threaded: every call must be made from the one OS thread that first uses it (the document
// thread, docs/BINDINGS.md section 18). Go moves goroutines between threads, so the goroutine that owns the document
// must call runtime.LockOSThread, usually in an init function of the main package, and make all calls from it.
// Objects are released by Go's garbage collector on a thread of its own, so the releases are queued; call
// DrainReleaseQueue from the document goroutine now and then (once per frame or event loop turn).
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

// DrainReleaseQueue runs the releases that the garbage collector queued. Call it from the document goroutine.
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
		// A finalizer runs on a goroutine of the runtime's, never on the document thread: always queue.
		C.margen_release_later(o.ptr, (*[0]byte)(release))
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

// check turns a failed status into an error. Call it straight after the failing call, on the same thread: the message
// is that thread's last error.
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
