#include "check.h"
#include "ox.h"
#include "probe.h"

#include <stdint.h>
#include <string.h>

#ifdef __SANITIZE_ADDRESS__
#define TEST_ASAN 1
#elifdef __has_feature
#if __has_feature(address_sanitizer)
#define TEST_ASAN 1
#endif
#endif
#ifndef TEST_ASAN
#define TEST_ASAN 0
#endif

static const OxDebugMode modes[] = {OX_DEBUG_MODE_ON, OX_DEBUG_MODE_OFF};

static bool is_zero(const void *bytes, size_t size) { return is_filled(bytes, size, 0); }

static OxArena *probe_arena(Probe *probe, OxArenaDesc desc) {
  probe_init(probe, false);
  return ox_arena_make(&probe->allocator, desc);
}

static void test_arena_identity_and_lazy_first_block(void) {
  char name[] = "frame";
  Probe probe;
  OxArena *arena = probe_arena(&probe, (OxArenaDesc){.name = name});
  name[0] = 'X';
  const OxAllocator *allocator = ox_arena_allocator(arena);
  CHECK(strcmp(allocator->name, "frame") == 0);
  CHECK(!allocator->thread_safe);

  OxTracking tracking = ox_arena_tracking(arena);
  CHECK(tracking.used_bytes == 0);
  CHECK(tracking.live_allocation_count == 0);
  CHECK(tracking.held_bytes == probe.used_bytes);
  CHECK(probe.live_count == 1);
  ox_arena_destroy(arena);
  CHECK(probe.used_bytes == 0);

  OxArena *unnamed = ox_arena_make(ox_heap_allocator(), (OxArenaDesc){});
  CHECK(strcmp(ox_arena_allocator(unnamed)->name, "arena") == 0);
  ox_arena_destroy(unnamed);
}

static void test_arena_push_returns_zeroed_aligned_memory(OxDebugMode debug) {
  static const size_t aligns[] = {1, 8, 64, 4096};
  static const size_t sizes[] = {1, 3, 100, 9000};
  OxArena *arena =
      ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.block_size = 1024, .debug = debug});
  for (size_t a = 0; a < sizeof aligns / sizeof aligns[0]; a++) {
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
      unsigned char *bytes = ox_arena_push(arena, sizes[s], aligns[a]);
      CHECK(bytes != nullptr);
      if (bytes == nullptr)
        continue;
      CHECK(is_aligned(bytes, aligns[a]));
      CHECK(is_zero(bytes, sizes[s]));
      memset(bytes, 0xAB, sizes[s]);
    }
  }
  ox_arena_destroy(arena);
}

static void test_arena_counts_bytes_and_matches_parent(OxDebugMode debug) {
  Probe probe;
  OxArena *arena = probe_arena(&probe, (OxArenaDesc){.block_size = 1024, .debug = debug});
  void *first = ox_arena_push(arena, 100, 8);
  void *second = ox_arena_push(arena, 50, 8);
  CHECK(first != nullptr && second != nullptr);
  OxTracking two = ox_arena_tracking(arena);
  CHECK(two.used_bytes == 150);
  CHECK(two.live_allocation_count == 2);
  CHECK(two.held_bytes == probe.used_bytes);
  CHECK(probe.live_count == 2);

  void *large = ox_arena_push(arena, 1000, 8);
  CHECK(large != nullptr);
  OxTracking three = ox_arena_tracking(arena);
  CHECK(three.used_bytes == 1150);
  CHECK(three.peak_used_bytes == 1150);
  CHECK(three.live_allocation_count == 3);
  CHECK(three.held_bytes == probe.used_bytes);
  CHECK(probe.live_count == 3);

  ox_arena_destroy(arena);
  CHECK(probe.used_bytes == 0);
  CHECK(probe.live_count == 0);
}

static void test_arena_reset_reuses_blocks_and_zeroes_dirty_memory(OxDebugMode debug) {
  static const size_t sizes[] = {100, 200, 1000};
  Probe probe;
  OxArena *arena = probe_arena(&probe, (OxArenaDesc){.block_size = 256, .debug = debug});
  uintptr_t first[3] = {};
  for (size_t i = 0; i < 3; i++) {
    unsigned char *bytes = ox_arena_push(arena, sizes[i], 8);
    CHECK(bytes != nullptr);
    if (bytes == nullptr)
      continue;
    memset(bytes, 0xAB, sizes[i]);
    first[i] = (uintptr_t)bytes;
  }
  size_t held = ox_arena_tracking(arena).held_bytes;
  size_t parent = probe.used_bytes;

  ox_arena_reset(arena);
  OxTracking reset = ox_arena_tracking(arena);
  CHECK(reset.used_bytes == 0);
  CHECK(reset.live_allocation_count == 0);
  CHECK(reset.held_bytes == held);

  for (size_t i = 0; i < 3; i++) {
    unsigned char *bytes = ox_arena_push(arena, sizes[i], 8);
    CHECK((uintptr_t)bytes == first[i]);
    CHECK(bytes != nullptr && is_zero(bytes, sizes[i]));
  }
  CHECK(probe.used_bytes == parent);
  ox_arena_destroy(arena);
  CHECK(probe.used_bytes == 0);
}

