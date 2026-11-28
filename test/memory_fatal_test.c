#include "ox.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *failing_alloc([[maybe_unused]] void *context, [[maybe_unused]] size_t size,
                           [[maybe_unused]] size_t align, [[maybe_unused]] OxSourceLocation at) {
  return nullptr;
}

static void *failing_resize([[maybe_unused]] void *context, [[maybe_unused]] void *ptr,
                            [[maybe_unused]] size_t old_size, [[maybe_unused]] size_t new_size,
                            [[maybe_unused]] size_t align, [[maybe_unused]] OxSourceLocation at) {
  return nullptr;
}

static void failing_free([[maybe_unused]] void *context, [[maybe_unused]] void *ptr,
                         [[maybe_unused]] size_t size, [[maybe_unused]] size_t align,
                         [[maybe_unused]] OxSourceLocation at) {}

static const OxAllocator failing = {
    .name = "failing",
    .alloc = failing_alloc,
    .resize = failing_resize,
    .free = failing_free,
};

static OxTracer *debug_tracer(const char *name) {
  return ox_tracer_make(ox_heap_allocator(),
                        (OxTracerDesc){.name = name, .debug = OX_DEBUG_MODE_ON});
}

static void leak(void) {
  OxTracer *tracer = debug_tracer("leaky");
  void *ptr = ox_alloc(ox_tracer_allocator(tracer), 24, 8);
  if (ptr == nullptr)
    return;
  ox_tracer_destroy(tracer);
}

static void free_with_wrong_size(void) {
  OxTracer *tracer = debug_tracer("sized");
  void *ptr = ox_alloc(ox_tracer_allocator(tracer), 16, 8);
  ox_free(ox_tracer_allocator(tracer), ptr, 8, 8);
}

static void resize_with_wrong_size(void) {
  OxTracer *tracer = debug_tracer("resized");
  void *ptr = ox_alloc(ox_tracer_allocator(tracer), 16, 8);
  void *grown = ox_resize(ox_tracer_allocator(tracer), ptr, 32, 64, 8);
  ox_free(ox_tracer_allocator(tracer), grown, 64, 8);
}

static void free_through_other_tracer(void) {
  OxTracer *owner = debug_tracer("owner");
  OxTracer *other = debug_tracer("other");
  void *ptr = ox_alloc(ox_tracer_allocator(owner), 16, 8);
  ox_free(ox_tracer_allocator(other), ptr, 16, 8);
}

static void make_without_memory(void) {
  OxTracer *tracer = ox_tracer_make(&failing, (OxTracerDesc){.name = "never"});
  ox_tracer_destroy(tracer);
}

static OxArena *debug_arena(const char *name) {
  return ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.name = name, .debug = OX_DEBUG_MODE_ON});
}

static void overflow(OxArena *arena) {
  unsigned char *bytes = ox_arena_push(arena, 13, 8);
  if (bytes == nullptr)
    return;
  bytes[13] = 1;
}

static void arena_overflow_found_by_reset(void) {
  OxArena *arena = debug_arena("spill");
  overflow(arena);
  ox_arena_reset(arena);
}

static void arena_overflow_found_by_destroy(void) {
  OxArena *arena = debug_arena("spill");
  overflow(arena);
  ox_arena_destroy(arena);
}

static void arena_overflow_found_by_free(void) {
  OxArena *arena = debug_arena("spill");
  const OxAllocator *allocator = ox_arena_allocator(arena);
  unsigned char *bytes = ox_alloc(allocator, 13, 8);
  if (bytes == nullptr)
    return;
  bytes[13] = 1;
  ox_free(allocator, bytes, 13, 8);
}

static void arena_rewind_to_mark_reused_by_push(void) {
  OxArena *arena = debug_arena("stale");
  OxArenaMark early = ox_arena_mark(arena);
  if (ox_arena_push(arena, 16, 8) == nullptr)
    return;
  OxArenaMark late = ox_arena_mark(arena);
  ox_arena_rewind(arena, early);
  if (ox_arena_push(arena, 64, 8) == nullptr)
    return;
  ox_arena_rewind(arena, late);
}

static void arena_rewind_to_mark_before_resize(void) {
  OxArena *arena = debug_arena("stale");
  const OxAllocator *allocator = ox_arena_allocator(arena);
  void *ptr = ox_alloc(allocator, 16, 8);
  if (ptr == nullptr)
    return;
  OxArenaMark mark = ox_arena_mark(arena);
  void *grown = ox_resize(allocator, ptr, 16, 64, 8);
  if (grown != ptr)
    return;
  ox_arena_rewind(arena, mark);
}

