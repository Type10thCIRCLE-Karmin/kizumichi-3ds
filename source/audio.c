#include "audio.h"

#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"

#define MUSIC_CH 0
#define SFX_CH   1
#define NBUF 4
#define BUF_FRAMES 4096          /* sample frames per buffer */
#define FADE_STEPS 36            /* ~0.6s at a 16 ms loop */

static bool s_ok;
static Thread s_thread;
static volatile bool s_quit;
static LightLock s_lock;

/* requests (guarded by s_lock) */
static char s_want_music[96];
static bool s_want_music_set;
static char s_want_sfx[96];
static bool s_want_sfx_set;
static volatile float s_music_gain = 0.8f, s_sfx_gain = 0.8f;
static char s_cur_name[96];       /* what the main thread believes is playing */

/* thread-owned state */
static stb_vorbis *s_vf;
static int s_vch;
static ndspWaveBuf s_wb[NBUF];
static s16 *s_pcm[NBUF];
static float s_vol, s_tgt;
static bool s_fading_out;
static char s_next_path[160];
static bool s_next_valid;

static ndspWaveBuf s_sfx_wb;
static s16 *s_sfx_pcm;

static void set_mix(int ch, float v) {
    float mix[12] = {0};
    mix[0] = mix[1] = v;
    ndspChnSetMix(ch, mix);
}

static void close_music(void) {
    ndspChnReset(MUSIC_CH);
    if (s_vf) { stb_vorbis_close(s_vf); s_vf = NULL; }
    for (int i = 0; i < NBUF; i++) { memset(&s_wb[i], 0, sizeof s_wb[i]); s_wb[i].status = NDSP_WBUF_DONE; }
}

static bool open_music(const char *path) {
    int err = 0;
    s_vf = stb_vorbis_open_filename(path, &err, NULL);
    if (!s_vf) return false;
    stb_vorbis_info info = stb_vorbis_get_info(s_vf);
    s_vch = info.channels > 2 ? 2 : info.channels;
    ndspChnReset(MUSIC_CH);
    ndspChnSetInterp(MUSIC_CH, NDSP_INTERP_LINEAR);
    ndspChnSetRate(MUSIC_CH, (float)info.sample_rate);
    ndspChnSetFormat(MUSIC_CH, s_vch == 2 ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);
    set_mix(MUSIC_CH, 0.0f);
    for (int i = 0; i < NBUF; i++) { memset(&s_wb[i], 0, sizeof s_wb[i]); s_wb[i].status = NDSP_WBUF_DONE; }
    return true;
}

static void feed_music(void) {
    if (!s_vf) return;
    for (int i = 0; i < NBUF; i++) {
        if (s_wb[i].status != NDSP_WBUF_DONE && s_wb[i].status != NDSP_WBUF_FREE) continue;
        int n = stb_vorbis_get_samples_short_interleaved(s_vf, s_vch, s_pcm[i], BUF_FRAMES * s_vch);
        if (n == 0) {                                   /* end of track: loop */
            stb_vorbis_seek_start(s_vf);
            n = stb_vorbis_get_samples_short_interleaved(s_vf, s_vch, s_pcm[i], BUF_FRAMES * s_vch);
            if (n == 0) return;
        }
        memset(&s_wb[i], 0, sizeof s_wb[i]);
        s_wb[i].data_pcm16 = s_pcm[i];
        s_wb[i].nsamples = n;
        DSP_FlushDataCache(s_pcm[i], n * s_vch * sizeof(s16));
        ndspChnWaveBufAdd(MUSIC_CH, &s_wb[i]);
    }
}

static void play_sfx(const char *path) {
    ndspChnReset(SFX_CH);
    if (s_sfx_pcm) { linearFree(s_sfx_pcm); s_sfx_pcm = NULL; }
    int ch = 0, rate = 0;
    short *out = NULL;
    int n = stb_vorbis_decode_filename(path, &ch, &rate, &out);
    if (n <= 0 || !out) { free(out); return; }
    size_t bytes = (size_t)n * ch * sizeof(s16);
    s_sfx_pcm = linearAlloc(bytes);
    if (!s_sfx_pcm) { free(out); return; }
    memcpy(s_sfx_pcm, out, bytes);
    free(out);
    ndspChnSetInterp(SFX_CH, NDSP_INTERP_LINEAR);
    ndspChnSetRate(SFX_CH, (float)rate);
    ndspChnSetFormat(SFX_CH, ch == 2 ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);
    set_mix(SFX_CH, s_sfx_gain);
    memset(&s_sfx_wb, 0, sizeof s_sfx_wb);
    s_sfx_wb.data_pcm16 = s_sfx_pcm;
    s_sfx_wb.nsamples = n;
    DSP_FlushDataCache(s_sfx_pcm, bytes);
    ndspChnWaveBufAdd(SFX_CH, &s_sfx_wb);
}

