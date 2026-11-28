#include "app.h"

static constexpr i32 default_width = 1280;
static constexpr i32 default_height = 720;
static constexpr i32 default_update_hz = 60;
static constexpr i32 max_update_hz = 1000;
static constexpr u64 ns_per_second = SDL_NS_PER_SECOND;
static constexpr u64 frame_limit_ns = SDL_MS_TO_NS(250);

#ifdef NDEBUG
static constexpr bool gpu_debug = false;
#else
static constexpr bool gpu_debug = true;
#endif

#ifdef SDL_PLATFORM_APPLE
static constexpr SDL_GPUShaderFormat gpu_format = SDL_GPU_SHADERFORMAT_MSL;
static constexpr char gpu_driver[] = "metal";
#elifdef SDL_PLATFORM_WINDOWS
static constexpr SDL_GPUShaderFormat gpu_format = SDL_GPU_SHADERFORMAT_DXBC;
static constexpr char gpu_driver[] = "direct3d12";
#else
static constexpr SDL_GPUShaderFormat gpu_format = SDL_GPU_SHADERFORMAT_SPIRV;
static constexpr char gpu_driver[] = "vulkan";
#endif

typedef struct App {
  u64 update_ns;
  u64 previous_ns;
  u64 accumulator_ns;
  u64 updates;
  SDL_Mutex *lock;
  SDL_Window *window;
  SDL_GPUDevice *gpu;
  OxAppDesc desc;
  SDL_AtomicInt result;
  i32 update_hz;
  bool created;
  bool init_ran;
  bool started;
  bool video;
  char fail_message[512];
} App;

static App app;

static void require_main_thread(void) { SDL_assert(app.created && SDL_IsMainThread()); }

void ox_quit(void) {
  SDL_assert(app.created);
  SDL_CompareAndSwapAtomicInt(&app.result, SDL_APP_CONTINUE, SDL_APP_SUCCESS);
}

void ox_fail(const char *format, ...) {
  SDL_assert(app.created);
  char message[ox_countof(app.fail_message)];
  va_list arguments;
  va_start(arguments, format);
  SDL_vsnprintf(message, sizeof message, format, arguments);
  va_end(arguments);
  SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "%s", message);
  SDL_LockMutex(app.lock);
  if (SDL_CompareAndSwapAtomicInt(&app.result, SDL_APP_CONTINUE, SDL_APP_FAILURE))
    SDL_strlcpy(app.fail_message, message, sizeof app.fail_message);
  SDL_UnlockMutex(app.lock);
}

static SDL_AppResult app_result(void) { return (SDL_AppResult)SDL_GetAtomicInt(&app.result); }

SDL_Window *ox_window(void) {
  require_main_thread();
  return app.window;
}

SDL_GPUDevice *ox_gpu(void) {
  require_main_thread();
  return app.gpu;
}

f32 ox_delta(void) {
  require_main_thread();
  return 1.0F / (f32)app.update_hz;
}

f64 ox_time(void) {
  require_main_thread();
  return (f64)app.updates / (f64)app.update_hz;
}

f32 ox_alpha(void) {
  require_main_thread();
  return (f32)((f64)app.accumulator_ns / (f64)app.update_ns);
}

static SDL_AppResult fail_start(const char *step) {
  ox_fail("ox: could not %s: %s", step, SDL_GetError());
  return SDL_APP_FAILURE;
}

