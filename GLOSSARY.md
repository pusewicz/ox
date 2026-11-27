# ox

A C23 framework for 2D games. This glossary gives the words that the code,
docs, and issues use.

## Language

### Memory

**Parent allocator**:
The allocator from which another allocator takes its memory. The heap
allocator has no parent.
_Avoid_: backing allocator, upstream allocator

**Heap allocator**:
The only allocator that gets memory from the C library. It is the root
allocator when the game sets none.
_Avoid_: system allocator, default allocator, malloc allocator

**Root allocator**:
The allocator that the game gives to ox at init. All memory of ox, SDL, and the
vendored libraries comes from it, unless the game sets a different allocator.
_Avoid_: global allocator, current allocator, context allocator

**Subsystem allocator**:
The named allocator that one subsystem (render, audio, assets, SDL) uses for
all its memory. Each one shows as one line on the memory graph.
_Avoid_: tag, category, memory label

**Used bytes**:
The bytes of caller requests that the allocator has not released yet.
Padding is not used bytes.
_Avoid_: allocated, live size

**Held bytes**:
The bytes that an allocator took from its parent and did not give back yet.
This includes headers, padding, and empty space. Held bytes minus used bytes is
the overhead.
_Avoid_: allocated, reserved, capacity, footprint

**Tracking**:
Counters for one allocator: used bytes, held bytes, peak, and allocation count.
_Avoid_: tracing, profiling

**Tracing**:
A record of each allocation event, with its operation, size, and call site.
_Avoid_: tracking, logging

**Tracer**:
An allocator that sends each request to its parent and does tracking and
tracing of them.
_Avoid_: tracing allocator, tracking allocator, profiler

**Budget**:
The optional limit on the held bytes of an arena. A push that goes above it
fails.
_Avoid_: cap, quota, max size

**Bridge**:
The code that sends the memory requests of SDL or a vendored library to an ox
allocator.
_Avoid_: adapter, shim, memory hook

**Debug arena**:
An arena with its debug option on. It records each push and finds use after
reset and overflows.
_Avoid_: checked arena, safe arena

**Leak**:
Used bytes above zero in a tracer when the tracer is destroyed.
_Avoid_: lost memory, dangling allocation
