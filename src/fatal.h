#ifndef OX_FATAL_H
#define OX_FATAL_H

[[gnu::format(printf, 1, 2)]] void ox_report(const char *format, ...);
[[noreturn, gnu::format(printf, 1, 2)]] void ox_fatal(const char *format, ...);

#endif
