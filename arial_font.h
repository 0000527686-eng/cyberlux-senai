#ifndef ARIAL_FONT_H
#define ARIAL_FONT_H

#include <stdbool.h>
#include <stdint.h>

#define FONT_FIRST_CHAR 32
#define FONT_NUM_CHARS  95 /* ASCII 32..126 */

typedef struct {
    float x0, y0, x1, y1; /* Atlas UV coordinates */
    float w, h;           /* Glyph bitmap size in pixels */
    float xoff, yoff;     /* Offset from pen position to top-left of glyph */
    float xadvance;       /* Horizontal advance */
} FontGlyph;

typedef struct {
    uint8_t*  atlas_pixels; /* Single-channel alpha atlas */
    int       atlas_w;
    int       atlas_h;
    float     pixel_height;
    float     ascent;
    float     descent;
    float     line_gap;
    FontGlyph glyphs[FONT_NUM_CHARS];
} ArialFont;

bool arial_font_load(ArialFont* font, const char* ttf_path, float pixel_height);
void arial_font_free(ArialFont* font);

#endif /* ARIAL_FONT_H */
