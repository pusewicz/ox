#ifndef OX_MAIN_H
#define OX_MAIN_H

#define SDL_MAIN_USE_CALLBACKS
#include <SDL3/SDL_main.h>

#include <ox.h>

SDL_AppResult SDLCALL SDL_AppInit(void **appstate, i32 argc, char *argv[]) {
  return ox_sdl_app_init(appstate, ox_main(argc, argv));
}

SDL_AppResult SDLCALL SDL_AppIterate(void *appstate) { return ox_sdl_app_iterate(appstate); }

SDL_AppResult SDLCALL SDL_AppEvent(void *appstate, SDL_Event *event) {
  return ox_sdl_app_event(appstate, event);
}

void SDLCALL SDL_AppQuit(void *appstate, SDL_AppResult result) {
  ox_sdl_app_quit(appstate, result);
}

#endif
