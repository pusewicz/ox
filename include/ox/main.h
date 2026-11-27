#ifndef OX_MAIN_H
#define OX_MAIN_H

#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL_main.h>

#include <ox.h>

SDL_AppResult SDLCALL SDL_AppInit([[maybe_unused]] void **appstate, i32 argc, char *argv[]) {
  return ox_sdl_app_init(ox_main(argc, argv));
}

SDL_AppResult SDLCALL SDL_AppIterate([[maybe_unused]] void *appstate) {
  return ox_sdl_app_iterate();
}

SDL_AppResult SDLCALL SDL_AppEvent([[maybe_unused]] void *appstate, SDL_Event *event) {
  return ox_sdl_app_event(event);
}

void SDLCALL SDL_AppQuit([[maybe_unused]] void *appstate, SDL_AppResult result) {
  ox_sdl_app_quit(result);
}

#endif
