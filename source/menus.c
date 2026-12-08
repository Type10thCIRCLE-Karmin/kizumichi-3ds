#include "menus.h"
#include "gfx.h"
#include "audio.h"
#include "save.h"
#include "game.h"
#include "codex.h"

/* ───────── shared list widget ───────── */
#define ROW_Y0 30
/* Handles d-pad + touch on a vertical list. Returns the activated row or -1. */
static int list_nav(const Input *in, int *sel, int n, int row_h) {
    if (n <= 0) return -1;
    if (in->down & KEY_DOWN) *sel = (*sel + 1) % n;
    if (in->down & KEY_UP)   *sel = (*sel + n - 1) % n;
    if (in->tdown) {
        for (int i = 0; i < n; i++)
            if (in_rect(in->tx, in->ty, 20, ROW_Y0 + i * row_h, 280, row_h - 3)) { *sel = i; return i; }
    }
    if (in->down & KEY_A) return *sel;
    return -1;
}

static void list_row(int i, int sel, int row_h, const char *label, bool enabled) {
    float y = ROW_Y0 + i * row_h;
    gfx_rect(20, y, 280, row_h - 3, i == sel ? COL_ACCENT : COL_PANEL);
    gfx_text(label, 30, y + (row_h - 3 - gfx_line_h(0.55f)) / 2, 0.55f, enabled ? COL_TEXT : COL_DIM);
}

/* ───────── title ───────── */
static Img s_logo;
static bool s_logo_tried;
static int s_title_sel;
static int s_title_map[8], s_title_n;
static const char *s_title_lbl[8];

static void title_build(void) {
    s_title_n = 0;
    if (save_has_progress()) { s_title_map[s_title_n] = 0; s_title_lbl[s_title_n++] = "Continue"; }
    s_title_map[s_title_n] = 1; s_title_lbl[s_title_n++] = "New Game";
    s_title_map[s_title_n] = 2; s_title_lbl[s_title_n++] = "Chapter Select";
    s_title_map[s_title_n] = 3; s_title_lbl[s_title_n++] = "Characters";
    s_title_map[s_title_n] = 4; s_title_lbl[s_title_n++] = "Settings";
    s_title_map[s_title_n] = 5; s_title_lbl[s_title_n++] = "Exit";
}

void title_enter(void) {
    if (!s_logo_tried) { s_logo_tried = true; img_load(&s_logo, DATA_DIR "/ui/logo.kimg"); }
    title_build();
    s_title_sel = 0;
    audio_music("onward");
}

void title_update(const Input *in) {
    int pick = list_nav(in, &s_title_sel, s_title_n, 32);
    if (pick < 0) return;
    switch (s_title_map[pick]) {
    case 0: audio_sfx("start_game"); game_start(g_save.scene, g_save.line); g_app = APP_GAME; break;
    case 1: audio_sfx("start_game"); game_start("c1", 0); g_app = APP_GAME; break;
    case 2: g_app = APP_CHAPTERS; break;
    case 3: g_app = APP_CODEX; break;
    case 4: g_settings_return = APP_TITLE; g_app = APP_SETTINGS; break;
    case 5: g_app = APP_QUIT; break;
    }
}

void title_draw_top(void) {
    gfx_top(COL_BLACK);
    if (s_logo.ok) img_draw(&s_logo, (TOP_W - s_logo.w) / 2.0f, 8, 1.0f);
    else gfx_text_center("KIZUMICHI", TOP_W / 2, 90, 1.0f, COL_TEXT);
    gfx_text_center("Inheritance of the Broken Road  -  3DS port (experimental)", TOP_W / 2, 220, 0.38f, COL_DIM);
}

void title_draw_bottom(void) {
    gfx_bottom(COL_BG);
    for (int i = 0; i < s_title_n; i++) list_row(i, s_title_sel, 32, s_title_lbl[i], true);
}

/* ───────── chapter select ───────── */
static struct { char id[32]; char title[96]; } s_ch[16];
static int s_ch_n, s_ch_sel;

void chapters_enter(void) {
    s_ch_n = 0; s_ch_sel = 0;
    FILE *f = fopen(DATA_DIR "/scn/_index.txt", "rb");
    if (!f) return;
    char line[200];
    while (s_ch_n < 16 && fgets(line, sizeof line, f)) {
        size_t L = strlen(line);
        while (L && (line[L - 1] == '\n' || line[L - 1] == '\r')) line[--L] = 0;
        char *t = strchr(line, '\t');
        if (!t) continue;
        *t++ = 0;
        snprintf(s_ch[s_ch_n].id, sizeof s_ch[0].id, "%s", line);
        snprintf(s_ch[s_ch_n].title, sizeof s_ch[0].title, "%s", t);
        s_ch_n++;
    }
    fclose(f);
}

