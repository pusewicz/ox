#ifndef OX_H
#define OX_H

#include <SDL3/SDL.h>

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
  i32 width, height;
  bool hidden;
} OxAppDesc;

SDL_Window *ox_window(void);
SDL_GPUDevice *ox_gpu(void);

SDL_AppResult ox_sdl_app_init(OxAppDesc desc);
void ox_sdl_app_quit(SDL_AppResult result);

#endif
