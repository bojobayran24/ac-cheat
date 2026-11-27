#pragma once

namespace acl {
// Hooks the frame presentation path (opengl32!wglSwapBuffers and
// gdi32!SwapBuffers) so the overlay can draw into the game's GL context.
bool installOverlay();
}
