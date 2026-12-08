#pragma once
#include "common.h"

void audio_init(void);
void audio_exit(void);
void audio_music(const char *id);   /* NULL or "none" fades the music out; same track = no-op */
void audio_sfx(const char *id);
void audio_apply_volumes(void);     /* call after g_set volumes change */
