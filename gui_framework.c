#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <GL/gl.h>

#include "gui_framework.h"
#include "arial_font.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct GuiContext {
    HWND      hwnd;
    HDC       hdc;
    HGLRC     hglrc;
    int       width;
    int       height;
    bool      should_close;

    float     mouse_x;
    float     mouse_y;
    bool      mouse_down;
    bool      mouse_clicked;

    ArialFont font;
    GLuint    font_tex;
    bool      font_loaded;
};

static LRESULT CALLBACK gui_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    GuiContext* ctx = (GuiContext*)GetWindowLongPtrA(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_CLOSE:
            if (ctx) ctx->should_close = true;
            PostQuitMessage(0);
            return 0;
        case WM_SIZE:
            if (ctx) {
                ctx->width  = LOWORD(lParam);
                ctx->height = HIWORD(lParam);
            }
            return 0;
        case WM_MOUSEMOVE:
            if (ctx) {
                ctx->mouse_x = (float)GET_X_LPARAM(lParam);
                ctx->mouse_y = (float)GET_Y_LPARAM(lParam);
            }
            return 0;
        case WM_LBUTTONDOWN:
            if (ctx) {
                ctx->mouse_down = true;
                ctx->mouse_clicked = true;
            }
            return 0;
        case WM_LBUTTONUP:
            if (ctx) {
                ctx->mouse_down = false;
            }
            return 0;
        default:
            return DefWindowProcA(hwnd, msg, wParam, lParam);
    }
}

GuiContext* gui_create(int width, int height, const char* title) {
    /* Prevent Windows DPI scaling so text & shapes are never blurry/pixelated */
    SetProcessDPIAware();

    GuiContext* ctx = (GuiContext*)calloc(1, sizeof(GuiContext));
    if (!ctx) return NULL;
    ctx->width  = width;
    ctx->height = height;

    WNDCLASSA wc = {0};
    wc.style         = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = gui_wnd_proc;
    wc.hInstance     = GetModuleHandleA(NULL);
    wc.hCursor       = LoadCursorA(NULL, IDC_ARROW);
    wc.lpszClassName = "CustomGuiOpenGLClass";
    RegisterClassA(&wc);

    RECT wr = { 0, 0, width, height };
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);

    ctx->hwnd = CreateWindowExA(
        0, wc.lpszClassName, title,
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        NULL, NULL, wc.hInstance, NULL
    );
    if (!ctx->hwnd) {
        free(ctx);
        return NULL;
    }

    SetWindowLongPtrA(ctx->hwnd, GWLP_USERDATA, (LONG_PTR)ctx);
    ctx->hdc = GetDC(ctx->hwnd);

    PIXELFORMATDESCRIPTOR pfd = {0};
    pfd.nSize      = sizeof(pfd);
    pfd.nVersion   = 1;
    pfd.dwFlags    = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cAlphaBits = 8;

    int pf = ChoosePixelFormat(ctx->hdc, &pfd);
    SetPixelFormat(ctx->hdc, pf, &pfd);

    ctx->hglrc = wglCreateContext(ctx->hdc);
    wglMakeCurrent(ctx->hdc, ctx->hglrc);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    return ctx;
}

void gui_destroy(GuiContext* ctx) {
    if (!ctx) return;
    if (ctx->font_tex) glDeleteTextures(1, &ctx->font_tex);
    arial_font_free(&ctx->font);
    if (ctx->hglrc) {
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(ctx->hglrc);
    }
    if (ctx->hdc && ctx->hwnd) ReleaseDC(ctx->hwnd, ctx->hdc);
    if (ctx->hwnd) DestroyWindow(ctx->hwnd);
    free(ctx);
}

bool gui_poll_events(GuiContext* ctx) {
    ctx->mouse_clicked = false;
    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            ctx->should_close = true;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return !ctx->should_close;
}

