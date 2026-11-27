# Dear ImGui is the only C++

ox and its games use no C++, with one exception: Dear ImGui. The debug UI
module wraps it through the dcimgui C bindings, so game code stays C. Release
builds do not have the module. We keep ImGui because defendr calls it from 218
places. A C replacement, such as Nuklear or microui, would mean porting all of
these places.

## Consequences

- The C++ compiler and the C++ standard library are needed only in builds that
  have the debug UI.
- The rule "no C++" in reviews and in CI applies to everything except
  `vendor/imgui` and the debug UI module.
