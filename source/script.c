#include "script.h"

static void unescape(char *s) {
    char *w = s;
    for (char *r = s; *r; r++) {
        if (*r == '\\' && r[1] == 'n') { *w++ = '\n'; r++; }
        else if (*r == '\\' && r[1] == '\\') { *w++ = '\\'; r++; }
        else *w++ = *r;
    }
    *w = 0;
}

bool flag_has(const char *flags, const char *name) {
    if (!flags) return false;
    size_t n = strlen(name);
    for (const char *p = flags; *p;) {
        const char *e = strchr(p, ',');
        size_t l = e ? (size_t)(e - p) : strlen(p);
        if (l == n && !strncmp(p, name, n)) return true;
        if (!e) break;
        p = e + 1;
    }
    return false;
}

bool script_load(Script *s, const char *id) {
    memset(s, 0, sizeof *s);
    char path[128];
    snprintf(path, sizeof path, DATA_DIR "/scn/%s.scn", id);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return false; }
    s->data = malloc(sz + 1);
    if (!s->data || fread(s->data, 1, sz, f) != (size_t)sz) { fclose(f); free(s->data); s->data = NULL; return false; }
    fclose(f);
    s->data[sz] = 0;
    strncpy(s->id, id, sizeof s->id - 1);

    int nrec = 0, nseq = 0;
    for (char *p = s->data; *p; ) {
        if (p[0] == '=' && (p[1] == '\n' || p[1] == '\r')) nrec++;
        else if (!strncmp(p, "seq ", 4)) nseq++;
        char *nl = strchr(p, '\n');
        if (!nl) break;
        p = nl + 1;
    }
    s->lines = calloc(nrec ? nrec : 1, sizeof(Line));
    s->seq   = calloc(nseq ? nseq : 1, sizeof(SeqStep));
    if (!s->lines || !s->seq) { script_free(s); return false; }

    Line *cur = NULL;
    char *p = s->data;
    while (*p) {
        char *nl = strchr(p, '\n');
        if (nl) *nl = 0;
        size_t L = strlen(p);
        if (L && p[L - 1] == '\r') p[L - 1] = 0;

        if (p[0] == '=' && p[1] == 0) {
            cur = &s->lines[s->nlines++];
            cur->seq_first = s->nseq;
        } else if (p[0]) {
            char *val = strchr(p, ' ');
            if (val) *val++ = 0; else val = p + strlen(p);
            if (!cur) {
                if (!strcmp(p, "title")) { unescape(val); s->title = val; }
                else if (!strcmp(p, "next")) s->next = val;
                else if (!strcmp(p, "battle")) s->battle = val;
            } else if (!strcmp(p, "bg")) cur->bg = val;
            else if (!strcmp(p, "music")) cur->music = val;
            else if (!strcmp(p, "sfx")) cur->sfx = val;
            else if (!strcmp(p, "loc")) { unescape(val); cur->loc = val; }
            else if (!strcmp(p, "who")) { unescape(val); cur->who = val; }
            else if (!strcmp(p, "p1")) cur->p[0] = val;
            else if (!strcmp(p, "p2")) cur->p[1] = val;
            else if (!strcmp(p, "p3")) cur->p[2] = val;
            else if (!strcmp(p, "intro")) { if (cur->nintro < 4) cur->intro[cur->nintro++] = val; }
            else if (!strcmp(p, "skipfade")) cur->skipfade = true;
            else if (!strcmp(p, "big")) cur->big = true;
            else if (!strcmp(p, "text")) { unescape(val); cur->text = val; }
            else if (!strcmp(p, "seq")) {
                SeqStep *st = &s->seq[s->nseq++];
                char *flags = strchr(val, ' ');
                char *hold = NULL;
                if (flags) { *flags++ = 0; hold = strchr(flags, ' '); if (hold) *hold++ = 0; }
                st->bg = val;
                st->flags = flags ? flags : "-";
                st->hold_ms = hold ? atoi(hold) : 0;
                cur->seq_n++;
            }
        }
        if (!nl) break;
        p = nl + 1;
    }
    return s->nlines > 0;
}

void script_free(Script *s) {
    free(s->data); free(s->lines); free(s->seq);
    memset(s, 0, sizeof *s);
}
