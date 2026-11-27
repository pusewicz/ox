# SDL_GPU is the only graphics API

ox draws through SDL_GPU on all platforms and has no graphics backend of its
own. ADR 0007 selects the backend for each platform. No SDL release has an
SDL_GPU backend for the web (latest: 3.4.20, 2026-11-03). The WebGPU backend,
SDL PR #16020, is approved but not merged. Its maintainers talk about 3.6.0,
and its milestone says 3.8.0. The web build stays off until SDL ships it.

## Considered Options

- An own WebGL2 backend, as Cute Framework has. This doubles the rendering code
  and the rendering tests.
- sokol_gfx. It runs on the web now, but it has no D3D12, and its shader tool,
  sokol-shdc, works offline.

## Consequences

- Shaders compile at runtime with cute_spirv: to SPIR-V for Vulkan, to MSL for
  Metal, and to HLSL for D3D12, which `D3DCompile` turns into DXBC. The web
  will need WGSL.
- The web target in ADR 0001 waits for an SDL release.
