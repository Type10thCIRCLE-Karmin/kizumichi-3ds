#include "game.h"
#include "gfx.h"
#include "script.h"
#include "save.h"
#include "audio.h"
#include "codex.h"
#include "battle.h"

/* ───────── layout ───────── */
#define TEXT_X   10.0f
#define TEXT_W   300.0f
#define TEXT_Y   30.0f
#define BAR_Y    212
#define BAR_H    28
#define BLOG_N   40
#define BLOG_TEXT 800

static const float TEXT_SCALES[3] = { 0.46f, 0.52f, 0.60f };
static const float CPS[5] = { 18.f, 32.f, 55.f, 95.f, 260.f };

typedef enum { G_CARD, G_SEQ, G_TYPE, G_WAIT, G_OUT, G_BATTLE, G_END } GState;

typedef struct { char who[40]; char text[BLOG_TEXT]; } BlogEntry;

static struct {
    Script  sc;
    int     idx;
    GState  st;
    int     timer;
    bool    cur_seen;

    /* backgrounds */
    Img     bg[2];
    int     bgcur;
    char    bgname[2][48];
    float   bgfade;

    /* overlay (fade to black / white) */
    float   ov, ov_target;
    u32     ov_color;

    /* portraits */
    Img     port[3];
    char    portname[3][32];
    float   portalpha[3];
    bool    big;

    /* dialogue text */
    char        wrapbuf[6144];
    const char *lines[WRAP_MAX_LINES];
    int         nlines, lpp, page_first, page_n;
    int         reveal, revealmax;
    float       acc;
    const char *speaker;
    float       scale;
    int         auto_timer;

    /* sequence */
    int     si, seq_phase;

    /* misc ui */
    char    loc[96];
    int     loc_timer;
    char    toast[64];
    int     toast_timer;
    bool    auto_mode, skip_mode;
    int     skip_cd;
    int     lines_since_save;

    /* overlays */
    bool    pause_open, blog_open;
    int     pause_sel;
    char    pause_msg[32];

    BlogEntry blog[BLOG_N];
    int       blog_head, blog_count;
    char      bl_buf[BLOG_N * (BLOG_TEXT + 48)];
    const char *bl_lines[600];
    bool        bl_is_name[600];
    int         bl_n, bl_scroll, bl_page;

    char    pending_next[32];
    char    end_msg[96];
} G;

static const char *PAUSE_ITEMS[] = { "Resume", "Backlog", "Settings", "Save", "Return to Title" };
#define PAUSE_N 5

/* ───────── helpers ───────── */
static void begin_line(void);
static void next_line(void);
static void start_page(void);

static void set_bg(const char *name, bool instant) {
    if (!name) return;
    if (!strcmp(name, G.bgname[G.bgcur])) return;
    int n = 1 - G.bgcur;
    img_free(&G.bg[n]);
    if (strcmp(name, "none")) {
        char path[128];
        data_path(path, sizeof path, "bg", name, ".kimg");
        img_load(&G.bg[n], path);
    }
    strncpy(G.bgname[n], name, sizeof G.bgname[n] - 1);
    G.bgcur = n;
    if (instant) { img_free(&G.bg[1 - n]); G.bgname[1 - n][0] = 0; G.bgfade = 1.0f; }
    else G.bgfade = 0.0f;
}

static void set_portrait(int i, const char *name) {
    if (!name || !name[0]) { img_free(&G.port[i]); G.portname[i][0] = 0; G.portalpha[i] = 0; return; }
    if (!strcmp(name, G.portname[i])) return;
    img_free(&G.port[i]);
    char path[128];
    data_path(path, sizeof path, "chr", name, ".kimg");
    img_load(&G.port[i], path);
    strncpy(G.portname[i], name, sizeof G.portname[i] - 1);
    G.portalpha[i] = 0;
}

static void blog_add(const char *who, const char *text) {
    BlogEntry *e = &G.blog[G.blog_head];
    G.blog_head = (G.blog_head + 1) % BLOG_N;
    if (G.blog_count < BLOG_N) G.blog_count++;
    snprintf(e->who, sizeof e->who, "%s", who ? who : "");
    snprintf(e->text, sizeof e->text, "%s", text ? text : "");
}

