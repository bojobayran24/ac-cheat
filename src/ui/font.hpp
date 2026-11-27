#pragma once

namespace ui {

// Draws ASCII text at screen pixel (x, y) using a GDI font baked into GL
// display lists. Must be called while a 2D ortho projection is active.
void text(float x, float y, float r, float g, float b, const char* fmt, ...);

// True once the glyph display lists exist (false = GDI font creation failed).
bool ready();

} // namespace ui