void chapters_update(const Input *in) {
    if (in->down & KEY_B) { g_app = APP_TITLE; return; }
    int pick = list_nav(in, &s_ch_sel, s_ch_n, 30);
    if (pick >= 0) { audio_sfx("start_game"); game_start(s_ch[pick].id, 0); g_app = APP_GAME; }
}

void chapters_draw_top(void) {
    gfx_top(COL_BG);
    gfx_text_center("CHAPTER SELECT", TOP_W / 2, 90, 0.8f, COL_TEXT);
    gfx_text_center("A / tap: start     B: back", TOP_W / 2, 130, 0.45f, COL_DIM);
}

void chapters_draw_bottom(void) {
    gfx_bottom(COL_BG);
    for (int i = 0; i < s_ch_n; i++) {
        float y = ROW_Y0 + i * 30;
        gfx_rect(20, y, 280, 27, i == s_ch_sel ? COL_ACCENT : COL_PANEL);
        /* titles are long: show the tail, which is the part that differs */
        const char *t = s_ch[i].title;
        char buf[64];
        const char *dash = strstr(t, "Chapter");
        snprintf(buf, sizeof buf, "%s", dash ? dash : t);
        gfx_text(buf, 28, y + 5, 0.42f, COL_TEXT);
    }
}

/* ───────── settings ───────── */
#define SET_ROWS 8
static int s_set_sel;
static const char *SET_LABEL[SET_ROWS] = { "Text speed", "Text size", "Skip read text", "Auto-advance",
                                            "Music volume", "SFX volume", "Skip battles", "Back" };

static void set_value(int i, char *o, size_t n) {
    switch (i) {
    case 0: snprintf(o, n, "%d / 5", g_set.text_speed); break;
    case 1: snprintf(o, n, "%s", (const char *[]){ "Small", "Medium", "Large" }[g_set.text_size]); break;
    case 2: snprintf(o, n, "%s", g_set.skip_seen ? "On" : "Off"); break;
    case 3: snprintf(o, n, "%s", g_set.auto_adv ? "On" : "Off"); break;
    case 4: snprintf(o, n, "%d / 10", g_set.music_vol); break;
    case 5: snprintf(o, n, "%d / 10", g_set.sfx_vol); break;
    case 6: snprintf(o, n, "%s", g_set.skip_battles ? "On" : "Off"); break;
    default: o[0] = 0;
    }
}

static int wrap_int(int v, int d, int lo, int hi) { v += d; if (v > hi) v = lo; if (v < lo) v = hi; return v; }

static void set_adjust(int i, int d) {
    switch (i) {
    case 0: g_set.text_speed = wrap_int(g_set.text_speed, d, 1, 5); break;
    case 1: g_set.text_size = wrap_int(g_set.text_size, d, 0, 2); break;
    case 2: g_set.skip_seen = !g_set.skip_seen; break;
    case 3: g_set.auto_adv = !g_set.auto_adv; break;
    case 4: g_set.music_vol = wrap_int(g_set.music_vol, d, 0, 10); break;
    case 5: g_set.sfx_vol = wrap_int(g_set.sfx_vol, d, 0, 10); break;
    case 6: g_set.skip_battles = !g_set.skip_battles; break;
    }
    audio_apply_volumes();
}

void settings_enter(void) { s_set_sel = 0; }

static void settings_leave(void) { save_write(); g_app = g_settings_return; }

void settings_update(const Input *in) {
    if (in->down & KEY_B) { settings_leave(); return; }
    if (in->down & KEY_DOWN) s_set_sel = (s_set_sel + 1) % SET_ROWS;
    if (in->down & KEY_UP)   s_set_sel = (s_set_sel + SET_ROWS - 1) % SET_ROWS;
    if (in->down & KEY_LEFT)  set_adjust(s_set_sel, -1);
    if (in->down & KEY_RIGHT) set_adjust(s_set_sel, +1);
    if (in->down & KEY_A) { if (s_set_sel == SET_ROWS - 1) { settings_leave(); return; } set_adjust(s_set_sel, +1); }
    if (in->tdown) {
        for (int i = 0; i < SET_ROWS; i++) {
            if (!in_rect(in->tx, in->ty, 20, ROW_Y0 + i * 24, 280, 22)) continue;
            s_set_sel = i;
            if (i == SET_ROWS - 1) { settings_leave(); return; }
            set_adjust(i, in->tx < 160 ? -1 : +1);          /* left half down, right half up */
        }
    }
}

void settings_draw_top(void) {
    gfx_top(COL_BG);
    gfx_text_center("SETTINGS", TOP_W / 2, 20, 0.8f, COL_TEXT);
    const char *help[] = {
        "Controls (in a scene)",
        "A / tap text: advance          B: backlog",
        "X: auto mode          Y: skip mode (read text)",
        "Hold R: fast-forward read text",
        "START: pause menu",
        "",
        "In settings: left/right or tap a side to change",
    };
    for (int i = 0; i < 7; i++) gfx_text(help[i], 24, 70 + i * 20, 0.42f, i == 0 ? COL_ACCENT : COL_DIM);
}

