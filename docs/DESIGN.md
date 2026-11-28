# ox design

Status: draft. The owner writes this document. Agents read it and do not
change it without a request.

Reference: the first spike, `ox/` in
[pusewicz/defendr#345](https://github.com/pusewicz/defendr/pull/345).
Terms are in `GLOSSARY.md`.

## 1. Purpose

- ox is a C23 framework for 2D sprite games for one player. defendr is its
  first game. ox gets a feature only when defendr needs it.
- ox makes these games easy: 2D sprite games from one screen up to some
  thousands of moving objects. Pixel art at a fixed game resolution is the main
  case. High-resolution art works, but ox does not optimize for it. Meshes can
  draw among sprites.
- ox is not for 3D games, multiplayer games, or games that need a physics
  engine.
- "Streamlined" means three rules:
  1. There is one way to do each task.
  2. ox and its games use no C++, except Dear ImGui (ADR 0008).
  3. The dependencies are SDL3 and single-file C libraries.
- ox does not have these Cute modules: coroutines, networking, HTTPS, physics,
  JSON, video encoding, PhysFS and crash reports.

## 2. Goals and non-goals

### Goals

- Ship defendr. When ox can run defendr, defendr gets ox from this repository,
  and defendr#345 closes.
- Run on Linux, macOS, Windows and the web.
- Hot reload and asset reload in debug builds on desktop.
- Sharp pixel art at a whole-number game scale.
- A CPU budget per Frame, measured (section 13).

### Non-goals

- 3D games, networking, ECS, an editor, a scripting language, a physics engine.
- Mobile and consoles.
- A stable API before 1.0. A breaking change goes in the changelog.
- Pixel match with Cute Framework.
- Archives and mod overlays (ADR 0011).
- Gamepads, input bindings and text input for the game, until defendr needs
  them.

## 3. Principles

- API style:
  - Free functions over global state.
  - Prefixes: `ox_` for functions, `Ox` for types, `ox__` for internal names.
  - The scalar types of `ox/types.h`, with `isize` for counts (ADR 0002).
  - Desc structs where zero means the default.
  - Handles are `{u32 id}`, with a slot and a generation, for every resource.
  - The public API hides the Platform. `ox.h` has no SDL types (ADR 0013). A
    Game that needs SDL includes `ox/sdl.h` and accepts the lock-in to SDL.
- Error model:
  - A programmer error asserts in debug builds. In release builds, the call
    does nothing and returns zero.
  - A resource error returns zero or false, and ox logs the reason.
  - If init fails, ox logs the reason and exits with a non-zero code.
- ox owns the loop, the Window, the host, input collection, the game state
  memory and all assets.
- The game owns its entities, its rules, its actions and press buffers, its
  animation state, its JSON and its video encoding.
- All ox calls run on the main thread. ox starts no threads. Only SDL's audio
  thread runs beside the main thread.

## 4. Platforms and toolchain

- Targets: Linux x86_64, macOS arm64, Windows x64 (clang-cl) and the web
  (Emscripten).
- C23 on GCC 15+, Clang 20+ and clang-cl, built with CMake (ADR 0001).
- Graphics: SDL_GPU only (ADR 0009).
  - One backend for each platform (ADR 0007): Vulkan on Linux, D3D12 on
    Windows, Metal on macOS.
  - The web waits for SDL's WebGPU backend.
- Dependencies:
  - SDL3 comes through FetchContent, from a release zip with a SHA256.
  - These are vendored in `vendor/`: cute_spirv with ckit, which it needs,
    cute_aseprite, stb_truetype, stb_vorbis, and Dear ImGui with dcimgui.
  - Never used: PhysFS (ADR 0011), sokol, Asyncify for the loop (ADR 0003), and
    C++ outside ImGui.
- A game gets ox through FetchContent at a pinned commit.
  `FETCHCONTENT_SOURCE_DIR_OX` points to a local clone for local work.
- License: zlib.

## 5. Architecture

- Public headers:
  - `ox.h` is the main header.
  - `ox/types.h` has the scalar types (ADR 0002).
  - `ox/math.h` has the math (section 12).
  - `ox/main.h` defines the four SDL callbacks in the Game's file. Each one
    forwards to a public ox function (ADR 0006). It includes `ox/sdl.h`.
  - `ox/sdl.h` is the escape hatch: `ox_window()`, `ox_gpu_device()` and the
    `ox_sdl_app_*` functions (ADR 0013).
  - `ox/version.h` is a generated include.
- Private headers are in `src/`.
- Only `ox/sdl.h` and `ox/main.h` include SDL (ADR 0013).
- The game defines one function that returns its desc. ox supplies the host.
- A CMake function builds a game in two forms:
  - Hot-reload builds: a host and a game library, with a shared libox.
  - All other builds: one executable.
- Build types:
  - Debug: asserts, the debug UI, and hot reload on desktop.
  - Release: optimized, with none of these.
- `OX_DEBUG_UI` is 0 or 1. The game puts its debug UI code in
  `#if OX_DEBUG_UI`.

## 6. Frame and main loop

- ox owns the loop and runs it through SDL's main callbacks (ADR 0003,
  ADR 0006).
