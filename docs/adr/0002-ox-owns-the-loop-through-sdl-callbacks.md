# ox owns the main loop through SDL main callbacks

ox runs the main loop through SDL's main callbacks (`SDL_MAIN_USE_CALLBACKS`),
and the game gives its own callbacks to ox. A game-owned `while` loop is easier
to read, but under Emscripten it works only with ASYNCIFY or with
`emscripten_set_main_loop`. iOS also prefers that the system starts each frame.
Callbacks work the same way on all platforms, and ox controls the order of the
steps in a frame.

## Consequences

- The game cannot block inside a frame.
- Hot reload must replace the game's callbacks between two frames.
- SDL GPU has no web backend in a released SDL. The WebGPU backend (planned
  for SDL 3.8) needs ASYNCIFY, even with callbacks.
