#include "codex.h"
#include "save.h"

CodexEntry g_codex[24];
int g_codex_n;

static void copy_field(char *dst, size_t cap, const char *s, size_t len) {
    if (len >= cap) len = cap - 1;
    memcpy(dst, s, len);
    dst[len] = 0;
}

void codex_load(void) {
    g_codex_n = 0;
    FILE *f = fopen(DATA_DIR "/codex.txt", "rb");
    if (!f) return;
    char line[700];
    while (g_codex_n < 24 && fgets(line, sizeof line, f)) {
        size_t L = strlen(line);
        while (L && (line[L - 1] == '\n' || line[L - 1] == '\r')) line[--L] = 0;
        char *fld[5]; int n = 0;
        char *p = line;
        while (n < 5) {
            fld[n++] = p;
            char *t = strchr(p, '\t');
            if (!t) break;
            *t = 0; p = t + 1;
        }
        if (n < 5) continue;
        CodexEntry *e = &g_codex[g_codex_n++];
        copy_field(e->key, sizeof e->key, fld[0], strlen(fld[0]));
        copy_field(e->name, sizeof e->name, fld[1], strlen(fld[1]));
        copy_field(e->role, sizeof e->role, fld[2], strlen(fld[2]));
        copy_field(e->portrait, sizeof e->portrait, fld[3], strlen(fld[3]));
        copy_field(e->bio, sizeof e->bio, fld[4], strlen(fld[4]));
    }
    fclose(f);
}

int codex_index(const char *key) {
    for (int i = 0; i < g_codex_n; i++) if (!strcmp(g_codex[i].key, key)) return i;
    return -1;
}

bool codex_unlocked(int i) { return i >= 0 && i < 32 && (g_save.codex_mask & (1u << i)); }

const char *codex_unlock(const char *key) {
    int i = codex_index(key);
    if (i < 0 || codex_unlocked(i)) return NULL;
    g_save.codex_mask |= 1u << i;
    return g_codex[i].name;
}
