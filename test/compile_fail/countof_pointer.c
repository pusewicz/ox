#include "ox/types.h"

isize ox_compile_fail_countof_pointer(const i32 *values);

isize ox_compile_fail_countof_pointer(const i32 *values) { return ox_countof(values); }
