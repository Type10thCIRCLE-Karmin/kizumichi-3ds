#include "gfx.h"

static C3D_RenderTarget *s_top, *s_bot;
static C2D_TextBuf s_buf, s_mbuf;
static float s_w = TOP_W;
#define Z 0.5f

void gfx_init(void) {
    gfxInitDefault();
    gfxSet3D(false);
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    s_top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    s_bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    s_buf  = C2D_TextBufNew(8192);
    s_mbuf = C2D_TextBufNew(1024);
}

void gfx_exit(void) {
    C2D_TextBufDelete(s_buf);
    C2D_TextBufDelete(s_mbuf);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
}

void gfx_frame_begin(void) { C3D_FrameBegin(C3D_FRAME_SYNCDRAW); C2D_TextBufClear(s_buf); }
void gfx_frame_end(void)   { C3D_FrameEnd(0); }
void gfx_top(u32 clear)    { C2D_TargetClear(s_top, clear); C2D_SceneBegin(s_top); s_w = TOP_W; }
void gfx_bottom(u32 clear) { C2D_TargetClear(s_bot, clear); C2D_SceneBegin(s_bot); s_w = BOT_W; }

/* ---------- images ---------- */
void data_path(char *out, size_t cap, const char *dir, const char *name, const char *ext) {
    snprintf(out, cap, DATA_DIR "/%s/%s%s", dir, name, ext);
}

bool img_load(Img *im, const char *path) {
    memset(im, 0, sizeof *im);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    u8 h[12];
    if (fread(h, 1, 12, f) != 12 || memcmp(h, "KIMG", 4) != 0) { fclose(f); return false; }
    int w = h[4] | (h[5] << 8), ht = h[6] | (h[7] << 8);
    int tw = h[8] | (h[9] << 8), th = h[10] | (h[11] << 8);
    size_t sz = (size_t)tw * th * 4;
    u32 *buf = linearAlloc(sz);
    if (!buf) { fclose(f); return false; }
    size_t rd = fread(buf, 1, sz, f);
    fclose(f);
    if (rd != sz || !C3D_TexInit(&im->tex, tw, th, GPU_RGBA8)) { linearFree(buf); return false; }
    C3D_TexSetFilter(&im->tex, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&im->tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    GSPGPU_FlushDataCache(buf, sz);
    C3D_SyncDisplayTransfer(buf, GX_BUFFER_DIM(tw, th), (u32 *)im->tex.data, GX_BUFFER_DIM(tw, th),
        GX_TRANSFER_FLIP_VERT(1) | GX_TRANSFER_OUT_TILED(1) | GX_TRANSFER_RAW_COPY(0) |
        GX_TRANSFER_IN_FORMAT(GPU_RGBA8) | GX_TRANSFER_OUT_FORMAT(GPU_RGBA8) |
        GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO));
    linearFree(buf);
    im->sub.width = (u16)w;  im->sub.height = (u16)ht;
    im->sub.left = 0.0f;     im->sub.top = 1.0f;
    im->sub.right = (float)w / tw;  im->sub.bottom = 1.0f - (float)ht / th;
    im->img.tex = &im->tex;  im->img.subtex = &im->sub;
    im->w = w; im->h = ht;   im->ok = true;
    return true;
}

void img_free(Img *im) {
    if (im->ok) C3D_TexDelete(&im->tex);
    memset(im, 0, sizeof *im);
}

void img_draw(const Img *im, float x, float y, float alpha) {
    if (!im->ok || alpha <= 0.0f) return;
    if (alpha >= 0.995f) {
        C2D_DrawImageAt(im->img, x, y, Z, NULL, 1.0f, 1.0f);
    } else {
        C2D_ImageTint t;
        C2D_AlphaImageTint(&t, alpha);
        C2D_DrawImageAt(im->img, x, y, Z, &t, 1.0f, 1.0f);
    }
}

/* ---------- primitives ---------- */
void gfx_rect(float x, float y, float w, float h, u32 color) { C2D_DrawRectSolid(x, y, Z, w, h, color); }