static void blog_build(void) {
    float sc = TEXT_SCALES[g_set.text_size];
    size_t used = 0;
    G.bl_n = 0;
    for (int k = 0; k < G.blog_count; k++) {
        int i = (G.blog_head - G.blog_count + k + BLOG_N * 2) % BLOG_N;
        BlogEntry *e = &G.blog[i];
        if (e->who[0] && G.bl_n < 598 && used + 64 < sizeof G.bl_buf) {
            char *dst = G.bl_buf + used;
            snprintf(dst, 48, "%s", e->who);
            G.bl_lines[G.bl_n] = dst; G.bl_is_name[G.bl_n++] = true;
            used += strlen(dst) + 1;
        }
        const char *tmp[WRAP_MAX_LINES];
        if (used + 64 >= sizeof G.bl_buf) break;
        int n = gfx_wrap(e->text, sc, TEXT_W, G.bl_buf + used, sizeof G.bl_buf - used, tmp, WRAP_MAX_LINES);
        for (int j = 0; j < n && G.bl_n < 600; j++) { G.bl_lines[G.bl_n] = tmp[j]; G.bl_is_name[G.bl_n++] = false; }
        if (n > 0) used = (size_t)(tmp[n - 1] - G.bl_buf) + strlen(tmp[n - 1]) + 1;
    }
    float lh = gfx_line_h(sc);
    G.bl_page = (int)((BAR_Y - 8) / lh);
    G.bl_scroll = imax(0, G.bl_n - G.bl_page);
}

/* ───────── text paging ───────── */
static void start_page(void) {
    G.page_n = imin(G.lpp, G.nlines - G.page_first);
    G.revealmax = 0;
    for (int i = 0; i < G.page_n; i++) G.revealmax += utf8_count(G.lines[G.page_first + i]);
    G.reveal = 0;
    G.acc = 0;
    G.auto_timer = 0;
    G.st = G_TYPE;
}

static void prepare_text(const Line *L) {
    G.scale = TEXT_SCALES[g_set.text_size];
    G.nlines = gfx_wrap(L->text ? L->text : "", G.scale, TEXT_W, G.wrapbuf, sizeof G.wrapbuf, G.lines, WRAP_MAX_LINES);
    G.lpp = (int)((BAR_Y - 6 - TEXT_Y) / gfx_line_h(G.scale));
    if (G.lpp < 1) G.lpp = 1;
    G.page_first = 0;
    G.speaker = L->who;
    start_page();
}

/* ───────── sequencing ───────── */
static void start_seq_step(void) {
    const Line *L = &G.sc.lines[G.idx];
    const SeqStep *s = &G.sc.seq[L->seq_first + G.si];
    bool cut = flag_has(s->flags, "skipFade");
    if (strcmp(s->bg, "-")) set_bg(s->bg, cut);
    G.ov_target = 0;
    G.seq_phase = 0;
    G.timer = (cut ? 10 : 34) + s->hold_ms * 60 / 1000;
}

static void update_seq(bool fast) {
    const Line *L = &G.sc.lines[G.idx];
    const SeqStep *s = &G.sc.seq[L->seq_first + G.si];
    G.timer -= fast ? 6 : 1;
    if (G.timer > 0) return;
    if (G.seq_phase == 0 && (flag_has(s->flags, "fadeToBlack") || flag_has(s->flags, "fadeToWhite"))) {
        G.ov_color = flag_has(s->flags, "fadeToWhite") ? C2D_Color32(255, 255, 255, 0) : C2D_Color32(0, 0, 0, 0);
        G.ov_target = 1.0f;
        G.seq_phase = 1;
        G.timer = 36;
        return;
    }
    if (G.si + 1 < L->seq_n) { G.si++; start_seq_step(); return; }
    G.ov_target = 0;
    G.ov_color = C2D_Color32(0, 0, 0, 0);
    prepare_text(L);
}

/* ───────── scene flow ───────── */
static void finish_scene(void) {
    save_seen_set(G.sc.id, G.sc.nlines);
    snprintf(G.pending_next, sizeof G.pending_next, "%s", G.sc.next ? G.sc.next : "");
    if (G.sc.battle && G.sc.battle[0] && !g_set.skip_battles) {
        battle_begin(G.sc.battle);
        G.st = G_BATTLE;
        return;
    }
    if (G.pending_next[0]) {
        char next[32];
        snprintf(next, sizeof next, "%s", G.pending_next);
        game_start(next, 0);
    } else {
        G.st = G_END;
        snprintf(G.end_msg, sizeof G.end_msg, "That's all there is in this build so far.");
        save_write();
    }
}

