# SDL callbacks forward to public ox functions

`<ox/main.h>` defines `SDL_MAIN_USE_CALLBACKS` and the four SDL callbacks in
the Game's file. Each callback calls one public function: `ox_sdl_app_init`,
`ox_sdl_app_iterate`, `ox_sdl_app_event` or `ox_sdl_app_quit`, with the same
arguments. The Game does not call these functions. SDL's `appstate` holds the
Game state.

- ox does not call `SDL_EnterAppMainCallbacks`. SDL documents it as internal to
  `SDL_main.h`, and not all platforms use it.
- ox does not define the SDL callbacks in the library. On Windows, a shared
  library cannot call `ox_main` in the executable.
- Tests call `ox_sdl_app_init`, `ox_sdl_app_event` and `ox_sdl_app_quit`
  directly. They step each Frame through the internal `ox__app_frame`,
  which takes the time as an argument.
