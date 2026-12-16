/*
 * C side of the callbacks that call into Go (see runtime.go). Cgo cannot hand a Go function to C directly, so each
 * callback passes through a small C function that calls the exported Go one.
 */

#include "_cgo_export.h"

void margen_go_free_user_data(void* user_data)
{
    goMargenFreeUserData((uintptr_t)user_data);
}