static void next_line(void) {
    G.idx++;
    if (G.idx >= G.sc.nlines) {
        G.st = G_OUT;
        G.ov_color = C2D_Color32(0, 0, 0, 0);
        G.ov_target = 1.0f;
        return;
    }
    begin_line();
}

static void advance(void) {
    if (G.page_first + G.page_n < G.nlines) { G.page_first += G.page_n; start_page(); return; }
    next_line();
}

static void begin_line(void) {
    const Line *L = &G.sc.lines[G.idx];
    G.cur_seen = G.idx < save_seen_get(G.sc.id);
    save_seen_set(G.sc.id, G.idx + 1);
    g_save.line = G.idx;
    if (++G.lines_since_save >= 8) { G.lines_since_save = 0; save_write(); }

    if (L->bg) set_bg(L->bg, L->skipfade);
    if (L->music) audio_music(L->music);
    if (L->sfx) audio_sfx(L->sfx);
    if (L->loc && L->loc[0] && strcmp(L->loc, G.loc)) {
        snprintf(G.loc, sizeof G.loc, "%s", L->loc);
        G.loc_timer = 180;
    }
    G.big = L->big;
    for (int i = 0; i < 3; i++) set_portrait(i, L->p[i]);
    for (int i = 0; i < L->nintro; i++) {
        const char *nm = codex_unlock(L->intro[i]);
        if (nm) { snprintf(G.toast, sizeof G.toast, "Character unlocked: %s", nm); G.toast_timer = 150; }
    }
    G.speaker = L->who;
    blog_add(L->who, L->text);
    G.si = 0;
    if (L->seq_n > 0) { G.st = G_SEQ; start_seq_step(); }
    else prepare_text(L);
}

void game_start(const char *scene_id, int line) {
    script_free(&G.sc);
    if (!script_load(&G.sc, scene_id)) {
        G.st = G_END;
        snprintf(G.end_msg, sizeof G.end_msg, "Couldn't load scene '%s'.", scene_id);
        return;
    }
    snprintf(g_save.scene, sizeof g_save.scene, "%s", scene_id);
    if (line < 0 || line >= G.sc.nlines) line = 0;
    G.idx = line;
    g_save.line = line;
    G.pause_open = G.blog_open = false;
    G.lines_since_save = 0;
    G.ov = 1.0f; G.ov_target = 0.0f; G.ov_color = C2D_Color32(0, 0, 0, 0);
    G.loc[0] = 0; G.loc_timer = 0;
    G.toast_timer = 0;
    for (int i = 0; i < 3; i++) set_portrait(i, NULL);
    set_bg("none", true);
    save_write();

    if (line == 0) {
        G.st = G_CARD;
        G.timer = 0;
        audio_music(NULL);
    } else {                                   /* resume: rebuild bg + music from earlier lines */
        const char *bg = NULL, *mus = NULL;
        for (int i = 0; i < line; i++) {
            if (G.sc.lines[i].bg) bg = G.sc.lines[i].bg;
            if (G.sc.lines[i].music) mus = G.sc.lines[i].music;
        }
        if (bg) set_bg(bg, true);
        if (mus) audio_music(mus);
        begin_line();
    }
}

void game_resume(void) {
    audio_apply_volumes();
    if (G.st == G_TYPE || G.st == G_WAIT) {
        bool done = G.st == G_WAIT;
        prepare_text(&G.sc.lines[G.idx]);
        if (done) { G.reveal = G.revealmax; G.st = G_WAIT; }
    }
}

/* ───────── per-frame ───────── */
static bool skipping(const Input *in) {
    return g_set.skip_seen && G.cur_seen && ((in->held & KEY_R) || G.skip_mode);
}

