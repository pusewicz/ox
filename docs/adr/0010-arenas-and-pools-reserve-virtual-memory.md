# Arenas and pools reserve virtual memory

Arenas and pools reserve a large range of virtual memory and commit pages as
they grow. They never move. So pointers into an arena stay valid, the slot of a
handle indexes its pool directly, and the desc has no pool sizes. The design
follows [this arena](https://ensotomasgarcia.com/blog/arena-allocator-c/),
which follows Ryan Fleury's arenas. The spike used linked blocks and fixed
pools. With linked blocks, a pool is not contiguous. A fixed pool fails when it
is full.

## Consequences

- A malloc-style allocator cannot reserve virtual memory, so `OxAllocator` has
  two levels. `alloc`, `realloc` and `free` serve SDL, the vendored libraries
  and small data. `reserve`, `commit`, `decommit` and `release` serve arenas
  and pools. A zero field means the default.
- The allocator is not in the desc. SDL accepts new memory functions only
  before its first allocation, and a hot reload unloads the code of the Game
  library.
- SDL 3.4.20 makes no allocation before `SDL_AppInit` on Linux, macOS, Windows
  or the web. On Windows, `SDL_RunApp` builds `argv` with `HeapAlloc`, so that
  the app can still change the allocator. So `SDL_AppInit` in `ox/main.h`
  installs the allocator as its first step, before it calls `ox_main`.
- The allocator's functions are in code that the executable links: the Game's
  file in normal builds, and the host in hot-reload builds.
- WebAssembly has no virtual memory. On the web, `reserve` allocates the full
  size, so reserves there must be small.
- ASan cannot see overflows inside a reserved range. Arenas poison their unused
  space under ASan.
- Each push aligns to `max_align_t`. The reserve and each size are checked for
  failure and overflow.
