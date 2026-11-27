#include "ox.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#include "app.h"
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

static void test_desc_fields_set_the_window_and_the_app_metadata(void) {
  CHECK(ox_sdl_app_init((OxAppDesc){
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
  ox_sdl_app_quit(SDL_APP_SUCCESS);
}

static void test_fullscreen_asks_for_a_fullscreen_window(void) {
  CHECK(ox_sdl_app_init((OxAppDesc){.fullscreen = true, .hidden = true}) == SDL_APP_CONTINUE);
  CHECK((SDL_GetWindowFlags(ox_window()) & SDL_WINDOW_FULLSCREEN) != 0);
  ox_sdl_app_quit(SDL_APP_SUCCESS);
}

static void test_each_present_mode_gives_a_working_app(void) {
  const SDL_GPUPresentMode modes[] = {
      SDL_GPU_PRESENTMODE_VSYNC,
      SDL_GPU_PRESENTMODE_IMMEDIATE,
      SDL_GPU_PRESENTMODE_MAILBOX,
  };
  for (isize i = 0; i < ox_countof(modes); i++) {
    CHECK(ox_sdl_app_init((OxAppDesc){.present_mode = modes[i], .hidden = true}) ==
          SDL_APP_CONTINUE);
    ox_sdl_app_quit(SDL_APP_SUCCESS);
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
} Recorder;

static Recorder recorder;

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
}

static void record_draw(void *state) {
  record_state(state);
  recorder.draw_time = ox_time();
  recorder.draw_alpha = ox_alpha();
  recorder.draw_delta = ox_delta();
  recorder.draw_calls++;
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
      .update = record_update,
      .draw = record_draw,
      .shutdown = record_shutdown,
  };
}

static void test_callbacks_receive_the_state_from_init(void) {
  CHECK(ox_sdl_app_init(recording_desc()) == SDL_APP_CONTINUE);
  CHECK(recorder.init_calls == 1);
  CHECK(ox__app_iterate(0) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(SDL_MS_TO_NS(100)) == SDL_APP_CONTINUE);
  ox_sdl_app_quit(SDL_APP_SUCCESS);
  CHECK(recorder.init_calls == 1);
  CHECK(recorder.update_calls > 0);
  CHECK(recorder.draw_calls == 2);
  CHECK(recorder.shutdown_calls == 1);
  CHECK(recorder.wrong_state_calls == 0);
}

static void test_an_app_without_callbacks_runs(void) {
  CHECK(ox_sdl_app_init((OxAppDesc){.hidden = true}) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(0) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(SDL_MS_TO_NS(100)) == SDL_APP_CONTINUE);
  ox_sdl_app_quit(SDL_APP_SUCCESS);
}

static bool near(f64 value, f64 expected, f64 tolerance) {
  return SDL_fabs(value - expected) <= tolerance;
}

static void test_the_first_frame_runs_one_update(void) {
  CHECK(ox_sdl_app_init(recording_desc()) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(SDL_NS_PER_SECOND) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 1);
  CHECK(recorder.draw_calls == 1);
  ox_sdl_app_quit(SDL_APP_SUCCESS);
}

static void test_frames_run_updates_for_the_elapsed_time_up_to_a_quarter_second(void) {
  CHECK(ox_sdl_app_init(recording_desc()) == SDL_APP_CONTINUE);
  const u64 start = SDL_NS_PER_SECOND;
  CHECK(ox__app_iterate(start) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(start + SDL_MS_TO_NS(34)) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 3);
  CHECK(ox__app_iterate(start + SDL_MS_TO_NS(34) + SDL_NS_PER_SECOND) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 18);
  CHECK(recorder.draw_calls == 3);
  ox_sdl_app_quit(SDL_APP_SUCCESS);
}

static void test_game_time_moves_only_with_updates(void) {
  CHECK(ox_sdl_app_init(recording_desc()) == SDL_APP_CONTINUE);
  const u64 start = SDL_NS_PER_SECOND;
  CHECK(ox__app_iterate(start) == SDL_APP_CONTINUE);
  CHECK(near(recorder.first_update_time, 0.0, 1e-9));
  CHECK(near(recorder.draw_time, 0.0166667, 1e-6));
  CHECK(near(recorder.draw_alpha, 0.0, 1e-6));
  CHECK(near(recorder.draw_delta, 0.0166667, 1e-6));
  CHECK(ox__app_iterate(start + SDL_MS_TO_NS(34)) == SDL_APP_CONTINUE);
  CHECK(near(recorder.draw_time, 0.05, 1e-9));
  CHECK(near(recorder.draw_alpha, 0.04, 1e-3));
  ox_sdl_app_quit(SDL_APP_SUCCESS);
}

static void test_update_hz_sets_the_update_length(void) {
  OxAppDesc desc = recording_desc();
  desc.update_hz = 30;
  CHECK(ox_sdl_app_init(desc) == SDL_APP_CONTINUE);
  const u64 start = SDL_NS_PER_SECOND;
  CHECK(ox__app_iterate(start) == SDL_APP_CONTINUE);
  CHECK(ox__app_iterate(start + SDL_MS_TO_NS(34)) == SDL_APP_CONTINUE);
  CHECK(recorder.update_calls == 2);
  CHECK(near(recorder.draw_delta, 0.0333333, 1e-6));
  ox_sdl_app_quit(SDL_APP_SUCCESS);
}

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
  return failures == 0 ? 0 : 1;
}
