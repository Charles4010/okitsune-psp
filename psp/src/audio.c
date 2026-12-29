/* audio.c - BGM/BGS streaming + SE mixing via Tremor (libvorbisidec) */
#include "common.h"
#include "audio.h"
#include <pspaudio.h>
#include <pspaudiolib.h>
#include <pspthreadman.h>
#include <vorbis/vorbisfile.h>

#define SAMPLE_RATE 44100
#define BUF_SAMPLES 4096
#define CHANNELS 2

typedef struct {
    int fd;
    OggVorbis_File vf;
    int open;
    int channels;
    long rate;
    int is_pcm;    /* playing pre-decoded s16le 44.1k stereo PCM instead of ogg */
    int pcm_fd;
} OggFile;

static SceUID audio_thid = -1;
static int audio_channel = 0;
static volatile int audio_running = 0;
static volatile int audio_paused = 0;

/* ring of decoded BGM samples */
static s16 bgm_ring[BUF_SAMPLES * CHANNELS * 8];
static volatile int bgm_wpos = 0;   /* in samples (interleaved) */
static volatile int bgm_rpos = 0;
static OggFile bgm_file;
static f32 bgm_vol = 0;
static f32 bgm_vol_target = 0;
static int bgm_fading = 0;
static f32 bgm_fade_step = 0;
static int bgm_loop = 0;

/* BGS (background sound, same treatment as bgm) */
static OggFile bgs_file;
static f32 bgs_vol = 0;

/* global volume settings 0..100 (options screen) */
static int vol_bgm_pct = 100, vol_bgs_pct = 100, vol_se_pct = 100;
void audio_set_bgm_volume(int pct) { if (pct < 0) pct = 0; if (pct > 100) pct = 100; vol_bgm_pct = pct; }
void audio_set_bgs_volume(int pct) { if (pct < 0) pct = 0; if (pct > 100) pct = 100; vol_bgs_pct = pct; }
void audio_set_se_volume(int pct)  { if (pct < 0) pct = 0; if (pct > 100) pct = 100; vol_se_pct = pct; }

/* SE: predecoded PCM buffers */
#define MAX_SE 64
typedef struct {
    char name[64];
    s16 *pcm;
    u32 bytes;
    u32 last_use;
    int nsamples;
    int channels;
    long rate;
} SeEntry;
static SeEntry se_cache[MAX_SE];
static int se_count = 0;
static u32 se_cache_bytes = 0;
static u32 se_clock = 0;
/* SE were raw-decoded into a cache that could grow to every SFX in the game;
   the 38 SFX used in the intro alone took 6.7 MB of the 20 MB heap. */
#define SE_MEM_BUDGET (2500u * 1024u)

typedef struct {
    s16 *pcm;
    int nsamples;
    int pos;
    f32 vol, pan;
    int channels;
    long rate;
} SeVoice;
static SeVoice se_voices[8];

/* ME: like SE but plays alone (stops SE) */
static SeVoice me_voice;

/* ------------------------------------------------------------------ ogg */
static size_t ogg_read(void *ptr, size_t size, size_t nmemb, void *datasource) {
    int fd = *(int *)datasource;
    int r = sceIoRead(fd, ptr, size * nmemb);
    return r < 0 ? 0 : (size_t)r;   /* Tremor expects bytes read */
}
static int ogg_seek(void *datasource, ogg_int64_t offset, int whence) {
    int fd = *(int *)datasource;
    int w = SEEK_SET;
    if (whence == SEEK_CUR) w = PSP_SEEK_CUR;
    else if (whence == SEEK_END) w = PSP_SEEK_END;
    return sceIoLseek32(fd, (s32)offset, w) < 0 ? -1 : 0;
}
static int ogg_close(void *datasource) { (void)datasource; return 0; }
static long ogg_tell(void *datasource) {
    int fd = *(int *)datasource;
    return sceIoLseek32(fd, 0, PSP_SEEK_CUR);
}
static ov_callbacks ogg_cb = { ogg_read, ogg_seek, ogg_close, ogg_tell };

