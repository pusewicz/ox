#include "ox.h"

static constexpr i32 default_width = 1280;
static constexpr i32 default_height = 720;

#ifdef NDEBUG
static constexpr bool gpu_debug = false;
#else
static constexpr bool gpu_debug = true;
#endif

typedef struct App {
  bool video;
  SDL_Window *window;
  SDL_GPUDevice *gpu;
  bool claimed;
} App;

static App app;

SDL_Window *ox_window(void) { return app.window; }

SDL_GPUDevice *ox_gpu(void) { return app.gpu; }

SDL_AppResult ox_sdl_app_init(OxAppDesc desc) {
  app.video = SDL_InitSubSystem(SDL_INIT_VIDEO);
  if (!app.video)
    return SDL_APP_FAILURE;

  SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
  if (desc.hidden)
    flags |= SDL_WINDOW_HIDDEN;
  app.window = SDL_CreateWindow(desc.title != nullptr ? desc.title : "ox",
                                desc.width != 0 ? desc.width : default_width,
                                desc.height != 0 ? desc.height : default_height, flags);
  if (app.window == nullptr)
    return SDL_APP_FAILURE;

  app.gpu = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL |
                                    SDL_GPU_SHADERFORMAT_MSL,
                                gpu_debug, nullptr);
  if (app.gpu == nullptr)
    return SDL_APP_FAILURE;

  app.claimed = SDL_ClaimWindowForGPUDevice(app.gpu, app.window);
  if (!app.claimed)
    return SDL_APP_FAILURE;

  return SDL_APP_CONTINUE;
}

void ox_sdl_app_quit([[maybe_unused]] SDL_AppResult result) {
  if (app.gpu != nullptr) {
    SDL_WaitForGPUIdle(app.gpu);
    if (app.claimed)
      SDL_ReleaseWindowFromGPUDevice(app.gpu, app.window);
    SDL_DestroyGPUDevice(app.gpu);
  }
  if (app.window != nullptr)
    SDL_DestroyWindow(app.window);
  if (app.video)
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
  app = (App){};
}
