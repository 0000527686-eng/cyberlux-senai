#include "gui_framework.h"
#include "cyberlux_logo.h"
#include <math.h>
#include <stdio.h>

typedef enum {
    TAB_PAINEL = 0,
    TAB_ESPECIFICACOES
} AppTab;

typedef struct {
    float x, y;
} Vec2;

static void draw_bullet(GuiContext* ctx, float x, float y, const char* text, GuiColor dot_col, GuiColor txt_col) {
    gui_draw_rounded_rect(ctx, (GuiRect){ x, y + 6.0f, 8.0f, 8.0f }, 4.0f, dot_col);
    gui_draw_text(ctx, x + 16.0f, y, text, 0.50f, txt_col);
}

static void draw_progress_bar(GuiContext* ctx, float x, float y, float w, float h,
                              float pct, GuiColor fill_col, GuiColor bg_col) {
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 1.0f) pct = 1.0f;
    gui_draw_rounded_rect(ctx, (GuiRect){ x, y, w, h }, h * 0.5f, bg_col);
    if (pct > 0.02f) {
        gui_draw_rounded_rect(ctx, (GuiRect){ x, y, w * pct, h }, h * 0.5f, fill_col);
    }
}

int main(void) {
    GuiContext* ctx = gui_create(1080, 680, "CYBERLUX - Sistema Inteligente de Iluminacao para Minas");
    if (!ctx) {
        printf("Failed to create GUI window.\n");
        return 1;
    }

    if (!gui_load_font(ctx, "C:\\Windows\\Fonts\\arial.ttf", 32.0f)) {
        printf("Failed to load Arial font from C:\\Windows\\Fonts\\arial.ttf\n");
    }

    unsigned int logo_tex = gui_create_texture_rgba(CYBERLUX_RGBA, CYBERLUX_WIDTH, CYBERLUX_HEIGHT);

    AppTab active_tab = TAB_PAINEL;

    /* Interactive Simulation State */
    bool modo_serracao   = false;
    bool sensor_presenca = true;
    bool energia_solar   = true;
    bool tracado_alt     = false;
    bool pausado         = false;
    float truck_t        = 0.0f;

    GuiColor bg_dark   = gui_rgba(10, 11, 14, 255);
    GuiColor bar_dark  = gui_rgba(16, 18, 24, 255);
    GuiColor card_dark = gui_rgba(18, 20, 26, 255);
    GuiColor panel_bg  = gui_rgba(24, 27, 35, 255);
    GuiColor border_c  = gui_rgba(42, 46, 58, 255);
    GuiColor red_acc   = gui_rgba(220, 28, 28, 255);
    GuiColor green_ok  = gui_rgba(72, 210, 125, 255);
    GuiColor amber_c   = gui_rgba(245, 175, 45, 255);
    GuiColor txt_white = gui_rgba(244, 246, 250, 255);
    GuiColor txt_gray  = gui_rgba(168, 178, 196, 255);

    while (gui_poll_events(ctx)) {
        int w = gui_width(ctx);
        int h = gui_height(ctx);

        if (!pausado) {
            truck_t += 0.0022f;
            if (truck_t > 1.0f) truck_t = 0.0f;
        }

        gui_begin_frame(ctx, bg_dark);

        /* Top Bar */
        gui_draw_rect(ctx, (GuiRect){ 0, 0, (float)w, 60.0f }, bar_dark);
        gui_draw_rect(ctx, (GuiRect){ 0, 59.0f, (float)w, 2.0f }, red_acc);

        gui_draw_image(ctx, logo_tex, (GuiRect){ 14.0f, 8.0f, 44.0f, 44.0f });
        gui_draw_text(ctx, 68.0f, 15.0f, "CYBERLUX", 0.72f, txt_white);
        gui_draw_text(ctx, 202.0f, 22.0f, "Inovacao em Cada Luz", 0.46f, red_acc);

        if (gui_menu_button(ctx, "t_painel", "Painel & Mapa", (GuiRect){ (float)w - 310.0f, 13.0f, 140.0f, 34.0f }, active_tab == TAB_PAINEL)) {
            active_tab = TAB_PAINEL;
        }
        if (gui_menu_button(ctx, "t_espec", "Especificacoes", (GuiRect){ (float)w - 160.0f, 13.0f, 140.0f, 34.0f }, active_tab == TAB_ESPECIFICACOES)) {
            active_tab = TAB_ESPECIFICACOES;
        }

        if (active_tab == TAB_PAINEL) {
            /* Left: Interactive Mine Road Simulation Map */
            GuiRect map_card = { 24.0f, 78.0f, (float)w - 370.0f, (float)h - 102.0f };
            gui_draw_rounded_rect(ctx, map_card, 12.0f, card_dark);
            gui_draw_rounded_rect_outline(ctx, map_card, 12.0f, 1.5f, border_c);

            gui_draw_text(ctx, map_card.x + 20.0f, map_card.y + 16.0f,
                          "Simulacao da Via de Mineracao (Tempo Real)", 0.64f, txt_white);
            gui_draw_text(ctx, map_card.x + 20.0f, map_card.y + 44.0f,
                          tracado_alt ? "Tracado B (Rota Alterada - Torres Moveis Reposicionadas)"
                                      : "Tracado A (Rota Principal - Operacao Autonoma)",
                          0.48f, red_acc);

            /* Map Viewport */
            GuiRect vp = { map_card.x + 18.0f, map_card.y + 74.0f, map_card.w - 36.0f, map_card.h - 94.0f };
            gui_draw_rounded_rect(ctx, vp, 10.0f, gui_rgba(12, 14, 18, 255));

            /* Road waypoints (normalized inside vp) */
            Vec2 pts_a[5] = {
                { vp.x + vp.w * 0.06f, vp.y + vp.h * 0.78f },
                { vp.x + vp.w * 0.28f, vp.y + vp.h * 0.65f },
                { vp.x + vp.w * 0.52f, vp.y + vp.h * 0.35f },
                { vp.x + vp.w * 0.76f, vp.y + vp.h * 0.42f },
                { vp.x + vp.w * 0.94f, vp.y + vp.h * 0.20f }
            };
            Vec2 pts_b[5] = {
                { vp.x + vp.w * 0.06f, vp.y + vp.h * 0.24f },
                { vp.x + vp.w * 0.30f, vp.y + vp.h * 0.28f },
                { vp.x + vp.w * 0.50f, vp.y + vp.h * 0.66f },
                { vp.x + vp.w * 0.75f, vp.y + vp.h * 0.74f },
                { vp.x + vp.w * 0.94f, vp.y + vp.h * 0.52f }
            };
            Vec2* road = tracado_alt ? pts_b : pts_a;

            /* Draw Mine Road */
            for (int i = 0; i < 4; i++) {
                gui_draw_line(ctx, road[i].x, road[i].y, road[i + 1].x, road[i + 1].y, 34.0f, gui_rgba(36, 39, 48, 255));
                gui_draw_line(ctx, road[i].x, road[i].y, road[i + 1].x, road[i + 1].y, 2.0f, gui_rgba(90, 96, 112, 255));
            }

            /* Compute Truck Position along road */
            float seg_f = truck_t * 4.0f;
            int seg_i = (int)seg_f;
            if (seg_i > 3) seg_i = 3;
            float local_t = seg_f - (float)seg_i;
            float tx = road[seg_i].x + (road[seg_i + 1].x - road[seg_i].x) * local_t;
            float ty = road[seg_i].y + (road[seg_i + 1].y - road[seg_i].y) * local_t;

            /* Fog overlay if Modo Serracao is active */
            if (modo_serracao) {
                gui_draw_rounded_rect(ctx, vp, 10.0f, gui_rgba(160, 175, 195, 55));
            }

            /* Mobile Light Towers (4 towers positioned beside the road) */
            float total_watts = 0.0f;
            int active_towers = 0;
            for (int i = 0; i < 4; i++) {
                float lx = (road[i].x + road[i + 1].x) * 0.5f;
                float ly = (road[i].y + road[i + 1].y) * 0.5f - 28.0f;

                float dx = tx - lx;
                float dy = ty - ly;
                float dist = sqrtf(dx * dx + dy * dy);

                float intensity = 1.0f;
                if (sensor_presenca) {
                    intensity = (dist < 130.0f) ? 1.0f : 0.25f;
                }
                if (intensity > 0.5f) active_towers++;
                total_watts += 45.0f * intensity * (modo_serracao ? 1.25f : 1.0f);

                /* Radial Light Beam */
                float glow_r = modo_serracao ? 95.0f : 120.0f;
                GuiColor c_in = modo_serracao
                    ? gui_rgba(255, 190, 70, (uint8_t)(165.0f * intensity))
                    : gui_rgba(255, 240, 210, (uint8_t)(150.0f * intensity));
                GuiColor c_out = gui_rgba(255, 200, 120, 0);
                gui_draw_circle_glow(ctx, lx, ly + 22.0f, glow_r, c_in, c_out);

                /* Tower Marker */
                gui_draw_rounded_rect(ctx, (GuiRect){ lx - 7.0f, ly - 7.0f, 14.0f, 14.0f }, 4.0f,
                                      intensity > 0.5f ? red_acc : gui_rgba(110, 118, 135, 255));
            }

            /* Draw Mine Truck */
            gui_draw_rounded_rect(ctx, (GuiRect){ tx - 14.0f, ty - 9.0f, 28.0f, 18.0f }, 4.0f, amber_c);
            gui_draw_rounded_rect(ctx, (GuiRect){ tx + 6.0f, ty - 7.0f, 6.0f, 14.0f }, 2.0f, txt_white);

            /* Legend inside map */
            gui_draw_text(ctx, vp.x + 14.0f, vp.y + vp.h - 26.0f,
                          "Legenda:  [Quadrado Vermelho] Torre Movel   |   [Amarelo] Veiculo de Mineracao",
                          0.44f, txt_gray);

            /* Right: Controls & Live Telemetry */
            GuiRect side = { (float)w - 330.0f, 78.0f, 306.0f, (float)h - 102.0f };
            gui_draw_rounded_rect(ctx, side, 12.0f, card_dark);
            gui_draw_rounded_rect_outline(ctx, side, 12.0f, 1.5f, border_c);

            float sx = side.x + 18.0f;
            float sy = side.y + 18.0f;
            float bw = side.w - 36.0f;

            gui_draw_text(ctx, sx, sy, "Controles Operacionais", 0.62f, txt_white);

            if (gui_button(ctx, "b_trac", tracado_alt ? "Tracado: Rota B (Alterada)" : "Tracado: Rota A (Principal)",
                           (GuiRect){ sx, sy + 36.0f, bw, 38.0f })) {
                tracado_alt = !tracado_alt;
            }
            if (gui_button(ctx, "b_serr", modo_serracao ? "Serracao / Neblina: ATIVA" : "Serracao / Neblina: OFF",
                           (GuiRect){ sx, sy + 82.0f, bw, 38.0f })) {
                modo_serracao = !modo_serracao;
            }
            if (gui_button(ctx, "b_sens", sensor_presenca ? "Sensor Presenca: ATIVO" : "Sensor Presenca: OFF",
                           (GuiRect){ sx, sy + 128.0f, bw, 38.0f })) {
                sensor_presenca = !sensor_presenca;
            }
            if (gui_button(ctx, "b_sol", energia_solar ? "Fonte: Solar + Bateria" : "Fonte: Bateria Reserva",
                           (GuiRect){ sx, sy + 174.0f, bw, 38.0f })) {
                energia_solar = !energia_solar;
            }
            if (gui_button(ctx, "b_pau", pausado ? "Retomar Simulacao" : "Pausar Veiculo",
                           (GuiRect){ sx, sy + 220.0f, bw, 36.0f })) {
                pausado = !pausado;
            }

            /* Telemetry Box */
            GuiRect tel = { sx, sy + 272.0f, bw, side.h - 292.0f };
            gui_draw_rounded_rect(ctx, tel, 10.0f, panel_bg);
            gui_draw_rounded_rect_outline(ctx, tel, 10.0f, 1.0f, border_c);

            float economia = (1.0f - (total_watts / 225.0f)) * 100.0f;
            if (economia < 0.0f) economia = 0.0f;
            int autonomia_h = energia_solar ? (sensor_presenca ? 36 : 22) : 10;
            int vis_pct = modo_serracao ? 94 : 99;

            char buf[96];
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 14.0f, "Telemetria em Tempo Real", 0.56f, red_acc);

            snprintf(buf, sizeof(buf), "Consumo Atual: %.0f W", total_watts);
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 46.0f, buf, 0.50f, txt_white);
            draw_progress_bar(ctx, tel.x + 14.0f, tel.y + 70.0f, tel.w - 28.0f, 8.0f,
                              total_watts / 225.0f, red_acc, bg_dark);

            snprintf(buf, sizeof(buf), "Economia de Energia: %.0f%%", economia);
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 92.0f, buf, 0.50f, txt_white);
            draw_progress_bar(ctx, tel.x + 14.0f, tel.y + 116.0f, tel.w - 28.0f, 8.0f,
                              economia / 100.0f, green_ok, bg_dark);

            snprintf(buf, sizeof(buf), "Visibilidade na Via: %d%%", vis_pct);
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 138.0f, buf, 0.50f, txt_white);
            draw_progress_bar(ctx, tel.x + 14.0f, tel.y + 162.0f, tel.w - 28.0f, 8.0f,
                              (float)vis_pct / 100.0f, amber_c, bg_dark);

            snprintf(buf, sizeof(buf), "Torres em Potencia Max: %d / 4", active_towers);
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 186.0f, buf, 0.48f, txt_gray);

            snprintf(buf, sizeof(buf), "Autonomia Estimada: %d horas", autonomia_h);
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 210.0f, buf, 0.48f, green_ok);
        } else {
            /* Specifications Tab: Overview, Benefits, Constraints, School */
            GuiRect card = { 24.0f, 78.0f, (float)w - 48.0f, (float)h - 102.0f };
            gui_draw_rounded_rect(ctx, card, 12.0f, card_dark);
            gui_draw_rounded_rect_outline(ctx, card, 12.0f, 1.5f, border_c);

            float lx = card.x + 28.0f;
            float ly = card.y + 24.0f;
            gui_draw_text(ctx, lx, ly, "CYBERLUX - Especificacoes do Projeto", 0.78f, txt_white);
            gui_draw_text(ctx, lx, ly + 32.0f, "(MG) SENAI Betim CETEM Maria Madalena Nogueira", 0.52f, red_acc);

            /* Left Column: Beneficios */
            GuiRect col1 = { lx, ly + 68.0f, (card.w - 76.0f) * 0.5f, card.h - 120.0f };
            gui_draw_rounded_rect(ctx, col1, 10.0f, panel_bg);
            gui_draw_text(ctx, col1.x + 18.0f, col1.y + 16.0f, "Beneficios Esperados", 0.62f, txt_white);

            float by = col1.y + 52.0f;
            draw_bullet(ctx, col1.x + 18.0f, by,         "Melhoria da visibilidade (inclusive serracao);", red_acc, txt_gray);
            draw_bullet(ctx, col1.x + 18.0f, by + 34.0f, "Seguranca para pedestres, operadores e veiculos;", red_acc, txt_gray);
            draw_bullet(ctx, col1.x + 18.0f, by + 68.0f, "Reducao do consumo de energia;", red_acc, txt_gray);
            draw_bullet(ctx, col1.x + 18.0f, by + 102.0f,"Solucoes moveis e adaptaveis as vias;", red_acc, txt_gray);
            draw_bullet(ctx, col1.x + 18.0f, by + 136.0f,"Menor necessidade de manutencao;", red_acc, txt_gray);
            draw_bullet(ctx, col1.x + 18.0f, by + 170.0f,"Tecnologias eficientes e sustentaveis;", red_acc, txt_gray);
            draw_bullet(ctx, col1.x + 18.0f, by + 204.0f,"Flexibilidade em areas remotas.", red_acc, txt_gray);

            /* Right Column: Restricoes */
            GuiRect col2 = { col1.x + col1.w + 20.0f, col1.y, col1.w, col1.h };
            gui_draw_rounded_rect(ctx, col2, 10.0f, panel_bg);
            gui_draw_text(ctx, col2.x + 18.0f, col2.y + 16.0f, "Restricoes (Requisitos)", 0.62f, txt_white);

            float ry = col2.y + 52.0f;
            draw_bullet(ctx, col2.x + 18.0f, ry,         "Nao depender exclusivamente de instalacao fixa;", red_acc, txt_gray);
            draw_bullet(ctx, col2.x + 18.0f, ry + 38.0f, "Permitir adaptacao as alteracoes das vias;", red_acc, txt_gray);
            draw_bullet(ctx, col2.x + 18.0f, ry + 76.0f, "Funcionar bem em baixa visibilidade (serracao);", red_acc, txt_gray);
            draw_bullet(ctx, col2.x + 18.0f, ry + 114.0f,"Nao comprometer a circulacao das vias;", red_acc, txt_gray);
            draw_bullet(ctx, col2.x + 18.0f, ry + 152.0f,"Baixo consumo e facilidade de manutencao;", red_acc, txt_gray);
            draw_bullet(ctx, col2.x + 18.0f, ry + 190.0f,"Compativel com o ambiente de mineracao.", red_acc, txt_gray);

            gui_draw_image(ctx, logo_tex, (GuiRect){ col2.x + col2.w - 130.0f, col2.y + col2.h - 130.0f, 112.0f, 112.0f });
        }

        gui_end_frame(ctx);
    }

    gui_destroy(ctx);
    return 0;
}
