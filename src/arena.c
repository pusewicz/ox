#include "internal.h"
#include "ox.h"

#include <assert.h>
#include <stdckdint.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef __SANITIZE_ADDRESS__
#define OX_ASAN 1
#elifdef __has_feature
#if __has_feature(address_sanitizer)
#define OX_ASAN 1
#endif
#endif
#ifndef OX_ASAN
#define OX_ASAN 0
#endif

#if OX_ASAN
#include <sanitizer/asan_interface.h>
#endif

static constexpr size_t DEFAULT_BLOCK_SIZE = 65'536;
static constexpr size_t RED_ZONE_SIZE = 16;
static constexpr unsigned char RED_ZONE_BYTE = 0xFD;
static constexpr unsigned char RELEASED_BYTE = 0xDD;
static constexpr size_t BLOCK_ALIGN = alignof(max_align_t);

typedef struct ArenaBlock ArenaBlock;
struct ArenaBlock {
  ArenaBlock *next;
  size_t capacity;
  size_t offset;
  size_t request_size;
};

static constexpr size_t BLOCK_HEADER = (sizeof(ArenaBlock) + BLOCK_ALIGN - 1) & ~(BLOCK_ALIGN - 1);

typedef struct ArenaRecord ArenaRecord;
struct ArenaRecord {
  const OxArena *owner;
  ArenaBlock *block;
  ArenaRecord *prev;
  size_t serial;
  size_t start;
  size_t size;
  size_t align;
  OxSourceLocation at;
};

struct OxArena {
  OxAllocator allocator;
  const OxAllocator *parent;
  ArenaBlock *first;
  ArenaBlock *current;
  ArenaRecord *last_record;
  size_t block_size;
  size_t budget;
  size_t object_size;
  size_t used_bytes;
  size_t held_bytes;
  size_t peak_used_bytes;
  size_t cycle_peak_used_bytes;
  size_t live_allocation_count;
  size_t last_serial;
  bool debug;
  char name[];
};

typedef struct Placement {
  size_t start;
  size_t user;
  size_t end;
} Placement;

static void expose([[maybe_unused]] void *ptr, [[maybe_unused]] size_t size) {
#if OX_ASAN
  ASAN_UNPOISON_MEMORY_REGION(ptr, size);
#endif
}

static void hide([[maybe_unused]] void *ptr, [[maybe_unused]] size_t size) {
#if OX_ASAN
  ASAN_POISON_MEMORY_REGION(ptr, size);
#endif
}

static char *block_data(const ArenaBlock *block) { return (char *)block + BLOCK_HEADER; }

static char *record_user(ArenaRecord *record) { return (char *)(record + 1); }

static size_t padding_for(const char *ptr, size_t align) {
  uintptr_t address = (uintptr_t)ptr;
  return (size_t)((align - (address & (align - 1))) & (align - 1));
}

static size_t prefix_size(const OxArena *arena) { return arena->debug ? sizeof(ArenaRecord) : 0; }

static size_t suffix_size(const OxArena *arena) { return arena->debug ? RED_ZONE_SIZE : 0; }

static size_t user_align(const OxArena *arena, size_t align) {
  if (arena->debug && align < alignof(ArenaRecord))
    return alignof(ArenaRecord);
  return align;
}

static bool place(const OxArena *arena, const ArenaBlock *block, size_t size, size_t align,
                  Placement *placement) {
  size_t cursor = 0;
  if (ckd_add(&cursor, block->offset, prefix_size(arena)))
    return false;
  if (cursor > block->capacity)
    return false;
  size_t user = 0;
  if (ckd_add(&user, cursor, padding_for(block_data(block) + cursor, user_align(arena, align))))
    return false;
  size_t end = 0;
  if (ckd_add(&end, user, size))
    return false;
  if (ckd_add(&end, end, suffix_size(arena)))
    return false;
  if (end > block->capacity)
    return false;
  *placement = (Placement){.start = block->offset, .user = user, .end = end};
  return true;
}

static bool fresh_need(const OxArena *arena, size_t size, size_t align, size_t *need) {
  size_t total = size;
  if (ckd_add(&total, total, prefix_size(arena)))
    return false;
  if (ckd_add(&total, total, user_align(arena, align) - 1))
    return false;
  if (ckd_add(&total, total, suffix_size(arena)))
    return false;
  *need = total;
  return true;
}

static void add_used(OxArena *arena, size_t size) {
  arena->used_bytes += size;
  if (arena->used_bytes > arena->peak_used_bytes)
    arena->peak_used_bytes = arena->used_bytes;
  if (arena->used_bytes > arena->cycle_peak_used_bytes)
    arena->cycle_peak_used_bytes = arena->used_bytes;
}

