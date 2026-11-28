#ifndef OX_TEST_PROBE_H
#define OX_TEST_PROBE_H

#include "ox.h"

typedef struct Probe {
  OxAllocator allocator;
  size_t used_bytes;
  size_t live_count;
  bool fail;
} Probe;

void probe_init(Probe *probe, bool thread_safe);

bool is_aligned(const void *ptr, size_t align);
bool is_filled(const unsigned char *bytes, size_t size, unsigned char value);

#endif