- Game callbacks:
  - `init`, `event`, `update`, `draw` and `shutdown`, plus an optional
    `reload`.
  - They are in one struct, `OxGameCallbacks`, so that the host can replace
    all of them between two Frames.
  - `event` gets each new event as an ox type, not as an SDL event
    (ADR 0013).
  - If `init` returns false, the App stops with a non-zero exit code.
    `shutdown` runs each time `init` ran, also when `init` returned false.
  - The game can ask to stop with `ox_quit()`. A Window close does the same.
    The App completes the current Frame, calls `shutdown` and exits with 0.
- Time step (ADR 0005):
  - Updates have a fixed length. `update_hz` is in the desc, and the default
    is 60.
  - ox snaps the Frame time to whole Updates within 2 ms.
  - One Frame is limited to 0.25 s. After a long stop, the game slows down. It
    does not run a burst of Updates.
  - `draw` gets the interpolation factor from `ox_alpha()`. The game gets no
    variable delta.
- One Frame:
  1. ox clears the frame arena.
  2. ox collects events and gives them to ImGui and to `event`.
  3. ox starts the ImGui frame.
  4. ox runs zero or more Updates. Each Update sees the input since the
     previous Update. Input is hidden when ImGui wants it.
  5. ox calls `draw`.
  6. ox renders the queue and scales the game canvas to the Window.
  7. ox renders ImGui and presents.
- `ImGui_` calls run only in `draw`. A Frame has zero or more Updates but one
  ImGui frame.
- Hot reload:
  - The host loads the new game library between Frames.
  - The game state stays if its size is the same. If the size changed, ox calls
    `shutdown` and then `init`.
  - `reload` runs before the next Update.

## 7. Memory

The terms are in `GLOSSARY.md`.

### Ownership

- The Game owns all memory that ox, SDL, and the vendored libraries use. They
  get it only through an `OxAllocator`.
- The heap allocator is the only code that calls the C library allocator.
  `rake check` fails on all other calls.
- In scope: the heap level, and the pages that arenas and pools commit. Out of
  scope: VRAM, driver memory, the stack, and the executable image. GPU code
  counts GPU resource bytes separately.

### Interface

- `OxAllocator` has two levels:
  - `alloc`, `resize`, and `free` serve SDL, the vendored libraries, and small
    data.
  - `reserve`, `commit`, `decommit`, and `release` serve arenas and pools
    (ADR 0010). This level comes with the arenas.
  - A test can make either level fail. A tracker can wrap both.
- `OxAllocator` also has a name, a context pointer, and a `thread_safe` flag.
  The heap allocator is named "heap". The description of a tracer gives its
  name.
- Each operation of the first level takes an explicit alignment and a source
  location. `resize` and `free` also take the old size. `resize` can move the
  block. Sizes, alignments, and counters are `isize`.
- A size of 0 is a precondition violation. Code that can have nothing to store
  checks for 0 and does not allocate. A bridge that gets size 0 from a library
  changes it to 1.
- `alloc` and the new part of `resize` return zeroed memory.
- An allocator returns null when it fails. This is a resource error (section
  3). ox code returns null or false and logs the size and the allocator name.
  Game code can check for null.
- The macros `ox_alloc`, `ox_resize`, `ox_free`, `ox_new`, and `ox_new_array`
  fill in the source location. When `OX_DEBUG` is 0, they give an empty
  location.
- An allocator is single-threaded unless it sets `thread_safe`. The heap
  allocator is thread-safe. A tracer is thread-safe only when its parent is,
  and it takes the flag from its parent. The sink of a thread-safe tracer must
  be thread-safe too.
- `make` and `destroy` are for allocator objects. `alloc`, `resize`, and `free`
  are for memory.

### Selection

- The allocator is not in the desc. `SDL_AppInit` in `ox/main.h` installs it
  as its first step, before `ox_main` and before any other SDL call. SDL makes
  no allocation before `SDL_AppInit` (ADR 0010).
- The allocator's functions are in code that the executable links: the Game's
  file in normal builds, and the host in hot-reload builds. A hot reload never
  unloads them. How the Game gives its allocator to `ox/main.h` is open
  (section 14).
- A zero field means the default: the heap allocator for the first level, and
  OS virtual memory for the second. On the web, `reserve` uses the heap
  allocator.
