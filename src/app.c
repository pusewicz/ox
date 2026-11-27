#include "app.h"

static constexpr i32 default_width = 1280;
static constexpr i32 default_height = 720;
static constexpr i32 default_update_hz = 60;
static constexpr u64 frame_limit_ns = SDL_MS_TO_NS(250);

#ifdef NDEBUG
static constexpr bool gpu_debug = false;
#else
static constexpr bool gpu_debug = true;
#endif

typedef struct App {
  OxAppDesc desc;
  void *state;
  bool init_ran;
  i32 update_hz;
  u64 update_ns;
  bool started;
  u64 previous_ns;
  u64 accumulator_ns;
  u64 updates;
  bool video;
  SDL_Window *window;
  SDL_GPUDevice *gpu;
  bool claimed;
} App;

static App app;

SDL_Window *ox_window(void) { return app.window; }

SDL_GPUDevice *ox_gpu(void) { return app.gpu; }

f32 ox_delta(void) { return 1.0F / (f32)app.update_hz; }

f64 ox_time(void) { return (f64)app.updates / (f64)app.update_hz; }

f32 ox_alpha(void) { return (f32)((f64)app.accumulator_ns / (f64)app.update_ns); }

SDL_AppResult ox_sdl_app_init(OxAppDesc desc) {
  const char *title = desc.title != nullptr ? desc.title : "ox";
  if (!SDL_SetAppMetadata(title, nullptr, desc.identifier))
    return SDL_APP_FAILURE;

  app.video = SDL_InitSubSystem(SDL_INIT_VIDEO);
  if (!app.video)
    return SDL_APP_FAILURE;

  SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY;
  if (desc.resizable)
    flags |= SDL_WINDOW_RESIZABLE;
  if (desc.fullscreen)
    flags |= SDL_WINDOW_FULLSCREEN;
  if (desc.hidden)
    flags |= SDL_WINDOW_HIDDEN;
  app.window = SDL_CreateWindow(title, desc.width != 0 ? desc.width : default_width,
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

  SDL_GPUPresentMode present_mode = desc.present_mode;
  if (!SDL_WindowSupportsGPUPresentMode(app.gpu, app.window, present_mode))
    present_mode = SDL_GPU_PRESENTMODE_VSYNC;
  if (!SDL_SetGPUSwapchainParameters(app.gpu, app.window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                                     present_mode))
    return SDL_APP_FAILURE;

  app.desc = desc;
  app.update_hz = desc.update_hz != 0 ? desc.update_hz : default_update_hz;
  app.update_ns = SDL_NS_PER_SECOND / (u64)app.update_hz;
  if (desc.init != nullptr)
    app.state = desc.init();
  app.init_ran = true;
  return SDL_APP_CONTINUE;
}

SDL_AppResult ox__app_iterate(u64 now_ns) {
  if (app.started) {
    const u64 elapsed_ns = now_ns > app.previous_ns ? now_ns - app.previous_ns : 0;
    app.accumulator_ns += SDL_min(elapsed_ns, frame_limit_ns);
  } else {
    app.started = true;
    app.accumulator_ns = app.update_ns;
  }
  app.previous_ns = now_ns;

  while (app.accumulator_ns >= app.update_ns) {
    if (app.desc.update != nullptr)
      app.desc.update(app.state);
    app.updates++;
    app.accumulator_ns -= app.update_ns;
  }

  if (app.desc.draw != nullptr)
    app.desc.draw(app.state);
  return SDL_APP_CONTINUE;
}

void ox_sdl_app_quit([[maybe_unused]] SDL_AppResult result) {
  if (app.init_ran && app.desc.shutdown != nullptr)
    app.desc.shutdown(app.state);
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