SDL_AppResult ox_sdl_app_init(void **appstate, OxAppDesc desc) {
  SDL_assert(!app.created && SDL_IsMainThread());
  SDL_assert(desc.width >= 0 && desc.height >= 0);
  SDL_assert(desc.update_hz >= 0 && desc.update_hz <= max_update_hz);
  SDL_assert(desc.state_size >= 0);
  app.created = true;
  app.desc = desc;
  *appstate = nullptr;
  app.update_hz =
      desc.update_hz > 0 && desc.update_hz <= max_update_hz ? desc.update_hz : default_update_hz;
  app.update_ns = ns_per_second / (u64)app.update_hz;
  const char *title = desc.title != nullptr ? desc.title : "ox";
  if (!SDL_SetAppMetadata(title, nullptr, desc.identifier))
    return fail_start("set the app metadata");

  app.lock = SDL_CreateMutex();
  if (app.lock == nullptr)
    return fail_start("create the App lock");

  app.video = SDL_InitSubSystem(SDL_INIT_VIDEO);
  if (!app.video)
    return fail_start("start SDL video");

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
    return fail_start("create the window");

  app.gpu = SDL_CreateGPUDevice(gpu_format, gpu_debug, gpu_driver);
  if (app.gpu == nullptr)
    return fail_start("create the GPU device");

  if (!SDL_ClaimWindowForGPUDevice(app.gpu, app.window))
    return fail_start("claim the window for the GPU device");

  SDL_GPUPresentMode present_mode = desc.present_mode;
  if (!SDL_WindowSupportsGPUPresentMode(app.gpu, app.window, present_mode))
    present_mode = SDL_GPU_PRESENTMODE_VSYNC;
  if (!SDL_SetGPUSwapchainParameters(app.gpu, app.window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                                     present_mode))
    return fail_start("set the swapchain parameters");

  if (desc.state_size > 0) {
    *appstate = SDL_calloc(1, (usize)desc.state_size);
    if (*appstate == nullptr)
      return fail_start("allocate the Game state");
  }
  if (desc.init != nullptr)
    desc.init(*appstate);
  app.init_ran = true;
  return app_result();
}

SDL_AppResult ox_sdl_app_event(void *appstate, const SDL_Event *event) {
  SDL_assert(app.created);
  if (event->type == SDL_EVENT_QUIT)
    ox_quit();
  if (app.desc.event != nullptr)
    app.desc.event(appstate, event);
  return app_result();
}

static void render_frame(void) {
  SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(app.gpu);
  if (commands == nullptr) {
    ox_fail("ox: could not acquire a GPU command buffer: %s", SDL_GetError());
    return;
  }
  SDL_GPUTexture *swapchain = nullptr;
  if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, app.window, &swapchain, nullptr, nullptr)) {
    ox_fail("ox: could not acquire the swapchain texture: %s", SDL_GetError());
    SDL_CancelGPUCommandBuffer(commands);
    return;
  }
  if (swapchain != nullptr) {
    const SDL_GPUColorTargetInfo target = {
        .texture = swapchain,
        .clear_color = {.r = 0.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F},
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
    };
    SDL_EndGPURenderPass(SDL_BeginGPURenderPass(commands, &target, 1, nullptr));
  }
  if (!SDL_SubmitGPUCommandBuffer(commands))
    ox_fail("ox: could not submit the GPU command buffer: %s", SDL_GetError());
}

SDL_AppResult ox__app_frame(void *appstate, u64 now_ns) {
  require_main_thread();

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
      app.desc.update(appstate);
    app.updates++;
    app.accumulator_ns -= app.update_ns;
  }

  if (app.desc.draw != nullptr)
    app.desc.draw(appstate);
  render_frame();
  return app_result();
}

SDL_AppResult ox_sdl_app_iterate(void *appstate) {
  return ox__app_frame(appstate, SDL_GetTicksNS());
}

void ox_sdl_app_quit(void *appstate, [[maybe_unused]] SDL_AppResult result) {
  require_main_thread();
  if (app.init_ran && app.desc.quit != nullptr)
    app.desc.quit(appstate);
  char fail_message[ox_countof(app.fail_message)] = {};
  SDL_LockMutex(app.lock);
  const bool failed = app_result() == SDL_APP_FAILURE;
  SDL_strlcpy(fail_message, app.fail_message, sizeof fail_message);
  SDL_UnlockMutex(app.lock);
  if (failed && !app.desc.hidden)
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,
                             SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_NAME_STRING),
                             fail_message, app.window);
  if (app.gpu != nullptr)
    SDL_DestroyGPUDevice(app.gpu);
  if (app.window != nullptr)
    SDL_DestroyWindow(app.window);
  if (app.video)
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
  SDL_free(appstate);
  SDL_DestroyMutex(app.lock);
  app = (App){};
}