- ox puts a tracer with the subsystem's name over the allocator for each
  subsystem. Each one is one line on the memory graph.
- ox has no implicit current allocator and no push or pop (ADR 0014).
- A function whose result the caller owns takes an allocator parameter.

### Arenas and pools

- Arenas and pools reserve virtual memory and commit as they grow (ADR 0010).
  - They never move, and the desc has no pool sizes.
  - Each push is zeroed and aligned to `max_align_t`.
  - The position can be saved and restored for scratch use.
  - The frame arena clears at the start of each Frame.
- The interface cannot show an arena reset. Thus a tracer goes under an arena,
  not over it, and counts its committed pages as held bytes. The arena reports
  its own used bytes.

### Tracers

- Each allocator that ox supplies, except the heap allocator, has a parent.
  Allocator objects are opaque, and their memory comes from their parent.
- A tracer sends each request to its parent and keeps tracking counters: used
  bytes, held bytes, peak, and allocation count.
- A tracer can send each event to a sink callback that the Game sets. ox keeps
  no event history. An event has no timestamp. The sink adds the time.
- A tracer has a debug option in its description. It is on by default when
  `OX_DEBUG` is 1. With it, the tracer puts a header in front of each block.
  The header holds the owner, the size, the alignment, the call site, and the
  links of a list of live allocations. The header counts as held bytes.
- With the debug option, `resize` and `free` compare the owner, the size, and
  the alignment with the header. A difference is a programmer error, and it is
  fatal.
- When `ox_tracer_destroy` finds used bytes above zero, it is a leak. ox logs
  the used bytes and the allocation count. With the debug option, ox also logs
  each live allocation with its call site, and the leak is fatal.

### Debug builds

- The CMake cache variable `OX_DEBUG` is `AUTO`, `ON`, or `OFF`. `AUTO` is the
  default and turns it on in the Debug config. It is a public definition,
  `OX_DEBUG=0` or `OX_DEBUG=1`, so that ox and the Game agree. The ABI is the
  same in both modes.

### SDL and vendored libraries

- A bridge sends the memory requests of SDL or a vendored library to an ox
  allocator.
- SDL's memory functions have no context pointer and apply to the full process.
  They are not safe to change after SDL's first allocation. ox installs the SDL
  bridge together with the allocator (see Selection).
- SDL allocates and frees on its own threads. Thus the allocator behind SDL must
  be thread-safe. ox rejects an allocator that is not.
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

### Game state and assets

- ox allocates the game state, zeroed, from a size in the desc, and gives it to
  each callback.
- An asset lives from its first load until quit. A second load of the same path
  returns the same handle.

## 8. Rendering

- A draw adds a command to the queue. A render runs the queue into a canvas.
- There is one stack of `OxDraw` state, with push and pop.
- The queue sorts by layer, then by sequence.
- Batching is lean (ADR 0012):
  - Unchanged binds, pushes and scissors are skipped.
  - A u64 batch id makes the batch test one compare.
  - A Frame has one map and one copy pass.
- 2D drawing:
  - Instanced quads of about 40 B, from atlas pages.
  - Atlas frames are trimmed. A full page starts a new page.
  - The sampler is nearest-only, and alpha is premultiplied.
  - Blend modes: alpha, replace and max alpha.
- Draw calls: rect, triangle, canvas, sprite, 9-slice, text and mesh. Lines,
  circles and SDF shapes wait until defendr needs them.
- Canvases are RGBA8 or RGBA32F, with optional depth. Readback is asynchronous.
- The blend modes, canvas formats, readback and draw calls come from the
  spike. When ox runs defendr, each one that defendr does not use goes.
- Meshes:
  - The game makes a mesh once, from vertices with a position and a normal.
  - It draws the mesh with a transform, a 3D camera and depth.
  - A mesh sorts with the sprites by layer.
  - No UVs, built-in shapes, lighting or model files.
- Shaders:
  - A `.shd` file holds `vec4 shader(vec4 color, Fragment frag)`.
  - cute_spirv compiles it at runtime in all builds: to SPIR-V, to MSL, or to
    HLSL that `D3DCompile` turns into DXBC (ADR 0007). The web will need WGSL.
- Text:
  - TTF through stb_truetype, as 1-bit glyphs at whole pixel sizes.
  - Ascent, descent and line gap come from the font. Kerning applies when the
    font has it.
  - There is no padding in layout.
- Sheets:
  - Frames with durations.
  - Animations in all three Aseprite directions.
  - Slices with keys, 9-slice centres and pivots.
  - Sheet layers by name.
- Animation: a pure function from sheet, animation and game time gives the
  frame. Sprites, with their playback state, live in the game state.
