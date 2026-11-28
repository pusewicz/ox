#include "internal.h"
#include "ox.h"

#include <assert.h>
#include <stdckdint.h>
#include <stdint.h>

bool ox_is_power_of_two(size_t value) {
  if (value == 0)
    return false;
  return (value & (value - 1)) == 0;
}

[[maybe_unused]] static bool is_aligned(const void *ptr, size_t align) {
  return ((uintptr_t)ptr & (align - 1)) == 0;
}

void *ox_alloc_at(const OxAllocator *allocator, size_t size, size_t align, OxSourceLocation at) {
  assert(allocator != nullptr);
  assert(size > 0);
  assert(ox_is_power_of_two(align));
  void *ptr = allocator->alloc(allocator->context, size, align, at);
  assert(ptr == nullptr || is_aligned(ptr, align));
  return ptr;
}

void *ox_alloc_array_at(const OxAllocator *allocator, size_t count, size_t size, size_t align,
                        OxSourceLocation at) {
  size_t total = 0;
  if (ckd_mul(&total, count, size))
    return nullptr;
  return ox_alloc_at(allocator, total, align, at);
}

void *ox_resize_at(const OxAllocator *allocator, void *ptr, size_t old_size, size_t new_size,
                   size_t align, OxSourceLocation at) {
  assert(allocator != nullptr);
  assert(ptr != nullptr);
  assert(old_size > 0);
  assert(new_size > 0);
  assert(ox_is_power_of_two(align));
  void *resized = allocator->resize(allocator->context, ptr, old_size, new_size, align, at);
  assert(resized == nullptr || is_aligned(resized, align));
  return resized;
}

void ox_free_at(const OxAllocator *allocator, void *ptr, size_t size, size_t align,
                OxSourceLocation at) {
  assert(allocator != nullptr);
  if (ptr == nullptr)
    return;
  assert(size > 0);
  assert(ox_is_power_of_two(align));
  allocator->free(allocator->context, ptr, size, align, at);
}

const char *ox_location_file(OxSourceLocation at) {
  return at.file != nullptr ? at.file : "unknown";
}

const char *ox_allocator_name(const OxAllocator *allocator) {
  return allocator->name != nullptr ? allocator->name : "unnamed";
}

bool ox_debug_enabled(OxDebugMode mode) {
  switch (mode) {
  case OX_DEBUG_MODE_ON:
    return true;
  case OX_DEBUG_MODE_OFF:
    return false;
  case OX_DEBUG_MODE_DEFAULT:
    break;
  }
  return OX_DEBUG != 0;
}