static void update_overlays(const Input *in) {
    /* pause menu */
    if (G.pause_open) {
        if (in->down & KEY_DOWN) G.pause_sel = (G.pause_sel + 1) % PAUSE_N;
        if (in->down & KEY_UP)   G.pause_sel = (G.pause_sel + PAUSE_N - 1) % PAUSE_N;
        int pick = -1;
        if (in->down & KEY_A) pick = G.pause_sel;
        if (in->tdown) for (int i = 0; i < PAUSE_N; i++)
            if (in_rect(in->tx, in->ty, 40, 36 + i * 34, 240, 30)) { G.pause_sel = i; pick = i; }
        if ((in->down & (KEY_B | KEY_START))) pick = 0;
        G.pause_msg[0] = 0;
        switch (pick) {
            case 0: G.pause_open = false; break;
            case 1: G.pause_open = false; G.blog_open = true; blog_build(); break;
            case 2: g_settings_return = APP_GAME; g_app = APP_SETTINGS; G.pause_open = false; break;
            case 3: snprintf(G.pause_msg, sizeof G.pause_msg, save_write() ? "Saved." : "Save failed!"); break;
            case 4: save_write(); g_app = APP_TITLE; break;
        }
        return;
    }
    if (G.blog_open) {
        if (in->down & KEY_UP)   G.bl_scroll = imax(0, G.bl_scroll - 1);
        if (in->down & KEY_DOWN) G.bl_scroll = imin(imax(0, G.bl_n - G.bl_page), G.bl_scroll + 1);
        if (in->held & KEY_CPAD_UP)   { if ((in->held & KEY_CPAD_UP) && (svcGetSystemTick() & 3) == 0) G.bl_scroll = imax(0, G.bl_scroll - 1); }
        if (in->held & KEY_CPAD_DOWN) { if ((svcGetSystemTick() & 3) == 0) G.bl_scroll = imin(imax(0, G.bl_n - G.bl_page), G.bl_scroll + 1); }
        if (in->down & KEY_L) G.bl_scroll = imax(0, G.bl_scroll - G.bl_page + 1);
        if (in->down & KEY_R) G.bl_scroll = imin(imax(0, G.bl_n - G.bl_page), G.bl_scroll + G.bl_page - 1);
        if ((in->down & (KEY_B | KEY_A | KEY_START)) || (in->tdown && in_rect(in->tx, in->ty, 232, BAR_Y + 3, 80, 22)))
            G.blog_open = false;
        return;
    }
}

void game_update(const Input *in) {
    /* animation counters */
    G.bgfade = G.bgfade < 1.0f ? G.bgfade + 1.0f / 30.0f : 1.0f;
    if (G.ov < G.ov_target) G.ov = G.ov + 1.0f / 30.0f > G.ov_target ? G.ov_target : G.ov + 1.0f / 30.0f;
    else if (G.ov > G.ov_target) G.ov = G.ov - 1.0f / 30.0f < G.ov_target ? G.ov_target : G.ov - 1.0f / 30.0f;
    for (int i = 0; i < 3; i++) if (G.portalpha[i] < 1.0f && G.port[i].ok) G.portalpha[i] += 1.0f / 20.0f;
    if (G.loc_timer > 0) G.loc_timer--;
    if (G.toast_timer > 0) G.toast_timer--;

    if (G.pause_open || G.blog_open) { update_overlays(in); return; }

    if (in->down & KEY_START) { G.pause_open = true; G.pause_sel = 0; G.pause_msg[0] = 0; save_write(); return; }
    if (G.st == G_TYPE || G.st == G_WAIT || G.st == G_SEQ) {
        if (in->down & KEY_B) { G.blog_open = true; blog_build(); return; }
        if (in->down & KEY_X) G.auto_mode = !G.auto_mode;
        if (in->down & KEY_Y) G.skip_mode = !G.skip_mode;
        if (in->tdown && in->ty >= BAR_Y) {
            int b = (in->tx - 8) / 78;
            if (b == 0) { G.blog_open = true; blog_build(); return; }
            if (b == 1) G.auto_mode = !G.auto_mode;
            if (b == 2) G.skip_mode = !G.skip_mode;
            if (b == 3) { G.pause_open = true; G.pause_sel = 0; G.pause_msg[0] = 0; save_write(); return; }
        }
    }
    bool press = (in->down & KEY_A) || (in->tdown && in->ty < BAR_Y);
    bool skip = skipping(in);
    if (G.skip_mode && !(g_set.skip_seen && G.cur_seen) && G.st == G_WAIT) G.skip_mode = false;   /* ran into unread text */

    switch (G.st) {
    case G_CARD:
        G.timer++;
        if (press || G.timer > 170) { G.st = G_WAIT; begin_line(); }
        break;
    case G_SEQ:
        update_seq(skip);
        break;
    case G_TYPE: {
        if (press || skip) { G.reveal = G.revealmax; }
        else {
            G.acc += CPS[g_set.text_speed - 1] / 60.0f;
            int add = (int)G.acc;
            G.acc -= add;
            G.reveal = imin(G.revealmax, G.reveal + add);
        }
        if (G.reveal >= G.revealmax) { G.st = G_WAIT; G.auto_timer = 0; G.skip_cd = 0; }
        break;
    }
    case G_WAIT:
        G.auto_timer++;
        if (press) { advance(); break; }
        if (skip) { if (++G.skip_cd >= 3) { G.skip_cd = 0; advance(); } break; }
        if (G.auto_mode || g_set.auto_adv) {
            int chars = G.revealmax;
            if (G.auto_timer > 50 + (int)(chars * 2.2f)) advance();
        }
        break;
    case G_OUT:
        if (G.ov >= 1.0f) finish_scene();
        break;
    case G_BATTLE:
        if (battle_update(in)) {
            if (G.pending_next[0]) { char n[32]; snprintf(n, sizeof n, "%s", G.pending_next); game_start(n, 0); }
            else { G.st = G_END; snprintf(G.end_msg, sizeof G.end_msg, "That's all there is in this build so far."); save_write(); }
        }
        break;
    case G_END:
        if ((in->down & (KEY_A | KEY_B | KEY_START)) || in->tdown) { audio_music(NULL); g_app = APP_TITLE; }
        break;
    }
}

