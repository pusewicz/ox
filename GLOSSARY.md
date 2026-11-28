# ox

A C23 framework for 2D games.

## Language

**App**:
The one running instance of ox in a process. It owns the Window, the GPU
device and the subsystems.
_Avoid_: Engine, context, instance, platform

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
