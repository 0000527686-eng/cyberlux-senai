#include "arial_font.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t read_u16(const uint8_t* p) {
    return (uint16_t)((p[0] << 8) | p[1]);
}

static int16_t read_i16(const uint8_t* p) {
    return (int16_t)read_u16(p);
}

static uint32_t read_u32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}

typedef struct {
    const uint8_t* data;
    size_t size;
    uint32_t head_off;
    uint32_t hhea_off;
    uint32_t hmtx_off;
    uint32_t loca_off;
    uint32_t glyf_off;
    uint32_t cmap_off;
    uint16_t units_per_em;
    int16_t  index_to_loc_format;
    uint16_t num_h_metrics;
} TtfInfo;

static uint32_t find_table(const uint8_t* data, const char* tag) {
    uint16_t num_tables = read_u16(data + 4);
    for (uint16_t i = 0; i < num_tables; i++) {
        const uint8_t* entry = data + 12 + i * 16;
        if (memcmp(entry, tag, 4) == 0) {
            return read_u32(entry + 8);
        }
    }
    return 0;
}

static uint16_t cmap_lookup(const TtfInfo* ttf, uint32_t codepoint) {
    if (!ttf->cmap_off || codepoint > 0xFFFF) return 0;
    const uint8_t* cmap = ttf->data + ttf->cmap_off;
    uint16_t num_subtables = read_u16(cmap + 2);
    const uint8_t* subtable = NULL;

    for (uint16_t i = 0; i < num_subtables; i++) {
        const uint8_t* rec = cmap + 4 + i * 8;
        uint16_t pid = read_u16(rec);
        uint16_t eid = read_u16(rec + 2);
        uint32_t off = read_u32(rec + 4);
        if ((pid == 3 && (eid == 1 || eid == 10)) || pid == 0) {
            if (read_u16(cmap + off) == 4) {
                subtable = cmap + off;
                break;
            }
        }
    }
    if (!subtable) return 0;

    uint16_t seg_count = read_u16(subtable + 6) / 2;
    const uint8_t* end_codes   = subtable + 14;
    const uint8_t* start_codes = end_codes + seg_count * 2 + 2;
    const uint8_t* id_deltas   = start_codes + seg_count * 2;
    const uint8_t* id_ranges   = id_deltas + seg_count * 2;

    for (uint16_t i = 0; i < seg_count; i++) {
        uint16_t end_c   = read_u16(end_codes + i * 2);
        uint16_t start_c = read_u16(start_codes + i * 2);
        if (codepoint >= start_c && codepoint <= end_c) {
            uint16_t range_off = read_u16(id_ranges + i * 2);
            if (range_off == 0) {
                return (uint16_t)(codepoint + read_i16(id_deltas + i * 2));
            } else {
                const uint8_t* ptr = id_ranges + i * 2 + range_off + (codepoint - start_c) * 2;
                uint16_t glyph_id = read_u16(ptr);
                if (glyph_id != 0) {
                    glyph_id = (uint16_t)(glyph_id + read_i16(id_deltas + i * 2));
                }
                return glyph_id;
            }
        }
    }
    return 0;
}

static uint32_t get_glyph_offset(const TtfInfo* ttf, uint16_t glyph_id) {
    const uint8_t* loca = ttf->data + ttf->loca_off;
    if (ttf->index_to_loc_format == 0) {
        uint32_t off0 = read_u16(loca + glyph_id * 2) * 2;
        uint32_t off1 = read_u16(loca + (glyph_id + 1) * 2) * 2;
        return (off0 == off1) ? 0xFFFFFFFFu : (ttf->glyf_off + off0);
    } else {
        uint32_t off0 = read_u32(loca + glyph_id * 4);
        uint32_t off1 = read_u32(loca + (glyph_id + 1) * 4);
        return (off0 == off1) ? 0xFFFFFFFFu : (ttf->glyf_off + off0);
    }
}

typedef struct {
    float x, y;
    bool on_curve;
} TtfPoint;

typedef struct {
    float x0, y0, x1, y1;
} Edge;

