# One GPU backend and one shader format for each platform

The App selects the SDL GPU backend itself: Metal on Apple platforms, Vulkan
on Linux, and D3D12 on Windows. It requests only the shader format of that
backend: MSL, SPIR-V or DXIL. D3D12 is always available on Windows, but a
Vulkan driver is not. Some PCs and virtual machines have no Vulkan driver.

## Considered options

- SPIR-V and MSL only, as in the defendr spike. This gives Vulkan on Windows,
  and ox then fails on PCs that have no Vulkan driver.
- All formats, and SDL selects the backend. Then the backend can change from
  one machine to the next, and the rendering slice must produce every format.

## Consequences

- The rendering slice must produce DXIL for Windows.
- The `SDL_GPU_DRIVER` hint cannot select a backend that needs a different
  shader format.