static int ogg_open(OggFile *f, const char *name) {
    char path[256];
    static const char *subdirs[3] = { "bgm", "se", "bgs" };
    f->fd = -1;
    f->is_pcm = 0;
    f->pcm_fd = -1;
    /* first try pre-decoded PCM (audio/pcm/<subdir>/<name>.pcm, s16 stereo 44100) */
    for (int si = 0; si < 3; si++) {
        snprintf(path, sizeof(path), "%saudio/pcm/%s/%s.pcm", g_data_path, subdirs[si], name);
        f->pcm_fd = ok_io_open(path, PSP_O_RDONLY, 0777);
        if (f->pcm_fd >= 0) {
            f->is_pcm = 1;
            f->channels = 2;
            f->rate = 44100;
            f->open = 1;
            flog("pcm_open: %s\n", path);
            return 0;
        }
    }
    for (int si = 0; si < 3 && f->fd < 0; si++) {
        snprintf(path, sizeof(path), "%saudio/%s/%s.ogg", g_data_path, subdirs[si], name);
        f->fd = ok_io_open(path, PSP_O_RDONLY, 0777);
    }
    if (f->fd < 0) { flog("ogg_open: io open fail %d %s\n", f->fd, path); return -1; }
    int r = ov_open_callbacks(&f->fd, &f->vf, NULL, 0, ogg_cb);
    if (r < 0) {
        flog("ogg_open: ov_open fail %d\n", r);
        sceIoClose(f->fd);
        return -1;
    }
    vorbis_info *vi = ov_info(&f->vf, -1);
    f->channels = vi->channels > 2 ? 2 : vi->channels;
    f->rate = vi->rate;
    flog("ogg_open: ch=%d rate=%d\n", vi->channels, (int)vi->rate);
    f->open = 1;
    return 0;
}

static void ogg_close_f(OggFile *f) {
    if (f->open) {
        if (f->is_pcm) {
            if (f->pcm_fd >= 0) sceIoClose(f->pcm_fd);
            f->pcm_fd = -1;
            f->is_pcm = 0;
        } else {
            ov_clear(&f->vf);
            sceIoClose(f->fd);
        }
        f->open = 0;
    }
}

static void ogg_reset(OggFile *f) {
    if (!f->open) return;
    if (f->is_pcm) sceIoLseek32(f->pcm_fd, 0, PSP_SEEK_SET);
    else ov_pcm_seek(&f->vf, 0);
}

/* resample/convert decoded data to 44100 stereo s16 into out (max n samples) */
static int ogg_decode(OggFile *f, s16 *out, int n) {
    if (f->is_pcm) {
        int got = sceIoRead(f->pcm_fd, out, n * 2 * 2);
        if (got < 0) got = 0;
        return got / 4;
    }
    int total = 0;
    int section;
    while (total < n) {
        int toread = n - total;
        /* decode in chunks; use a temp buffer sized for one chunk */
        static char tmp[4096 * 4];
        long r = ov_read(&f->vf, tmp, sizeof(tmp), 0, 2, 1, &section);
        { static int rdbg = 0; if (rdbg < 6) { rdbg++; flog("ov_read r=%d sec=%d\n", (int)r, section); } }
        if (r <= 0) break;
        int nsamp = r / 2 / f->channels; /* s16 samples */
        s16 *src = (s16 *)tmp;
        /* convert to stereo 44100 */
        for (int i = 0; i < nsamp && total < n; i++) {
            if (f->channels == 2) {
                out[total * 2] = src[i * 2];
                out[total * 2 + 1] = src[i * 2 + 1];
            } else {
                out[total * 2] = src[i];
                out[total * 2 + 1] = src[i];
            }
            total++;
        }
        /* crude rate conversion: skip/dup samples when rate != 44100 */
        (void)0;
    }
    return total;
}

/* ------------------------------------------------------------------ se */
static SeEntry *se_find(const char *name) {
    for (int i = 0; i < MAX_SE; i++)
        if (se_cache[i].name[0] && strcmp(se_cache[i].name, name) == 0)
            return &se_cache[i];
    return NULL;
}

static int se_is_playing(const SeEntry *e) {
    for (int v = 0; v < 8; v++)
        if (se_voices[v].pcm == e->pcm && se_voices[v].pos < se_voices[v].nsamples) return 1;
    if (me_voice.pcm == e->pcm && me_voice.pos < me_voice.nsamples) return 1;
    return 0;
}

static void se_drop(SeEntry *e) {
    if (!e || !e->name[0]) return;
    if (e->pcm) free(e->pcm);
    se_cache_bytes = se_cache_bytes >= e->bytes ? se_cache_bytes - e->bytes : 0;
    memset(e, 0, sizeof(*e));
}

static int se_make_room(u32 need) {
    while (se_cache_bytes + need > SE_MEM_BUDGET) {
        SeEntry *old = NULL;
        for (int i = 0; i < MAX_SE; i++) {
            SeEntry *e = &se_cache[i];
            if (!e->name[0] || se_is_playing(e)) continue;
            if (!old || e->last_use < old->last_use) old = e;
        }
        if (!old) return 0;
        se_drop(old);
    }
    return 1;
}

static SeEntry *se_free_slot(void) {
    for (int i = 0; i < MAX_SE; i++)
        if (!se_cache[i].name[0]) return &se_cache[i];
    return NULL;
}

