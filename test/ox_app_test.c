#include "ox.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#include "check.h"

#include <string.h>

static void test_defaults_give_a_1280_by_720_window_titled_ox_with_a_gpu_device(void) {
  CHECK(ox_sdl_app_init((OxAppDesc){.hidden = true}) == SDL_APP_CONTINUE);
  i32 width = 0;
  i32 height = 0;
  CHECK(SDL_GetWindowSize(ox_window(), &width, &height));
  CHECK(width == 1280);
  CHECK(height == 720);
  CHECK(strcmp(SDL_GetWindowTitle(ox_window()), "ox") == 0);
  CHECK(ox_gpu() != nullptr);
  ox_sdl_app_quit(SDL_APP_SUCCESS);
}

int main(void) {
  SDL_SetMainReady();
  test_defaults_give_a_1280_by_720_window_titled_ox_with_a_gpu_device();
  return failures == 0 ? 0 : 1;
}
