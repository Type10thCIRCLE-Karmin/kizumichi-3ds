#include "common.h"
#include "gfx.h"
#include "audio.h"
#include "save.h"
#include "codex.h"
#include "game.h"
#include "menus.h"

AppState g_app = APP_TITLE;
AppState g_settings_return = APP_TITLE;

static bool data_present(void) {
    FILE *f = fopen(DATA_DIR "/scn/_index.txt", "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

static void on_enter(AppState now, AppState before) {
    switch (now) {
    case APP_TITLE:    title_enter(); break;
    case APP_CHAPTERS: chapters_enter(); break;
    case APP_SETTINGS: settings_enter(); break;
    case APP_CODEX:    codex_enter(); break;
    case APP_GAME:     if (before == APP_SETTINGS) game_resume(); break;
    default: break;
    }
}

int main(void) {
    gfx_init();
    bool romfs_ok = R_SUCCEEDED(romfsInit());
    osSetSpeedupEnable(true);
    save_load();
    codex_load();
    audio_init();
    audio_apply_volumes();

    bool have_data = romfs_ok && data_present();
    if (!have_data) g_app = APP_ERROR;

    AppState last = (AppState)-1;
    int tx = 0, ty = 0;
    while (aptMainLoop() && g_app != APP_QUIT) {
        hidScanInput();
        Input in = { .down = hidKeysDown(), .held = hidKeysHeld(), .up = hidKeysUp() };
        if (in.held & KEY_TOUCH) { touchPosition t; hidTouchRead(&t); tx = t.px; ty = t.py; }
        in.tx = tx; in.ty = ty;
        in.tdown = in.down & KEY_TOUCH;
        in.theld = in.held & KEY_TOUCH;
        in.tup   = in.up & KEY_TOUCH;
        hidCircleRead(&in.cp);

        if (g_app != last) { AppState before = last; last = g_app; on_enter(g_app, before); }

        switch (g_app) {
        case APP_TITLE:    title_update(&in); break;
        case APP_GAME:     game_update(&in); break;
        case APP_SETTINGS: settings_update(&in); break;
        case APP_CHAPTERS: chapters_update(&in); break;
        case APP_CODEX:    codex_update(&in); break;
        case APP_ERROR:    if (in.down & KEY_START) g_app = APP_QUIT; break;
        default: break;
        }

        gfx_frame_begin();
        switch (g_app) {
        case APP_TITLE:    title_draw_top(); title_draw_bottom(); break;
        case APP_GAME:     game_draw_top(); game_draw_bottom(); break;
        case APP_SETTINGS: settings_draw_top(); settings_draw_bottom(); break;
        case APP_CHAPTERS: chapters_draw_top(); chapters_draw_bottom(); break;
        case APP_CODEX:    codex_draw_top(); codex_draw_bottom(); break;
        case APP_ERROR:
            error_draw("The game data embedded in this .3dsx couldn't be read. Make sure you launched kizumichi.3dsx "
                       "from the Homebrew Launcher (not a cut-down copy), or rebuild it with the romfs folder present.");
            break;
        default: break;
        }
        gfx_frame_end();
    }

    if (have_data) save_write();
    audio_exit();
    if (romfs_ok) romfsExit();
    gfx_exit();
    return 0;
}
