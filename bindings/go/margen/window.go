package margen

/*
#include <margen/window.h>
*/
import "C"

import (
	"runtime"
	"unsafe"
)

// releaseWindow is the C function that drops a reference to a window.
var releaseWindow = unsafe.Pointer(C.margen_window_release)

// Window is a browser window without the browser: the content, the settings and the engines that a document lives in
// (margen/window.h). This package makes the empty window with the defaults; it is what gives a program its Document, the
// way `window.document` does on the web. Hand-written, not generated.
//
// Any goroutine may use a Window and everything it makes (docs/BINDINGS.md, section 18). A document outlives the window
// that made it, so a program may keep the document and let the window go.
type Window struct {
	obj *object
}

// NewWindow makes an empty window with the default settings.
func NewWindow() (*Window, error) {
	var a arena
	defer a.free()
	a.pin()
	var out *C.margen_window
	status := C.margen_window_new(nil, &out)
	if err := check(status); err != nil {
		return nil, err
	}
	return &Window{obj: newObject(unsafe.Pointer(out), releaseWindow)}, nil
}

// Document is `window.document`: the window's document.
func (self *Window) Document() *Document {
	document := C.margen_window_document((*C.margen_window)(self.obj.ptr))
	runtime.KeepAlive(self)
	return wrapDocument(document)
}
