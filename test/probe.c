#include "probe.h"

#include <stdint.h>

static void *probe_alloc(void *context, size_t size, size_t align, OxSourceLocation at) {
  Probe *probe = context;
  if (probe->fail)
    return nullptr;
  void *ptr = ox_alloc_at(ox_heap_allocator(), size, align, at);
  if (ptr != nullptr) {
    probe->used_bytes += size;
    probe->live_count++;
  }
  return ptr;
}

static void *probe_resize(void *context, void *ptr, size_t old_size, size_t new_size, size_t align,
                          OxSourceLocation at) {
  Probe *probe = context;
  if (probe->fail)
    return nullptr;
  void *resized = ox_resize_at(ox_heap_allocator(), ptr, old_size, new_size, align, at);
  if (resized != nullptr)
    probe->used_bytes = probe->used_bytes - old_size + new_size;
  return resized;
}

static void probe_free(void *context, void *ptr, size_t size, size_t align, OxSourceLocation at) {
  Probe *probe = context;
  ox_free_at(ox_heap_allocator(), ptr, size, align, at);
  probe->used_bytes -= size;
  probe->live_count--;
}

void probe_init(Probe *probe, bool thread_safe) {
  *probe = (Probe){
      .allocator =
          {
              .name = "probe",
              .context = probe,
              .alloc = probe_alloc,
              .resize = probe_resize,
              .free = probe_free,
              .thread_safe = thread_safe,
          },
  };
}

bool is_aligned(const void *ptr, size_t align) { return ((uintptr_t)ptr & (align - 1)) == 0; }

bool is_filled(const unsigned char *bytes, size_t size, unsigned char value) {
  for (size_t i = 0; i < size; i++)
    if (bytes[i] != value)
      return false;
  return true;
}
