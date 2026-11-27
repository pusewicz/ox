# C23 on GCC, Clang and clang-cl; no MSVC cl

ox is written in C23. MSVC `cl` supports only some C23 features, so to use it
we would have to write C17. We keep C23 and build on Windows with clang-cl.
clang-cl uses the MSVC ABI, UCRT, the Windows SDK and the Visual Studio
debugger. The lowest compiler versions we support are GCC 15 and Clang 20.
These are the first versions that support all of the C23 language features
reliably. CI tests the lowest versions and the latest versions on Linux x86_64,
macOS arm64 (Apple Clang), Windows x64 (clang-cl) and the web (Emscripten).

## Consequences

- C23 library support comes from the libc, not the compiler. Apple libc has
  no `<stdbit.h>` or `<threads.h>`, so ox uses SDL or compiler builtins for
  these.
- Apple Clang is usually behind upstream Clang. A C23 feature that Clang 20
  supports can still fail on macOS. CI finds these gaps.
- The CMake configure step stops on GCC older than 15 and Clang older than 20.
