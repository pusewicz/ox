#include "ox.h"

#include <stdckdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <malloc.h>
#endif

static constexpr isize NATURAL_ALIGN = (isize)alignof(max_align_t) < 2 * ox_sizeof(void *)
                                           ? (isize)alignof(max_align_t)
                                           : 2 * ox_sizeof(void *);

static bool is_natural(isize align) { return align <= NATURAL_ALIGN; }

static void zero_tail(void *ptr, isize old_size, isize new_size) {
  if (ptr != nullptr && new_size > old_size)
    memset((char *)ptr + old_size, 0, (usize)(new_size - old_size));
}

static void *aligned_zeroed(isize size, isize align) {
#ifdef _WIN32
  void *ptr = _aligned_malloc((usize)size, (usize)align);
#else
  isize rounded = 0;
  if (ckd_add(&rounded, size, align - 1))
    return nullptr;
  void *ptr = aligned_alloc((usize)align, (usize)rounded & ~((usize)align - 1));
#endif
  if (ptr != nullptr)
    memset(ptr, 0, (usize)size);
  return ptr;
}

static void *heap_alloc([[maybe_unused]] void *context, isize size, isize align,
                        [[maybe_unused]] OxSourceLocation at) {
  if (is_natural(align))
    return calloc(1, (usize)size);
  return aligned_zeroed(size, align);
}

static void *heap_resize([[maybe_unused]] void *context, void *ptr, isize old_size, isize new_size,
                         isize align, [[maybe_unused]] OxSourceLocation at) {
  if (is_natural(align)) {
    void *resized = realloc(ptr, (usize)new_size);
    zero_tail(resized, old_size, new_size);
    return resized;
  }
#ifdef _WIN32
  void *resized = _aligned_realloc(ptr, (usize)new_size, (usize)align);
  zero_tail(resized, old_size, new_size);
  return resized;
#else
  void *resized = aligned_zeroed(new_size, align);
  if (resized == nullptr)
    return nullptr;
  memcpy(resized, ptr, (usize)(old_size < new_size ? old_size : new_size));
  free(ptr);
  return resized;
#endif
}

static void heap_free([[maybe_unused]] void *context, void *ptr, [[maybe_unused]] isize size,
                      [[maybe_unused]] isize align, [[maybe_unused]] OxSourceLocation at) {
#ifdef _WIN32
  if (!is_natural(align)) {
    _aligned_free(ptr);
    return;
  }
#endif
  free(ptr);
}

static const OxAllocator heap = {
    .name = "heap",
    .alloc = heap_alloc,
    .resize = heap_resize,
    .free = heap_free,
    .thread_safe = true,
};

const OxAllocator *ox_heap_allocator(void) { return &heap; }
