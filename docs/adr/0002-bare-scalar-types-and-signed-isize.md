# Bare scalar types in the public API; signed isize as the default integer

ox defines `i8` to `i64`, `u8` to `u64`, `f32`, `f64`, `isize`, `usize` and
`uptr` in `ox/types.h`, with no prefix and no opt-out. The public API and the
game use the same names. Counts, indices and lengths are `isize`, because
unsigned arithmetic wraps with no diagnostic, and UBSan finds signed overflow.

## Considered options

- Types with an `ox_` prefix: no collisions, but noise in each signature and
  in the game.
- An opt-out macro: `ox.h` must then spell each signature two times.
- `usize` for counts: it agrees with `sizeof` and libc, but `n - 1` wraps when
  `n` is 0.
- `i32` for counts: buffers stop at 2 GiB.

## Consequences

- A library that defines one of these names as a different type cannot be in
  the same translation unit as `ox.h`. C11 and later permit a repeated typedef
  to the same type, so libraries that use `<stdint.h>` types are safe.
- `-Wconversion` warns where `isize` meets `size_t`. ox code casts at libc and
  SDL calls, and uses `ox_countof` and `ox_sizeof`.
- ox code uses only these names. A clang-tidy custom check in `rake lint`
  enforces this. The check is experimental in clang-tidy 23, so an LLVM
  upgrade can make a change to the check necessary.