static void test_arena_rewind_releases_pushes_after_mark(OxDebugMode debug) {
  OxArena *arena =
      ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.block_size = 256, .debug = debug});
  void *kept = ox_arena_push(arena, 10, 8);
  CHECK(kept != nullptr);
  OxArenaMark mark = ox_arena_mark(arena);
  void *second = ox_arena_push(arena, 100, 8);
  uintptr_t second_address = (uintptr_t)second;
  void *third = ox_arena_push(arena, 300, 8);
  CHECK(second != nullptr && third != nullptr);
  size_t held = ox_arena_tracking(arena).held_bytes;

  ox_arena_rewind(arena, mark);
  OxTracking tracking = ox_arena_tracking(arena);
  CHECK(tracking.used_bytes == 10);
  CHECK(tracking.live_allocation_count == 1);
  CHECK(tracking.held_bytes == held);
  CHECK((uintptr_t)ox_arena_push(arena, 100, 8) == second_address);
  ox_arena_destroy(arena);
}

static void test_arena_mark_before_first_push(OxDebugMode debug) {
  OxArena *arena = ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.debug = debug});
  OxArenaMark start = ox_arena_mark(arena);
  void *ptr = ox_arena_push(arena, 64, 8);
  uintptr_t address = (uintptr_t)ptr;
  ox_arena_rewind(arena, start);
  CHECK(ox_arena_tracking(arena).used_bytes == 0);
  CHECK((uintptr_t)ox_arena_push(arena, 64, 8) == address);
  ox_arena_destroy(arena);
}

static void test_arena_free_releases_only_last_push(OxDebugMode debug) {
  OxArena *arena = ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.debug = debug});
  const OxAllocator *allocator = ox_arena_allocator(arena);
  void *first = ox_alloc(allocator, 40, 8);
  void *second = ox_alloc(allocator, 40, 8);
  uintptr_t second_address = (uintptr_t)second;

  ox_free(allocator, second, 40, 8);
  OxTracking after_last = ox_arena_tracking(arena);
  CHECK(after_last.used_bytes == 40);
  CHECK(after_last.live_allocation_count == 1);

  void *again = ox_alloc(allocator, 40, 8);
  CHECK((uintptr_t)again == second_address);
  ox_free(allocator, first, 40, 8);
  OxTracking after_middle = ox_arena_tracking(arena);
  CHECK(after_middle.used_bytes == 80);
  CHECK(after_middle.live_allocation_count == 2);
  ox_arena_destroy(arena);
}

static void test_arena_free_ignores_push_in_earlier_block(OxDebugMode debug) {
  OxArena *arena =
      ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.block_size = 256, .debug = debug});
  const OxAllocator *allocator = ox_arena_allocator(arena);
  void *small = ox_alloc(allocator, 32, 8);
  void *large = ox_alloc(allocator, 1000, 8);
  CHECK(small != nullptr && large != nullptr);

  ox_free(allocator, large, 1000, 8);
  CHECK(ox_arena_tracking(arena).used_bytes == 32);
  ox_free(allocator, small, 32, 8);
  OxTracking tracking = ox_arena_tracking(arena);
  CHECK(tracking.used_bytes == 32);
  CHECK(tracking.live_allocation_count == 1);
  ox_arena_destroy(arena);
}

static void test_arena_resize_in_place_and_by_copy(OxDebugMode debug) {
  OxArena *arena = ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.debug = debug});
  const OxAllocator *allocator = ox_arena_allocator(arena);
  unsigned char *bytes = ox_alloc(allocator, 10, 8);
  CHECK(bytes != nullptr);
  if (bytes == nullptr) {
    ox_arena_destroy(arena);
    return;
  }
  memset(bytes, 0x11, 10);

  unsigned char *grown = ox_resize(allocator, bytes, 10, 100, 8);
  CHECK(grown == bytes);
  CHECK(grown != nullptr && is_filled(grown, 10, 0x11) && is_zero(grown + 10, 90));
  CHECK(ox_arena_tracking(arena).used_bytes == 100);

  unsigned char *shrunk = ox_resize(allocator, grown, 100, 20, 8);
  CHECK(shrunk == bytes);
  CHECK(ox_arena_tracking(arena).used_bytes == 20);

  void *other = ox_alloc(allocator, 8, 8);
  CHECK(other != nullptr);
  unsigned char *moved = ox_resize(allocator, shrunk, 20, 40, 8);
  CHECK(moved != nullptr && moved != bytes);
  CHECK(moved != nullptr && is_filled(moved, 10, 0x11) && is_zero(moved + 10, 30));
  OxTracking tracking = ox_arena_tracking(arena);
  CHECK(tracking.used_bytes == 68);
  CHECK(tracking.live_allocation_count == 3);
  ox_arena_destroy(arena);
}

