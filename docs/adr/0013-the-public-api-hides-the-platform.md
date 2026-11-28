# The public API hides the Platform

`ox.h` has no SDL types. ox defines its own types for window flags, colors,
events and input, and converts them to SDL types internally. A Game that uses
only `ox.h` can move to a different Platform with no change to its code. The
escape hatch is `ox/sdl.h`. It gives `ox_window()`, `ox_gpu_device()` and the
`ox_sdl_app_*` functions, and a Game that includes it accepts the lock-in to
SDL. `<ox/main.h>` includes `ox/sdl.h`. Tests that have their own `main`
include only `ox/sdl.h`. This supersedes ADR 0004.

## Considered options

- SDL in the public API (ADR 0004). ox copies no SDL enums, but each Game
  depends on SDL, and a change of Platform breaks each Game.
- Only input and events as ox types. Games still use SDL types for the window
  flags, colors and handles, so a change of Platform still breaks them.

## Consequences

- ox must define and keep its own enums, for example the keys, and convert
  them to SDL values.
- The rendering API must hide SDL GPU too.
- `<ox/main.h>` is the Platform entry header (ADR 0006). It uses SDL, but the
  Game's own code does not. Thus each Game still builds against the SDL
  headers. The Game's code is portable, but its build is not.