static void audio_thread(void *arg) {
    (void)arg;
    while (!s_quit) {
        LightLock_Lock(&s_lock);
        bool wm = s_want_music_set, ws = s_want_sfx_set;
        char music[96], sfx[96];
        strcpy(music, s_want_music);
        strcpy(sfx, s_want_sfx);
        s_want_music_set = s_want_sfx_set = false;
        LightLock_Unlock(&s_lock);

        if (wm) {
            if (music[0]) snprintf(s_next_path, sizeof s_next_path, DATA_DIR "/bgm/%s.ogg", music);
            s_next_valid = music[0] != 0;
            if (s_vf) s_fading_out = true;
            else if (s_next_valid) { if (open_music(s_next_path)) { s_vol = 0; s_tgt = 1; } s_next_valid = false; }
        }
        if (ws && sfx[0]) {
            char p[160];
            snprintf(p, sizeof p, DATA_DIR "/sfx/%s.ogg", sfx);
            play_sfx(p);
        }

        if (s_fading_out) {
            s_vol -= 1.0f / FADE_STEPS;
            if (s_vol <= 0.0f) {
                s_vol = 0;
                s_fading_out = false;
                close_music();
                if (s_next_valid) {
                    if (open_music(s_next_path)) { s_tgt = 1; }
                    s_next_valid = false;
                }
            }
        } else if (s_vf) {
            if (s_vol < s_tgt) { s_vol += 1.0f / FADE_STEPS; if (s_vol > s_tgt) s_vol = s_tgt; }
        }
        if (s_vf) { set_mix(MUSIC_CH, s_vol * s_music_gain); feed_music(); }
        set_mix(SFX_CH, s_sfx_gain);
        svcSleepThread(16 * 1000 * 1000LL);
    }
    close_music();
    ndspChnReset(SFX_CH);
}

void audio_apply_volumes(void) {
    s_music_gain = g_set.music_vol / 10.0f;
    s_sfx_gain   = g_set.sfx_vol / 10.0f;
}

void audio_init(void) {
    LightLock_Init(&s_lock);
    if (R_FAILED(ndspInit())) { s_ok = false; return; }     /* needs dspfirm.cdc dumped on the console */
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    for (int i = 0; i < NBUF; i++) {
        s_pcm[i] = linearAlloc(BUF_FRAMES * 2 * sizeof(s16));
        s_wb[i].status = NDSP_WBUF_DONE;
    }
    audio_apply_volumes();
    s_ok = true;
    APT_SetAppCpuTimeLimit(30);
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    s_thread = threadCreate(audio_thread, NULL, 32 * 1024, prio - 1, 1, false);
    if (!s_thread) s_thread = threadCreate(audio_thread, NULL, 32 * 1024, prio - 1, -2, false);
    if (!s_thread) s_ok = false;
}

void audio_exit(void) {
    if (!s_ok) return;
    s_quit = true;
    if (s_thread) { threadJoin(s_thread, U64_MAX); threadFree(s_thread); }
    if (s_sfx_pcm) linearFree(s_sfx_pcm);
    for (int i = 0; i < NBUF; i++) linearFree(s_pcm[i]);
    ndspExit();
}

void audio_music(const char *id) {
    if (!s_ok) return;
    const char *want = (id && strcmp(id, "none")) ? id : "";
    if (!strcmp(want, s_cur_name)) return;
    strncpy(s_cur_name, want, sizeof s_cur_name - 1);
    LightLock_Lock(&s_lock);
    strncpy(s_want_music, want, sizeof s_want_music - 1);
    s_want_music_set = true;
    LightLock_Unlock(&s_lock);
}

void audio_sfx(const char *id) {
    if (!s_ok || !id || !id[0] || !strcmp(id, "none")) return;
    LightLock_Lock(&s_lock);
    strncpy(s_want_sfx, id, sizeof s_want_sfx - 1);
    s_want_sfx_set = true;
    LightLock_Unlock(&s_lock);
}