void settings_draw_bottom(void) {
    gfx_bottom(COL_BG);
    for (int i = 0; i < SET_ROWS; i++) {
        float y = ROW_Y0 + i * 24;
        gfx_rect(20, y, 280, 22, i == s_set_sel ? COL_ACCENT : COL_PANEL);
        gfx_text(SET_LABEL[i], 28, y + 3, 0.45f, COL_TEXT);
        char v[24]; set_value(i, v, sizeof v);
        if (v[0]) gfx_text(v, 300 - gfx_text_width(v, 0.45f) - 8, y + 3, 0.45f, COL_TEXT);
    }
}

/* ───────── characters ───────── */
static int s_cx_sel;
static bool s_cx_detail;
static Img s_cx_img;
static char s_cx_loaded[24];

void codex_enter(void) { s_cx_sel = 0; s_cx_detail = false; }

static void cx_load_portrait(void) {
    const char *want = (g_codex_n && codex_unlocked(s_cx_sel)) ? g_codex[s_cx_sel].portrait : "";
    if (!strcmp(want, s_cx_loaded)) return;
    img_free(&s_cx_img);
    snprintf(s_cx_loaded, sizeof s_cx_loaded, "%s", want);
    if (want[0]) {
        char p[128];
        data_path(p, sizeof p, "chr", want, ".kimg");
        img_load(&s_cx_img, p);
    }
}

void codex_update(const Input *in) {
    if (in->down & KEY_B) { if (s_cx_detail) s_cx_detail = false; else g_app = APP_TITLE; return; }
    if (s_cx_detail) {
        if (in->down & (KEY_LEFT | KEY_L)) s_cx_sel = (s_cx_sel + g_codex_n - 1) % g_codex_n;
        if (in->down & (KEY_RIGHT | KEY_R)) s_cx_sel = (s_cx_sel + 1) % g_codex_n;
        if (in->tdown) s_cx_detail = false;
        if (in->down & KEY_A) s_cx_detail = false;
    } else {
        int pick = list_nav(in, &s_cx_sel, g_codex_n, 22);
        if (pick >= 0 && codex_unlocked(pick)) s_cx_detail = true;
    }
    cx_load_portrait();
}

void codex_draw_top(void) {
    gfx_top(COL_BG);
    cx_load_portrait();
    if (s_cx_img.ok) img_draw(&s_cx_img, 30, SCR_H - s_cx_img.h, 1.0f);
    if (g_codex_n && codex_unlocked(s_cx_sel)) {
        const CodexEntry *e = &g_codex[s_cx_sel];
        gfx_text(e->name, 220, 80, 0.7f, COL_TEXT);
        gfx_text(e->role, 220, 110, 0.45f, COL_ACCENT);
    } else {
        gfx_text_center("CHARACTERS", TOP_W / 2, 100, 0.8f, COL_TEXT);
        gfx_text_center("Meet people in the story to unlock them", TOP_W / 2, 135, 0.4f, COL_DIM);
    }
}

void codex_draw_bottom(void) {
    gfx_bottom(COL_BG);
    if (s_cx_detail && g_codex_n) {
        char buf[1200]; const char *ln[32];
        int n = gfx_wrap(g_codex[s_cx_sel].bio, 0.55f, 290, buf, sizeof buf, ln, 32);
        for (int i = 0; i < n; i++) gfx_text(ln[i], 15, 20 + i * gfx_line_h(0.55f), 0.55f, COL_TEXT);
        gfx_text("L/R: next      B / tap: back", 15, 215, 0.4f, COL_DIM);
        return;
    }
    for (int i = 0; i < g_codex_n; i++) {
        float y = ROW_Y0 + i * 22;
        bool un = codex_unlocked(i);
        gfx_rect(20, y, 280, 19, i == s_cx_sel ? COL_ACCENT : COL_PANEL);
        gfx_text(un ? g_codex[i].name : "???", 28, y + 1, 0.45f, un ? COL_TEXT : COL_DIM);
    }
}

void error_draw(const char *msg) {
    gfx_top(C2D_Color32(0x30, 0x08, 0x0a, 0xff));
    gfx_text_center("Kizumichi", TOP_W / 2, 60, 0.8f, COL_TEXT);
    char buf[512]; const char *ln[12];
    int n = gfx_wrap(msg, 0.45f, 360, buf, sizeof buf, ln, 12);
    for (int i = 0; i < n; i++) gfx_text_center(ln[i], TOP_W / 2, 105 + i * 18, 0.45f, COL_TEXT);
    gfx_bottom(COL_BG);
    gfx_text_center("Press START to exit", BOT_W / 2, 110, 0.5f, COL_DIM);
}
