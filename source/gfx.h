#pragma once
#include "common.h"

typedef struct {
    C3D_Tex tex;
    Tex3DS_SubTexture sub;
    C2D_Image img;
    int w, h;
    bool ok;
} Img;

#define WRAP_MAX_LINES 96

void  gfx_init(void);
void  gfx_exit(void);
void  gfx_frame_begin(void);
void  gfx_frame_end(void);
void  gfx_top(u32 clear);
void  gfx_bottom(u32 clear);

bool  img_load(Img *im, const char *path);
void  img_free(Img *im);
void  img_draw(const Img *im, float x, float y, float alpha);

void  gfx_rect(float x, float y, float w, float h, u32 color);
void  gfx_overlay(u32 rgb_color, float alpha);          /* full-screen tint on current target */
void  gfx_text(const char *s, float x, float y, float scale, u32 color);
void  gfx_text_n(const char *s, int bytes, float x, float y, float scale, u32 color);
void  gfx_text_center(const char *s, float cx, float y, float scale, u32 color);
float gfx_text_width(const char *s, float scale);
float gfx_line_h(float scale);

/* Word-wraps text into NUL-separated lines inside `out`; returns number of lines. */
int   gfx_wrap(const char *text, float scale, float max_w, char *out, size_t cap,
               const char **lines, int max_lines);
int   utf8_len(const char *s);                          /* bytes in the codepoint starting at s */
int   utf8_count(const char *s);                        /* codepoints in s */

void  data_path(char *out, size_t cap, const char *dir, const char *name, const char *ext);