static void test_arena_grow_in_place_zeroes_dirty_memory(OxDebugMode debug) {
  OxArena *arena = ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.debug = debug});
  const OxAllocator *allocator = ox_arena_allocator(arena);
  unsigned char *dirty = ox_arena_push(arena, 400, 8);
  CHECK(dirty != nullptr);
  if (dirty != nullptr)
    memset(dirty, 0xAB, 400);
  ox_arena_reset(arena);

  unsigned char *bytes = ox_alloc(allocator, 10, 8);
  unsigned char *grown = ox_resize(allocator, bytes, 10, 300, 8);
  CHECK(grown == bytes);
  CHECK(grown != nullptr && is_zero(grown, 300));
  ox_arena_destroy(arena);
}

static void test_arena_budget_limits_parent_memory(OxDebugMode debug) {
  Probe probe;
  probe_init(&probe, false);
  OxArena *probe_size = ox_arena_make(&probe.allocator, (OxArenaDesc){.debug = debug});
  size_t object_size = probe.used_bytes;
  ox_arena_destroy(probe_size);

  size_t budget = object_size + 1000;
  OxArena *arena = ox_arena_make(
      &probe.allocator, (OxArenaDesc){.block_size = 4096, .budget = budget, .debug = debug});
  size_t pushes = 0;
  while (ox_arena_push(arena, 32, 8) != nullptr) {
    pushes++;
    CHECK(probe.used_bytes <= budget);
  }
  CHECK(pushes > 0);
  CHECK(probe.used_bytes <= budget);
  CHECK(ox_arena_tracking(arena).held_bytes == probe.used_bytes);
  CHECK(ox_arena_tracking(arena).used_bytes == pushes * 32);

  size_t parent = probe.used_bytes;
  ox_arena_reset(arena);
  size_t again = 0;
  while (ox_arena_push(arena, 32, 8) != nullptr)
    again++;
  CHECK(again == pushes);
  CHECK(probe.used_bytes == parent);
  ox_arena_destroy(arena);
  CHECK(probe.used_bytes == 0);
}

static void test_arena_failed_push_changes_nothing(OxDebugMode debug) {
  Probe probe;
  OxArena *arena = probe_arena(&probe, (OxArenaDesc){.block_size = 128, .debug = debug});
  const OxAllocator *allocator = ox_arena_allocator(arena);
  unsigned char *middle = ox_alloc(allocator, 16, 8);
  void *last = ox_alloc(allocator, 16, 8);
  CHECK(middle != nullptr && last != nullptr);
  if (middle == nullptr || last == nullptr) {
    ox_arena_destroy(arena);
    return;
  }
  memset(middle, 0x22, 16);
  OxTracking before = ox_arena_tracking(arena);
  size_t parent = probe.used_bytes;

  probe.fail = true;
  CHECK(ox_arena_push(arena, 4096, 8) == nullptr);
  CHECK(ox_resize(allocator, middle, 16, 4096, 8) == nullptr);
  probe.fail = false;
  CHECK(ox_arena_push(arena, SIZE_MAX, 8) == nullptr);
  CHECK(ox_arena_push(arena, SIZE_MAX - 4, 4096) == nullptr);

  OxTracking after = ox_arena_tracking(arena);
  CHECK(after.used_bytes == before.used_bytes);
  CHECK(after.held_bytes == before.held_bytes);
  CHECK(after.live_allocation_count == before.live_allocation_count);
  CHECK(probe.used_bytes == parent);
  CHECK(is_filled(middle, 16, 0x22));

  ox_free(allocator, last, 16, 8);
  CHECK(ox_arena_tracking(arena).used_bytes == 16);
  ox_arena_destroy(arena);
  CHECK(probe.used_bytes == 0);
}

static void test_arena_cycle_peak(void) {
  OxArena *arena = ox_arena_make(ox_heap_allocator(), (OxArenaDesc){});
  CHECK(ox_arena_push(arena, 100, 8) != nullptr);
  CHECK(ox_arena_push(arena, 50, 8) != nullptr);
  CHECK(ox_arena_cycle_peak(arena) == 150);
  ox_arena_reset(arena);
  CHECK(ox_arena_cycle_peak(arena) == 0);
  CHECK(ox_arena_push(arena, 30, 8) != nullptr);
  CHECK(ox_arena_cycle_peak(arena) == 30);
  CHECK(ox_arena_tracking(arena).peak_used_bytes == 150);
  ox_arena_destroy(arena);
}