static void write_red_zone(char *zone) {
  expose(zone, RED_ZONE_SIZE);
  memset(zone, RED_ZONE_BYTE, RED_ZONE_SIZE);
  hide(zone, RED_ZONE_SIZE);
}

static void check_red_zone(const OxArena *arena, ArenaRecord *record) {
  unsigned char *zone = (unsigned char *)record_user(record) + record->size;
  expose(zone, RED_ZONE_SIZE);
  for (size_t i = 0; i < RED_ZONE_SIZE; i++)
    if (zone[i] != RED_ZONE_BYTE)
      ox_fatal("arena '%s': push of %zu bytes at %s:%d wrote past its end", arena->name,
               record->size, ox_location_file(record->at), record->at.line);
  hide(zone, RED_ZONE_SIZE);
}

static void check_red_zones_after(const OxArena *arena, const ArenaRecord *stop) {
  for (ArenaRecord *record = arena->last_record; record != stop; record = record->prev)
    check_red_zone(arena, record);
}

static void release_range(ArenaBlock *block, size_t from, size_t to) {
  if (to <= from)
    return;
  char *data = block_data(block);
  expose(data + from, to - from);
  memset(data + from, RELEASED_BYTE, to - from);
  hide(data + from, to - from);
}

static ArenaRecord *checked_record(const OxArena *arena, const char *operation, void *ptr,
                                   size_t size, size_t align, OxSourceLocation at) {
  ArenaRecord *record = (ArenaRecord *)((char *)ptr - sizeof(ArenaRecord));
  if (record->owner != arena)
    ox_fatal("arena '%s': %s of %p at %s:%d, but the push does not belong to this arena",
             arena->name, operation, ptr, ox_location_file(at), at.line);
  if (record->size != size || record->align != align)
    ox_fatal("arena '%s': %s of %zu bytes with alignment %zu at %s:%d, but the push has %zu "
             "bytes with alignment %zu from %s:%d",
             arena->name, operation, size, align, ox_location_file(at), at.line, record->size,
             record->align, ox_location_file(record->at), record->at.line);
  return record;
}

static ArenaBlock *new_block(OxArena *arena, ArenaBlock *next, size_t need, size_t size,
                             OxSourceLocation at) {
  size_t capacity = need > arena->block_size ? need : arena->block_size;
  size_t request = 0;
  if (ckd_add(&request, BLOCK_HEADER, capacity))
    return nullptr;
  if (arena->budget != 0) {
    size_t room = arena->budget - arena->held_bytes;
    if (request > room) {
      if (room < BLOCK_HEADER || room - BLOCK_HEADER < need) {
        if (arena->debug)
          ox_report("arena '%s': push of %zu bytes at %s:%d goes above the budget of %zu bytes",
                    arena->name, size, ox_location_file(at), at.line, arena->budget);
        return nullptr;
      }
      request = room;
      capacity = room - BLOCK_HEADER;
    }
  }
  ArenaBlock *block = ox_alloc_at(arena->parent, request, BLOCK_ALIGN, at);
  if (block == nullptr)
    return nullptr;
  *block = (ArenaBlock){.next = next, .capacity = capacity, .request_size = request};
  if (arena->current == nullptr)
    arena->first = block;
  else
    arena->current->next = block;
  arena->held_bytes += request;
  if (arena->debug)
    hide(block_data(block), capacity);
  return block;
}

static ArenaBlock *advance(OxArena *arena, size_t size, size_t align, OxSourceLocation at) {
  size_t need = 0;
  if (!fresh_need(arena, size, align, &need))
    return nullptr;
  ArenaBlock *next = arena->current != nullptr ? arena->current->next : arena->first;
  if (next != nullptr && next->capacity >= need)
    return next;
  return new_block(arena, next, need, size, at);
}

void *ox_arena_push_at(OxArena *arena, size_t size, size_t align, OxSourceLocation at) {
  assert(arena != nullptr);
  assert(size > 0);
  assert(ox_is_power_of_two(align));
  Placement placement = {};
  ArenaBlock *block = arena->current;
  if (block == nullptr || !place(arena, block, size, align, &placement)) {
    block = advance(arena, size, align, at);
    if (block == nullptr || !place(arena, block, size, align, &placement))
      return nullptr;
  }
  arena->current = block;
  char *user = block_data(block) + placement.user;
  if (arena->debug) {
    ArenaRecord *record = (ArenaRecord *)(user - sizeof(ArenaRecord));
    expose(record, sizeof(ArenaRecord) + size);
    *record = (ArenaRecord){
        .owner = arena,
        .block = block,
        .prev = arena->last_record,
        .serial = ++arena->last_serial,
        .start = placement.start,
        .size = size,
        .align = align,
        .at = at,
    };
    arena->last_record = record;
    write_red_zone(user + size);
  }
  memset(user, 0, size);
  block->offset = placement.end;
  add_used(arena, size);
  arena->live_allocation_count++;
  return user;
}

