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

typedef struct {
    float battery;   /* 0.0 .. 100.0 */
    bool  fault;     /* true = falha tecnica */
    bool  depleted;  /* hysteresis: true until battery >= 15% */
    float intensity; /* 0.0 .. 1.0 */
    float watts;
} TowerState;

static float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

static void draw_bullet(GuiContext* ctx, float x, float y, const char* text, GuiColor dot_col, GuiColor txt_col) {
    gui_draw_circle_glow(ctx, x + 4.0f, y + 10.0f, 10.0f,
                         gui_rgba((uint8_t)(dot_col.r * 255), (uint8_t)(dot_col.g * 255), (uint8_t)(dot_col.b * 255), 80),
                         gui_rgba(0, 0, 0, 0));
    gui_draw_rounded_rect(ctx, (GuiRect){ x, y + 6.0f, 8.0f, 8.0f }, 4.0f, dot_col);
    gui_draw_text(ctx, x + 18.0f, y, text, 0.50f, txt_col);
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
    GuiContext* ctx = gui_create(1100, 700, "CYBERLUX - Sistema Inteligente de Iluminacao para Minas");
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
    float anim_time      = 0.0f;

    TowerState towers[4] = {
        { 94.0f, false, false, 1.0f, 45.0f },
        { 88.0f, false, false, 1.0f, 45.0f },
        { 76.0f, false, false, 1.0f, 45.0f },
        { 91.0f, false, false, 1.0f, 45.0f }
    };
    int fault_target = 1; /* T2 by default when fault is triggered */

    /* Smoothly interpolated telemetry */
    float disp_watts = 110.0f;
    float disp_econ  = 50.0f;
    float disp_vis   = 99.0f;

    /* Welcome overlay timer (0..1.8s hold, 1.8..2.8s fade out) */
    float welcome_timer = 0.0f;

    GuiColor bg_dark   = gui_rgba(8, 9, 12, 255);
    GuiColor bar_dark  = gui_rgba(14, 16, 22, 255);
    GuiColor card_dark = gui_rgba(17, 19, 25, 255);
    GuiColor panel_bg  = gui_rgba(23, 26, 34, 255);
    GuiColor border_c  = gui_rgba(44, 49, 62, 255);
    GuiColor red_acc   = gui_rgba(225, 28, 28, 255);
    GuiColor green_ok  = gui_rgba(72, 210, 125, 255);
    GuiColor amber_c   = gui_rgba(245, 175, 45, 255);
    GuiColor txt_white = gui_rgba(244, 246, 250, 255);
    GuiColor txt_gray  = gui_rgba(168, 178, 196, 255);

    while (gui_poll_events(ctx)) {
        int w = gui_width(ctx);
        int h = gui_height(ctx);

        anim_time += 0.016f;
        welcome_timer += 0.016f;
        if (!pausado) {
            truck_t += 0.0020f;
            if (truck_t > 1.0f) truck_t = 0.0f;
        }

        gui_begin_frame(ctx, bg_dark);

        /* Subtle ambient red glow in top-left & bottom-right */
        gui_draw_circle_glow(ctx, 120.0f, 40.0f, 260.0f,
                             gui_rgba(220, 24, 24, 24), gui_rgba(0, 0, 0, 0));
        gui_draw_circle_glow(ctx, (float)w - 140.0f, (float)h - 80.0f, 300.0f,
                             gui_rgba(220, 24, 24, 18), gui_rgba(0, 0, 0, 0));

        /* Top Bar */
        gui_draw_rect(ctx, (GuiRect){ 0, 0, (float)w, 64.0f }, bar_dark);
        gui_draw_rect(ctx, (GuiRect){ 0, 62.0f, (float)w, 2.0f }, red_acc);

        gui_draw_image(ctx, logo_tex, (GuiRect){ 16.0f, 10.0f, 44.0f, 44.0f });
        gui_draw_text(ctx, 70.0f, 16.0f, "CYBERLUX", 0.74f, txt_white);
        gui_draw_text(ctx, 208.0f, 24.0f, "Inovacao em Cada Luz", 0.46f, red_acc);

        if (gui_menu_button(ctx, "t_painel", "Painel & Mapa", (GuiRect){ (float)w - 316.0f, 15.0f, 142.0f, 34.0f }, active_tab == TAB_PAINEL)) {
            active_tab = TAB_PAINEL;
        }
        if (gui_menu_button(ctx, "t_espec", "Especificacoes", (GuiRect){ (float)w - 162.0f, 15.0f, 142.0f, 34.0f }, active_tab == TAB_ESPECIFICACOES)) {
            active_tab = TAB_ESPECIFICACOES;
        }

        if (active_tab == TAB_PAINEL) {
            /* Left: Interactive Mine Road Simulation Map */
            GuiRect map_card = { 24.0f, 82.0f, (float)w - 378.0f, (float)h - 106.0f };
            gui_draw_rounded_rect(ctx, map_card, 14.0f, card_dark);
            gui_draw_rounded_rect_outline(ctx, map_card, 14.0f, 1.5f, border_c);

            gui_draw_text(ctx, map_card.x + 22.0f, map_card.y + 18.0f,
                          "Simulacao da Via de Mineracao (Tempo Real)", 0.64f, txt_white);
            gui_draw_text(ctx, map_card.x + 22.0f, map_card.y + 46.0f,
                          tracado_alt ? "Tracado B (Rota Alterada - Torres Moveis Reposicionadas)"
                                      : "Tracado A (Rota Principal - Operacao Autonoma)",
                          0.48f, red_acc);

            /* Map Viewport */
            GuiRect vp = { map_card.x + 18.0f, map_card.y + 74.0f, map_card.w - 36.0f, map_card.h - 210.0f };
            gui_draw_rounded_rect(ctx, vp, 10.0f, gui_rgba(11, 13, 17, 255));
            gui_draw_rounded_rect_outline(ctx, vp, 10.0f, 1.0f, gui_rgba(32, 36, 46, 255));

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
                gui_draw_line(ctx, road[i].x, road[i].y, road[i + 1].x, road[i + 1].y, 36.0f, gui_rgba(34, 37, 46, 255));
                gui_draw_line(ctx, road[i].x, road[i].y, road[i + 1].x, road[i + 1].y, 2.0f, gui_rgba(88, 95, 112, 255));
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
                gui_draw_rounded_rect(ctx, vp, 10.0f, gui_rgba(165, 180, 200, 58));
            }

            /* Mobile Light Towers */
            float total_watts = 0.0f;
            int active_towers = 0;
            int fault_count = 0;
            float pulse = 0.92f + 0.08f * sinf(anim_time * 3.5f);

            for (int i = 0; i < 4; i++) {
                float lx = (road[i].x + road[i + 1].x) * 0.5f;
                float ly = (road[i].y + road[i + 1].y) * 0.5f - 28.0f;

                float dx = tx - lx;
                float dy = ty - ly;
                float dist = sqrtf(dx * dx + dy * dy);

                if (towers[i].battery <= 1.0f) {
                    towers[i].depleted = true;
                } else if (towers[i].battery >= 15.0f) {
                    towers[i].depleted = false;
                }

                if (towers[i].fault || towers[i].depleted) {
                    towers[i].intensity = 0.0f;
                    towers[i].watts = 0.0f;
                    fault_count++;
                } else {
                    float target_int = 1.0f;
                    if (sensor_presenca) {
                        target_int = (dist < 135.0f) ? 1.0f : 0.25f;
                    }
                    towers[i].intensity = target_int;
                    towers[i].watts = 45.0f * target_int * (modo_serracao ? 1.25f : 1.0f);
                    if (target_int > 0.5f) active_towers++;
                    total_watts += towers[i].watts;
                }

                /* Realistic battery drain/charge */
                if (!pausado) {
                    float drain = towers[i].watts * 0.00045f;
                    float charge = energia_solar ? 0.032f : 0.0f;
                    towers[i].battery += charge - drain;
                    if (towers[i].battery > 100.0f) towers[i].battery = 100.0f;
                    if (towers[i].battery < 0.0f) towers[i].battery = 0.0f;
                }

                if (towers[i].fault) {
                    /* Blinking fault warning on map */
                    if (sinf(anim_time * 8.0f) > 0.0f) {
                        gui_draw_circle_glow(ctx, lx, ly, 26.0f, gui_rgba(255, 30, 30, 170), gui_rgba(0, 0, 0, 0));
                    }
                    gui_draw_rounded_rect(ctx, (GuiRect){ lx - 8.0f, ly - 8.0f, 16.0f, 16.0f }, 4.0f, red_acc);
                } else {
                    float glow_r = (modo_serracao ? 105.0f : 128.0f) * pulse;
                    GuiColor c_in = modo_serracao
                        ? gui_rgba(255, 190, 70, (uint8_t)(175.0f * towers[i].intensity))
                        : gui_rgba(255, 240, 210, (uint8_t)(155.0f * towers[i].intensity));
                    GuiColor c_out = gui_rgba(255, 200, 120, 0);
                    gui_draw_circle_glow(ctx, lx, ly + 22.0f, glow_r, c_in, c_out);

                    if (towers[i].intensity > 0.5f) {
                        gui_draw_circle_glow(ctx, lx, ly, 18.0f, gui_rgba(225, 28, 28, 120), gui_rgba(0, 0, 0, 0));
                    }
                    gui_draw_rounded_rect(ctx, (GuiRect){ lx - 7.0f, ly - 7.0f, 14.0f, 14.0f }, 4.0f,
                                          towers[i].intensity > 0.5f ? red_acc : gui_rgba(110, 118, 135, 255));
                }

                char t_lbl[8];
                snprintf(t_lbl, sizeof(t_lbl), "T%d", i + 1);
                gui_draw_text(ctx, lx - 9.0f, ly - 24.0f, t_lbl, 0.42f, txt_white);
            }

            /* Mine Truck + Headlight Glow */
            gui_draw_circle_glow(ctx, tx + 14.0f, ty, 38.0f, gui_rgba(255, 230, 150, 110), gui_rgba(0, 0, 0, 0));
            gui_draw_rounded_rect(ctx, (GuiRect){ tx - 14.0f, ty - 9.0f, 28.0f, 18.0f }, 4.0f, amber_c);
            gui_draw_rounded_rect(ctx, (GuiRect){ tx + 6.0f, ty - 7.0f, 6.0f, 14.0f }, 2.0f, txt_white);

            gui_draw_text(ctx, vp.x + 14.0f, vp.y + vp.h - 26.0f,
                          "Legenda:  [Vermelho] Torre Movel   |   [Amarelo] Veiculo de Mineracao",
                          0.44f, txt_gray);

            /* Bottom Strip: Per-Tower Battery & Health Diagnostics */
            float diag_y = vp.y + vp.h + 12.0f;
            float diag_w = (vp.w - 30.0f) / 4.0f;
            float diag_h = 104.0f;
            for (int i = 0; i < 4; i++) {
                GuiRect tc = { vp.x + (diag_w + 10.0f) * (float)i, diag_y, diag_w, diag_h };
                gui_draw_rounded_rect(ctx, tc, 8.0f, panel_bg);
                gui_draw_rounded_rect_outline(ctx, tc, 8.0f, 1.0f,
                                              towers[i].fault ? red_acc : border_c);

                char t_hdr[32];
                const char* st = towers[i].fault ? "FALHA!" :
                                 (towers[i].intensity > 0.5f ? "100% MAX" : "25% ECO");
                GuiColor st_col = towers[i].fault ? red_acc :
                                  (towers[i].intensity > 0.5f ? amber_c : green_ok);

                snprintf(t_hdr, sizeof(t_hdr), "Torre %d", i + 1);
                gui_draw_text(ctx, tc.x + 10.0f, tc.y + 10.0f, t_hdr, 0.48f, txt_white);
                gui_draw_text(ctx, tc.x + tc.w - 68.0f, tc.y + 10.0f, st, 0.42f, st_col);

                char bat_txt[32];
                snprintf(bat_txt, sizeof(bat_txt), "Bat: %.0f%% | %.0fW", towers[i].battery, towers[i].watts);
                gui_draw_text(ctx, tc.x + 10.0f, tc.y + 38.0f, bat_txt, 0.44f, txt_gray);

                GuiColor bat_col = (towers[i].battery < 25.0f || towers[i].fault) ? red_acc : green_ok;
                draw_progress_bar(ctx, tc.x + 10.0f, tc.y + 68.0f, tc.w - 20.0f, 8.0f,
                                  towers[i].battery / 100.0f, bat_col, bg_dark);
            }

            /* Right: Controls & Live Telemetry */
            GuiRect side = { (float)w - 336.0f, 82.0f, 312.0f, (float)h - 106.0f };
            gui_draw_rounded_rect(ctx, side, 14.0f, card_dark);
            gui_draw_rounded_rect_outline(ctx, side, 14.0f, 1.5f, border_c);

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
            if (gui_button(ctx, "b_falha", fault_count > 0 ? "Reparar Torre(s)" : "Simular Falha (T2)",
                           (GuiRect){ sx, sy + 264.0f, bw, 36.0f })) {
                if (fault_count > 0) {
                    for (int i = 0; i < 4; i++) towers[i].fault = false;
                } else {
                    towers[fault_target].fault = true;
                    fault_target = (fault_target + 1) % 4;
                }
            }

            /* Smooth Telemetry */
            float target_econ = (1.0f - (total_watts / 225.0f)) * 100.0f;
            if (target_econ < 0.0f) target_econ = 0.0f;
            float target_vis = modo_serracao ? 75.0f : 99.0f;
            if (fault_count > 0) target_vis -= 18.0f * (float)fault_count;
            if (target_vis < 15.0f) target_vis = 15.0f;

            disp_watts = lerpf(disp_watts, total_watts, 0.12f);
            disp_econ  = lerpf(disp_econ, target_econ, 0.12f);
            disp_vis   = lerpf(disp_vis, target_vis, 0.12f);

            int autonomia_h = energia_solar ? (sensor_presenca ? 36 : 22) : 10;

            GuiRect tel = { sx, sy + 312.0f, bw, side.h - 332.0f };
            gui_draw_rounded_rect(ctx, tel, 10.0f, panel_bg);
            gui_draw_rounded_rect_outline(ctx, tel, 10.0f, 1.0f, border_c);

            char buf[96];
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 14.0f, "Telemetria em Tempo Real", 0.56f, red_acc);

            snprintf(buf, sizeof(buf), "Consumo Atual: %.0f W", disp_watts);
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 46.0f, buf, 0.50f, txt_white);
            draw_progress_bar(ctx, tel.x + 14.0f, tel.y + 70.0f, tel.w - 28.0f, 8.0f,
                              disp_watts / 225.0f, red_acc, bg_dark);

            snprintf(buf, sizeof(buf), "Economia de Energia: %.0f%%", disp_econ);
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 92.0f, buf, 0.50f, txt_white);
            draw_progress_bar(ctx, tel.x + 14.0f, tel.y + 116.0f, tel.w - 28.0f, 8.0f,
                              disp_econ / 100.0f, green_ok, bg_dark);

            snprintf(buf, sizeof(buf), "Visibilidade na Via: %.0f%%", disp_vis);
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 138.0f, buf, 0.50f, txt_white);
            draw_progress_bar(ctx, tel.x + 14.0f, tel.y + 162.0f, tel.w - 28.0f, 8.0f,
                              disp_vis / 100.0f, amber_c, bg_dark);

            snprintf(buf, sizeof(buf), "Torres em Potencia Max: %d / 4", active_towers);
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 186.0f, buf, 0.48f, txt_gray);

            snprintf(buf, sizeof(buf), "Autonomia Estimada: %d horas", autonomia_h);
            gui_draw_text(ctx, tel.x + 14.0f, tel.y + 210.0f, buf, 0.48f, green_ok);
        } else {
            GuiRect card = { 24.0f, 82.0f, (float)w - 48.0f, (float)h - 106.0f };
            gui_draw_rounded_rect(ctx, card, 14.0f, card_dark);
            gui_draw_rounded_rect_outline(ctx, card, 14.0f, 1.5f, border_c);

            float lx = card.x + 28.0f;
            float ly = card.y + 24.0f;
            gui_draw_text(ctx, lx, ly, "CYBERLUX - Especificacoes do Projeto", 0.78f, txt_white);
            gui_draw_text(ctx, lx, ly + 32.0f, "(MG) SENAI Betim CETEM Maria Madalena Nogueira", 0.52f, red_acc);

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

        /* Welcome Splash Overlay (fades out smoothly while GUI renders underneath) */
        if (welcome_timer < 1.5f) {
            float alpha = 1.0f;
            if (welcome_timer > 0.9f) {
                alpha = 1.0f - (welcome_timer - 0.9f) / 0.6f;
                if (alpha < 0.0f) alpha = 0.0f;
            }
            uint8_t a_bg  = (uint8_t)(235.0f * alpha);
            uint8_t a_txt = (uint8_t)(255.0f * alpha);

            gui_draw_rect(ctx, (GuiRect){ 0, 0, (float)w, (float)h }, gui_rgba(8, 9, 12, a_bg));
            gui_draw_circle_glow(ctx, (float)w * 0.5f, (float)h * 0.44f, 240.0f,
                                 gui_rgba(220, 24, 24, (uint8_t)(75.0f * alpha)),
                                 gui_rgba(0, 0, 0, 0));

            float cx = (float)w * 0.5f;
            float cy = (float)h * 0.42f;
            gui_draw_image_alpha(ctx, logo_tex, (GuiRect){ cx - 75.0f, cy - 110.0f, 150.0f, 150.0f }, alpha);

            const char* w_title = "Bem-vindo ao CYBERLUX";
            float tw = gui_measure_text_width(ctx, w_title, 0.95f);
            gui_draw_text(ctx, cx - tw * 0.5f, cy + 56.0f, w_title, 0.95f, gui_rgba(244, 246, 250, a_txt));

            const char* w_sub = "Inovacao em Cada Luz  |  SENAI Betim CETEM";
            float sw = gui_measure_text_width(ctx, w_sub, 0.54f);
            gui_draw_text(ctx, cx - sw * 0.5f, cy + 102.0f, w_sub, 0.54f, gui_rgba(225, 40, 40, a_txt));
        }

        gui_end_frame(ctx);
    }

    gui_destroy(ctx);
    return 0;
}
