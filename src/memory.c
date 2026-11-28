#include "ox.h"

#include <assert.h>
#include <stdckdint.h>

[[maybe_unused]] static bool is_power_of_two(isize value) {
  if (value <= 0)
    return false;
  usize bits = (usize)value;
  return (bits & (bits - 1)) == 0;
}

[[maybe_unused]] static bool is_aligned(const void *ptr, isize align) {
  return ((uptr)ptr & ((uptr)align - 1)) == 0;
}

void *ox_alloc_at(const OxAllocator *allocator, isize size, isize align, OxSourceLocation at) {
  assert(allocator != nullptr);
  assert(size > 0);
  assert(is_power_of_two(align));
  void *ptr = allocator->alloc(allocator->context, size, align, at);
  assert(ptr == nullptr || is_aligned(ptr, align));
  return ptr;
}

void *ox_alloc_array_at(const OxAllocator *allocator, isize count, isize size, isize align,
                        OxSourceLocation at) {
  isize total = 0;
  if (ckd_mul(&total, count, size))
    return nullptr;
  return ox_alloc_at(allocator, total, align, at);
}

void *ox_resize_at(const OxAllocator *allocator, void *ptr, isize old_size, isize new_size,
                   isize align, OxSourceLocation at) {
  assert(allocator != nullptr);
  assert(ptr != nullptr);
  assert(old_size > 0);
  assert(new_size > 0);
  assert(is_power_of_two(align));
  void *resized = allocator->resize(allocator->context, ptr, old_size, new_size, align, at);
  assert(resized == nullptr || is_aligned(resized, align));
  return resized;
}

void ox_free_at(const OxAllocator *allocator, void *ptr, isize size, isize align,
                OxSourceLocation at) {
  assert(allocator != nullptr);
  if (ptr == nullptr)
    return;
  assert(size > 0);
  assert(is_power_of_two(align));
  allocator->free(allocator->context, ptr, size, align, at);
}
