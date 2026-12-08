#pragma once
#include "common.h"

#define SEEN_MAX 48

typedef struct {
    char magic[4];
    u32  version;
    char scene[32];
    s32  line;
    u32  codex_mask;
    Settings set;
    struct { char id[24]; u16 max; } seen[SEEN_MAX];
} SaveFile;

extern SaveFile g_save;

void save_defaults(void);
void save_load(void);
bool save_write(void);
bool save_has_progress(void);
void save_seen_set(const char *id, int count);   /* lines [0,count) of this scene are read */
int  save_seen_get(const char *id);
