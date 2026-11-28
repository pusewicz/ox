#ifndef OX_INTERNAL_H
#define OX_INTERNAL_H

#include "ox.h"

#define OX_NOWHERE ((OxSourceLocation){})

[[gnu::format(printf, 1, 2)]] void ox_report(const char *format, ...);
[[noreturn, gnu::format(printf, 1, 2)]] void ox_fatal(const char *format, ...);

const char *ox_location_file(OxSourceLocation at);
const char *ox_allocator_name(const OxAllocator *allocator);
bool ox_debug_enabled(OxDebugMode mode);
bool ox_is_power_of_two(size_t value);

#endif
