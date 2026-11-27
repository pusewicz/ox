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
