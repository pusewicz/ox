# ox design

Status: draft. The owner writes this document. Agents read it and do not
change it without a request.

Reference: the first spike, `ox/` in
[pusewicz/defendr#345](https://github.com/pusewicz/defendr/pull/345).

## 1. Purpose

- What is ox for?
- Which games must it make easy? Which games is it not for?
- What does "streamlined" mean here, and what does Cute do that ox will not?

## 2. Goals and non-goals

### Goals

-

### Non-goals

-

## 3. Principles

- API style (free functions, handles, zero-is-default descriptions, ...).
- Error model: what fails loudly, what returns a value, what asserts.
- What the framework owns and what the game owns.

## 4. Platforms and toolchain

- Target platforms and graphics backends.
- C standard, compilers, and build system.
- Dependencies: what is vendored, what is fetched, what is never used.

## 5. Architecture

- Modules and how they depend on each other.
- Public header layout and the boundary between public and private code.
- Static or shared library; hot reload of game code.

## 6. Frame and main loop

- Who owns the loop: the game or the framework?
- Fixed or variable time step; interpolation.
- The order of input, update, and render in one frame.

## 7. Memory

- Allocators, arenas, and lifetimes.
- Handles and resource ownership.

## 8. Rendering

- Draw API and state model.
- Sprites, atlases, text, shapes, canvases, shaders.
- Batching and sorting.

## 9. Input

- Keyboard, mouse, gamepad, text input.
- Actions and bindings, or raw state only?

## 10. Audio

-

## 11. Assets

- Formats (images, Aseprite, fonts, sounds).
- Loading, caching, and hot reload of assets.

## 12. Other subsystems

- Math, collision, random, time, logging, files, UI and debug tools.

## 13. Verification

- Unit tests: what we test and how.
- Rendering tests: screenshot comparison, headless GPU.
- Sanitizers, static analysis, fuzzing.
- Performance budgets and how we measure them.

## 14. Open questions

-

## 15. Decisions

ADRs are in `docs/adr/`.
