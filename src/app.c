#include "app.h"

static constexpr i32 default_width = 1280;
static constexpr i32 default_height = 720;
static constexpr i32 default_update_hz = 60;
static constexpr u64 ns_per_second = SDL_NS_PER_SECOND;
static constexpr u64 frame_limit_ns = SDL_MS_TO_NS(250);
static constexpr isize first_event_capacity = 64;

#ifdef NDEBUG
static constexpr bool gpu_debug = false;
#else
static constexpr bool gpu_debug = true;
#endif

typedef struct EventBuffer {
  SDL_Event *items;
  isize count;
  isize capacity;
} EventBuffer;

typedef struct App {
  const char *title;
  u64 update_ns;
  u64 previous_ns;
  u64 accumulator_ns;
  u64 updates;
  SDL_Mutex *lock;
  SDL_Window *window;
  SDL_GPUDevice *gpu;
  EventBuffer queued_events;
  EventBuffer frame_events;
  OxAppDesc desc;
  SDL_AtomicInt result;
  i32 update_hz;
  bool created;
  bool init_ran;
  bool started;
  bool video;
  bool claimed;
  char fail_message[512];
} App;

static App app;
static thread_local bool in_lifecycle_event;

static void require_main_thread(void) {
  SDL_assert(app.created && SDL_IsMainThread() && !in_lifecycle_event);
}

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
  SDL_assert(desc.width >= 0 && desc.height >= 0 && desc.update_hz >= 0);
  app.created = true;
  app.desc = desc;
  app.title = desc.title != nullptr ? desc.title : "ox";
  if (!SDL_SetAppMetadata(app.title, nullptr, desc.identifier))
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
  app.window = SDL_CreateWindow(app.title, desc.width != 0 ? desc.width : default_width,
                                desc.height != 0 ? desc.height : default_height, flags);
  if (app.window == nullptr)
    return fail_start("create the window");

  app.gpu = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL |
                                    SDL_GPU_SHADERFORMAT_MSL,
                                gpu_debug, nullptr);
  if (app.gpu == nullptr)
    return fail_start("create the GPU device");

  app.claimed = SDL_ClaimWindowForGPUDevice(app.gpu, app.window);
  if (!app.claimed)
    return fail_start("claim the window for the GPU device");

  SDL_GPUPresentMode present_mode = desc.present_mode;
  if (!SDL_WindowSupportsGPUPresentMode(app.gpu, app.window, present_mode))
    present_mode = SDL_GPU_PRESENTMODE_VSYNC;
  if (!SDL_SetGPUSwapchainParameters(app.gpu, app.window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                                     present_mode))
    return fail_start("set the swapchain parameters");

  app.update_hz = desc.update_hz > 0 ? desc.update_hz : default_update_hz;
  app.update_ns = ns_per_second / (u64)app.update_hz;
  if (desc.init != nullptr)
    *appstate = desc.init();
  app.init_ran = true;
  return app_result();
}

static bool is_lifecycle_event(u32 type) {
  switch (type) {
  case SDL_EVENT_TERMINATING:
  case SDL_EVENT_LOW_MEMORY:
  case SDL_EVENT_WILL_ENTER_BACKGROUND:
  case SDL_EVENT_DID_ENTER_BACKGROUND:
  case SDL_EVENT_WILL_ENTER_FOREGROUND:
  case SDL_EVENT_DID_ENTER_FOREGROUND:
    return true;
  default:
    return false;
  }
}

static bool push_event(EventBuffer *buffer, const SDL_Event *event) {
  if (buffer->count == buffer->capacity) {
    const isize capacity = buffer->capacity > 0 ? buffer->capacity * 2 : first_event_capacity;
    SDL_Event *items = SDL_realloc(buffer->items, (usize)capacity * (usize)ox_sizeof(SDL_Event));
    if (items == nullptr)
      return false;
    buffer->items = items;
    buffer->capacity = capacity;
  }
  buffer->items[buffer->count++] = *event;
  return true;
}

SDL_AppResult ox_sdl_app_event(void *appstate, const SDL_Event *event) {
  SDL_assert(app.created);
  if (is_lifecycle_event(event->type)) {
    if (app.desc.event != nullptr) {
      in_lifecycle_event = true;
      app.desc.event(appstate, event);
      in_lifecycle_event = false;
    }
    return app_result();
  }
  SDL_LockMutex(app.lock);
  const bool queued = push_event(&app.queued_events, event);
  SDL_UnlockMutex(app.lock);
  if (!queued)
    ox_fail("ox: no memory for event %" PRIu32, event->type);
  return app_result();
}

static void process_events(void *appstate) {
  SDL_LockMutex(app.lock);
  const EventBuffer events = app.queued_events;
  app.queued_events = app.frame_events;
  app.frame_events = events;
  SDL_UnlockMutex(app.lock);

  for (isize i = 0; i < app.frame_events.count; i++) {
    const SDL_Event *event = &app.frame_events.items[i];
    if (event->type == SDL_EVENT_QUIT)
      ox_quit();
    if (app.desc.event != nullptr)
      app.desc.event(appstate, event);
  }
  app.frame_events.count = 0;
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

SDL_AppResult ox__app_iterate(void *appstate, u64 now_ns) {
  require_main_thread();
  process_events(appstate);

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
  return ox__app_iterate(appstate, SDL_GetTicksNS());
}

void ox_sdl_app_quit(void *appstate, [[maybe_unused]] SDL_AppResult result) {
  require_main_thread();
  if (app.init_ran && app.desc.shutdown != nullptr)
    app.desc.shutdown(appstate);
  char fail_message[ox_countof(app.fail_message)] = {};
  SDL_LockMutex(app.lock);
  const bool failed = app_result() == SDL_APP_FAILURE;
  SDL_strlcpy(fail_message, app.fail_message, sizeof fail_message);
  SDL_UnlockMutex(app.lock);
  if (failed && !app.desc.hidden)
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, app.title, fail_message, app.window);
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
  SDL_free(app.queued_events.items);
  SDL_free(app.frame_events.items);
  SDL_DestroyMutex(app.lock);
  app = (App){};
}