static void add_line_edge(Edge** edges, int* count, int* cap, float x0, float y0, float x1, float y1) {
    if (fabsf(y0 - y1) < 1e-5f) return;
    if (*count >= *cap) {
        *cap = (*cap == 0) ? 128 : (*cap * 2);
        *edges = (Edge*)realloc(*edges, (size_t)(*cap) * sizeof(Edge));
    }
    Edge e = { x0, y0, x1, y1 };
    (*edges)[(*count)++] = e;
}

static void flatten_quad(Edge** edges, int* count, int* cap,
                         float x0, float y0, float cx, float cy, float x1, float y1, int depth) {
    float mx = (x0 + 2.0f * cx + x1) * 0.25f;
    float my = (y0 + 2.0f * cy + y1) * 0.25f;
    float lx = (x0 + x1) * 0.5f;
    float ly = (y0 + y1) * 0.5f;
    float dx = mx - lx, dy = my - ly;
    if (depth >= 5 || (dx * dx + dy * dy) < 0.05f) {
        add_line_edge(edges, count, cap, x0, y0, x1, y1);
        return;
    }
    float q0x = (x0 + cx) * 0.5f, q0y = (y0 + cy) * 0.5f;
    float q1x = (cx + x1) * 0.5f, q1y = (cy + y1) * 0.5f;
    flatten_quad(edges, count, cap, x0, y0, q0x, q0y, mx, my, depth + 1);
    flatten_quad(edges, count, cap, mx, my, q1x, q1y, x1, y1, depth + 1);
}

static int cmp_float(const void* a, const void* b) {
    float fa = *(const float*)a;
    float fb = *(const float*)b;
    return (fa > fb) - (fa < fb);
}

static void rasterize_edges(const Edge* edges, int edge_count,
                            uint8_t* out, int w, int h, int stride,
                            float ox, float oy) {
    const int SUB = 8;
    float xs[256];

    for (int py = 0; py < h; py++) {
        for (int sy = 0; sy < SUB; sy++) {
            float y = (float)py + ((float)sy + 0.5f) / (float)SUB + oy;
            int n = 0;
            for (int i = 0; i < edge_count && n < 255; i++) {
                float y0 = edges[i].y0;
                float y1 = edges[i].y1;
                if ((y0 <= y && y1 > y) || (y1 <= y && y0 > y)) {
                    float t = (y - y0) / (y1 - y0);
                    xs[n++] = edges[i].x0 + t * (edges[i].x1 - edges[i].x0) - ox;
                }
            }
            if (n < 2) continue;
            qsort(xs, (size_t)n, sizeof(float), cmp_float);
            for (int i = 0; i + 1 < n; i += 2) {
                int x_start = (int)floorf(xs[i]);
                int x_end   = (int)ceilf(xs[i + 1]);
                if (x_start < 0) x_start = 0;
                if (x_end > w) x_end = w;
                for (int px = x_start; px < x_end; px++) {
                    float cov = 0.0f;
                    float left  = (float)px;
                    float right = (float)(px + 1);
                    float a = xs[i] > left ? xs[i] : left;
                    float b = xs[i + 1] < right ? xs[i + 1] : right;
                    if (b > a) cov = b - a;
                    int idx = py * stride + px;
                    int val = (int)out[idx] + (int)roundf(cov * (255.0f / (float)SUB));
                    out[idx] = (uint8_t)(val > 255 ? 255 : val);
                }
            }
        }
    }
}