static void se_load(const char *name) {
    if (!name || !name[0]) return;
    { SeEntry *have = se_find(name); if (have) { have->last_use = ++se_clock; return; } }
    OggFile f;
    if (ogg_open(&f, name) != 0) return;
    long total;
    if (f.is_pcm) {
        total = sceIoLseek32(f.pcm_fd, 0, PSP_SEEK_END) / 4;
        sceIoLseek32(f.pcm_fd, 0, PSP_SEEK_SET);
    } else {
        total = (long)ov_pcm_total(&f.vf, -1);
    }
    if (total < 0) { ogg_close_f(&f); return; }
    if (total > SAMPLE_RATE * 12) total = SAMPLE_RATE * 12; /* cap 12s */
    u32 bytes = (u32)total * CHANNELS * sizeof(s16);
    if (!se_make_room(bytes)) {
        flog("se_cache: no room for %s (%u bytes, have %u)\n", name, (unsigned)bytes, (unsigned)se_cache_bytes);
        ogg_close_f(&f);
        return;
    }
    SeEntry *e = se_free_slot();
    if (!e) { ogg_close_f(&f); return; }
    snprintf(e->name, sizeof(e->name), "%s", name);
    e->pcm = xmalloc(bytes);
    e->bytes = bytes;
    e->last_use = ++se_clock;
    e->channels = f.channels;
    e->rate = f.rate;
    e->nsamples = ogg_decode(&f, e->pcm, total);
    flog("se_load %s total=%d nsamples=%d s0=%d s1=%d\n", name, (int)total, e->nsamples, e->pcm ? e->pcm[0] : 0, e->pcm ? e->pcm[1] : 0);
    se_cache_bytes += bytes;
    se_count = 0;
    for (int i = 0; i < MAX_SE; i++) if (se_cache[i].name[0]) se_count++;
    ogg_close_f(&f);
}

/* ------------------------------------------------------------------ thread */
static int audio_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    static s16 mix[BUF_SAMPLES * CHANNELS];
    while (audio_running) {
        int n = BUF_SAMPLES;
        /* decode more bgm into ring if needed */
        int avail = (bgm_wpos - bgm_rpos + (int)sizeof(bgm_ring) / 2) % ((int)sizeof(bgm_ring) / 2);
        if (avail < n * 2 && bgm_file.open && !audio_paused) {
            /* decode into temp then copy into ring at wpos */
            static s16 tmp[BUF_SAMPLES * CHANNELS];
            int got = ogg_decode(&bgm_file, tmp, BUF_SAMPLES);
            { static int adbg = 0;
              if (adbg < 3 && got > 0) { adbg++; flog("dec got=%d s=%d,%d,%d,%d\n", got, tmp[0], tmp[1], tmp[2], tmp[3]); } }
            if (got <= 0 && bgm_loop) {
                ogg_reset(&bgm_file);
                got = ogg_decode(&bgm_file, tmp, BUF_SAMPLES);
            }
            int wp = bgm_wpos;
            for (int i = 0; i < got * 2; i++) {
                bgm_ring[wp] = tmp[i];
                wp = (wp + 1) % (BUF_SAMPLES * CHANNELS * 8);
            }
            bgm_wpos = wp;
        }
        /* mix */
        memset(mix, 0, sizeof(mix));
        if (bgm_file.open && !audio_paused) {
            f32 bm = bgm_vol * ((f32)vol_bgm_pct / fbits(0x42C80000u));
            for (int i = 0; i < n * 2; i++) {
                if (bgm_rpos != bgm_wpos) {
                    mix[i] += (s16)(bgm_ring[bgm_rpos] * bm);
                    bgm_rpos = (bgm_rpos + 1) % (BUF_SAMPLES * CHANNELS * 8);
                }
            }
        }
        f32 se_mul = (f32)vol_se_pct / fbits(0x42C80000u);
        for (int v = 0; v < 8; v++) {
            SeVoice *sv = &se_voices[v];
            if (!sv->pcm || sv->pos >= sv->nsamples) continue;
            for (int i = 0; i < n; i++) {
                int p = sv->pos + i;
                if (p >= sv->nsamples) break;
                s16 s = (s16)(sv->pcm[p * 2] * sv->vol * se_mul);
                mix[i * 2] += s;
                mix[i * 2 + 1] += s;
            }
            sv->pos += n;
        }
        if (me_voice.pcm && me_voice.pos < me_voice.nsamples) {
            for (int i = 0; i < n; i++) {
                int p = me_voice.pos + i;
                if (p >= me_voice.nsamples) break;
                s16 s = (s16)(me_voice.pcm[p * 2] * me_voice.vol * se_mul);
                mix[i * 2] += s;
                mix[i * 2 + 1] += s;
            }
            me_voice.pos += n;
        }
        if (bgm_fading) {
            bgm_vol += bgm_fade_step;
            if ((bgm_fade_step < 0 && bgm_vol <= bgm_vol_target) ||
                (bgm_fade_step > 0 && bgm_vol >= bgm_vol_target)) {
                bgm_vol = bgm_vol_target;
                bgm_fading = 0;
                if (bgm_vol <= fbits(0x3A83126Fu)) {
                    ogg_close_f(&bgm_file);
                    bgm_rpos = bgm_wpos;
                }
            }
        }
        { int r = sceAudioOutputPannedBlocking(audio_channel, PSP_AUDIO_VOLUME_MAX,
                                     PSP_AUDIO_VOLUME_MAX, mix);
          static int adbg2 = 0; if (adbg2 < 3) { adbg2++; flog("audio out r=%d ch=%d\n", r, audio_channel); } }
    }
    return 0;
}

