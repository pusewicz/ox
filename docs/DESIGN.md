# ox design

Status: draft. The owner writes this document. Agents read it and do not
change it without a request.

Reference: the first spike, `ox/` in
[pusewicz/defendr#345](https://github.com/pusewicz/defendr/pull/345).

## 1. Purpose

- What is ox for?
- Which games must it make easy? Which games is it not for?
- What does "streamlined" mean here, and what does Cute do that ox will not?

## 2. Goals and non-goals

### Goals

-

### Non-goals

-

## 3. Principles

- API style (free functions, handles, zero-is-default descriptions, ...).
- Error model: what fails loudly, what returns a value, what asserts.
- What the framework owns and what the game owns.

## 4. Platforms and toolchain

- Target platforms and graphics backends.
- C standard, compilers, and build system.
- Dependencies: what is vendored, what is fetched, what is never used.

## 5. Architecture

- Modules and how they depend on each other.
- Public header layout and the boundary between public and private code.
- Static or shared library; hot reload of game code.

## 6. Frame and main loop

- Who owns the loop: the game or the framework?
- Fixed or variable time step; interpolation.
- The order of input, update, and render in one frame.

## 7. Memory

The terms are in `GLOSSARY.md`.

### Ownership

- The game owns all host heap memory. ox, SDL, and the vendored libraries get
  memory only through an `OxAllocator`.
- The heap allocator is the only code that calls the C library allocator.
  `rake check` fails on all other calls.
- If the game sets no root allocator, ox uses the heap allocator.
- Only host heap memory is in scope. VRAM, driver memory, OS memory, the stack,
  and the executable image are out of scope. GPU code counts GPU resource bytes
  separately.

### Interface

- `OxAllocator` has a name, a context pointer, a `thread_safe` flag, and three
  operations: `alloc`, `resize`, and `free`. The heap allocator is named
  "heap". The description of an arena or a tracer gives its name.
- Each operation takes an explicit alignment and a source location. `resize`
  and `free` also take the old size. `resize` can move the block.
- A size of 0 is a precondition violation. Code that can have nothing to store
  checks for 0 and does not allocate. A bridge that gets size 0 from a library
  changes it to 1.
- `alloc` and the new part of `resize` return zeroed memory.
- An allocator returns null when it fails. ox code treats null as fatal: it
  writes the size and the allocator name to stderr and calls `abort`. Game code
  can check for null.
- The macros `ox_alloc`, `ox_resize`, `ox_free`, `ox_new`, and `ox_new_array`
  fill in the source location. When `OX_DEBUG` is 0, they give an empty
  location.
- An allocator is single-threaded unless it sets `thread_safe`. The heap
  allocator is thread-safe. A tracer is thread-safe only when its parent is,
  and it takes the flag from its parent. The sink of a thread-safe tracer must
  be thread-safe too. Arenas are not thread-safe.
- `make` and `destroy` are for allocator objects. `alloc`, `resize`, and `free`
  are for memory.

### Selection

- ox has no implicit current allocator and no push or pop (ADR-0002).
- The game sets the root allocator at init.
- Each subsystem has an allocator field in the init description. Zero means the
  root allocator.
- A function whose result the caller owns takes an allocator parameter.

### Composition

- Each allocator that ox supplies, except the heap allocator, has a parent. Allocator objects are
  opaque, and their memory comes from their parent.
- A tracer sends each request to its parent and keeps tracking counters: used
  bytes, held bytes, peak, and allocation count.
- A tracer can send each event to a sink callback that the game sets. ox keeps
  no event history. An event has no timestamp. The sink adds the time.
- A tracer has a debug option in its description. It is on by default when
  `OX_DEBUG` is 1. With it, the tracer puts a header in front of each block.
  The header holds the owner, the size, the alignment, the call site, and the
  links of a list of live allocations. The header counts as held bytes.
- With the debug option, `resize` and `free` compare the owner, the size, and
  the alignment with the header. A difference is fatal.
- An arena takes blocks from its parent. It does not reserve virtual memory.
  It takes the first block at the first push. A reset keeps all blocks for
  reuse. The default block size is 64 KiB. A push that is larger than the block
  size gets its own block.
- Each push returns zeroed memory, also when the arena reuses a block.
- The interface cannot show an arena reset. Thus a tracer goes under an arena,
  not over it. The arena reports its own used bytes and held bytes. Its held
  bytes include the arena object and the block headers.
- An arena reports the peak used bytes since its last reset (the cycle peak).
- In an arena, `free` releases the block only when it is the last push in the
  current block. All other frees do nothing until a reset or a rewind. `resize` changes the last
  push in place when it fits. In all other cases it pushes and copies, and the
  old bytes stay used.
- A push that fails changes nothing in the arena.
- A rewind to a mark of a different arena, or to a mark that is ahead of the
  current position, is fatal. With the debug option, a rewind to a stale mark is
  also fatal. A mark is stale when the push before it was released or changed
  in place after the mark. Without the debug option, ox cannot find a stale
  mark that is behind the current position.
- An arena can have a budget on its held bytes. The arena never takes more than
  the budget from its parent. A push that needs more returns null. A budget
  that is not above the arena object plus one block header is fatal.
- The debug option of an arena adds these items:
  - A record in front of each push, with its owner, size, alignment, and call
    site. `resize` and `free` compare them. A difference is fatal.
  - A 16-byte red zone after each push. Reset, rewind, destroy, and `free` or
    `resize` of the last push check it. A changed red zone is fatal.
  - A fill and ASan poison of released memory on reset and rewind.
  - A log line for each push that goes above the budget.
- The debug option is on by default when `OX_DEBUG` is 1.
- When `ox_tracer_destroy` finds used bytes above zero, it is a leak. ox logs
  the used bytes and the allocation count. With the debug option, ox also logs
  each live allocation with its call site, and the leak is fatal.
- `ox_arena_destroy` gives all blocks back to the parent. It is never a leak.

### Debug builds

- The CMake cache variable `OX_DEBUG` is `AUTO`, `ON`, or `OFF`. `AUTO` is the
  default and turns it on in the Debug config. It is a public definition,
  `OX_DEBUG=0` or `OX_DEBUG=1`, so that ox and the game agree. The ABI is the
  same in both modes.

### SDL and vendored libraries

- A bridge sends the memory requests of SDL or a vendored library to an ox
  allocator.
- SDL's memory functions have no context pointer and apply to the full process.
  They are not safe to change after SDL's first allocation. ox installs the SDL
  bridge as the first step of init. The game must not call SDL before ox init.
- SDL allocates and frees on its own threads. Thus the allocator behind SDL must
  be thread-safe. ox init rejects an allocator that is not.
- ox does not use `SDL_GetNumAllocations`, because standard SDL builds return
  -1. The SDL bridge counts SDL memory itself.
- SDL, ImGui, and ckit do not give the size on free. Their bridges keep a small
  header.
- A library with a context pointer gets its subsystem allocator through that
  pointer. A library without one uses a global bridge. A library with no memory
  hook is not vendored.

### Shutdown

- The root allocator stays valid until ox shutdown returns.
- At shutdown, ox checks the used bytes of each subsystem allocator. It checks
  SDL after `SDL_Quit`. Used bytes above zero is a leak. ox logs the used bytes
  and the allocation count. With the debug option, ox also logs each live
  allocation with its call site, and the process exits with a failure.
- If SDL holds no memory, ox restores SDL's original memory functions. If SDL
  still holds memory, the bridge stays.

### Open

- Standard arenas (frame, scratch, permanent) wait for §6.
- A fatal-error hook that the game sets waits for logging (§12).
- How ox gives each subsystem a named line on the memory graph. A tracer over
  the subsystem allocator does not work when that allocator is an arena.
- Handles and resource ownership.

## 8. Rendering

- Draw API and state model.
- Sprites, atlases, text, shapes, canvases, shaders.
- Batching and sorting.

## 9. Input

- Keyboard, mouse, gamepad, text input.
- Actions and bindings, or raw state only?

## 10. Audio

-

## 11. Assets

- Formats (images, Aseprite, fonts, sounds).
- Loading, caching, and hot reload of assets.

## 12. Other subsystems

- Math, collision, random, time, logging, files, UI and debug tools.

## 13. Verification

- Unit tests: what we test and how.
- Rendering tests: screenshot comparison, headless GPU.
- Sanitizers, static analysis, fuzzing.
- Performance budgets and how we measure them.

## 14. Open questions

-

## 15. Decisions

ADRs are in `docs/adr/`.
