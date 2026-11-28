#include "ox.h"

#include "check.h"

#include <stdint.h>
#include <string.h>

typedef struct Probe {
  OxAllocator allocator;
  isize used_bytes;
  isize live_count;
  bool fail;
} Probe;

static void *probe_alloc(void *context, isize size, isize align, OxSourceLocation at) {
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

static void *probe_resize(void *context, void *ptr, isize old_size, isize new_size, isize align,
                          OxSourceLocation at) {
  Probe *probe = context;
  if (probe->fail)
    return nullptr;
  void *resized = ox_resize_at(ox_heap_allocator(), ptr, old_size, new_size, align, at);
  if (resized != nullptr)
    probe->used_bytes = probe->used_bytes - old_size + new_size;
  return resized;
}

static void probe_free(void *context, void *ptr, isize size, isize align, OxSourceLocation at) {
  Probe *probe = context;
  ox_free_at(ox_heap_allocator(), ptr, size, align, at);
  probe->used_bytes -= size;
  probe->live_count--;
}

static void probe_init(Probe *probe, bool thread_safe) {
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

typedef struct EventLog {
  OxTraceEvent events[8];
  isize count;
} EventLog;

static void record_event(void *context, const OxTraceEvent *event) {
  EventLog *log = context;
  if (log->count < ox_countof(log->events))
    log->events[log->count] = *event;
  log->count++;
}

static bool is_aligned(const void *ptr, isize align) {
  return ((uptr)ptr & ((uptr)align - 1)) == 0;
}

static bool is_zero(const u8 *bytes, isize size) {
  for (isize i = 0; i < size; i++)
    if (bytes[i] != 0)
      return false;
  return true;
}

static void test_heap_allocator_identity(void) {
  const OxAllocator *heap = ox_heap_allocator();
  CHECK(heap != nullptr);
  if (heap == nullptr)
    return;
  CHECK(strcmp(heap->name, "heap") == 0);
  CHECK(heap->thread_safe);
}

static void test_heap_alloc_returns_zeroed_aligned_memory(void) {
  static const isize aligns[] = {1, 2, 4, 8, 16, 32, 64, 128, 4096};
  static const isize sizes[] = {1, 3, 100, 5000};
  const OxAllocator *heap = ox_heap_allocator();
  for (isize a = 0; a < ox_countof(aligns); a++) {
    for (isize s = 0; s < ox_countof(sizes); s++) {
      u8 *bytes = ox_alloc(heap, sizes[s], aligns[a]);
      CHECK(bytes != nullptr);
      if (bytes == nullptr)
        continue;
      CHECK(is_aligned(bytes, aligns[a]));
      CHECK(is_zero(bytes, sizes[s]));
      memset(bytes, 0xAB, (usize)sizes[s]);
      ox_free(heap, bytes, sizes[s], aligns[a]);
    }
  }
}

static void test_heap_resize_keeps_bytes_and_zeroes_new_part(void) {
  static const isize aligns[] = {8, 64, 4096};
  const OxAllocator *heap = ox_heap_allocator();
  for (isize a = 0; a < ox_countof(aligns); a++) {
    isize align = aligns[a];
    u8 *bytes = ox_alloc(heap, 10, align);
    CHECK(bytes != nullptr);
    if (bytes == nullptr)
      continue;
    for (isize i = 0; i < 10; i++)
      bytes[i] = (u8)(i + 1);

    u8 *grown = ox_resize(heap, bytes, 10, 1000, align);
    CHECK(grown != nullptr);
    if (grown == nullptr) {
      ox_free(heap, bytes, 10, align);
      continue;
    }
    CHECK(is_aligned(grown, align));
    bool kept = true;
    for (isize i = 0; i < 10; i++)
      if (grown[i] != i + 1)
        kept = false;
    CHECK(kept);
    CHECK(is_zero(grown + 10, 990));

    u8 *shrunk = ox_resize(heap, grown, 1000, 5, align);
    CHECK(shrunk != nullptr);
    if (shrunk == nullptr) {
      ox_free(heap, grown, 1000, align);
      continue;
    }
    CHECK(is_aligned(shrunk, align));
    CHECK(shrunk[4] == 5);
    ox_free(heap, shrunk, 5, align);
  }
}

typedef struct Wide {
  alignas(64) u8 bytes[64];
} Wide;

static void test_new_uses_type_size_and_alignment(void) {
  const OxAllocator *heap = ox_heap_allocator();
  Wide *wide = ox_new(heap, Wide);
  CHECK(wide != nullptr);
  if (wide != nullptr) {
    CHECK(is_aligned(wide, (isize)alignof(Wide)));
    CHECK(is_zero(wide->bytes, ox_sizeof(wide->bytes)));
    ox_free(heap, wide, ox_sizeof(*wide), (isize)alignof(Wide));
  }

  u32 *values = ox_new_array(heap, u32, 16);
  CHECK(values != nullptr);
  if (values != nullptr) {
    CHECK(is_aligned(values, (isize)alignof(u32)));
    CHECK(is_zero((const u8 *)values, 16 * ox_sizeof(*values)));
    ox_free(heap, values, 16 * ox_sizeof(*values), (isize)alignof(u32));
  }
}

static void test_new_array_returns_null_when_size_overflows(void) {
  CHECK(ox_new_array(ox_heap_allocator(), u64, ISIZE_MAX) == nullptr);
}

static void test_here_gives_call_site_only_in_debug_builds(void) {
#if OX_DEBUG
  OxSourceLocation at = OX_HERE;
  i32 line = __LINE__ - 1;
  CHECK(at.file != nullptr && strstr(at.file, "memory_test.c") != nullptr);
  CHECK(at.line == line);
#else
  OxSourceLocation at = OX_HERE;
  CHECK(at.file == nullptr);
  CHECK(at.line == 0);
#endif
}

static void test_tracer_counts_bytes(OxDebugMode debug) {
  Probe probe;
  probe_init(&probe, false);
  OxTracer *tracer =
      ox_tracer_make(&probe.allocator, (OxTracerDesc){.name = "counts", .debug = debug});
  const OxAllocator *traced = ox_tracer_allocator(tracer);

  OxTracking start = ox_tracer_tracking(tracer);
  CHECK(start.used_bytes == 0);
  CHECK(start.peak_used_bytes == 0);
  CHECK(start.live_allocation_count == 0);
  CHECK(start.held_bytes == probe.used_bytes);

  void *first = ox_alloc(traced, 100, 8);
  void *second = ox_alloc(traced, 50, 8);
  OxTracking both = ox_tracer_tracking(tracer);
  CHECK(both.used_bytes == 150);
  CHECK(both.peak_used_bytes == 150);
  CHECK(both.live_allocation_count == 2);
  CHECK(both.held_bytes == probe.used_bytes);
  if (debug == OX_DEBUG_MODE_ON)
    CHECK(both.held_bytes > start.held_bytes + 150);
  else
    CHECK(both.held_bytes == start.held_bytes + 150);

  ox_free(traced, first, 100, 8);
  void *resized = ox_resize(traced, second, 50, 200, 8);
  CHECK(resized != nullptr);
  OxTracking grown = ox_tracer_tracking(tracer);
  CHECK(grown.used_bytes == 200);
  CHECK(grown.peak_used_bytes == 200);
  CHECK(grown.live_allocation_count == 1);
  CHECK(grown.held_bytes == probe.used_bytes);

  ox_free(traced, resized, 200, 8);
  OxTracking end = ox_tracer_tracking(tracer);
  CHECK(end.used_bytes == 0);
  CHECK(end.peak_used_bytes == 200);
  CHECK(end.live_allocation_count == 0);
  CHECK(end.held_bytes == start.held_bytes);

  ox_tracer_destroy(tracer);
  CHECK(probe.used_bytes == 0);
  CHECK(probe.live_count == 0);
}

static void test_tracer_copies_name_and_follows_parent_thread_safety(void) {
  char name[] = "copied";
  Probe probe;
  probe_init(&probe, false);
  OxTracer *tracer = ox_tracer_make(&probe.allocator, (OxTracerDesc){.name = name});
  name[0] = 'X';
  CHECK(strcmp(ox_tracer_allocator(tracer)->name, "copied") == 0);
  CHECK(!ox_tracer_allocator(tracer)->thread_safe);
  ox_tracer_destroy(tracer);
  CHECK(probe.used_bytes == 0);

  OxTracer *unnamed = ox_tracer_make(ox_heap_allocator(), (OxTracerDesc){});
  CHECK(strcmp(ox_tracer_allocator(unnamed)->name, "tracer") == 0);
  CHECK(ox_tracer_allocator(unnamed)->thread_safe);
  ox_tracer_destroy(unnamed);
}

static void test_tracer_sends_events_to_sink(OxDebugMode debug) {
  EventLog log = {};
  OxTracerDesc desc = {
      .name = "events",
      .sink = record_event,
      .sink_context = &log,
      .debug = debug,
  };
  OxTracer *tracer = ox_tracer_make(ox_heap_allocator(), desc);
  const OxAllocator *traced = ox_tracer_allocator(tracer);

  void *ptr = ox_alloc(traced, 32, 16);
  uptr first = (uptr)ptr;
  void *grown = ox_resize(traced, ptr, 32, 64, 16);
  uptr second = (uptr)grown;
  ox_free(traced, grown, 64, 16);

  CHECK(log.count == 3);
  if (log.count != 3) {
    ox_tracer_destroy(tracer);
    return;
  }
  const OxTraceEvent *alloc = &log.events[0];
  CHECK(alloc->operation == OX_TRACE_ALLOC);
  CHECK(strcmp(alloc->tracer, "events") == 0);
  CHECK((uptr)alloc->ptr == first);
  CHECK(alloc->old_ptr == nullptr);
  CHECK(alloc->old_size == 0);
  CHECK(alloc->new_size == 32);
  CHECK(alloc->align == 16);

  const OxTraceEvent *resize = &log.events[1];
  CHECK(resize->operation == OX_TRACE_RESIZE);
  CHECK((uptr)resize->old_ptr == first);
  CHECK((uptr)resize->ptr == second);
  CHECK(resize->old_size == 32);
  CHECK(resize->new_size == 64);
  CHECK(resize->align == 16);

  const OxTraceEvent *release = &log.events[2];
  CHECK(release->operation == OX_TRACE_FREE);
  CHECK((uptr)release->ptr == second);
  CHECK(release->old_size == 64);
  CHECK(release->new_size == 0);
  CHECK(release->align == 16);

#if OX_DEBUG
  CHECK(alloc->at.file != nullptr && strstr(alloc->at.file, "memory_test.c") != nullptr);
  CHECK(resize->at.line == alloc->at.line + 2);
  CHECK(release->at.line == alloc->at.line + 4);
#endif
  ox_tracer_destroy(tracer);
}

static void test_tracer_keeps_state_when_parent_fails(OxDebugMode debug) {
  Probe probe;
  probe_init(&probe, false);
  EventLog log = {};
  OxTracerDesc desc = {
      .name = "failing",
      .sink = record_event,
      .sink_context = &log,
      .debug = debug,
  };
  OxTracer *tracer = ox_tracer_make(&probe.allocator, desc);
  const OxAllocator *traced = ox_tracer_allocator(tracer);

  u8 *bytes = ox_alloc(traced, 8, 8);
  CHECK(bytes != nullptr);
  if (bytes == nullptr) {
    ox_tracer_destroy(tracer);
    return;
  }
  bytes[0] = 42;
  OxTracking before = ox_tracer_tracking(tracer);

  probe.fail = true;
  CHECK(ox_alloc(traced, 16, 8) == nullptr);
  CHECK(ox_resize(traced, bytes, 8, 4096, 8) == nullptr);
  probe.fail = false;

  OxTracking after = ox_tracer_tracking(tracer);
  CHECK(after.used_bytes == before.used_bytes);
  CHECK(after.held_bytes == before.held_bytes);
  CHECK(after.live_allocation_count == before.live_allocation_count);
  CHECK(bytes[0] == 42);
  CHECK(log.count == 3);
  CHECK(log.events[1].operation == OX_TRACE_ALLOC && log.events[1].ptr == nullptr);
  CHECK(log.events[2].operation == OX_TRACE_RESIZE && log.events[2].ptr == nullptr);

  ox_free(traced, bytes, 8, 8);
  CHECK(ox_tracer_tracking(tracer).used_bytes == 0);
  ox_tracer_destroy(tracer);
  CHECK(probe.used_bytes == 0);
}

static void test_tracer_returns_zeroed_aligned_memory(OxDebugMode debug) {
  static const isize aligns[] = {1, 8, 64, 4096};
  OxTracer *tracer =
      ox_tracer_make(ox_heap_allocator(), (OxTracerDesc){.name = "aligned", .debug = debug});
  const OxAllocator *traced = ox_tracer_allocator(tracer);
  for (isize a = 0; a < ox_countof(aligns); a++) {
    u8 *bytes = ox_alloc(traced, 100, aligns[a]);
    CHECK(bytes != nullptr);
    if (bytes == nullptr)
      continue;
    CHECK(is_aligned(bytes, aligns[a]));
    CHECK(is_zero(bytes, 100));
    memset(bytes, 0xCD, 100);

    u8 *grown = ox_resize(traced, bytes, 100, 300, aligns[a]);
    CHECK(grown != nullptr);
    if (grown == nullptr) {
      ox_free(traced, bytes, 100, aligns[a]);
      continue;
    }
    CHECK(is_aligned(grown, aligns[a]));
    CHECK(grown[99] == 0xCD);
    CHECK(is_zero(grown + 100, 200));
    ox_free(traced, grown, 300, aligns[a]);
  }
  CHECK(ox_tracer_tracking(tracer).used_bytes == 0);
  ox_tracer_destroy(tracer);
}

static void test_tracer_held_bytes_match_parent_tracer_used_bytes(void) {
  OxTracer *outer = ox_tracer_make(ox_heap_allocator(),
                                   (OxTracerDesc){.name = "outer", .debug = OX_DEBUG_MODE_ON});
  OxTracer *inner = ox_tracer_make(ox_tracer_allocator(outer),
                                   (OxTracerDesc){.name = "inner", .debug = OX_DEBUG_MODE_ON});
  CHECK(ox_tracer_tracking(inner).held_bytes == ox_tracer_tracking(outer).used_bytes);

  void *ptr = ox_alloc(ox_tracer_allocator(inner), 40, 8);
  CHECK(ox_tracer_tracking(inner).held_bytes == ox_tracer_tracking(outer).used_bytes);
  ox_free(ox_tracer_allocator(inner), ptr, 40, 8);

  ox_tracer_destroy(inner);
  CHECK(ox_tracer_tracking(outer).used_bytes == 0);
  ox_tracer_destroy(outer);
}

static void test_tracer_make_returns_null_when_parent_fails(void) {
  Probe probe;
  probe_init(&probe, false);
  probe.fail = true;
  CHECK(ox_tracer_make(&probe.allocator, (OxTracerDesc){.name = "never"}) == nullptr);
  CHECK(probe.used_bytes == 0);
  CHECK(probe.live_count == 0);
}

static void test_tracer_leak_without_debug_is_not_fatal(void) {
  Probe probe;
  probe_init(&probe, false);
  OxTracer *tracer =
      ox_tracer_make(&probe.allocator, (OxTracerDesc){.name = "quiet", .debug = OX_DEBUG_MODE_OFF});
  void *leaked = ox_alloc(ox_tracer_allocator(tracer), 24, 8);
  ox_tracer_destroy(tracer);
  CHECK(probe.live_count == 1);
  ox_free(&probe.allocator, leaked, 24, 8);
  CHECK(probe.used_bytes == 0);
}

static void test_tracer_default_debug_mode_follows_build(void) {
  OxTracer *tracer = ox_tracer_make(ox_heap_allocator(), (OxTracerDesc){.name = "default"});
  const OxAllocator *traced = ox_tracer_allocator(tracer);
  OxTracking start = ox_tracer_tracking(tracer);
  void *ptr = ox_alloc(traced, 16, 8);
  OxTracking after = ox_tracer_tracking(tracer);
#if OX_DEBUG
  CHECK(after.held_bytes > start.held_bytes + 16);
#else
  CHECK(after.held_bytes == start.held_bytes + 16);
#endif
  ox_free(traced, ptr, 16, 8);
  ox_tracer_destroy(tracer);
}

int main(void) {
  test_heap_allocator_identity();
  test_heap_alloc_returns_zeroed_aligned_memory();
  test_heap_resize_keeps_bytes_and_zeroes_new_part();
  test_new_uses_type_size_and_alignment();
  test_new_array_returns_null_when_size_overflows();
  test_here_gives_call_site_only_in_debug_builds();

  static const OxDebugMode modes[] = {OX_DEBUG_MODE_ON, OX_DEBUG_MODE_OFF};
  for (isize m = 0; m < ox_countof(modes); m++) {
    test_tracer_counts_bytes(modes[m]);
    test_tracer_sends_events_to_sink(modes[m]);
    test_tracer_keeps_state_when_parent_fails(modes[m]);
    test_tracer_returns_zeroed_aligned_memory(modes[m]);
  }
  test_tracer_copies_name_and_follows_parent_thread_safety();
  test_tracer_held_bytes_match_parent_tracer_used_bytes();
  test_tracer_make_returns_null_when_parent_fails();
  test_tracer_leak_without_debug_is_not_fatal();
  test_tracer_default_debug_mode_follows_build();
  return failures == 0 ? 0 : 1;
}