/* ───────── drawing ───────── */
static void draw_portraits(void) {
    int active[3], n = 0;
    for (int i = 0; i < 3; i++) if (G.port[i].ok) active[n++] = i;
    for (int k = 0; k < n; k++) {
        const Img *im = &G.port[active[k]];
        float cx = TOP_W * (k + 1) / (float)(n + 1);
        float x = cx - im->w * 0.5f, y = SCR_H - im->h;
        img_draw(im, x, y, G.portalpha[active[k]]);
    }
}

void game_draw_top(void) {
    gfx_top(COL_BLACK);
    if (G.st == G_BATTLE) { battle_draw_top(); return; }
    if (G.st == G_CARD) {
        const Script *s = &G.sc;
        char buf[256]; const char *ln[8];
        int n = gfx_wrap(s->title ? s->title : "", 0.7f, 360, buf, sizeof buf, ln, 8);
        float lh = gfx_line_h(0.7f), y = SCR_H / 2 - n * lh / 2;
        float a = G.timer < 30 ? G.timer / 30.0f : (G.timer > 140 ? (170 - G.timer) / 30.0f : 1.0f);
        if (a < 0) a = 0;
        u32 col = C2D_Color32(0xf4, 0xea, 0xea, (u8)(a * 255));
        for (int i = 0; i < n; i++) gfx_text_center(ln[i], TOP_W / 2, y + i * lh, 0.7f, col);
        return;
    }
    if (G.st == G_END) {
        gfx_text_center("To be continued...", TOP_W / 2, 90, 0.8f, COL_TEXT);
        gfx_text_center(G.end_msg, TOP_W / 2, 130, 0.45f, COL_DIM);
        return;
    }

    int cur = G.bgcur, prev = 1 - G.bgcur;
    if (G.bgfade < 1.0f && G.bg[prev].ok) { img_draw(&G.bg[prev], 0, 0, 1.0f); img_draw(&G.bg[cur], 0, 0, G.bgfade); }
    else img_draw(&G.bg[cur], 0, 0, G.bgfade < 1.0f ? G.bgfade : 1.0f);
    draw_portraits();

    if (G.speaker && G.speaker[0] && G.st != G_SEQ) {
        float w = gfx_text_width(G.speaker, 0.6f) + 20;
        gfx_rect(10, 200, w, 26, C2D_Color32(0x10, 0x08, 0x0a, 0xc0));
        gfx_rect(10, 200, 3, 26, COL_ACCENT);
        gfx_text(G.speaker, 20, 203, 0.6f, COL_TEXT);
    }
    if (G.loc_timer > 0 && G.loc[0]) {
        float a = G.loc_timer > 150 ? (180 - G.loc_timer) / 30.0f : (G.loc_timer < 30 ? G.loc_timer / 30.0f : 1.0f);
        float w = gfx_text_width(G.loc, 0.5f) + 20;
        gfx_rect(0, 10, w, 22, C2D_Color32(0x10, 0x08, 0x0a, (u8)(0xc0 * a)));
        gfx_rect(0, 10, 3, 22, C2D_Color32(0xe2, 0x50, 0x5f, (u8)(255 * a)));
        gfx_text(G.loc, 12, 12, 0.5f, C2D_Color32(0xf4, 0xea, 0xea, (u8)(255 * a)));
    }
    if (G.toast_timer > 0) {
        float a = G.toast_timer < 20 ? G.toast_timer / 20.0f : 1.0f;
        float w = gfx_text_width(G.toast, 0.5f) + 24;
        gfx_rect(TOP_W - w, 40, w, 24, C2D_Color32(0x10, 0x08, 0x0a, (u8)(0xd0 * a)));
        gfx_rect(TOP_W - w, 40, 3, 24, C2D_Color32(0xe2, 0x50, 0x5f, (u8)(255 * a)));
        gfx_text(G.toast, TOP_W - w + 12, 43, 0.5f, C2D_Color32(0xf4, 0xea, 0xea, (u8)(255 * a)));
    }
    gfx_overlay(G.ov_color, G.ov);
    if (G.skip_mode || G.auto_mode) {
        const char *t = G.skip_mode ? "SKIP" : "AUTO";
        gfx_text(t, TOP_W - 50, 8, 0.45f, COL_ACCENT);
    }
}

