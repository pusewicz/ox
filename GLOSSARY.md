# ox

ox is a C23 framework for 2D sprite games for one player. defendr is its first
Game.

## Language

**Framework**:
The ox library and its tools.
_Avoid_: Engine

**App**:
The one running instance of ox in a process. It owns the Window, the GPU
device and the subsystems.
_Avoid_: Engine, context, instance

**Platform**:
The layer under ox that gives it the Window, the events, the input and the GPU.
Today it is SDL3.
_Avoid_: Backend, OS, system

**Window**:
The one main OS window of the App. ox has no secondary windows.
_Avoid_: Screen, display, surface

**Game**:
The user's code that the App runs.
_Avoid_: Client, user code, application

**Game state**:
The block of memory that the App owns for the Game. The App gives it to each
Game callback. It stays valid when the Game code reloads.
_Avoid_: User data, context, globals

**Game resolution**:
The fixed size in pixels that the Game draws at. The App scales it to the
Window.
_Avoid_: Virtual resolution, logical resolution, design resolution

**Game scale**:
The largest whole number by which the Game resolution fits in the Window. It
is never less than 1.
_Avoid_: Zoom, pixel ratio

**Debug UI**:
The optional framework module that wraps Dear ImGui. Release builds do not
have it.
_Avoid_: Dev UI, editor, overlay

## Loop

**Frame**:
One pass of the App. It gives the new events to the Game, runs zero or more
Updates, then draws once.
_Avoid_: Iteration, loop, tick

**Update**:
One step of the Game's logic. Each Update has the same length of time.
_Avoid_: Tick, step, fixed update

**Game time**:
The time of the Game. Only Updates move it forward.
_Avoid_: Elapsed time, simulation time, real time

**Frame arena**:
The arena that the App clears at the start of each Frame.
_Avoid_: Scratch arena, temp arena

## Input

**Pressed**:
A button is pressed in an Update when it went down after the previous Update.
_Avoid_: Just pressed, triggered

## Rendering

**Draw**:
To add a command to the draw queue.
_Avoid_: Submit, render

**Render**:
To run the draw queue into a canvas.
_Avoid_: Flush, draw

**Canvas**:
An image that the App renders into. The Game can draw a canvas as it draws a
sprite.
_Avoid_: Render target, framebuffer, surface

**Layer**:
The number that orders draws in a render. Draws on a lower layer come first.
_Avoid_: Z, z-order, depth

**Sheet**:
The frames, animations, sheet layers and slices from one Aseprite file.
_Avoid_: Sprite sheet, atlas, image

**Sheet layer**:
One Aseprite layer of a sheet.
_Avoid_: Layer

**Animation**:
The frames of one Aseprite tag, with its direction.
_Avoid_: Tag, clip

**Slice**:
A named rectangle in a sheet, with keys per frame and an optional 9-slice
centre and pivot.
_Avoid_: Hitbox, region

**Sprite**:
A value in the Game state that refers to a sheet and says what to show from it.
_Avoid_: Sheet, entity, object

**Mesh**:
A set of 3D triangles that the Game builds and that the App draws among
sprites, with depth.
_Avoid_: Model, geometry

## Assets and files

**Asset**:
A source file that the App loads at runtime, such as an Aseprite, TrueType,
WAV, OGG or shader file.
_Avoid_: Resource, content

**Asset directory**:
The read-only directory that holds the Game's assets.
_Avoid_: Base path, data directory, mount

**Save directory**:
The directory where the Game writes its own files.
_Avoid_: Pref path, user directory, write directory

## Audio

**Sound**:
A short audio asset that plays to its end, with a volume and a pan.
_Avoid_: Effect, SFX, sample

**Music**:
The one long audio asset that can loop and crossfade to the next music.
_Avoid_: Track, BGM, song

## Hot reload

**Hot reload**:
Loading a new build of the Game code while the Game runs, and keeping the
Game state.
_Avoid_: Live reload, code reload

**Asset reload**:
Loading a changed asset again, in place, while the Game runs.
_Avoid_: Hot reload, asset hot reload

**Host**:
The program that loads the Game library and reloads it. Only hot-reload builds
have a host.
_Avoid_: Launcher, runner, shell

**Game library**:
The Game code built as a shared library for the host.
_Avoid_: Game DLL, plugin, module

## Errors

**Programmer error**:
A wrong use of the API by the Game, such as a bad handle or a bad argument.
_Avoid_: Bug, misuse

**Resource error**:
A failure that the Game cannot prevent, such as a missing file, a bad asset or
a GPU failure.
_Avoid_: Runtime error, failure