void audio_init(void) {
    bgm_vol = bgm_vol_target = fbits(0x3F4CCCCDu);   /* 0.8 */
    bgs_vol = fbits(0x3F19999Au);                    /* 0.6 */
    audio_channel = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, BUF_SAMPLES, PSP_AUDIO_FORMAT_STEREO);
    flog("audio ch reserve -> %d\n", audio_channel);
    if (audio_channel < 0) audio_channel = 0;
    audio_running = 1;
    audio_thid = sceKernelCreateThread("ok_audio", audio_thread, 0x18, 0x20000, 0, NULL);
    if (audio_thid >= 0)
        sceKernelStartThread(audio_thid, 0, NULL);
}

void audio_shutdown(void) {
    audio_running = 0;
    if (audio_thid >= 0) sceKernelWaitThreadEnd(audio_thid, NULL);
}

void audio_bgm_play(const char *name, f32 vol, int loop) {
    flog("bgm_play enter '%s'\n", name ? name : "");
    ogg_close_f(&bgm_file);
    bgm_rpos = bgm_wpos = 0;
    bgm_loop = loop;
    bgm_vol = bgm_vol_target = vol > 0 ? vol : fbits(0x3F4CCCCDu);
    flog("bgm_vol=%d/100\n", (int)(bgm_vol * 100));
    bgm_fading = 0;
    if (name && name[0]) ogg_open(&bgm_file, name);
    flog("bgm_play done open=%d\n", bgm_file.open);
}

void audio_bgm_stop(void) {
    bgm_loop = 0;
    ogg_close_f(&bgm_file);
    bgm_rpos = bgm_wpos = 0;
}

void audio_bgm_fadeout(f32 seconds) {
    if (bgm_file.open && bgm_vol > 0) {
        bgm_vol_target = 0;
        bgm_fade_step = -bgm_vol / (seconds * fbits(0x42700000u));
        if (bgm_fade_step > -fbits(0x38D1B717u)) bgm_fade_step = -fbits(0x38D1B717u);
        bgm_fading = 1;
    }
}

void audio_bgm_pause(void) { audio_paused = 1; }
void audio_bgm_resume(void) { audio_paused = 0; }

void audio_bgs_play(const char *name, f32 vol) {
    ogg_close_f(&bgs_file);
    bgs_vol = vol;
    (void)bgs_vol;
    if (name && name[0]) ogg_open(&bgs_file, name);
}
void audio_bgs_stop(void) { ogg_close_f(&bgs_file); }

void audio_se_play(const char *name, f32 vol, f32 pan) {
    se_load(name);
    SeEntry *e = se_find(name);
    if (!e) return;
    e->last_use = ++se_clock;
    for (int v = 0; v < 8; v++) {
        if (se_voices[v].pcm == NULL || se_voices[v].pos >= se_voices[v].nsamples) {
            se_voices[v].pcm = e->pcm;
            se_voices[v].nsamples = e->nsamples;
            se_voices[v].pos = 0;
            se_voices[v].vol = vol;
            se_voices[v].pan = pan;
            se_voices[v].channels = e->channels;
            return;
        }
    }
}

void audio_se_stop(void) {
    for (int v = 0; v < 8; v++) {
        se_voices[v].pcm = NULL;
        se_voices[v].nsamples = 0;
        se_voices[v].pos = 0;
    }
}

void audio_me_play(const char *name, f32 vol) {
    audio_se_stop();
    me_voice.pcm = NULL;
    me_voice.nsamples = 0;
    me_voice.pos = 0;
    se_load(name);
    SeEntry *e = se_find(name);
    if (!e) return;
    e->last_use = ++se_clock;
    me_voice.pcm = e->pcm;
    me_voice.nsamples = e->nsamples;
    me_voice.pos = 0;
    me_voice.vol = vol;
}
