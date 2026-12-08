#pragma once
#include "common.h"

void title_enter(void);
void title_update(const Input *in);
void title_draw_top(void);
void title_draw_bottom(void);

void chapters_enter(void);
void chapters_update(const Input *in);
void chapters_draw_top(void);
void chapters_draw_bottom(void);

void settings_enter(void);
void settings_update(const Input *in);
void settings_draw_top(void);
void settings_draw_bottom(void);

void codex_enter(void);
void codex_update(const Input *in);
void codex_draw_top(void);
void codex_draw_bottom(void);

void error_draw(const char *msg);
