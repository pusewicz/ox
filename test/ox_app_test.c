#include "ox.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#include "app.h"
#include "check.h"

#include <string.h>

static constexpr u64 second_ns = SDL_NS_PER_SECOND;

static void *appstate;

static void test_defaults_give_a_1280_by_720_window_titled_ox_with_a_gpu_device(void) {
  CHECK(ox_sdl_app_init(&appstate, (OxAppDesc){.hidden = true}) == SDL_APP_CONTINUE);
  i32 width = 0;
  i32 height = 0;
  CHECK(SDL_GetWindowSize(ox_window(), &width, &height));
  CHECK(width == 1280);
  CHECK(height == 720);
  CHECK(strcmp(SDL_GetWindowTitle(ox_window()), "ox") == 0);
  CHECK(ox_gpu() != nullptr);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_the_app_uses_the_gpu_backend_of_the_platform(void) {
#ifdef SDL_PLATFORM_APPLE
  const char *expected = "metal";
#elifdef SDL_PLATFORM_WINDOWS
  const char *expected = "direct3d12";
#else
  const char *expected = "vulkan";
#endif
  CHECK(ox_sdl_app_init(&appstate, (OxAppDesc){.hidden = true}) == SDL_APP_CONTINUE);
  CHECK(strcmp(SDL_GetGPUDeviceDriver(ox_gpu()), expected) == 0);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_desc_fields_set_the_window_and_the_app_metadata(void) {
  CHECK(ox_sdl_app_init(&appstate, (OxAppDesc){
                                       .title = "Defendr",
                                       .identifier = "com.example.defendr",
                                       .width = 640,
                                       .height = 360,
                                       .resizable = true,
                                       .hidden = true,
                                   }) == SDL_APP_CONTINUE);
  i32 width = 0;
  i32 height = 0;
  CHECK(SDL_GetWindowSize(ox_window(), &width, &height));
  CHECK(width == 640);
  CHECK(height == 360);
  CHECK(strcmp(SDL_GetWindowTitle(ox_window()), "Defendr") == 0);
  const SDL_WindowFlags flags = SDL_GetWindowFlags(ox_window());
  CHECK((flags & SDL_WINDOW_RESIZABLE) != 0);
  CHECK((flags & SDL_WINDOW_HIGH_PIXEL_DENSITY) != 0);
  CHECK(strcmp(SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_NAME_STRING), "Defendr") == 0);
  CHECK(strcmp(SDL_GetAppMetadataProperty(SDL_PROP_APP_METADATA_IDENTIFIER_STRING),
               "com.example.defendr") == 0);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_fullscreen_asks_for_a_fullscreen_window(void) {
  CHECK(ox_sdl_app_init(&appstate, (OxAppDesc){.fullscreen = true, .hidden = true}) ==
        SDL_APP_CONTINUE);
  CHECK((SDL_GetWindowFlags(ox_window()) & SDL_WINDOW_FULLSCREEN) != 0);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_each_present_mode_gives_a_working_app(void) {
  const SDL_GPUPresentMode modes[] = {
      SDL_GPU_PRESENTMODE_VSYNC,
      SDL_GPU_PRESENTMODE_IMMEDIATE,
      SDL_GPU_PRESENTMODE_MAILBOX,
  };
  for (isize i = 0; i < ox_countof(modes); i++) {
    CHECK(ox_sdl_app_init(&appstate, (OxAppDesc){.present_mode = modes[i], .hidden = true}) ==
          SDL_APP_CONTINUE);
    ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
  }
}

typedef struct GameState {
  u8 bytes[64];
} GameState;

typedef struct Recorder {
  void *state;
  bool state_was_zeroed;
  i32 init_calls;
  i32 update_calls;
  i32 draw_calls;
  i32 quit_calls;
  i32 wrong_state_calls;
  f64 first_update_time;
  f64 draw_time;
  f32 draw_alpha;
  f32 draw_delta;
  i32 event_calls;
  u32 last_event_type;
  char order[16];
  isize order_length;
} Recorder;

static Recorder recorder;

static void record_order(char step) {
  if (recorder.order_length < ox_countof(recorder.order) - 1)
    recorder.order[recorder.order_length++] = step;
}

static void record_state(void *state) {
  if (state != recorder.state)
    recorder.wrong_state_calls++;
}

static void record_init(void *state) {
  recorder.init_calls++;
  recorder.state = state;
  const GameState zeroed = {};
  if (state != nullptr)
    recorder.state_was_zeroed = SDL_memcmp(state, &zeroed, sizeof zeroed) == 0;
}

static void record_update(void *state) {
  record_state(state);
  if (recorder.update_calls == 0)
    recorder.first_update_time = ox_time();
  recorder.update_calls++;
  record_order('u');
}

static void record_draw(void *state) {
  record_state(state);
  recorder.draw_time = ox_time();
  recorder.draw_alpha = ox_alpha();
  recorder.draw_delta = ox_delta();
  recorder.draw_calls++;
  record_order('d');
}

static void record_event(void *state, const SDL_Event *event) {
  record_state(state);
  recorder.event_calls++;
  recorder.last_event_type = event->type;
  record_order('e');
}

static void record_quit(void *state) {
  record_state(state);
  recorder.quit_calls++;
}

static OxAppDesc recording_desc(void) {
  recorder = (Recorder){};
  return (OxAppDesc){
      .hidden = true,
      .state_size = ox_sizeof(GameState),
      .init = record_init,
      .event = record_event,
      .update = record_update,
      .draw = record_draw,
      .quit = record_quit,
  };
}

static void test_init_gets_a_zeroed_game_state_that_each_callback_receives(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(recorder.init_calls == 1);
  CHECK(recorder.state != nullptr);
  CHECK(recorder.state_was_zeroed);
  CHECK(appstate == recorder.state);
  CHECK(ox__app_frame(appstate, 0) == SDL_APP_CONTINUE);
  CHECK(ox__app_frame(appstate, SDL_MS_TO_NS(100)) == SDL_APP_CONTINUE);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
  CHECK(recorder.init_calls == 1);
  CHECK(recorder.update_calls == 7);
  CHECK(recorder.draw_calls == 2);
  CHECK(recorder.quit_calls == 1);
  CHECK(recorder.wrong_state_calls == 0);
}

static void test_a_zero_state_size_gives_no_game_state(void) {
  OxAppDesc desc = recording_desc();
  desc.state_size = 0;
  recorder.state = &recorder;
  CHECK(ox_sdl_app_init(&appstate, desc) == SDL_APP_CONTINUE);
  CHECK(recorder.init_calls == 1);
  CHECK(recorder.state == nullptr);
  CHECK(appstate == nullptr);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_an_app_without_callbacks_runs(void) {
  CHECK(ox_sdl_app_init(&appstate, (OxAppDesc){.hidden = true}) == SDL_APP_CONTINUE);
  CHECK(ox__app_frame(appstate, 0) == SDL_APP_CONTINUE);
  CHECK(ox__app_frame(appstate, SDL_MS_TO_NS(100)) == SDL_APP_CONTINUE);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static bool near(f64 value, f64 expected, f64 tolerance) {
  return SDL_fabs(value - expected) <= tolerance;
}

static void test_the_first_frame_runs_one_update(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox__app_frame(appstate, second_ns) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 1);
  CHECK(recorder.draw_calls == 1);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_frames_run_updates_for_the_elapsed_time_up_to_a_quarter_second(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  const u64 start = second_ns;
  CHECK(ox__app_frame(appstate, start) == SDL_APP_CONTINUE);
  CHECK(ox__app_frame(appstate, start + SDL_MS_TO_NS(34)) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 3);
  CHECK(ox__app_frame(appstate, start + SDL_MS_TO_NS(34) + second_ns) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 18);
  CHECK(recorder.draw_calls == 3);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_game_time_moves_only_with_updates(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  const u64 start = second_ns;
  CHECK(ox__app_frame(appstate, start) == SDL_APP_CONTINUE);
  CHECK(near(recorder.first_update_time, 0.0, 1e-9));
  CHECK(near(recorder.draw_time, 0.0166667, 1e-6));
  CHECK(near(recorder.draw_alpha, 0.0, 1e-6));
  CHECK(near(recorder.draw_delta, 0.0166667, 1e-6));
  CHECK(ox__app_frame(appstate, start + SDL_MS_TO_NS(34)) == SDL_APP_CONTINUE);
  CHECK(near(recorder.draw_time, 0.05, 1e-9));
  CHECK(near(recorder.draw_alpha, 0.04, 1e-3));
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_update_hz_sets_the_update_length(void) {
  OxAppDesc desc = recording_desc();
  desc.update_hz = 30;
  CHECK(ox_sdl_app_init(&appstate, desc) == SDL_APP_CONTINUE);
  const u64 start = second_ns;
  CHECK(ox__app_frame(appstate, start) == SDL_APP_CONTINUE);
  CHECK(ox__app_frame(appstate, start + SDL_MS_TO_NS(34)) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 2);
  CHECK(near(recorder.draw_delta, 0.0333333, 1e-6));
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void quit_in_update(void *state) {
  record_update(state);
  ox_quit();
}

static void fail_in_update(void *state) {
  record_update(state);
  ox_fail("broken %d", 7);
}

static void fail_in_init(void *state) {
  ox_fail("no save file");
  record_init(state);
}

typedef struct LogRecord {
  SDL_LogPriority priority;
  char message[64];
} LogRecord;

static LogRecord last_log;

static void record_log([[maybe_unused]] void *userdata, [[maybe_unused]] i32 category,
                       SDL_LogPriority priority, const char *message) {
  last_log.priority = priority;
  SDL_strlcpy(last_log.message, message, sizeof last_log.message);
}

static SDL_LogOutputFunction previous_log_output;
static void *previous_log_userdata;

static void start_log_capture(void) {
  SDL_GetLogOutputFunction(&previous_log_output, &previous_log_userdata);
  SDL_SetLogOutputFunction(record_log, nullptr);
  last_log = (LogRecord){};
}

static void stop_log_capture(void) {
  SDL_SetLogOutputFunction(previous_log_output, previous_log_userdata);
}

static void test_quit_ends_the_app_after_the_current_frame(void) {
  OxAppDesc desc = recording_desc();
  desc.update = quit_in_update;
  CHECK(ox_sdl_app_init(&appstate, desc) == SDL_APP_CONTINUE);
  CHECK(ox__app_frame(appstate, second_ns) == SDL_APP_SUCCESS);
  CHECK(recorder.draw_calls == 1);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
  CHECK(recorder.quit_calls == 1);
}

static void test_fail_logs_the_message_and_ends_the_app_with_failure(void) {
  start_log_capture();
  OxAppDesc desc = recording_desc();
  desc.update = fail_in_update;
  CHECK(ox_sdl_app_init(&appstate, desc) == SDL_APP_CONTINUE);
  CHECK(ox__app_frame(appstate, second_ns) == SDL_APP_FAILURE);
  CHECK(recorder.draw_calls == 1);
  CHECK(last_log.priority == SDL_LOG_PRIORITY_CRITICAL);
  CHECK(strcmp(last_log.message, "broken 7") == 0);
  ox_sdl_app_quit(appstate, SDL_APP_FAILURE);
  CHECK(recorder.quit_calls == 1);
  stop_log_capture();
}

static void test_fail_in_init_fails_init_and_still_calls_quit(void) {
  OxAppDesc desc = recording_desc();
  desc.init = fail_in_init;
  CHECK(ox_sdl_app_init(&appstate, desc) == SDL_APP_FAILURE);
  ox_sdl_app_quit(appstate, SDL_APP_FAILURE);
  CHECK(recorder.quit_calls == 1);
  CHECK(recorder.wrong_state_calls == 0);
}

static void test_an_event_reaches_the_game_when_sdl_sends_it(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox_sdl_app_event(appstate, &(SDL_Event){.type = SDL_EVENT_KEY_DOWN}) == SDL_APP_CONTINUE);
  CHECK(recorder.event_calls == 1);
  CHECK(recorder.last_event_type == SDL_EVENT_KEY_DOWN);
  CHECK(ox__app_frame(appstate, second_ns) == SDL_APP_CONTINUE);
  CHECK(strcmp(recorder.order, "eud") == 0);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_a_quit_event_ends_the_app_after_the_game_sees_it(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox_sdl_app_event(appstate, &(SDL_Event){.type = SDL_EVENT_QUIT}) == SDL_APP_SUCCESS);
  CHECK(recorder.last_event_type == SDL_EVENT_QUIT);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
  CHECK(recorder.quit_calls == 1);
}

static void test_a_gpu_device_failure_fails_init_without_game_callbacks(void) {
  SDL_SetHint(SDL_HINT_GPU_DRIVER, "ox_no_such_driver");
  start_log_capture();
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_FAILURE);
  stop_log_capture();
  SDL_ResetHint(SDL_HINT_GPU_DRIVER);
  CHECK(last_log.priority == SDL_LOG_PRIORITY_CRITICAL);
  CHECK(strstr(last_log.message, "GPU device") != nullptr);
  ox_sdl_app_quit(appstate, SDL_APP_FAILURE);
  CHECK(recorder.init_calls == 0);
  CHECK(recorder.quit_calls == 0);
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_a_new_app_after_quit_starts_again_from_zero(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox__app_frame(appstate, second_ns) == SDL_APP_CONTINUE);
  ox_quit();
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox__app_frame(appstate, 5 * second_ns) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 1);
  CHECK(near(recorder.draw_time, 0.0166667, 1e-6));
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

#if SDL_ASSERT_LEVEL >= 2
static SDL_AtomicInt assertion_count;

static SDL_AssertState count_assertion([[maybe_unused]] const SDL_AssertData *data,
                                       [[maybe_unused]] void *userdata) {
  SDL_AddAtomicInt(&assertion_count, 1);
  return SDL_ASSERTION_IGNORE;
}

static i32 read_time_from_thread([[maybe_unused]] void *data) {
  (void)ox_time();
  return 0;
}

static void test_wrong_use_fails_an_assertion(void) {
  void *previous_userdata = nullptr;
  const SDL_AssertionHandler previous_handler = SDL_GetAssertionHandler(&previous_userdata);
  SDL_SetAssertionHandler(count_assertion, nullptr);
  SDL_SetAtomicInt(&assertion_count, 0);

  (void)ox_window();
  CHECK(SDL_GetAtomicInt(&assertion_count) == 1);

  CHECK(ox_sdl_app_init(&appstate, (OxAppDesc){.hidden = true}) == SDL_APP_CONTINUE);
  (void)ox_window();
  CHECK(SDL_GetAtomicInt(&assertion_count) == 1);

  SDL_Thread *thread = SDL_CreateThread(read_time_from_thread, "ox_test_assert", nullptr);
  SDL_WaitThread(thread, nullptr);
  CHECK(SDL_GetAtomicInt(&assertion_count) == 2);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);

  OxAppDesc desc = recording_desc();
  desc.update_hz = -1;
  CHECK(ox_sdl_app_init(&appstate, desc) == SDL_APP_CONTINUE);
  CHECK(SDL_GetAtomicInt(&assertion_count) == 3);
  CHECK(ox__app_frame(appstate, second_ns) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 1);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);

  desc = recording_desc();
  desc.update_hz = 1001;
  CHECK(ox_sdl_app_init(&appstate, desc) == SDL_APP_CONTINUE);
  CHECK(SDL_GetAtomicInt(&assertion_count) == 4);
  CHECK(ox__app_frame(appstate, second_ns) == SDL_APP_CONTINUE);
  CHECK(near(recorder.draw_delta, 0.0166667, 1e-6));
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
  SDL_SetAssertionHandler(previous_handler, previous_userdata);
}
#endif

int main(void) {
  SDL_SetMainReady();
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
    fprintf(stderr, "SDL video: %s\n", SDL_GetError());
    return 1;
  }
  test_defaults_give_a_1280_by_720_window_titled_ox_with_a_gpu_device();
  test_the_app_uses_the_gpu_backend_of_the_platform();
  test_desc_fields_set_the_window_and_the_app_metadata();
  test_fullscreen_asks_for_a_fullscreen_window();
  test_each_present_mode_gives_a_working_app();
  test_init_gets_a_zeroed_game_state_that_each_callback_receives();
  test_a_zero_state_size_gives_no_game_state();
  test_an_app_without_callbacks_runs();
  test_the_first_frame_runs_one_update();
  test_frames_run_updates_for_the_elapsed_time_up_to_a_quarter_second();
  test_game_time_moves_only_with_updates();
  test_update_hz_sets_the_update_length();
  test_quit_ends_the_app_after_the_current_frame();
  test_fail_logs_the_message_and_ends_the_app_with_failure();
  test_fail_in_init_fails_init_and_still_calls_quit();
  test_an_event_reaches_the_game_when_sdl_sends_it();
  test_a_quit_event_ends_the_app_after_the_game_sees_it();
  test_a_gpu_device_failure_fails_init_without_game_callbacks();
  test_a_new_app_after_quit_starts_again_from_zero();
#if SDL_ASSERT_LEVEL >= 2
  test_wrong_use_fails_an_assertion();
#endif
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
  return failures == 0 ? 0 : 1;
}
