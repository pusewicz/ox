# Lean batches, not vertex pulling

The renderer keeps the shape of the spike: instanced quads in a vertex buffer,
draws sorted by layer and then by sequence, and one texture for each atlas
page. It removes waste:

- It skips binds, pushes and scissors that did not change.
- A u64 batch id makes the batch test one compare.
- A frame has one map and one copy pass.
- A quad takes about 40 B.
- Atlas frames are trimmed, and a full page starts a new page.

The spike already uses 0.18 to 0.33 ms of CPU per frame. So the gain is
headroom and robustness, not speed for defendr.

## Considered Options

- Vertex pulling from a storage buffer, as in the SDL_GPU examples. The gain
  over instance attributes is small. SDL makes raw buffer views that break
  `StructuredBuffer` on AMD with D3D12 (SDL issue #12200). WebGPU
  compatibility mode allows no storage buffers in the vertex stage.
- A 2D-array atlas. Page changes would not break batches. But the array cannot
  grow in place, and canvases and game shaders would need array variants.
- Depth for sprites. Opaque draws could sort by state. But partial alpha still
  needs back-to-front order, and the meaning of a draw changes.

## Consequences

- These options come back only when a measurement shows a need.
