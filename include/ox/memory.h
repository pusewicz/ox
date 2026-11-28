#ifndef OX_MEMORY_H
#define OX_MEMORY_H

#include "ox/types.h"

#ifndef OX_DEBUG
#define OX_DEBUG 0
#endif

typedef struct OxSourceLocation {
  const char *file;
  i32 line;
} OxSourceLocation;

#if OX_DEBUG
#define OX_HERE ((OxSourceLocation){.file = __FILE__, .line = __LINE__})
#else
#define OX_HERE ((OxSourceLocation){})
#endif

typedef void *OxAllocFunction(void *context, isize size, isize align, OxSourceLocation at);
typedef void *OxResizeFunction(void *context, void *ptr, isize old_size, isize new_size,
                               isize align, OxSourceLocation at);
typedef void OxFreeFunction(void *context, void *ptr, isize size, isize align, OxSourceLocation at);

typedef struct OxAllocator {
  const char *name;
  void *context;
  OxAllocFunction *alloc;
  OxResizeFunction *resize;
  OxFreeFunction *free;
  bool thread_safe;
} OxAllocator;

typedef enum OxDebugMode : u8 {
  OX_DEBUG_MODE_DEFAULT,
  OX_DEBUG_MODE_ON,
  OX_DEBUG_MODE_OFF,
} OxDebugMode;

[[__nodiscard__]] void *ox_alloc_at(const OxAllocator *allocator, isize size, isize align,
                                    OxSourceLocation at);
[[__nodiscard__]] void *ox_alloc_array_at(const OxAllocator *allocator, isize count, isize size,
                                          isize align, OxSourceLocation at);
[[__nodiscard__]] void *ox_resize_at(const OxAllocator *allocator, void *ptr, isize old_size,
                                     isize new_size, isize align, OxSourceLocation at);
void ox_free_at(const OxAllocator *allocator, void *ptr, isize size, isize align,
                OxSourceLocation at);

#define ox_alloc(allocator, size, align) ox_alloc_at((allocator), (size), (align), OX_HERE)
#define ox_resize(allocator, ptr, old_size, new_size, align)                                       \
  ox_resize_at((allocator), (ptr), (old_size), (new_size), (align), OX_HERE)
#define ox_free(allocator, ptr, size, align)                                                       \
  ox_free_at((allocator), (ptr), (size), (align), OX_HERE)
#define ox_new(allocator, T)                                                                       \
  ((typeof(T) *)ox_alloc_at((allocator), ox_sizeof(T), (isize)alignof(T), OX_HERE))
#define ox_new_array(allocator, T, count)                                                          \
  ((typeof(T) *)ox_alloc_array_at((allocator), (count), ox_sizeof(T), (isize)alignof(T), OX_HERE))

const OxAllocator *ox_heap_allocator(void);

typedef enum OxTraceOperation : u8 {
  OX_TRACE_ALLOC,
  OX_TRACE_RESIZE,
  OX_TRACE_FREE,
} OxTraceOperation;

typedef struct OxTraceEvent {
  const char *tracer;
  void *ptr;
  void *old_ptr;
  isize old_size;
  isize new_size;
  isize align;
  OxSourceLocation at;
  OxTraceOperation operation;
} OxTraceEvent;

typedef void OxTraceSink(void *context, const OxTraceEvent *event);

typedef struct OxTracerDesc {
  const char *name;
  OxTraceSink *sink;
  void *sink_context;
  OxDebugMode debug;
} OxTracerDesc;

typedef struct OxTracking {
  isize used_bytes;
  isize held_bytes;
  isize peak_used_bytes;
  isize live_allocation_count;
} OxTracking;

typedef struct OxTracer OxTracer;

[[__nodiscard__]] OxTracer *ox_tracer_make(const OxAllocator *parent, OxTracerDesc desc);
const OxAllocator *ox_tracer_allocator(const OxTracer *tracer);
OxTracking ox_tracer_tracking(const OxTracer *tracer);
void ox_tracer_destroy(OxTracer *tracer);

#endif
