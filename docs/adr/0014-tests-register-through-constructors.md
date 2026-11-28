# Tests register through constructors

Each `OX_TEST(name)` defines a static test case and a `[[gnu::constructor]]`
function. Before `main` starts, the function adds the test case to one sorted
list. The runner in `test/test_helper.c` owns `main`. The suite of a test is
the name of its file without `_test.c`, so `test/ox/types_test.c` gives
`types.sizeof_gives_isize`. After each link, a build step runs `ox_test --list`
and makes one CTest test for each name. The same code works on GCC, Clang,
clang-cl and Emscripten, with no platform branches.

## Considered options

- `autolist.h` from bullno1/libs, with no changes. Each entry goes into a
  linker section, and the runner walks the section. It failed three CI gates.
  On macOS, ASan puts redzones between the slots, and the walk reads them as a
  global-buffer-overflow. On Linux, `clang-analyzer-security.ArrayBound` in
  `rake lint` reports the `__start_` walk. clang-cl gives `-Wextra-semi`,
  `-Wsection` and `-Wextern-initializer` errors, also from a system header.
- `autolist.h` with our patches: `no_sanitize("address")` on Mach-O, an array
  declaration on ELF, and three `-Wno-` flags for clang-cl. This is a fork,
  and we must merge each upstream change into it.
- Our own section list, as in `autolist.h`. No code runs before `main`, but it
  needs three linker backends and has the same sanitizer and analyzer risks.
- A list of test calls in `main`. Each new test must then also go in the list.

## Consequences

- Before `main`, test code only adds nodes to the list.
- The list order is by suite, then name, then file, then line. The link order
  has no effect.
- Two tests with the same suite and name stop the runner, and `--list` then
  stops the build.
- A test executable links the runner as object files. A linker can drop an
  object from a static library when no other object uses it, and the tests in
  that object are then lost.
- `OX_CHECK_EQ` copies each operand into a `typeof` local, so it evaluates
  each operand one time. Integer and floating operands compile. Pointers and
  structs do not compile.
