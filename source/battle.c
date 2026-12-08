#include "battle.h"
#include "gfx.h"

static char s_name[64], s_sub[96], s_loc[64];
static bool s_boss;

static void kv_load(const char *id) {
    s_name[0] = s_sub[0] = s_loc[0] = 0;
    s_boss = false;
    char path[128];
    snprintf(path, sizeof path, DATA_DIR "/enc/%s.kv", id);
    FILE *f = fopen(path, "rb");
    if (!f) { strncpy(s_name, id, sizeof s_name - 1); return; }
    char line[256];
    while (fgets(line, sizeof line, f)) {
        size_t L = strlen(line);
        while (L && (line[L - 1] == '\n' || line[L - 1] == '\r')) line[--L] = 0;
        char *v = strchr(line, ' ');
        if (!v) continue;
        *v++ = 0;
        if (!strcmp(line, "name")) strncpy(s_name, v, sizeof s_name - 1);
        else if (!strcmp(line, "subtitle")) strncpy(s_sub, v, sizeof s_sub - 1);
        else if (!strcmp(line, "location")) strncpy(s_loc, v, sizeof s_loc - 1);
        else if (!strcmp(line, "boss")) s_boss = atoi(v) != 0;
    }
    fclose(f);
}

void battle_begin(const char *id) { kv_load(id); }

bool battle_update(const Input *in) {
    return (in->down & (KEY_A | KEY_START)) || in->tdown;
}

void battle_draw_top(void) {
    gfx_top(C2D_Color32(0x10, 0x04, 0x06, 0xff));
    gfx_text_center(s_boss ? "BOSS ENCOUNTER" : "ENCOUNTER", TOP_W / 2, 60, 0.6f, COL_ACCENT);
    gfx_text_center(s_name, TOP_W / 2, 95, 0.9f, COL_TEXT);
    if (s_sub[0]) gfx_text_center(s_sub, TOP_W / 2, 135, 0.5f, COL_DIM);
    if (s_loc[0]) gfx_text_center(s_loc, TOP_W / 2, 160, 0.45f, COL_DIM);
}

void battle_draw_bottom(void) {
    gfx_bottom(COL_BG);
    gfx_text_center("Battles aren't ported yet.", BOT_W / 2, 90, 0.55f, COL_TEXT);
    gfx_text_center("Tap or press A to continue", BOT_W / 2, 115, 0.5f, COL_DIM);
    gfx_text_center("(counts as a win)", BOT_W / 2, 135, 0.45f, COL_DIM);
}