static void draw_button(int i, const char *label, bool on) {
    float x = 8 + i * 78;
    gfx_rect(x, BAR_Y + 3, 72, 22, on ? COL_ACCENT : COL_PANEL);
    gfx_text_center(label, x + 36, BAR_Y + 6, 0.45f, COL_TEXT);
}

void game_draw_bottom(void) {
    gfx_bottom(COL_BG);
    if (G.st == G_BATTLE) { battle_draw_bottom(); return; }

    if (G.pause_open) {
        gfx_text_center("PAUSED", BOT_W / 2, 8, 0.6f, COL_ACCENT);
        for (int i = 0; i < PAUSE_N; i++) {
            gfx_rect(40, 36 + i * 34, 240, 30, i == G.pause_sel ? COL_ACCENT : COL_PANEL);
            gfx_text_center(PAUSE_ITEMS[i], BOT_W / 2, 41 + i * 34, 0.55f, COL_TEXT);
        }
        if (G.pause_msg[0]) gfx_text_center(G.pause_msg, BOT_W / 2, 215, 0.5f, COL_DIM);
        return;
    }
    if (G.blog_open) {
        float sc = TEXT_SCALES[g_set.text_size], lh = gfx_line_h(sc);
        int end = imin(G.bl_n, G.bl_scroll + G.bl_page);
        for (int i = G.bl_scroll; i < end; i++) {
            float y = 4 + (i - G.bl_scroll) * lh;
            if (G.bl_is_name[i]) gfx_text(G.bl_lines[i], TEXT_X, y, sc, COL_ACCENT);
            else gfx_text(G.bl_lines[i], TEXT_X, y, sc, COL_TEXT);
        }
        gfx_rect(232, BAR_Y + 3, 80, 22, COL_ACCENT);
        gfx_text_center("Close", 272, BAR_Y + 6, 0.45f, COL_TEXT);
        gfx_text("Up/Down: scroll   L/R: page", 8, BAR_Y + 7, 0.4f, COL_DIM);
        return;
    }

    if (G.st == G_TYPE || G.st == G_WAIT) {
        if (G.speaker && G.speaker[0]) gfx_text(G.speaker, TEXT_X, 6, 0.55f, COL_ACCENT);
        float lh = gfx_line_h(G.scale);
        int remaining = G.reveal;
        for (int i = 0; i < G.page_n && remaining > 0; i++) {
            const char *ln = G.lines[G.page_first + i];
            int cp = utf8_count(ln);
            float y = TEXT_Y + i * lh;
            if (remaining >= cp) { gfx_text(ln, TEXT_X, y, G.scale, COL_TEXT); remaining -= cp; }
            else {
                int bytes = 0;
                for (int k = 0; k < remaining; k++) bytes += utf8_len(ln + bytes);
                gfx_text_n(ln, bytes, TEXT_X, y, G.scale, COL_TEXT);
                remaining = 0;
            }
        }
        if (G.st == G_WAIT && ((G.auto_timer / 20) & 1)) {
            bool more = G.page_first + G.page_n < G.nlines;
            gfx_text(more ? "v" : ">", BOT_W - 18, BAR_Y - 20, 0.6f, COL_ACCENT);
        }
    }
    gfx_rect(0, BAR_Y, BOT_W, 1, COL_PANEL);
    draw_button(0, "Log", false);
    draw_button(1, "Auto", G.auto_mode || g_set.auto_adv);
    draw_button(2, "Skip", G.skip_mode);
    draw_button(3, "Menu", false);
}
