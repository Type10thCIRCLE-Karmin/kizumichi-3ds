#pragma once
#include "common.h"

typedef struct { const char *bg, *flags; int hold_ms; } SeqStep;

typedef struct {
    const char *bg, *music, *sfx, *loc, *who, *text;
    const char *p[3];
    const char *intro[4];
    int  nintro;
    bool skipfade, big;
    int  seq_first, seq_n;
} Line;

typedef struct {
    char   id[32];
    char  *data;
    const char *title, *next, *battle;
    Line  *lines;   int nlines;
    SeqStep *seq;   int nseq;
} Script;

bool script_load(Script *s, const char *id);
void script_free(Script *s);
bool flag_has(const char *flags, const char *name);
