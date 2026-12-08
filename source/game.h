#pragma once
#include "common.h"

void game_start(const char *scene_id, int line);   /* begins (or resumes) a scene */
void game_resume(void);                             /* returning from the settings screen */
void game_update(const Input *in);
void game_draw_top(void);
void game_draw_bottom(void);