void gfx_overlay(u32 rgb_color, float alpha) {
    if (alpha <= 0.0f) return;
    if (alpha > 1.0f) alpha = 1.0f;
    u32 c = (rgb_color & 0x00ffffffu) | ((u32)(alpha * 255.0f) << 24);
    C2D_DrawRectSolid(0, 0, Z, s_w, SCR_H, c);
}

/* ---------- text ---------- */
void gfx_text(const char *s, float x, float y, float scale, u32 color) {
    C2D_Text t;
    C2D_TextParse(&t, s_buf, s);
    C2D_DrawText(&t, C2D_WithColor, x, y, Z, scale, scale, color);
}

void gfx_text_n(const char *s, int bytes, float x, float y, float scale, u32 color) {
    char tmp[512];
    if (bytes > (int)sizeof tmp - 1) bytes = sizeof tmp - 1;
    memcpy(tmp, s, bytes);
    tmp[bytes] = 0;
    gfx_text(tmp, x, y, scale, color);
}

float gfx_text_width(const char *s, float scale) {
    C2D_Text t;
    float w = 0, h = 0;
    C2D_TextBufClear(s_mbuf);
    C2D_TextParse(&t, s_mbuf, s);
    C2D_TextGetDimensions(&t, scale, scale, &w, &h);
    return w;
}

void gfx_text_center(const char *s, float cx, float y, float scale, u32 color) {
    gfx_text(s, cx - gfx_text_width(s, scale) * 0.5f, y, scale, color);
}

float gfx_line_h(float scale) { return fontGetInfo(NULL)->lineFeed * scale; }

int utf8_len(const char *s) {
    unsigned char c = (unsigned char)*s;
    if (c < 0x80) return 1;
    if ((c >> 5) == 0x6) return 2;
    if ((c >> 4) == 0xE) return 3;
    if ((c >> 3) == 0x1E) return 4;
    return 1;
}

int utf8_count(const char *s) {
    int n = 0;
    while (*s) { s += utf8_len(s); n++; }
    return n;
}

int gfx_wrap(const char *text, float scale, float max_w, char *out, size_t cap,
             const char **lines, int max_lines) {
    int n = 0;
    size_t o = 0;
    float space_w = gfx_text_width(" ", scale);
    if (space_w < 1.0f) space_w = 4.0f * scale * 2.0f;
    float cur_w = 0;
    size_t line_start = 0;
    bool line_open = false;
    const char *p = text;

    #define CLOSE_LINE() do { if (line_open) { if (o + 1 >= cap) goto done; out[o++] = 0; line_open = false; } } while (0)
    #define OPEN_LINE()  do { if (n >= max_lines || o + 1 >= cap) goto done; line_start = o; lines[n++] = out + o; line_open = true; cur_w = 0; } while (0)

    while (*p) {
        if (*p == '\n') {                       /* explicit break */
            if (!line_open) OPEN_LINE();
            CLOSE_LINE();
            p++;
            continue;
        }
        if (*p == ' ') { p++; continue; }
        const char *we = p;
        while (*we && *we != ' ' && *we != '\n') we++;
        size_t wl = (size_t)(we - p);
        char word[160];
        if (wl > sizeof word - 1) wl = sizeof word - 1;
        memcpy(word, p, wl);
        word[wl] = 0;
        float ww = gfx_text_width(word, scale);

        if (line_open && cur_w + space_w + ww > max_w) CLOSE_LINE();
        if (!line_open) OPEN_LINE();
        else { if (o + 1 >= cap) goto done; out[o++] = ' '; cur_w += space_w; }
        if (o + wl + 1 >= cap) goto done;
        memcpy(out + o, word, wl);
        o += wl;
        cur_w += ww;
        p = we;
    }
done:
    (void)line_start;
    if (line_open && o < cap) out[o++] = 0;
    return n;
    #undef CLOSE_LINE
    #undef OPEN_LINE
}
