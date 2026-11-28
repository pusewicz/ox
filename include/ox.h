#ifndef OX_H
#define OX_H

#include <SDL3/SDL.h>

#include "ox/memory.h"
#include "ox/types.h"
#include "ox/version.h"

typedef struct OxVersion {
  i32 major;
  i32 minor;
  i32 patch;
} OxVersion;

OxVersion ox_version(void);

typedef struct OxAppDesc {
  const char *title;
  const char *identifier;
  i32 width, height;
  bool resizable, fullscreen, hidden;
  SDL_GPUPresentMode present_mode;
  i32 update_hz;
  isize state_size;
  void (*init)(void *state);
  void (*event)(void *state, const SDL_Event *event);
  void (*update)(void *state);
  void (*draw)(void *state);
  void (*quit)(void *state);
} OxAppDesc;

OxAppDesc ox_main(i32 argc, char *argv[]);

void ox_quit(void);
void ox_fail(SDL_PRINTF_FORMAT_STRING const char *format, ...) SDL_PRINTF_VARARG_FUNC(1);
SDL_Window *ox_window(void);
SDL_GPUDevice *ox_gpu(void);
f32 ox_delta(void);
f64 ox_time(void);
f32 ox_alpha(void);

SDL_AppResult ox_sdl_app_init(void **appstate, OxAppDesc desc);
SDL_AppResult ox_sdl_app_iterate(void *appstate);
SDL_AppResult ox_sdl_app_event(void *appstate, const SDL_Event *event);
void ox_sdl_app_quit(void *appstate, SDL_AppResult result);

#endif