void gui_begin_frame(GuiContext* ctx, GuiColor clear_color) {
    glViewport(0, 0, ctx->width, ctx->height);
    glClearColor(clear_color.r, clear_color.g, clear_color.b, clear_color.a);
    glClear(GL_COLOR_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0.0, (double)ctx->width, (double)ctx->height, 0.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}

void gui_end_frame(GuiContext* ctx) {
    SwapBuffers(ctx->hdc);
}

bool gui_load_font(GuiContext* ctx, const char* ttf_path, float pixel_height) {
    if (!arial_font_load(&ctx->font, ttf_path, pixel_height)) {
        return false;
    }
    if (ctx->font_tex) glDeleteTextures(1, &ctx->font_tex);
    glGenTextures(1, &ctx->font_tex);
    glBindTexture(GL_TEXTURE_2D, ctx->font_tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA,
                 ctx->font.atlas_w, ctx->font.atlas_h, 0,
                 GL_ALPHA, GL_UNSIGNED_BYTE, ctx->font.atlas_pixels);
    ctx->font_loaded = true;
    return true;
}

void gui_draw_rect(GuiContext* ctx, GuiRect r, GuiColor color) {
    (void)ctx;
    glDisable(GL_TEXTURE_2D);
    glColor4f(color.r, color.g, color.b, color.a);
    glBegin(GL_QUADS);
    glVertex2f(r.x, r.y);
    glVertex2f(r.x + r.w, r.y);
    glVertex2f(r.x + r.w, r.y + r.h);
    glVertex2f(r.x, r.y + r.h);
    glEnd();
}

static void emit_arc(float cx, float cy, float r, float start_ang, float end_ang, int segs) {
    for (int i = 0; i <= segs; i++) {
        float a = start_ang + (end_ang - start_ang) * ((float)i / (float)segs);
        glVertex2f(cx + cosf(a) * r, cy + sinf(a) * r);
    }
}

static void emit_arc_aa(float cx, float cy, float r_in, float r_out,
                        float start_ang, float end_ang, int segs,
                        GuiColor color) {
    for (int i = 0; i <= segs; i++) {
        float a = start_ang + (end_ang - start_ang) * ((float)i / (float)segs);
        float ca = cosf(a);
        float sa = sinf(a);
        glColor4f(color.r, color.g, color.b, color.a);
        glVertex2f(cx + ca * r_in, cy + sa * r_in);
        glColor4f(color.r, color.g, color.b, 0.0f);
        glVertex2f(cx + ca * r_out, cy + sa * r_out);
    }
}

void gui_draw_rounded_rect(GuiContext* ctx, GuiRect r, float radius, GuiColor color) {
    (void)ctx;
    if (radius <= 0.0f) {
        gui_draw_rect(ctx, r, color);
        return;
    }
    float max_r = (r.w < r.h ? r.w : r.h) * 0.5f;
    if (radius > max_r) radius = max_r;

    const int segs = 24;
    const float aa = 1.25f;
    float r_in  = radius - aa * 0.5f;
    float r_out = radius + aa * 0.5f;
    if (r_in < 0.0f) r_in = 0.0f;

    glDisable(GL_TEXTURE_2D);

    /* Solid interior */
    glColor4f(color.r, color.g, color.b, color.a);
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(r.x + r.w * 0.5f, r.y + r.h * 0.5f);
    emit_arc(r.x + r.w - radius, r.y + radius,        r_in, -(float)M_PI * 0.5f, 0.0f, segs);
    emit_arc(r.x + r.w - radius, r.y + r.h - radius,  r_in, 0.0f, (float)M_PI * 0.5f, segs);
    emit_arc(r.x + radius,       r.y + r.h - radius,  r_in, (float)M_PI * 0.5f, (float)M_PI, segs);
    emit_arc(r.x + radius,       r.y + radius,        r_in, (float)M_PI, (float)M_PI * 1.5f, segs);
    glVertex2f(r.x + r.w - radius, r.y + (radius - r_in));
    glEnd();

    /* Anti-aliased 1.25px outer fringe */
    glBegin(GL_QUAD_STRIP);
    emit_arc_aa(r.x + r.w - radius, r.y + radius,       r_in, r_out, -(float)M_PI * 0.5f, 0.0f, segs, color);
    emit_arc_aa(r.x + r.w - radius, r.y + r.h - radius, r_in, r_out, 0.0f, (float)M_PI * 0.5f, segs, color);
    emit_arc_aa(r.x + radius,       r.y + r.h - radius, r_in, r_out, (float)M_PI * 0.5f, (float)M_PI, segs, color);
    emit_arc_aa(r.x + radius,       r.y + radius,       r_in, r_out, (float)M_PI, (float)M_PI * 1.5f, segs, color);
    glColor4f(color.r, color.g, color.b, color.a);
    glVertex2f(r.x + r.w - radius, r.y + (radius - r_in));
    glColor4f(color.r, color.g, color.b, 0.0f);
    glVertex2f(r.x + r.w - radius, r.y + (radius - r_out));
    glEnd();
}

void gui_draw_rounded_rect_outline(GuiContext* ctx, GuiRect r, float radius, float thickness, GuiColor color) {
    (void)ctx;
    float max_r = (r.w < r.h ? r.w : r.h) * 0.5f;
    if (radius > max_r) radius = max_r;

    const int segs = 12;
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    glLineWidth(thickness);
    glColor4f(color.r, color.g, color.b, color.a);
    glBegin(GL_LINE_LOOP);
    emit_arc(r.x + r.w - radius, r.y + radius,        radius, -(float)M_PI * 0.5f, 0.0f, segs);
    emit_arc(r.x + r.w - radius, r.y + r.h - radius,  radius, 0.0f, (float)M_PI * 0.5f, segs);
    emit_arc(r.x + radius,       r.y + r.h - radius,  radius, (float)M_PI * 0.5f, (float)M_PI, segs);
    emit_arc(r.x + radius,       r.y + radius,        radius, (float)M_PI, (float)M_PI * 1.5f, segs);
    glEnd();
    glDisable(GL_LINE_SMOOTH);
}

void gui_draw_circle_glow(GuiContext* ctx, float cx, float cy, float radius, GuiColor center_col, GuiColor edge_col) {
    (void)ctx;
    const int segs = 36;
    glDisable(GL_TEXTURE_2D);
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(center_col.r, center_col.g, center_col.b, center_col.a);
    glVertex2f(cx, cy);
    glColor4f(edge_col.r, edge_col.g, edge_col.b, edge_col.a);
    for (int i = 0; i <= segs; i++) {
        float a = (float)i / (float)segs * 2.0f * (float)M_PI;
        glVertex2f(cx + cosf(a) * radius, cy + sinf(a) * radius);
    }
    glEnd();
}

void gui_draw_line(GuiContext* ctx, float x0, float y0, float x1, float y1, float thickness, GuiColor color) {
    (void)ctx;
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    glLineWidth(thickness);
    glColor4f(color.r, color.g, color.b, color.a);
    glBegin(GL_LINES);
    glVertex2f(x0, y0);
    glVertex2f(x1, y1);
    glEnd();
    glDisable(GL_LINE_SMOOTH);
}

void gui_draw_text(GuiContext* ctx, float x, float y, const char* text, float scale, GuiColor color) {
    if (!ctx->font_loaded || !text) return;

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, ctx->font_tex);
    glColor4f(color.r, color.g, color.b, color.a);

    float pen_x = x;
    float baseline_y = y + ctx->font.ascent * scale;

    glBegin(GL_QUADS);
    for (const char* p = text; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch < FONT_FIRST_CHAR || ch >= FONT_FIRST_CHAR + FONT_NUM_CHARS) continue;
        const FontGlyph* g = &ctx->font.glyphs[ch - FONT_FIRST_CHAR];
        if (g->w > 0 && g->h > 0) {
            float gx = floorf(pen_x + g->xoff * scale + 0.5f);
            float gy = floorf(baseline_y + g->yoff * scale + 0.5f);
            float gw = g->w * scale;
            float gh = g->h * scale;

            glTexCoord2f(g->x0, g->y0); glVertex2f(gx,      gy);
            glTexCoord2f(g->x1, g->y0); glVertex2f(gx + gw, gy);
            glTexCoord2f(g->x1, g->y1); glVertex2f(gx + gw, gy + gh);
            glTexCoord2f(g->x0, g->y1); glVertex2f(gx,      gy + gh);
        }
        pen_x += g->xadvance * scale;
    }
    glEnd();
    glDisable(GL_TEXTURE_2D);
}

