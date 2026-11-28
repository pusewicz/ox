#ifndef OX_MEMORY_H
#define OX_MEMORY_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

#ifndef OX_DEBUG
#define OX_DEBUG 0
#endif

typedef struct OxSourceLocation {
  const char *file;
  int line;
} OxSourceLocation;

#if OX_DEBUG
#define OX_HERE ((OxSourceLocation){.file = __FILE__, .line = __LINE__})
#else
#define OX_HERE ((OxSourceLocation){})
#endif

typedef void *OxAllocFunction(void *context, size_t size, size_t align, OxSourceLocation at);
typedef void *OxResizeFunction(void *context, void *ptr, size_t old_size, size_t new_size,
                               size_t align, OxSourceLocation at);
typedef void OxFreeFunction(void *context, void *ptr, size_t size, size_t align,
                            OxSourceLocation at);

typedef struct OxAllocator {
  const char *name;
  void *context;
  OxAllocFunction *alloc;
  OxResizeFunction *resize;
  OxFreeFunction *free;
  bool thread_safe;
} OxAllocator;

typedef enum OxDebugMode : uint8_t {
  OX_DEBUG_MODE_DEFAULT,
  OX_DEBUG_MODE_ON,
  OX_DEBUG_MODE_OFF,
} OxDebugMode;

[[__nodiscard__]] void *ox_alloc_at(const OxAllocator *allocator, size_t size, size_t align,
                                    OxSourceLocation at);
[[__nodiscard__]] void *ox_alloc_array_at(const OxAllocator *allocator, size_t count, size_t size,
                                          size_t align, OxSourceLocation at);
[[__nodiscard__]] void *ox_resize_at(const OxAllocator *allocator, void *ptr, size_t old_size,
                                     size_t new_size, size_t align, OxSourceLocation at);
void ox_free_at(const OxAllocator *allocator, void *ptr, size_t size, size_t align,
                OxSourceLocation at);

#define ox_alloc(allocator, size, align) ox_alloc_at((allocator), (size), (align), OX_HERE)
#define ox_resize(allocator, ptr, old_size, new_size, align)                                       \
  ox_resize_at((allocator), (ptr), (old_size), (new_size), (align), OX_HERE)
#define ox_free(allocator, ptr, size, align)                                                       \
  ox_free_at((allocator), (ptr), (size), (align), OX_HERE)
#define ox_new(allocator, T) ((typeof(T) *)ox_alloc_at((allocator), sizeof(T), alignof(T), OX_HERE))
#define ox_new_array(allocator, T, count)                                                          \
  ((typeof(T) *)ox_alloc_array_at((allocator), (count), sizeof(T), alignof(T), OX_HERE))

const OxAllocator *ox_heap_allocator(void);

typedef enum OxTraceOperation : uint8_t {
  OX_TRACE_ALLOC,
  OX_TRACE_RESIZE,
  OX_TRACE_FREE,
} OxTraceOperation;

typedef struct OxTraceEvent {
  const char *tracer;
  void *ptr;
  void *old_ptr;
  size_t old_size;
  size_t new_size;
  size_t align;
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
  size_t used_bytes;
  size_t held_bytes;
  size_t peak_used_bytes;
  size_t live_allocation_count;
} OxTracking;

typedef struct OxTracer OxTracer;

[[__nodiscard__]] OxTracer *ox_tracer_make(const OxAllocator *parent, OxTracerDesc desc);
const OxAllocator *ox_tracer_allocator(const OxTracer *tracer);
OxTracking ox_tracer_tracking(const OxTracer *tracer);
void ox_tracer_destroy(OxTracer *tracer);

typedef struct OxArenaDesc {
  const char *name;
  size_t block_size;
  size_t budget;
  OxDebugMode debug;
} OxArenaDesc;

typedef struct OxArena OxArena;

typedef struct OxArenaMark {
  const OxArena *arena;
  const void *block;
  const void *record;
  size_t serial;
  size_t offset;
  size_t used_bytes;
  size_t allocation_count;
} OxArenaMark;

[[__nodiscard__]] OxArena *ox_arena_make(const OxAllocator *parent, OxArenaDesc desc);
const OxAllocator *ox_arena_allocator(const OxArena *arena);
OxTracking ox_arena_tracking(const OxArena *arena);
size_t ox_arena_cycle_peak(const OxArena *arena);
void ox_arena_destroy(OxArena *arena);

[[__nodiscard__]] void *ox_arena_push_at(OxArena *arena, size_t size, size_t align,
                                         OxSourceLocation at);
void ox_arena_reset(OxArena *arena);
OxArenaMark ox_arena_mark(const OxArena *arena);
void ox_arena_rewind(OxArena *arena, OxArenaMark mark);
[[__nodiscard__, __gnu__::__format__(__printf__, 3, 4)]] char *
ox_arena_printf_at(OxArena *arena, OxSourceLocation at, const char *format, ...);
[[__nodiscard__, __gnu__::__format__(__printf__, 3, 0)]] char *
ox_arena_vprintf_at(OxArena *arena, OxSourceLocation at, const char *format, va_list args);

#define ox_arena_push(arena, size, align) ox_arena_push_at((arena), (size), (align), OX_HERE)
#define ox_arena_printf(arena, ...) ox_arena_printf_at((arena), OX_HERE, __VA_ARGS__)
#define ox_arena_vprintf(arena, format, args)                                                      \
  ox_arena_vprintf_at((arena), OX_HERE, (format), (args))

#endif
