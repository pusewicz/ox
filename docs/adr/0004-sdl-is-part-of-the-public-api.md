---
status: superseded by ADR-0013
---

# SDL is part of the public API

ox does not wrap SDL. The public headers include SDL, and the public API uses
SDL types such as `SDL_Event`, `SDL_Window *` and `SDL_Scancode` directly.
Wrappers would copy SDL's enums and structs. They would not make SDL
replaceable, because ox already depends on SDL GPU. The game can use SDL
directly for all that ox does not cover.

## Consequences

- SDL is part of the ABI of ox. A change to the SDL ABI is a change to the ox
  ABI.
- Each game links SDL3.