float gui_measure_text_width(GuiContext* ctx, const char* text, float scale) {
    if (!ctx->font_loaded || !text) return 0.0f;
    float w = 0.0f;
    for (const char* p = text; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch < FONT_FIRST_CHAR || ch >= FONT_FIRST_CHAR + FONT_NUM_CHARS) continue;
        w += ctx->font.glyphs[ch - FONT_FIRST_CHAR].xadvance * scale;
    }
    return w;
}

unsigned int gui_create_texture_rgba(const uint8_t* rgba, int w, int h) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    return (unsigned int)tex;
}

void gui_draw_image_alpha(GuiContext* ctx, unsigned int tex_id, GuiRect r, float alpha) {
    (void)ctx;
    if (!tex_id) return;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, (GLuint)tex_id);
    glColor4f(1.0f, 1.0f, 1.0f, alpha);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(r.x,       r.y);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(r.x + r.w, r.y);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(r.x + r.w, r.y + r.h);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(r.x,       r.y + r.h);
    glEnd();
    glDisable(GL_TEXTURE_2D);
}

void gui_draw_image(GuiContext* ctx, unsigned int tex_id, GuiRect r) {
    gui_draw_image_alpha(ctx, tex_id, r, 1.0f);
}

static bool point_in_rect(float px, float py, GuiRect r) {
    return px >= r.x && px <= r.x + r.w && py >= r.y && py <= r.y + r.h;
}

