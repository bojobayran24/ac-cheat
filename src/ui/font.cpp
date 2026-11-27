#include "font.hpp"

#include <windows.h>
#include <GL/gl.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace ui {
namespace {

GLuint g_base = 0;
bool g_ready = false;
bool g_tried = false;

void ensure() {
    if (g_ready || g_tried) return;
    g_tried = true;

    HDC dc = wglGetCurrentDC();
    if (!dc) return;

    HFONT font = CreateFontA(-14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                             ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                             ANTIALIASED_QUALITY, FF_DONTCARE, "Consolas");
    if (!font) return;

    HGDIOBJ old = SelectObject(dc, font);
    g_base = glGenLists(256);
    if (!g_base || !wglUseFontBitmapsA(dc, 0, 255, g_base)) {
        if (g_base) {
            glDeleteLists(g_base, 256);
            g_base = 0;
        }
        SelectObject(dc, old);
        DeleteObject(font);
        return;
    }
    SelectObject(dc, old);
    DeleteObject(font);
    g_ready = true;
}

} // namespace

bool ready() {
    ensure();
    return g_ready;
}

void text(float x, float y, float r, float g, float b, const char* fmt, ...) {
    ensure();
    if (!g_ready) return;

    char line[256] = {0};
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);

    glColor3f(r, g, b);
    glRasterPos2f(x, y);
    glListBase(g_base);
    glCallLists(static_cast<GLsizei>(std::strlen(line)), GL_UNSIGNED_BYTE, line);
}

} // namespace ui
