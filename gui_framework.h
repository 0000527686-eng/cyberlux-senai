#ifndef GUI_FRAMEWORK_H
#define GUI_FRAMEWORK_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float r, g, b, a;
} GuiColor;

typedef struct {
    float x, y, w, h;
} GuiRect;

typedef struct GuiContext GuiContext;

/* Lifecycle */
GuiContext* gui_create(int width, int height, const char* title);
void        gui_destroy(GuiContext* ctx);
bool        gui_poll_events(GuiContext* ctx);
void        gui_begin_frame(GuiContext* ctx, GuiColor clear_color);
void        gui_end_frame(GuiContext* ctx);

/* Font loading (TrueType .ttf, e.g. C:\Windows\Fonts\arial.ttf) */
bool        gui_load_font(GuiContext* ctx, const char* ttf_path, float pixel_height);

/* Drawing primitives (anti-aliased, non-GDI OpenGL) */
void        gui_draw_rect(GuiContext* ctx, GuiRect r, GuiColor color);
void        gui_draw_rounded_rect(GuiContext* ctx, GuiRect r, float radius, GuiColor color);
void        gui_draw_rounded_rect_outline(GuiContext* ctx, GuiRect r, float radius, float thickness, GuiColor color);
void        gui_draw_circle_glow(GuiContext* ctx, float cx, float cy, float radius, GuiColor center_col, GuiColor edge_col);
void        gui_draw_line(GuiContext* ctx, float x0, float y0, float x1, float y1, float thickness, GuiColor color);
void        gui_draw_text(GuiContext* ctx, float x, float y, const char* text, float scale, GuiColor color);
float       gui_measure_text_width(GuiContext* ctx, const char* text, float scale);

/* Embedded / raw RGBA image rendering */
unsigned int gui_create_texture_rgba(const uint8_t* rgba, int w, int h);
void         gui_draw_image(GuiContext* ctx, unsigned int tex_id, GuiRect r);
void         gui_draw_image_alpha(GuiContext* ctx, unsigned int tex_id, GuiRect r, float alpha);

/* Basic Immediate-Mode Menu & Widgets */
bool        gui_menu_button(GuiContext* ctx, const char* id, const char* label, GuiRect r, bool active);
bool        gui_button(GuiContext* ctx, const char* id, const char* label, GuiRect r);

/* Helpers */
int         gui_width(const GuiContext* ctx);
int         gui_height(const GuiContext* ctx);

static inline GuiColor gui_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    GuiColor c = { r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f };
    return c;
}

#endif /* GUI_FRAMEWORK_H */
