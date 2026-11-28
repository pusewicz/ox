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

typedef struct Recorder {
  i32 init_calls;
  i32 update_calls;
  i32 draw_calls;
  i32 shutdown_calls;
  i32 wrong_state_calls;
  f64 first_update_time;
  f64 draw_time;
  f32 draw_alpha;
  f32 draw_delta;
  i32 event_calls;
  u32 last_event_type;
  SDL_ThreadID event_thread;
  char order[16];
  isize order_length;
} Recorder;

static Recorder recorder;

static void record_order(char step) {
  if (recorder.order_length < ox_countof(recorder.order) - 1)
    recorder.order[recorder.order_length++] = step;
}

static void record_state(void *state) {
  if (state != &recorder)
    recorder.wrong_state_calls++;
}

static void *record_init(void) {
  recorder.init_calls++;
  return &recorder;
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
  recorder.event_thread = SDL_GetCurrentThreadID();
  record_order('e');
}

static void record_shutdown(void *state) {
  record_state(state);
  recorder.shutdown_calls++;
}

static OxAppDesc recording_desc(void) {
  recorder = (Recorder){};
  return (OxAppDesc){
      .hidden = true,
      .init = record_init,
      .event = record_event,
      .update = record_update,
      .draw = record_draw,
      .shutdown = record_shutdown,
  };
}

static void test_callbacks_receive_the_state_from_init(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(recorder.init_calls == 1);
  CHECK(appstate == &recorder);
  CHECK(ox__app_iterate(appstate, 0) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(appstate, SDL_MS_TO_NS(100)) == SDL_APP_CONTINUE);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
  CHECK(recorder.init_calls == 1);
  CHECK(recorder.update_calls > 0);
  CHECK(recorder.draw_calls == 2);
  CHECK(recorder.shutdown_calls == 1);
  CHECK(recorder.wrong_state_calls == 0);
}