bool arial_font_load(ArialFont* font, const char* ttf_path, float pixel_height) {
    memset(font, 0, sizeof(*font));
    FILE* f = fopen(ttf_path, "rb");
    if (!f) return false;

    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (fsize <= 0) {
        fclose(f);
        return false;
    }

    uint8_t* data = (uint8_t*)malloc((size_t)fsize);
    if (!data) {
        fclose(f);
        return false;
    }
    if (fread(data, 1, (size_t)fsize, f) != (size_t)fsize) {
        free(data);
        fclose(f);
        return false;
    }
    fclose(f);

    TtfInfo ttf = {0};
    ttf.data = data;
    ttf.size = (size_t)fsize;
    ttf.head_off = find_table(data, "head");
    ttf.hhea_off = find_table(data, "hhea");
    ttf.hmtx_off = find_table(data, "hmtx");
    ttf.loca_off = find_table(data, "loca");
    ttf.glyf_off = find_table(data, "glyf");
    ttf.cmap_off = find_table(data, "cmap");

    if (!ttf.head_off || !ttf.hhea_off || !ttf.hmtx_off ||
        !ttf.loca_off || !ttf.glyf_off || !ttf.cmap_off) {
        free(data);
        return false;
    }

    ttf.units_per_em = read_u16(data + ttf.head_off + 18);
    ttf.index_to_loc_format = read_i16(data + ttf.head_off + 50);
    int16_t raw_ascent  = read_i16(data + ttf.hhea_off + 4);
    int16_t raw_descent = read_i16(data + ttf.hhea_off + 6);
    int16_t raw_gap     = read_i16(data + ttf.hhea_off + 8);
    ttf.num_h_metrics   = read_u16(data + ttf.hhea_off + 34);

    float scale = pixel_height / (float)ttf.units_per_em;
    font->pixel_height = pixel_height;
    font->ascent   = raw_ascent * scale;
    font->descent  = raw_descent * scale;
    font->line_gap = raw_gap * scale;

    font->atlas_w = 512;
    font->atlas_h = 512;
    font->atlas_pixels = (uint8_t*)calloc((size_t)(font->atlas_w * font->atlas_h), 1);

    int pen_x = 2;
    int pen_y = 2;
    int row_h = 0;

    for (int c = 0; c < FONT_NUM_CHARS; c++) {
        uint32_t cp = (uint32_t)(FONT_FIRST_CHAR + c);
        uint16_t gid = cmap_lookup(&ttf, cp);

        uint16_t hm_idx = gid < ttf.num_h_metrics ? gid : (uint16_t)(ttf.num_h_metrics - 1);
        uint16_t adv_raw = read_u16(data + ttf.hmtx_off + hm_idx * 4);
        font->glyphs[c].xadvance = adv_raw * scale;

        uint32_t goff = get_glyph_offset(&ttf, gid);
        if (goff == 0xFFFFFFFFu) {
            continue;
        }

        const uint8_t* g = data + goff;
        int16_t num_contours = read_i16(g);
        if (num_contours <= 0) {
            continue;
        }

        int16_t x_min = read_i16(g + 2);
        int16_t y_min = read_i16(g + 4);
        int16_t x_max = read_i16(g + 6);
        int16_t y_max = read_i16(g + 8);

        int gw = (int)ceilf((x_max - x_min) * scale) + 2;
        int gh = (int)ceilf((y_max - y_min) * scale) + 2;
        if (gw <= 0 || gh <= 0) continue;

        if (pen_x + gw + 2 >= font->atlas_w) {
            pen_x = 2;
            pen_y += row_h + 2;
            row_h = 0;
        }
        if (pen_y + gh + 2 >= font->atlas_h) break;

        const uint8_t* end_pts = g + 10;
        int total_pts = read_u16(end_pts + (num_contours - 1) * 2) + 1;
        uint16_t instr_len = read_u16(end_pts + num_contours * 2);
        const uint8_t* ptr = end_pts + num_contours * 2 + 2 + instr_len;

        uint8_t* flags = (uint8_t*)malloc((size_t)total_pts);
        for (int i = 0; i < total_pts; i++) {
            uint8_t fl = *ptr++;
            flags[i] = fl;
            if (fl & 8) {
                uint8_t rep = *ptr++;
                for (int r = 0; r < rep && i + 1 < total_pts; r++) {
                    flags[++i] = fl;
                }
            }
        }

        TtfPoint* pts = (TtfPoint*)malloc((size_t)total_pts * sizeof(TtfPoint));
        int32_t cur_x = 0;
        for (int i = 0; i < total_pts; i++) {
            uint8_t fl = flags[i];
            if (fl & 2) {
                int32_t dx = *ptr++;
                cur_x += (fl & 16) ? dx : -dx;
            } else if (!(fl & 16)) {
                cur_x += read_i16(ptr);
                ptr += 2;
            }
            pts[i].x = (float)cur_x * scale;
            pts[i].on_curve = (fl & 1) != 0;
        }

        int32_t cur_y = 0;
        for (int i = 0; i < total_pts; i++) {
            uint8_t fl = flags[i];
            if (fl & 4) {
                int32_t dy = *ptr++;
                cur_y += (fl & 32) ? dy : -dy;
            } else if (!(fl & 32)) {
                cur_y += read_i16(ptr);
                ptr += 2;
            }
            /* Flip Y so +Y is down */
            pts[i].y = -(float)cur_y * scale;
        }

        Edge* edges = NULL;
        int edge_count = 0, edge_cap = 0;

        int start_pt = 0;
        for (int k = 0; k < num_contours; k++) {
            int end_pt = read_u16(end_pts + k * 2);
            int n = end_pt - start_pt + 1;
            if (n >= 2) {
                TtfPoint* cp_pts = pts + start_pt;
                /* Find an on-curve starting point or synthesize midpoint */
                float sx, sy;
                int first_idx = 0;
                if (cp_pts[0].on_curve) {
                    sx = cp_pts[0].x;
                    sy = cp_pts[0].y;
                    first_idx = 1;
                } else if (cp_pts[n - 1].on_curve) {
                    sx = cp_pts[n - 1].x;
                    sy = cp_pts[n - 1].y;
                    first_idx = 0;
                } else {
                    sx = (cp_pts[0].x + cp_pts[n - 1].x) * 0.5f;
                    sy = (cp_pts[0].y + cp_pts[n - 1].y) * 0.5f;
                    first_idx = 0;
                }

                float px = sx, py = sy;
                for (int i = 0; i < n; i++) {
                    int idx = (first_idx + i) % n;
                    TtfPoint p = cp_pts[idx];
                    if (p.on_curve) {
                        add_line_edge(&edges, &edge_count, &edge_cap, px, py, p.x, p.y);
                        px = p.x;
                        py = p.y;
                    } else {
                        int next_idx = (idx + 1) % n;
                        TtfPoint p_next = cp_pts[next_idx];
                        if (p_next.on_curve) {
                            flatten_quad(&edges, &edge_count, &edge_cap,
                                         px, py, p.x, p.y, p_next.x, p_next.y, 0);
                            px = p_next.x;
                            py = p_next.y;
                            i++;
                        } else {
                            float mx = (p.x + p_next.x) * 0.5f;
                            float my = (p.y + p_next.y) * 0.5f;
                            flatten_quad(&edges, &edge_count, &edge_cap,
                                         px, py, p.x, p.y, mx, my, 0);
                            px = mx;
                            py = my;
                        }
                    }
                }
                if (fabsf(px - sx) > 1e-4f || fabsf(py - sy) > 1e-4f) {
                    add_line_edge(&edges, &edge_count, &edge_cap, px, py, sx, sy);
                }
            }
            start_pt = end_pt + 1;
        }

        float ox = floorf((float)x_min * scale) - 1.0f;
        float oy = floorf(-(float)y_max * scale) - 1.0f;

        rasterize_edges(edges, edge_count,
                        font->atlas_pixels + pen_y * font->atlas_w + pen_x,
                        gw, gh, font->atlas_w, ox, oy);

        FontGlyph* fg = &font->glyphs[c];
        fg->x0 = (float)pen_x / (float)font->atlas_w;
        fg->y0 = (float)pen_y / (float)font->atlas_h;
        fg->x1 = (float)(pen_x + gw) / (float)font->atlas_w;
        fg->y1 = (float)(pen_y + gh) / (float)font->atlas_h;
        fg->w = (float)gw;
        fg->h = (float)gh;
        fg->xoff = ox;
        fg->yoff = oy;

        pen_x += gw + 2;
        if (gh > row_h) row_h = gh;

        free(edges);
        free(pts);
        free(flags);
    }

    free(data);
    return true;
}

void arial_font_free(ArialFont* font) {
    if (font->atlas_pixels) {
        free(font->atlas_pixels);
        font->atlas_pixels = NULL;
    }
}