bool gui_menu_button(GuiContext* ctx, const char* id, const char* label, GuiRect r, bool active) {
    (void)id;
    bool hovered = point_in_rect(ctx->mouse_x, ctx->mouse_y, r);
    GuiColor bg = active  ? gui_rgba(215, 24, 24, 255) :
                  hovered ? gui_rgba(42, 46, 56, 255)  :
                            gui_rgba(22, 24, 30, 255);
    gui_draw_rounded_rect(ctx, r, 6.0f, bg);

    float tw = gui_measure_text_width(ctx, label, 0.54f);
    float tx = r.x + (r.w - tw) * 0.5f;
    float ty = r.y + (r.h - ctx->font.pixel_height * 0.54f) * 0.5f - 2.0f;
    gui_draw_text(ctx, tx, ty, label, 0.54f, gui_rgba(244, 246, 250, 255));

    return hovered && ctx->mouse_clicked;
}

bool gui_button(GuiContext* ctx, const char* id, const char* label, GuiRect r) {
    (void)id;
    bool hovered = point_in_rect(ctx->mouse_x, ctx->mouse_y, r);
    bool pressed = hovered && ctx->mouse_down;

    GuiColor bg = pressed ? gui_rgba(165, 18, 18, 255) :
                  hovered ? gui_rgba(235, 38, 38, 255) :
                            gui_rgba(205, 24, 24, 255);
    gui_draw_rounded_rect(ctx, r, 8.0f, bg);

    float tw = gui_measure_text_width(ctx, label, 0.56f);
    float tx = r.x + (r.w - tw) * 0.5f;
    float ty = r.y + (r.h - ctx->font.pixel_height * 0.56f) * 0.5f - 2.0f;
    gui_draw_text(ctx, tx, ty, label, 0.56f, gui_rgba(255, 255, 255, 255));

    return hovered && ctx->mouse_clicked;
}

int gui_width(const GuiContext* ctx)  { return ctx->width; }
int gui_height(const GuiContext* ctx) { return ctx->height; }