static void test_an_app_without_callbacks_runs(void) {
  CHECK(ox_sdl_app_init(&appstate, (OxAppDesc){.hidden = true}) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(appstate, 0) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(appstate, SDL_MS_TO_NS(100)) == SDL_APP_CONTINUE);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static bool near(f64 value, f64 expected, f64 tolerance) {
  return SDL_fabs(value - expected) <= tolerance;
}

static void test_the_first_frame_runs_one_update(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(appstate, second_ns) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 1);
  CHECK(recorder.draw_calls == 1);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_frames_run_updates_for_the_elapsed_time_up_to_a_quarter_second(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  const u64 start = second_ns;
  CHECK(ox__app_iterate(appstate, start) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(appstate, start + SDL_MS_TO_NS(34)) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 3);
  CHECK(ox__app_iterate(appstate, start + SDL_MS_TO_NS(34) + second_ns) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 18);
  CHECK(recorder.draw_calls == 3);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_game_time_moves_only_with_updates(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  const u64 start = second_ns;
  CHECK(ox__app_iterate(appstate, start) == SDL_APP_CONTINUE);
  CHECK(near(recorder.first_update_time, 0.0, 1e-9));
  CHECK(near(recorder.draw_time, 0.0166667, 1e-6));
  CHECK(near(recorder.draw_alpha, 0.0, 1e-6));
  CHECK(near(recorder.draw_delta, 0.0166667, 1e-6));
  CHECK(ox__app_iterate(appstate, start + SDL_MS_TO_NS(34)) == SDL_APP_CONTINUE);
  CHECK(near(recorder.draw_time, 0.05, 1e-9));
  CHECK(near(recorder.draw_alpha, 0.04, 1e-3));
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_update_hz_sets_the_update_length(void) {
  OxAppDesc desc = recording_desc();
  desc.update_hz = 30;
  CHECK(ox_sdl_app_init(&appstate, desc) == SDL_APP_CONTINUE);
  const u64 start = second_ns;
  CHECK(ox__app_iterate(appstate, start) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(appstate, start + SDL_MS_TO_NS(34)) == SDL_APP_CONTINUE);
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

static void *fail_in_init(void) {
  ox_fail("no save file");
  return record_init();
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
  CHECK(ox__app_iterate(appstate, second_ns) == SDL_APP_SUCCESS);
  CHECK(recorder.draw_calls == 1);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
  CHECK(recorder.shutdown_calls == 1);
}

static void test_fail_logs_the_message_and_ends_the_app_with_failure(void) {
  start_log_capture();
  OxAppDesc desc = recording_desc();
  desc.update = fail_in_update;
  CHECK(ox_sdl_app_init(&appstate, desc) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(appstate, second_ns) == SDL_APP_FAILURE);
  CHECK(recorder.draw_calls == 1);
  CHECK(last_log.priority == SDL_LOG_PRIORITY_CRITICAL);
  CHECK(strcmp(last_log.message, "broken 7") == 0);
  ox_sdl_app_quit(appstate, SDL_APP_FAILURE);
  CHECK(recorder.shutdown_calls == 1);
  stop_log_capture();
}

static void test_fail_in_init_fails_init_and_still_shuts_down(void) {
  OxAppDesc desc = recording_desc();
  desc.init = fail_in_init;
  CHECK(ox_sdl_app_init(&appstate, desc) == SDL_APP_FAILURE);
  ox_sdl_app_quit(appstate, SDL_APP_FAILURE);
  CHECK(recorder.shutdown_calls == 1);
  CHECK(recorder.wrong_state_calls == 0);
}

static void test_an_event_reaches_the_game_before_the_updates_of_the_next_frame(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox_sdl_app_event(appstate, &(SDL_Event){.type = SDL_EVENT_KEY_DOWN}) == SDL_APP_CONTINUE);
  CHECK(recorder.event_calls == 0);
  CHECK(ox__app_iterate(appstate, second_ns) == SDL_APP_CONTINUE);
  CHECK(recorder.event_calls == 1);
  CHECK(recorder.last_event_type == SDL_EVENT_KEY_DOWN);
  CHECK(strcmp(recorder.order, "eud") == 0);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static i32 send_event_from_thread([[maybe_unused]] void *data) {
  ox_sdl_app_event(appstate, &(SDL_Event){.type = SDL_EVENT_USER});
  return 0;
}

static void test_an_event_from_another_thread_reaches_the_game_on_the_main_thread(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  SDL_Thread *thread = SDL_CreateThread(send_event_from_thread, "ox_test_events", nullptr);
  CHECK(thread != nullptr);
  SDL_WaitThread(thread, nullptr);
  CHECK(ox__app_iterate(appstate, second_ns) == SDL_APP_CONTINUE);
  CHECK(recorder.last_event_type == SDL_EVENT_USER);
  CHECK(recorder.event_thread == SDL_GetCurrentThreadID());
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_a_lifecycle_event_reaches_the_game_immediately(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox_sdl_app_event(appstate, &(SDL_Event){.type = SDL_EVENT_WILL_ENTER_BACKGROUND}) ==
        SDL_APP_CONTINUE);
  CHECK(recorder.event_calls == 1);
  CHECK(recorder.last_event_type == SDL_EVENT_WILL_ENTER_BACKGROUND);
  CHECK(ox__app_iterate(appstate, second_ns) == SDL_APP_CONTINUE);
  CHECK(recorder.event_calls == 1);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_a_quit_event_ends_the_app_after_the_game_sees_it(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox_sdl_app_event(appstate, &(SDL_Event){.type = SDL_EVENT_QUIT}) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(appstate, second_ns) == SDL_APP_SUCCESS);
  CHECK(recorder.last_event_type == SDL_EVENT_QUIT);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
  CHECK(recorder.shutdown_calls == 1);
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
  CHECK(recorder.shutdown_calls == 0);
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
}

static void test_a_new_app_after_quit_starts_again_from_zero(void) {
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(appstate, second_ns) == SDL_APP_CONTINUE);
  ox_quit();
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
  CHECK(ox_sdl_app_init(&appstate, recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(appstate, 5 * second_ns) == SDL_APP_CONTINUE);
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

static void read_window_in_event([[maybe_unused]] void *state,
                                 [[maybe_unused]] const SDL_Event *event) {
  (void)ox_window();
}

static void test_wrong_use_fails_an_assertion(void) {
  void *previous_userdata = nullptr;
  const SDL_AssertionHandler previous_handler = SDL_GetAssertionHandler(&previous_userdata);
  SDL_SetAssertionHandler(count_assertion, nullptr);
  SDL_SetAtomicInt(&assertion_count, 0);

  (void)ox_window();
  CHECK(SDL_GetAtomicInt(&assertion_count) == 1);

  CHECK(ox_sdl_app_init(&appstate, (OxAppDesc){.hidden = true, .event = read_window_in_event}) ==
        SDL_APP_CONTINUE);
  (void)ox_window();
  CHECK(SDL_GetAtomicInt(&assertion_count) == 1);

  SDL_Thread *thread = SDL_CreateThread(read_time_from_thread, "ox_test_assert", nullptr);
  SDL_WaitThread(thread, nullptr);
  CHECK(SDL_GetAtomicInt(&assertion_count) == 2);

  CHECK(ox_sdl_app_event(appstate, &(SDL_Event){.type = SDL_EVENT_LOW_MEMORY}) == SDL_APP_CONTINUE);
  CHECK(SDL_GetAtomicInt(&assertion_count) == 3);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);

  OxAppDesc desc = recording_desc();
  desc.update_hz = -1;
  CHECK(ox_sdl_app_init(&appstate, desc) == SDL_APP_CONTINUE);
  CHECK(SDL_GetAtomicInt(&assertion_count) == 4);
  CHECK(ox__app_iterate(appstate, second_ns) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 1);
  ox_sdl_app_quit(appstate, SDL_APP_SUCCESS);
  SDL_SetAssertionHandler(previous_handler, previous_userdata);
}
#endif

int main(void) {
  SDL_SetMainReady();
  test_defaults_give_a_1280_by_720_window_titled_ox_with_a_gpu_device();
  test_desc_fields_set_the_window_and_the_app_metadata();
  test_fullscreen_asks_for_a_fullscreen_window();
  test_each_present_mode_gives_a_working_app();
  test_callbacks_receive_the_state_from_init();
  test_an_app_without_callbacks_runs();
  test_the_first_frame_runs_one_update();
  test_frames_run_updates_for_the_elapsed_time_up_to_a_quarter_second();
  test_game_time_moves_only_with_updates();
  test_update_hz_sets_the_update_length();
  test_quit_ends_the_app_after_the_current_frame();
  test_fail_logs_the_message_and_ends_the_app_with_failure();
  test_fail_in_init_fails_init_and_still_shuts_down();
  test_an_event_reaches_the_game_before_the_updates_of_the_next_frame();
  test_an_event_from_another_thread_reaches_the_game_on_the_main_thread();
  test_a_lifecycle_event_reaches_the_game_immediately();
  test_a_quit_event_ends_the_app_after_the_game_sees_it();
  test_a_gpu_device_failure_fails_init_without_game_callbacks();
  test_a_new_app_after_quit_starts_again_from_zero();
#if SDL_ASSERT_LEVEL >= 2
  test_wrong_use_fails_an_assertion();
#endif
  return failures == 0 ? 0 : 1;
}
