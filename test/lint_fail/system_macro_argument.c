#include "ox/types.h"

#include <ox_lint_system.h>

[[maybe_unused]] static i32 ox_lint_fail_system_macro_argument(f32 value) {
  return OX_LINT_SYSTEM_IDENTITY((short)value);
}
