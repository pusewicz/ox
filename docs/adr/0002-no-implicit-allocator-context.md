# No implicit allocator context

Odin and Jai have an implicit context that holds the current allocator. The
language passes it to each call and restores it at the end of a scope. C has no
such context. In C, a thread-local "current allocator" is a hidden input to each
function, and SDL's own threads do not see it. Thus ox has no implicit
allocator and no push or pop. The game sets the root allocator at init. Each
subsystem has an allocator field in the init description. A function whose
result the caller owns takes an allocator parameter.

## Considered options

- A thread-local current allocator with a manual pop. A pop that is missing or
  out of order corrupts the state, and an early `return` skips the pop.
- A thread-local current allocator with a scoped push through
  `__attribute__((cleanup))`. GCC, Clang and clang-cl support it, so an early
  `return` is safe. The allocator is still a hidden input, and it is still
  local to one thread.
