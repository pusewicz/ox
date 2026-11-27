# SDL3 file I/O, not PhysFS

ox reads and writes files through SDL3, behind a thin layer with an asset
directory, a save directory and no `..` in paths. Cute Framework uses PhysFS,
and defendr uses PhysFS through Cute. ox does not use it, for these reasons:

- PhysFS has had no release since 3.2.0 (2022). Its SDL3 backend and its
  Emscripten port are only on its `main` branch.
- It has about 31k lines in many files. This breaks the rule that dependencies
  are SDL3 and single-file C libraries.
- Its CI tests neither clang-cl nor Emscripten, and it refuses contributions
  written with an LLM.
- Cute measured 12.5 to 130 ms for a stat scan over PhysFS mounts, and added a
  native directory walk for hot reload.

defendr uses only mount, file exists, read file and base directory. SDL3 has
all of these.

## Consequences

- ox has no archives and no mount overlays. If a game needs them, PhysFS is the
  first option again.
