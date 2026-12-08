#include "save.h"
#include <sys/stat.h>

#define SAVE_PATH SAVE_DIR "/save.dat"
#define SAVE_VERSION 1

SaveFile g_save;
Settings g_set;

void save_defaults(void) {
    memset(&g_save, 0, sizeof g_save);
    memcpy(g_save.magic, "KZ3S", 4);
    g_save.version = SAVE_VERSION;
    g_set = (Settings){ .text_speed = 3, .text_size = 1, .skip_seen = true, .auto_adv = false,
                        .music_vol = 8, .sfx_vol = 8, .skip_battles = true };
}

void save_load(void) {
    save_defaults();
    FILE *f = fopen(SAVE_PATH, "rb");
    if (!f) return;
    SaveFile tmp;
    if (fread(&tmp, 1, sizeof tmp, f) == sizeof tmp && !memcmp(tmp.magic, "KZ3S", 4) && tmp.version == SAVE_VERSION) {
        g_save = tmp;
        g_set = tmp.set;
        g_set.text_speed = g_set.text_speed < 1 ? 1 : (g_set.text_speed > 5 ? 5 : g_set.text_speed);
        g_set.text_size  = g_set.text_size  < 0 ? 0 : (g_set.text_size  > 2 ? 2 : g_set.text_size);
        g_set.music_vol  = g_set.music_vol  < 0 ? 0 : (g_set.music_vol  > 10 ? 10 : g_set.music_vol);
        g_set.sfx_vol    = g_set.sfx_vol    < 0 ? 0 : (g_set.sfx_vol    > 10 ? 10 : g_set.sfx_vol);
    }
    fclose(f);
}

bool save_write(void) {
    mkdir("sdmc:/3ds", 0777);
    mkdir(SAVE_DIR, 0777);
    g_save.set = g_set;
    FILE *f = fopen(SAVE_PATH, "wb");
    if (!f) return false;
    bool ok = fwrite(&g_save, 1, sizeof g_save, f) == sizeof g_save;
    fclose(f);
    return ok;
}

bool save_has_progress(void) { return g_save.scene[0] != 0; }

int save_seen_get(const char *id) {
    for (int i = 0; i < SEEN_MAX; i++)
        if (g_save.seen[i].id[0] && !strncmp(g_save.seen[i].id, id, sizeof g_save.seen[i].id - 1))
            return g_save.seen[i].max;
    return 0;
}

void save_seen_set(const char *id, int count) {
    int free_slot = -1;
    for (int i = 0; i < SEEN_MAX; i++) {
        if (!g_save.seen[i].id[0]) { if (free_slot < 0) free_slot = i; continue; }
        if (!strncmp(g_save.seen[i].id, id, sizeof g_save.seen[i].id - 1)) {
            if (count > g_save.seen[i].max) g_save.seen[i].max = (u16)count;
            return;
        }
    }
    if (free_slot >= 0) {
        strncpy(g_save.seen[free_slot].id, id, sizeof g_save.seen[free_slot].id - 1);
        g_save.seen[free_slot].max = (u16)count;
    }
}