static void arena_free_with_wrong_size(void) {
  OxArena *arena = debug_arena("sized");
  void *ptr = ox_alloc(ox_arena_allocator(arena), 16, 8);
  ox_free(ox_arena_allocator(arena), ptr, 8, 8);
}

static void arena_rewind_to_stale_mark(void) {
  OxArena *arena = ox_arena_make(ox_heap_allocator(),
                                 (OxArenaDesc){.name = "stale", .debug = OX_DEBUG_MODE_OFF});
  OxArenaMark early = ox_arena_mark(arena);
  void *ptr = ox_arena_push(arena, 16, 8);
  if (ptr == nullptr)
    return;
  OxArenaMark late = ox_arena_mark(arena);
  ox_arena_rewind(arena, early);
  ox_arena_rewind(arena, late);
}

static void arena_rewind_to_other_arena_mark(void) {
  OxArena *first = debug_arena("first");
  OxArena *second = debug_arena("second");
  ox_arena_rewind(second, ox_arena_mark(first));
}

static void arena_budget_below_fixed_cost(void) {
  OxArena *arena = ox_arena_make(ox_heap_allocator(), (OxArenaDesc){.name = "tiny", .budget = 1});
  ox_arena_destroy(arena);
}

static void arena_push_above_budget_is_logged(void) {
  OxArena *probe_size = debug_arena("budget");
  size_t held = ox_arena_tracking(probe_size).held_bytes;
  ox_arena_destroy(probe_size);
  OxArena *arena = ox_arena_make(
      ox_heap_allocator(),
      (OxArenaDesc){.name = "budget", .budget = held + 256, .debug = OX_DEBUG_MODE_ON});
  if (ox_arena_push(arena, 1000, 8) != nullptr)
    fputs("push above the budget did not fail\n", stderr);
  ox_arena_destroy(arena);
}

static void arena_read_after_reset(void) {
  OxArena *arena = debug_arena("poisoned");
  volatile unsigned char *bytes = ox_arena_push(arena, 16, 8);
  if (bytes == nullptr)
    return;
  ox_arena_reset(arena);
  fprintf(stderr, "read %d\n", bytes[0]);
}

typedef struct Scenario {
  const char *name;
  void (*run)(void);
} Scenario;

static const Scenario scenarios[] = {
    {.name = "leak", .run = leak},
    {.name = "free_with_wrong_size", .run = free_with_wrong_size},
    {.name = "resize_with_wrong_size", .run = resize_with_wrong_size},
    {.name = "free_through_other_tracer", .run = free_through_other_tracer},
    {.name = "make_without_memory", .run = make_without_memory},
    {.name = "arena_overflow_found_by_reset", .run = arena_overflow_found_by_reset},
    {.name = "arena_overflow_found_by_destroy", .run = arena_overflow_found_by_destroy},
    {.name = "arena_overflow_found_by_free", .run = arena_overflow_found_by_free},
    {.name = "arena_rewind_to_mark_reused_by_push", .run = arena_rewind_to_mark_reused_by_push},
    {.name = "arena_rewind_to_mark_before_resize", .run = arena_rewind_to_mark_before_resize},
    {.name = "arena_free_with_wrong_size", .run = arena_free_with_wrong_size},
    {.name = "arena_rewind_to_stale_mark", .run = arena_rewind_to_stale_mark},
    {.name = "arena_rewind_to_other_arena_mark", .run = arena_rewind_to_other_arena_mark},
    {.name = "arena_budget_below_fixed_cost", .run = arena_budget_below_fixed_cost},
    {.name = "arena_push_above_budget_is_logged", .run = arena_push_above_budget_is_logged},
    {.name = "arena_read_after_reset", .run = arena_read_after_reset},
};

static void exit_on_abort([[maybe_unused]] int signal_number) { _Exit(EXIT_FAILURE); }

int main(int argc, char *argv[]) {
#ifdef _WIN32
  _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
  if (signal(SIGABRT, exit_on_abort) == SIG_ERR) {
    fputs("cannot catch SIGABRT\n", stderr);
    return 2;
  }
  if (argc != 2) {
    fputs("usage: ox_memory_fatal_test SCENARIO\n", stderr);
    return 2;
  }
  for (size_t i = 0; i < sizeof scenarios / sizeof scenarios[0]; i++) {
    if (strcmp(argv[1], scenarios[i].name) != 0)
      continue;
    scenarios[i].run();
    fputs("ox-test: returned\n", stderr);
    return 1;
  }
  fprintf(stderr, "unknown scenario: %s\n", argv[1]);
  return 2;
}
