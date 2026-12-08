#pragma once
#include <3ds.h>
#include <citro2d.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DATA_DIR "romfs:"                      /* game data is embedded in the .3dsx */
#define SAVE_DIR "sdmc:/3ds/kizumichi"         /* the only thing written to the SD card */
#define TOP_W 400
#define BOT_W 320
#define SCR_H 240

#define COL_BLACK  C2D_Color32(0x00, 0x00, 0x00, 0xff)
#define COL_BG     C2D_Color32(0x16, 0x0c, 0x0e, 0xff)
#define COL_PANEL  C2D_Color32(0x24, 0x14, 0x17, 0xff)
#define COL_ACCENT C2D_Color32(0xe2, 0x50, 0x5f, 0xff)
#define COL_TEXT   C2D_Color32(0xf4, 0xea, 0xea, 0xff)
#define COL_DIM    C2D_Color32(0x9a, 0x8a, 0x8c, 0xff)

typedef enum { APP_TITLE, APP_GAME, APP_SETTINGS, APP_CHAPTERS, APP_CODEX, APP_ERROR, APP_QUIT } AppState;
extern AppState g_app;
extern AppState g_settings_return;

typedef struct {
    int  text_speed;   /* 1..5 */
    int  text_size;    /* 0..2 (S, M, L) */
    bool skip_seen;    /* hold R / Skip button fast-forwards text you've already read */
    bool auto_adv;
    int  music_vol;    /* 0..10 */
    int  sfx_vol;      /* 0..10 */
    bool skip_battles; /* battles aren't ported yet, so this defaults to on */
} Settings;
extern Settings g_set;

typedef struct {
    u32 down, held, up;
    int tx, ty;                 /* last touch position */
    bool tdown, theld, tup;     /* touch edge/state */
    circlePosition cp;
} Input;

static inline bool in_rect(int x, int y, int rx, int ry, int rw, int rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}
static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