- Window:
  - The game resolution is scaled by the game scale. The bars are black, and ox
    uses pixel sizes on high-DPI screens.
  - The desc has the title, `width` and `height` in window coordinates, and
    `OxWindowFlags`: `OX_WINDOW_RESIZABLE`, `OX_WINDOW_CENTERED`,
    `OX_WINDOW_FULLSCREEN`, `OX_WINDOW_BORDERLESS` and `OX_WINDOW_HIDDEN`.
  - A zero size gives 1280 × 720. Zero flags give a plain Window: fixed size,
    at a position that the OS selects, not fullscreen, with a border, and
    visible.
  - `OX_WINDOW_HIDDEN` runs the App with a hidden Window, for example in tests.
    Vulkan gives no swapchain image to a hidden Window, so the App draws
    nothing there.
  - `ox_set_fullscreen(bool)` changes fullscreen while the game runs.

## 9. Input

- Raw state only: the keyboard by physical key, with ox's own key enum
  (ADR 0013), and the mouse.
- "Pressed" means pressed since the previous Update. A Frame with two Updates
  shows a press only in the first Update.
- When ImGui wants the mouse or the keyboard, the game reads no state from that
  device.

## 10. Audio

- Sounds play on SDL3 audio streams, and SDL mixes them. WAV loads through SDL,
  and OGG through stb_vorbis.
- Sounds have a volume and a pan, and can be checked for whether they still
  play.
- There is one music, with loop, crossfade, stop and play time.
- There is a master volume.
- No 3D sound.

## 11. Assets

- ox loads `.ase`, `.ttf`, `.wav`, `.ogg` and `.shd` source files at runtime.
  There is no bake step. Assets are cached by path.
- Files go through SDL3 behind a thin layer (ADR 0011):
  - an asset directory, which is read-only
  - a save directory
  - no `..` in paths
- Asset reload in debug builds on desktop:
  - ox checks the modification times of loaded assets with `SDL_GetPathInfo`,
    a few files each Frame.
  - It reloads changed sheets, fonts, sounds and shaders in place, so handles
    stay valid.
  - A failed reload keeps the old asset and logs the reason.
- The web build packs the same files.

## 12. Other subsystems

- Math is in `ox/math.h`, not in `ox.h`, as inline functions with `_Generic`
  overloads. It includes AABB, point and ray tests, xorshift random numbers and
  an FNV hash.
- ox gives the game its own log functions, and they write through `SDL_Log`
  (ADR 0013).
- The debug UI is an optional module that wraps Dear ImGui through dcimgui
  (ADR 0008).

## 13. Verification

- ox is written again here, test first, one module at a time, with the spike as
  a reference.
- Unit tests use one small harness header of ox's own. There is no test
  framework.
- Rendering tests run in CI with no GPU:
  - Linux: lavapipe, with `SDL_VIDEO_DRIVER=offscreen`.
  - Windows: D3D12 on WARP.
  - macOS: Metal. The test waits for its fences before it exits.
  - lavapipe makes the reference images. All backends compare with them at ±1
    per channel.
- The web CI builds and tests all modules that do not need the GPU.
- Sanitizers: ASan and UBSan. Arenas poison their unused space under ASan.
- No fuzzing, because the game ships its own assets.
- Performance:
  - `rake bench` runs a benchmark scene in Release on the owner's computer.
  - CI has no performance gate.
  - The first budget is 0.33 ms of CPU per Frame for defendr's busiest scene.

## 14. Open questions

- When SDL ships the SDL_GPU WebGPU backend, and whether device creation still
  needs Asyncify then.
- How the game gives its allocator to `ox/main.h`.
- The reserve sizes for arenas and pools on the web.
- A hook that the Game sets for fatal errors.
- How the modules depend on each other.
- Whether ±1 per channel is enough across lavapipe, WARP and Metal.

## 15. Decisions

ADRs are in `docs/adr/`:

- 0001: C23 on GCC, Clang and clang-cl; no MSVC cl.
- 0002: Bare scalar types in the public API; signed isize as the default
  integer.
- 0003: ox owns the main loop through SDL main callbacks.
- 0004: SDL is part of the public API. Superseded by 0013.
- 0005: Fixed-length Updates and one draw each Frame.
- 0006: SDL callbacks forward to public ox functions.
- 0007: One GPU backend and one shader format for each platform.
- 0008: Dear ImGui is the only C++.
- 0009: SDL_GPU is the only graphics API.
- 0010: Arenas and pools reserve virtual memory.
- 0011: SDL3 file I/O, not PhysFS.
- 0012: Lean batches, not vertex pulling.
- 0013: The public API hides the Platform.
- 0014: No implicit allocator context.
