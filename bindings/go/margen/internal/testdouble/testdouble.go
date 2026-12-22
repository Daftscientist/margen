//go:build testdouble

// Package testdouble reads the test counters (margen_testing_*), so a test can tell that objects and strings are not
// leaked. Both the C test double (bindings/testdouble) and the real library have them, so the same tests run against
// either. It exists only for the tests, behind the build tag "testdouble", and is never shipped.
package testdouble

/*
#include <margen/testdouble.h>
*/
import "C"

func init() { C.margen_testing_enable() }

// LiveObjects is the number of engine objects that have been created and not yet destroyed.
func LiveObjects() int { return int(C.margen_testing_live_objects()) }

// LiveStrings is the number of strings handed out and not yet given back.
func LiveStrings() int { return int(C.margen_testing_live_strings()) }

// PendingReleases is the number of handles queued by margen_release_later that have not been drained yet.
func PendingReleases() int { return int(C.margen_testing_pending_releases()) }

// WrongThreadCalls is the number of API calls that touched the engine from a thread other than its own (always 0: a call
// from another thread is handed over).
func WrongThreadCalls() int { return int(C.margen_testing_wrong_thread_calls()) }

// NoOp calls a function of the library that does nothing, margen_abi_version, so a benchmark can tell what one call
// across cgo costs without anything else in it.
func NoOp() int { return int(C.margen_abi_version()) }