static bool is_last_push(const OxArena *arena, const ArenaRecord *record, const char *ptr,
                         size_t size) {
  const ArenaBlock *block = arena->current;
  if (block == nullptr)
    return false;
  if (arena->debug) {
    if (record != arena->last_record)
      return false;
    return record->block == block;
  }
  return ptr + size == block_data(block) + block->offset;
}

static bool resize_in_place(OxArena *arena, ArenaRecord *record, char *ptr, size_t old_size,
                            size_t new_size, OxSourceLocation at) {
  if (!is_last_push(arena, record, ptr, old_size))
    return false;
  ArenaBlock *block = arena->current;
  size_t user = (size_t)(ptr - block_data(block));
  size_t end = 0;
  if (ckd_add(&end, user, new_size))
    return false;
  if (ckd_add(&end, end, suffix_size(arena)))
    return false;
  if (end > block->capacity)
    return false;
  if (arena->debug)
    check_red_zone(arena, record);
  if (new_size > old_size) {
    expose(ptr + old_size, new_size - old_size);
    memset(ptr + old_size, 0, new_size - old_size);
  }
  if (arena->debug) {
    write_red_zone(ptr + new_size);
    release_range(block, end, block->offset);
    record->size = new_size;
    record->at = at;
    record->serial = ++arena->last_serial;
  }
  block->offset = end;
  if (new_size > old_size)
    add_used(arena, new_size - old_size);
  else
    arena->used_bytes -= old_size - new_size;
  return true;
}

static void *arena_alloc(void *context, size_t size, size_t align, OxSourceLocation at) {
  return ox_arena_push_at(context, size, align, at);
}

static void *arena_resize(void *context, void *ptr, size_t old_size, size_t new_size, size_t align,
                          OxSourceLocation at) {
  OxArena *arena = context;
  ArenaRecord *record =
      arena->debug ? checked_record(arena, "resize", ptr, old_size, align, at) : nullptr;
  if (resize_in_place(arena, record, ptr, old_size, new_size, at))
    return ptr;
  void *moved = ox_arena_push_at(arena, new_size, align, at);
  if (moved == nullptr)
    return nullptr;
  memcpy(moved, ptr, old_size < new_size ? old_size : new_size);
  return moved;
}

static void arena_free(void *context, void *ptr, size_t size, size_t align, OxSourceLocation at) {
  OxArena *arena = context;
  ArenaRecord *record =
      arena->debug ? checked_record(arena, "free", ptr, size, align, at) : nullptr;
  if (!is_last_push(arena, record, ptr, size))
    return;
  ArenaBlock *block = arena->current;
  if (arena->debug) {
    check_red_zone(arena, record);
    size_t start = record->start;
    arena->last_record = record->prev;
    release_range(block, start, block->offset);
    block->offset = start;
  } else {
    block->offset = (size_t)((char *)ptr - block_data(block));
  }
  arena->used_bytes -= size;
  arena->live_allocation_count--;
}

OxArena *ox_arena_make(const OxAllocator *parent, OxArenaDesc desc) {
  assert(parent != nullptr);
  const char *name = desc.name != nullptr ? desc.name : "arena";
  size_t name_size = strlen(name) + 1;
  size_t object_size = sizeof(OxArena) + name_size;
  size_t fixed_cost = object_size + BLOCK_HEADER;
  if (desc.budget != 0 && desc.budget <= fixed_cost)
    ox_fatal("arena '%s': budget of %zu bytes is not above the fixed cost of %zu bytes", name,
             desc.budget, fixed_cost);
  OxArena *arena = ox_alloc_at(parent, object_size, alignof(OxArena), OX_NOWHERE);
  if (arena == nullptr)
    ox_fatal("out of memory: %zu bytes from allocator '%s'", object_size,
             ox_allocator_name(parent));
  *arena = (OxArena){
      .parent = parent,
      .block_size = desc.block_size != 0 ? desc.block_size : DEFAULT_BLOCK_SIZE,
      .budget = desc.budget,
      .object_size = object_size,
      .held_bytes = object_size,
      .debug = ox_debug_enabled(desc.debug),
  };
  memcpy(arena->name, name, name_size);
  arena->allocator = (OxAllocator){
      .name = arena->name,
      .context = arena,
      .alloc = arena_alloc,
      .resize = arena_resize,
      .free = arena_free,
      .thread_safe = false,
  };
  return arena;
}

const OxAllocator *ox_arena_allocator(const OxArena *arena) {
  assert(arena != nullptr);
  return &arena->allocator;
}

