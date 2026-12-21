//go:build testdouble

// Package testdouble reads the counters of the C test double (bindings/testdouble), so a test can tell that objects and
// strings are not leaked. It exists only for the tests, behind the build tag "testdouble", and is never shipped: the
// real library has none of these functions.
package testdouble

/*
#include <margen/testdouble.h>
*/
import "C"

// LiveObjects is the number of engine objects that have been created and not yet destroyed.
func LiveObjects() int { return int(C.margen_testdouble_live_objects()) }

// LiveStrings is the number of strings handed out and not yet given back.
func LiveStrings() int { return int(C.margen_testdouble_live_strings()) }

// PendingReleases is the number of handles queued by margen_release_later that have not been drained yet.
func PendingReleases() int { return int(C.margen_testdouble_pending_releases()) }

// WrongThreadCalls is the number of API calls made from a thread other than the document thread.
func WrongThreadCalls() int { return int(C.margen_testdouble_wrong_thread_calls()) }

// NoOp calls a function of the library that does nothing, margen_abi_version, so a benchmark can tell what one call
// across cgo costs without anything else in it.
func NoOp() int { return int(C.margen_abi_version()) }
