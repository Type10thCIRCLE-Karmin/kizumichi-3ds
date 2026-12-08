#pragma once
#include "common.h"

/* Placeholder: the real ATB battle system is the next milestone. */
void battle_begin(const char *encounter_id);
bool battle_update(const Input *in);      /* returns true when the battle is over */
void battle_draw_top(void);
void battle_draw_bottom(void);
