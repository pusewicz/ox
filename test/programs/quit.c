#include <ox/main.h>

static void update([[maybe_unused]] void *state) { ox_quit(); }

OxAppDesc ox_main([[maybe_unused]] i32 argc, [[maybe_unused]] char *argv[]) {
  return (OxAppDesc){.hidden = true, .update = update};
}