OxTracking ox_arena_tracking(const OxArena *arena) {
  assert(arena != nullptr);
  return (OxTracking){
      .used_bytes = arena->used_bytes,
      .held_bytes = arena->held_bytes,
      .peak_used_bytes = arena->peak_used_bytes,
      .live_allocation_count = arena->live_allocation_count,
  };
}

size_t ox_arena_cycle_peak(const OxArena *arena) {
  assert(arena != nullptr);
  return arena->cycle_peak_used_bytes;
}

static void move_back(OxArena *arena, ArenaBlock *target, size_t offset, ArenaRecord *record,
                      size_t used, size_t count) {
  if (arena->debug)
    check_red_zones_after(arena, record);
  ArenaBlock *stop = arena->current;
  ArenaBlock *block = target != nullptr ? target : arena->first;
  size_t from = target != nullptr ? offset : 0;
  while (block != nullptr) {
    if (arena->debug)
      release_range(block, from, block->offset);
    block->offset = from;
    if (block == stop)
      break;
    block = block->next;
    from = 0;
  }
  arena->current = target != nullptr ? target : arena->first;
  arena->last_record = record;
  arena->used_bytes = used;
  arena->live_allocation_count = count;
}

void ox_arena_reset(OxArena *arena) {
  assert(arena != nullptr);
  move_back(arena, nullptr, 0, nullptr, 0, 0);
  arena->cycle_peak_used_bytes = 0;
}

OxArenaMark ox_arena_mark(const OxArena *arena) {
  assert(arena != nullptr);
  const ArenaBlock *block = arena->current;
  return (OxArenaMark){
      .arena = arena,
      .block = block,
      .record = arena->last_record,
      .serial = arena->last_record != nullptr ? arena->last_record->serial : 0,
      .offset = block != nullptr ? block->offset : 0,
      .used_bytes = arena->used_bytes,
      .allocation_count = arena->live_allocation_count,
  };
}

static bool mark_position_valid(const OxArena *arena, OxArenaMark mark) {
  if (mark.block == nullptr) {
    if (mark.offset != 0 || mark.record != nullptr)
      return false;
    if (mark.used_bytes != 0)
      return false;
    return mark.allocation_count == 0;
  }
  for (const ArenaBlock *block = arena->first; block != nullptr; block = block->next) {
    if (block == mark.block)
      return mark.offset <= block->offset;
    if (block == arena->current)
      return false;
  }
  return false;
}

static bool mark_valid(const OxArena *arena, OxArenaMark mark) {
  if (mark.arena != arena)
    return false;
  if (!mark_position_valid(arena, mark))
    return false;
  if (mark.used_bytes > arena->used_bytes)
    return false;
  if (mark.allocation_count > arena->live_allocation_count)
    return false;
  if (!arena->debug)
    return true;
  if (mark.record == nullptr)
    return mark.serial == 0;
  for (const ArenaRecord *record = arena->last_record; record != nullptr; record = record->prev)
    if (record == mark.record)
      return record->serial == mark.serial;
  return false;
}

void ox_arena_rewind(OxArena *arena, OxArenaMark mark) {
  assert(arena != nullptr);
  if (!mark_valid(arena, mark))
    ox_fatal("arena '%s': rewind to a mark that is not valid for this arena", arena->name);
  move_back(arena, (ArenaBlock *)mark.block, mark.offset, (ArenaRecord *)mark.record,
            mark.used_bytes, mark.allocation_count);
}

void ox_arena_destroy(OxArena *arena) {
  if (arena == nullptr)
    return;
  if (arena->debug)
    check_red_zones_after(arena, nullptr);
  ArenaBlock *block = arena->first;
  while (block != nullptr) {
    ArenaBlock *next = block->next;
    if (arena->debug)
      expose(block_data(block), block->capacity);
    ox_free_at(arena->parent, block, block->request_size, BLOCK_ALIGN, OX_NOWHERE);
    block = next;
  }
  ox_free_at(arena->parent, arena, arena->object_size, alignof(OxArena), OX_NOWHERE);
}

char *ox_arena_vprintf_at(OxArena *arena, OxSourceLocation at, const char *format, va_list args) {
  va_list measure;
  va_copy(measure, args);
  int length = vsnprintf(nullptr, 0, format, measure);
  va_end(measure);
  if (length < 0)
    return nullptr;
  size_t size = (size_t)length + 1;
  char *text = ox_arena_push_at(arena, size, 1, at);
  if (text == nullptr)
    return nullptr;
  vsnprintf(text, size, format, args);
  return text;
}

char *ox_arena_printf_at(OxArena *arena, OxSourceLocation at, const char *format, ...) {
  va_list args;
  va_start(args, format);
  char *text = ox_arena_vprintf_at(arena, at, format, args);
  va_end(args);
  return text;
}
