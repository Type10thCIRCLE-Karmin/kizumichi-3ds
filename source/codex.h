#pragma once
#include "common.h"

typedef struct { char key[16], name[40], role[56], portrait[24], bio[360]; } CodexEntry;
extern CodexEntry g_codex[24];
extern int g_codex_n;

void codex_load(void);
int  codex_index(const char *key);
bool codex_unlocked(int i);
/* returns the character's name if this call newly unlocked them, else NULL */
const char *codex_unlock(const char *key);
