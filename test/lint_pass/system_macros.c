#include "ox/types.h"

#include <assert.h>
#include <ctype.h>
#include <inttypes.h>
#include <ox_lint_system.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct OxLintPassRecord {
  i32 number;
  bool flag;
  char letter;
} OxLintPassRecord;

[[maybe_unused]] static i32 ox_lint_pass_system_macros(const char *text, f32 value) {
  static_assert(sizeof(OxLintPassRecord) >= sizeof(i32));
  assert(text != nullptr);
  void *pointer = nullptr;
  (void)pointer;
  const i32 digit = isdigit((u8)text[0]);
  const bool empty = text[0] == '\0';
  const usize offset = offsetof(OxLintPassRecord, flag);
  (void)empty;
  printf("%" PRId64 " %zu %" PRId32 "\n", INT64_MAX, offset, digit);
  return OX_LINT_SYSTEM_CAST(value);
}