static void test_arena_over_debug_tracer(OxDebugMode debug) {
  OxTracer *tracer = ox_tracer_make(ox_heap_allocator(),
                                    (OxTracerDesc){.name = "arenas", .debug = OX_DEBUG_MODE_ON});
  OxTracking base = ox_tracer_tracking(tracer);
  OxArena *arena =
      ox_arena_make(ox_tracer_allocator(tracer), (OxArenaDesc){.block_size = 256, .debug = debug});
  CHECK(ox_arena_push(arena, 100, 8) != nullptr);
  CHECK(ox_arena_push(arena, 1000, 64) != nullptr);
  CHECK(ox_tracer_tracking(tracer).used_bytes == ox_arena_tracking(arena).held_bytes);
  ox_arena_destroy(arena);
  CHECK(ox_tracer_tracking(tracer).used_bytes == base.used_bytes);
  ox_tracer_destroy(tracer);
}

static void test_arena_over_arena(OxDebugMode debug) {
  OxArena *outer = ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.debug = OX_DEBUG_MODE_ON});
  OxArena *inner =
      ox_arena_make(ox_arena_allocator(outer), (OxArenaDesc){.block_size = 256, .debug = debug});
  CHECK(ox_arena_push(inner, 100, 8) != nullptr);
  CHECK(ox_arena_push(inner, 500, 8) != nullptr);
  CHECK(ox_arena_tracking(outer).used_bytes == ox_arena_tracking(inner).held_bytes);
  ox_arena_destroy(inner);
  ox_arena_destroy(outer);
}

static void test_arena_printf(OxDebugMode debug) {
  OxArena *arena = ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.debug = debug});
  char *text = ox_arena_printf(arena, "%s-%d", "frame", 42);
  CHECK(text != nullptr && strcmp(text, "frame-42") == 0);
  CHECK(ox_arena_tracking(arena).used_bytes == 9);
  char *empty = ox_arena_printf(arena, "%s", "");
  CHECK(empty != nullptr && empty[0] == '\0');
  CHECK(ox_arena_tracking(arena).used_bytes == 10);
  ox_arena_destroy(arena);
}

static void test_debug_arena_fills_released_memory(void) {
#if !TEST_ASAN
  OxArena *arena = ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.debug = OX_DEBUG_MODE_ON});
  unsigned char *bytes = ox_arena_push(arena, 16, 8);
  CHECK(bytes != nullptr);
  if (bytes != nullptr) {
    memset(bytes, 0xAB, 16);
    ox_arena_reset(arena);
    CHECK(is_filled(bytes, 16, 0xDD));
  }
  ox_arena_destroy(arena);
#endif
}

static void test_arena_default_debug_mode_follows_build(void) {
  Probe probe;
  OxArena *arena = probe_arena(&probe, (OxArenaDesc){});
  CHECK(ox_arena_push(arena, 16, 8) != nullptr);
  OxArenaMark mark = ox_arena_mark(arena);
#if OX_DEBUG
  CHECK(mark.record != nullptr);
#else
  CHECK(mark.record == nullptr);
#endif
  ox_arena_destroy(arena);
}

int main(void) {
  test_arena_identity_and_lazy_first_block();
  for (size_t m = 0; m < sizeof modes / sizeof modes[0]; m++) {
    test_arena_push_returns_zeroed_aligned_memory(modes[m]);
    test_arena_counts_bytes_and_matches_parent(modes[m]);
    test_arena_reset_reuses_blocks_and_zeroes_dirty_memory(modes[m]);
    test_arena_rewind_releases_pushes_after_mark(modes[m]);
    test_arena_mark_before_first_push(modes[m]);
    test_arena_free_releases_only_last_push(modes[m]);
    test_arena_free_ignores_push_in_earlier_block(modes[m]);
    test_arena_resize_in_place_and_by_copy(modes[m]);
    test_arena_grow_in_place_zeroes_dirty_memory(modes[m]);
    test_arena_budget_limits_parent_memory(modes[m]);
    test_arena_failed_push_changes_nothing(modes[m]);
    test_arena_over_debug_tracer(modes[m]);
    test_arena_over_arena(modes[m]);
    test_arena_printf(modes[m]);
  }
  test_arena_cycle_peak();
  test_debug_arena_fills_released_memory();
  test_arena_default_debug_mode_follows_build();
  return check_failures() == 0 ? 0 : 1;
}
