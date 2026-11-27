#include "fatal.h"
#include "ox.h"

#include <assert.h>
#include <stdatomic.h>
#include <stdckdint.h>
#include <string.h>

typedef struct TraceHeader TraceHeader;
struct TraceHeader {
  TraceHeader *prev;
  TraceHeader *next;
  const OxTracer *owner;
  size_t size;
  size_t align;
  OxSourceLocation at;
};

struct OxTracer {
  OxAllocator allocator;
  const OxAllocator *parent;
  OxTraceSink *sink;
  void *sink_context;
  TraceHeader live;
  size_t object_size;
  atomic_size_t used_bytes;
  atomic_size_t held_bytes;
  atomic_size_t peak_used_bytes;
  atomic_size_t live_allocation_count;
  atomic_bool locked;
  bool debug;
  char name[];
};

static constexpr OxSourceLocation NOWHERE = {};

static const char *file_of(OxSourceLocation at) { return at.file != nullptr ? at.file : "unknown"; }

static const char *allocator_name(const OxAllocator *allocator) {
  return allocator->name != nullptr ? allocator->name : "unnamed";
}

static const char *plural(size_t count) { return count == 1 ? "" : "s"; }

static bool debug_enabled(OxDebugMode mode) {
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

static void lock(OxTracer *tracer) {
  while (atomic_exchange_explicit(&tracer->locked, true, memory_order_acquire))
    continue;
}

static void unlock(OxTracer *tracer) {
  atomic_store_explicit(&tracer->locked, false, memory_order_release);
}

static size_t adjust(atomic_size_t *counter, size_t removed, size_t added) {
  if (added >= removed)
    return atomic_fetch_add_explicit(counter, added - removed, memory_order_relaxed) + added -
           removed;
  return atomic_fetch_sub_explicit(counter, removed - added, memory_order_relaxed) - removed +
         added;
}

static void raise_peak(OxTracer *tracer, size_t used) {
  size_t peak = atomic_load_explicit(&tracer->peak_used_bytes, memory_order_relaxed);
  while (peak < used)
    if (atomic_compare_exchange_weak_explicit(&tracer->peak_used_bytes, &peak, used,
                                              memory_order_relaxed, memory_order_relaxed))
      return;
}

static void record(OxTracer *tracer, size_t old_used, size_t new_used, size_t old_held,
                   size_t new_held) {
  size_t used = adjust(&tracer->used_bytes, old_used, new_used);
  adjust(&tracer->held_bytes, old_held, new_held);
  raise_peak(tracer, used);
}

static void count_live(OxTracer *tracer, bool added) {
  if (added)
    atomic_fetch_add_explicit(&tracer->live_allocation_count, 1, memory_order_relaxed);
  else
    atomic_fetch_sub_explicit(&tracer->live_allocation_count, 1, memory_order_relaxed);
}

static void emit(const OxTracer *tracer, OxTraceEvent event) {
  if (tracer->sink == nullptr)
    return;
  event.tracer = tracer->name;
  tracer->sink(tracer->sink_context, &event);
}

static size_t header_align(size_t align) {
  return align > alignof(TraceHeader) ? align : alignof(TraceHeader);
}

static size_t header_offset(size_t align) {
  size_t block_align = header_align(align);
  return (sizeof(TraceHeader) + block_align - 1) & ~(block_align - 1);
}

static TraceHeader *header_of(void *ptr) {
  return (TraceHeader *)((char *)ptr - sizeof(TraceHeader));
}

static void link_header(OxTracer *tracer, TraceHeader *header) {
  lock(tracer);
  header->owner = tracer;
  header->prev = &tracer->live;
  header->next = tracer->live.next;
  tracer->live.next->prev = header;
  tracer->live.next = header;
  unlock(tracer);
}

static void unlink_header(OxTracer *tracer, TraceHeader *header) {
  lock(tracer);
  header->prev->next = header->next;
  header->next->prev = header->prev;
  unlock(tracer);
}

static TraceHeader *checked_header(const OxTracer *tracer, const char *operation, void *ptr,
                                   size_t size, size_t align, OxSourceLocation at) {
  TraceHeader *header = header_of(ptr);
  if (header->owner != tracer)
    ox_fatal("tracer '%s': %s of %p at %s:%d, but the block does not belong to this tracer",
             tracer->name, operation, ptr, file_of(at), at.line);
  if (header->size != size || header->align != align)
    ox_fatal("tracer '%s': %s of %zu bytes with alignment %zu at %s:%d, but the block has %zu "
             "bytes with alignment %zu from %s:%d",
             tracer->name, operation, size, align, file_of(at), at.line, header->size,
             header->align, file_of(header->at), header->at.line);
  return header;
}

static void *plain_alloc(OxTracer *tracer, size_t size, size_t align, OxSourceLocation at) {
  void *ptr = ox_alloc_at(tracer->parent, size, align, at);
  if (ptr == nullptr)
    return nullptr;
  record(tracer, 0, size, 0, size);
  count_live(tracer, true);
  return ptr;
}

static void *debug_alloc(OxTracer *tracer, size_t size, size_t align, OxSourceLocation at) {
  size_t offset = header_offset(align);
  size_t total = 0;
  if (ckd_add(&total, size, offset))
    return nullptr;
  char *block = ox_alloc_at(tracer->parent, total, header_align(align), at);
  if (block == nullptr)
    return nullptr;
  char *ptr = block + offset;
  TraceHeader *header = header_of(ptr);
  header->size = size;
  header->align = align;
  header->at = at;
  link_header(tracer, header);
  record(tracer, 0, size, 0, total);
  count_live(tracer, true);
  return ptr;
}

static void *tracer_alloc(void *context, size_t size, size_t align, OxSourceLocation at) {
  OxTracer *tracer = context;
  void *ptr =
      tracer->debug ? debug_alloc(tracer, size, align, at) : plain_alloc(tracer, size, align, at);
  emit(tracer, (OxTraceEvent){
                   .operation = OX_TRACE_ALLOC,
                   .ptr = ptr,
                   .new_size = size,
                   .align = align,
                   .at = at,
               });
  return ptr;
}

static void *plain_resize(OxTracer *tracer, void *ptr, size_t old_size, size_t new_size,
                          size_t align, OxSourceLocation at) {
  void *resized = ox_resize_at(tracer->parent, ptr, old_size, new_size, align, at);
  if (resized != nullptr)
    record(tracer, old_size, new_size, old_size, new_size);
  return resized;
}

static void *debug_resize(OxTracer *tracer, void *ptr, size_t old_size, size_t new_size,
                          size_t align, OxSourceLocation at) {
  TraceHeader *header = checked_header(tracer, "resize", ptr, old_size, align, at);
  size_t offset = header_offset(align);
  size_t old_total = old_size + offset;
  size_t new_total = 0;
  if (ckd_add(&new_total, new_size, offset))
    return nullptr;
  unlink_header(tracer, header);
  char *block = ox_resize_at(tracer->parent, (char *)ptr - offset, old_total, new_total,
                             header_align(align), at);
  if (block == nullptr) {
    link_header(tracer, header);
    return nullptr;
  }
  char *resized = block + offset;
  TraceHeader *moved = header_of(resized);
  moved->size = new_size;
  moved->at = at;
  link_header(tracer, moved);
  record(tracer, old_size, new_size, old_total, new_total);
  return resized;
}

static void *tracer_resize(void *context, void *ptr, size_t old_size, size_t new_size, size_t align,
                           OxSourceLocation at) {
  OxTracer *tracer = context;
  void *resized = tracer->debug ? debug_resize(tracer, ptr, old_size, new_size, align, at)
                                : plain_resize(tracer, ptr, old_size, new_size, align, at);
  emit(tracer, (OxTraceEvent){
                   .operation = OX_TRACE_RESIZE,
                   .ptr = resized,
                   .old_ptr = ptr,
                   .old_size = old_size,
                   .new_size = new_size,
                   .align = align,
                   .at = at,
               });
  return resized;
}

static void tracer_free(void *context, void *ptr, size_t size, size_t align, OxSourceLocation at) {
  OxTracer *tracer = context;
  if (tracer->debug) {
    TraceHeader *header = checked_header(tracer, "free", ptr, size, align, at);
    size_t offset = header_offset(align);
    unlink_header(tracer, header);
    ox_free_at(tracer->parent, (char *)ptr - offset, size + offset, header_align(align), at);
    record(tracer, size, 0, size + offset, 0);
  } else {
    ox_free_at(tracer->parent, ptr, size, align, at);
    record(tracer, size, 0, size, 0);
  }
  count_live(tracer, false);
  emit(tracer, (OxTraceEvent){
                   .operation = OX_TRACE_FREE,
                   .ptr = ptr,
                   .old_size = size,
                   .align = align,
                   .at = at,
               });
}

OxTracer *ox_tracer_make(const OxAllocator *parent, OxTracerDesc desc) {
  assert(parent != nullptr);
  const char *name = desc.name != nullptr ? desc.name : "tracer";
  size_t name_size = strlen(name) + 1;
  size_t object_size = sizeof(OxTracer) + name_size;
  OxTracer *tracer = ox_alloc_at(parent, object_size, alignof(OxTracer), NOWHERE);
  if (tracer == nullptr)
    ox_fatal("out of memory: %zu bytes from allocator '%s'", object_size, allocator_name(parent));

  memcpy(tracer->name, name, name_size);
  tracer->allocator = (OxAllocator){
      .name = tracer->name,
      .context = tracer,
      .alloc = tracer_alloc,
      .resize = tracer_resize,
      .free = tracer_free,
      .thread_safe = parent->thread_safe,
  };
  tracer->parent = parent;
  tracer->sink = desc.sink;
  tracer->sink_context = desc.sink_context;
  tracer->live.prev = &tracer->live;
  tracer->live.next = &tracer->live;
  tracer->object_size = object_size;
  tracer->debug = debug_enabled(desc.debug);
  atomic_init(&tracer->used_bytes, 0);
  atomic_init(&tracer->held_bytes, object_size);
  atomic_init(&tracer->peak_used_bytes, 0);
  atomic_init(&tracer->live_allocation_count, 0);
  atomic_init(&tracer->locked, false);
  return tracer;
}

const OxAllocator *ox_tracer_allocator(const OxTracer *tracer) {
  assert(tracer != nullptr);
  return &tracer->allocator;
}

OxTracking ox_tracer_tracking(const OxTracer *tracer) {
  assert(tracer != nullptr);
  return (OxTracking){
      .used_bytes = atomic_load_explicit(&tracer->used_bytes, memory_order_relaxed),
      .held_bytes = atomic_load_explicit(&tracer->held_bytes, memory_order_relaxed),
      .peak_used_bytes = atomic_load_explicit(&tracer->peak_used_bytes, memory_order_relaxed),
      .live_allocation_count =
          atomic_load_explicit(&tracer->live_allocation_count, memory_order_relaxed),
  };
}

static void report_leak(const OxTracer *tracer, size_t used, size_t count) {
  if (!tracer->debug) {
    ox_report("tracer '%s' leaked %zu bytes in %zu allocation%s", tracer->name, used, count,
              plural(count));
    return;
  }
  for (const TraceHeader *header = tracer->live.next; header != &tracer->live;
       header = header->next)
    ox_report("tracer '%s' leaked %zu bytes at %s:%d", tracer->name, header->size,
              file_of(header->at), header->at.line);
  ox_fatal("tracer '%s' leaked %zu bytes in %zu allocation%s", tracer->name, used, count,
           plural(count));
}

void ox_tracer_destroy(OxTracer *tracer) {
  if (tracer == nullptr)
    return;
  OxTracking tracking = ox_tracer_tracking(tracer);
  if (tracking.used_bytes > 0 || tracking.live_allocation_count > 0)
    report_leak(tracer, tracking.used_bytes, tracking.live_allocation_count);
  ox_free_at(tracer->parent, tracer, tracer->object_size, alignof(OxTracer), NOWHERE);
}
