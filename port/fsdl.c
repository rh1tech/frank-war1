/*
 * frank-war1 — the SDL3 subset war1 uses, on plat.h.
 *
 * The renderer draws into the platform's 320x200 RGB565 frame. war1 works
 * in float coordinates with a canvas-style transform (war_render.c); every
 * primitive here rounds to whole pixels and clips to the frame.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: Zlib
 */
#include "SDL3/SDL.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "plat.h"

#ifndef FSDL_HOT
#define FSDL_HOT
#endif

#define W PLAT_W
#define H PLAT_H

/* ------------------------------------------------------------------ init */

static const char *last_error = "";

bool SDL_Init(SDL_InitFlags flags) {
    (void)flags;
    return plat_init();
}

void SDL_Quit(void) {}

const char *SDL_GetError(void) { return last_error; }

/* ------------------------------------------------- time, random, strings */

uint64_t SDL_GetTicksNS(void) { return plat_time_ns(); }

void SDL_Delay(uint32_t ms) { plat_sleep_ms(ms); }

/* PCG32: the same quality as SDL's generator, no floating point. */
static uint64_t rng_state = 0x853c49e6748fea9bull;

static uint32_t pcg32(uint64_t *s) {
    uint64_t old = *s;
    *s = old * 6364136223846793005ull + 1442695040888963407ull;
    uint32_t x = (uint32_t)(((old >> 18) ^ old) >> 27);
    uint32_t r = (uint32_t)(old >> 59);
    return (x >> r) | (x << ((32 - r) & 31));
}

int32_t SDL_rand_r(uint64_t *state, int32_t n) {
    if (n <= 0) return 0;
    return (int32_t)(((uint64_t)pcg32(state) * (uint32_t)n) >> 32);
}

int32_t SDL_rand(int32_t n) { return SDL_rand_r(&rng_state, n); }

uint64_t fsdl_rngState(void) { return rng_state; }
void fsdl_setRngState(uint64_t s) { rng_state = s; }

float SDL_randf(void) { return (float)(pcg32(&rng_state) >> 8) * (1.0f / 16777216.0f); }

size_t SDL_strlcpy(char *dst, const char *src, size_t maxlen) {
    size_t n = strlen(src);
    if (maxlen) {
        size_t c = n < maxlen - 1 ? n : maxlen - 1;
        memcpy(dst, src, c);
        dst[c] = 0;
    }
    return n;
}

uint32_t SDL_StepUTF8(const char **pstr, size_t *pslen) {
    const unsigned char *s = (const unsigned char *)*pstr;
    size_t left = pslen ? *pslen : 4;
    if (!left || !*s) return 0;
    uint32_t c = *s;
    int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    if ((size_t)n > left) n = (int)left;
    if (n > 1) {
        c &= 0x3Fu >> (n - 1);
        for (int i = 1; i < n; i++) c = c << 6 | (s[i] & 0x3F);
    }
    *pstr += n;
    if (pslen) *pslen -= (size_t)n;
    return c;
}

/* ------------------------------------------------------------------- log */

#ifndef FSDL_LOG_MIN
#define FSDL_LOG_MIN SDL_LOG_PRIORITY_INFO
#endif
static SDL_LogPriority log_min = FSDL_LOG_MIN;

void SDL_SetLogPriority(int category, SDL_LogPriority priority) {
    (void)category;
    /* The game asks for DEBUG; never go below the build's floor. */
    log_min = priority > FSDL_LOG_MIN ? priority : FSDL_LOG_MIN;
}

void SDL_LogMessage(int category, SDL_LogPriority priority, const char *fmt, ...) {
    (void)category;
    if (priority < log_min) return;
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    plat_log(priority, line);
}

/* ----------------------------------------------------------------- mutex */

SDL_Mutex *SDL_CreateMutex(void) { return (SDL_Mutex *)plat_mutex_create(); }
void SDL_DestroyMutex(SDL_Mutex *m) { if (m) plat_mutex_destroy(m); }
void SDL_LockMutex(SDL_Mutex *m) { if (m) plat_mutex_lock(m); }
void SDL_UnlockMutex(SDL_Mutex *m) { if (m) plat_mutex_unlock(m); }

/* ----------------------------------------------------------------- files */

SDL_IOStream *SDL_IOFromFile(const char *file, const char *mode) {
    FILE *f = fopen(file, mode);
    if (!f) last_error = "cannot open file";
    return (SDL_IOStream *)f;
}

int64_t SDL_GetIOSize(SDL_IOStream *s) {
    FILE *f = (FILE *)s;
    long pos = ftell(f);
    if (fseek(f, 0, SEEK_END) != 0) return -1;
    long size = ftell(f);
    fseek(f, pos, SEEK_SET);
    return size;
}

size_t SDL_ReadIO(SDL_IOStream *s, void *ptr, size_t size) { return fread(ptr, 1, size, (FILE *)s); }
size_t SDL_WriteIO(SDL_IOStream *s, const void *ptr, size_t size) { return fwrite(ptr, 1, size, (FILE *)s); }
bool SDL_CloseIO(SDL_IOStream *s) { return fclose((FILE *)s) == 0; }

/* -------------------------------------------------------- window, misc */

struct SDL_Window { int dummy; };
struct SDL_Surface { int dummy; };
static struct SDL_Window the_window;

SDL_Window *SDL_CreateWindow(const char *title, int w, int h, uint64_t flags) {
    (void)title; (void)w; (void)h; (void)flags;
    return &the_window;
}
void SDL_DestroyWindow(SDL_Window *w) { (void)w; }
bool SDL_SetWindowSize(SDL_Window *w, int width, int height) { (void)w; (void)width; (void)height; return true; }
bool SDL_SetWindowTitle(SDL_Window *w, const char *title) { (void)w; (void)title; return true; }
bool SDL_SetWindowIcon(SDL_Window *w, SDL_Surface *icon) { (void)w; (void)icon; return true; }
bool SDL_SetWindowMouseGrab(SDL_Window *w, bool grabbed) { (void)w; (void)grabbed; return true; }
SDL_Surface *SDL_CreateSurfaceFrom(int w, int h, SDL_PixelFormat f, void *pixels, int pitch) {
    (void)w; (void)h; (void)f; (void)pixels; (void)pitch;
    return NULL;
}
void SDL_DestroySurface(SDL_Surface *s) { (void)s; }
bool SDL_HideCursor(void) { return true; }
bool SDL_StartTextInput(SDL_Window *w) { (void)w; return true; }
bool SDL_StopTextInput(SDL_Window *w) { (void)w; return true; }

/* ---------------------------------------------------------------- events */

#define EVQ 64
static SDL_Event evq[EVQ];
static unsigned evq_head, evq_tail;
static bool polled_this_frame;

static bool fsdl_push(const SDL_Event *e) {
    if (evq_head - evq_tail >= EVQ) return false;
    evq[evq_head++ % EVQ] = *e;
    return true;
}

static uint16_t hid_to_kmod(uint8_t m) {
    uint16_t k = 0;
    if (m & 0x11) k |= SDL_KMOD_CTRL;
    if (m & 0x22) k |= SDL_KMOD_SHIFT;
    if (m & 0x44) k |= SDL_KMOD_ALT;
    return k;
}

/* A key or button went down or up: the frame that reads it is drawn even
 * at a fast speed (plat_draw_frame), since war1's buttons act on these edges
 * while drawing. */
bool fsdl_input_edge;

void fsdl_key(uint8_t hid, uint8_t hid_mods, bool down) {
    fsdl_input_edge = true;
    SDL_Event e = {0};
    e.key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.key = hid;
    e.key.mod = hid_to_kmod(hid_mods);
    e.key.down = down;
    fsdl_push(&e);
}

void fsdl_text(char c) {
    fsdl_input_edge = true;
    SDL_Event e = {0};
    e.text.type = SDL_EVENT_TEXT_INPUT;
    e.text.text[0] = c;
    fsdl_push(&e);
}

static float mouse_x, mouse_y;

void fsdl_mouse_move(int x, int y) {
    SDL_Event e = {0};
    e.motion.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.xrel = (float)x - mouse_x;
    e.motion.yrel = (float)y - mouse_y;
    e.motion.x = mouse_x = (float)x;
    e.motion.y = mouse_y = (float)y;
    fsdl_push(&e);
}

void fsdl_mouse_button(int button, bool down, int x, int y) {
    fsdl_input_edge = true;
    SDL_Event e = {0};
    e.button.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.button = (uint8_t)button;
    e.button.down = down;
    e.button.clicks = 1;
    e.button.x = mouse_x = (float)x;
    e.button.y = mouse_y = (float)y;
    fsdl_push(&e);
}

void fsdl_quit(void) {
    SDL_Event e = {0};
    e.type = SDL_EVENT_QUIT;
    fsdl_push(&e);
}

bool SDL_PushEvent(SDL_Event *e) {
    if (e->type == SDL_EVENT_QUIT) plat_quit();
    return fsdl_push(e);
}

bool SDL_PollEvent(SDL_Event *e) {
    if (!polled_this_frame) {
        polled_this_frame = true;
        plat_poll();
    }
    if (evq_head == evq_tail) {
        polled_this_frame = false;  /* next frame's loop polls again */
        return false;
    }
    *e = evq[evq_tail++ % EVQ];
    return true;
}

bool SDL_ConvertEventToRenderCoordinates(SDL_Renderer *r, SDL_Event *e) {
    (void)r; (void)e;   /* the platform already reports 320x200 coordinates */
    return true;
}

/* ----------------------------------------------------------------- audio */

struct SDL_AudioStream {
    SDL_AudioStreamCallback cb;
    void *userdata;
    int16_t *dst;
    int dst_left;   /* bytes */
    bool running;
};
static struct SDL_AudioStream the_stream;

SDL_AudioStream *SDL_OpenAudioDeviceStream(SDL_AudioDeviceID dev, const SDL_AudioSpec *spec,
                                           SDL_AudioStreamCallback cb, void *userdata) {
    (void)dev;
    if (spec->format != SDL_AUDIO_S16 || spec->channels != 1) {
        last_error = "only S16 mono";
        return NULL;
    }
    the_stream.cb = cb;
    the_stream.userdata = userdata;
    if (!plat_audio_open(spec->freq)) {
        last_error = "no audio";
        return NULL;
    }
    return &the_stream;
}

bool SDL_ResumeAudioStreamDevice(SDL_AudioStream *s) {
    plat_audio_lock();
    s->running = true;
    plat_audio_unlock();
    return true;
}

bool SDL_PutAudioStreamData(SDL_AudioStream *s, const void *buf, int len) {
    if (!s->dst) return false;
    if (len > s->dst_left) len = s->dst_left;
    memcpy(s->dst, buf, (size_t)len & ~1u);
    s->dst += len / 2;
    s->dst_left -= len & ~1;
    return true;
}

void SDL_DestroyAudioStream(SDL_AudioStream *s) {
    plat_audio_lock();
    s->running = false;
    s->cb = NULL;
    plat_audio_unlock();
}

void fsdl_audio_render(int16_t *out, int frames) {
    struct SDL_AudioStream *s = &the_stream;
    int16_t *start = out;
    s->dst = out;
    s->dst_left = frames * 2;
    if (s->running && s->cb) s->cb(s->userdata, s, frames * 2, frames * 2);
    /* Whatever the callback did not fill is silence. */
    int done = (int)(s->dst - start);
    if (done < frames) memset(start + done, 0, (size_t)(frames - done) * 2);
    s->dst = NULL;
}

/* -------------------------------------------------------------- renderer */

struct SDL_Renderer {
    uint16_t *fb;
    uint8_t r, g, b, a;
    uint16_t c565;
};
static struct SDL_Renderer the_renderer;

/* What is drawn stays inside this: the map's window while the map is drawn,
 * a piece of the panels while they are (below); else the screen. */
static struct { int x0, y0, x1, y1; } clip = { 0, 0, W, H };

struct SDL_Texture {
    int w, h;
    SDL_PixelFormat fmt;
    const uint8_t *px;
    const uint16_t *lut;
    int div;
    int cx, cy, cw, ch;  /* crop: px covers this part of the texture */
    uint8_t alpha;
    uint8_t mr, mg, mb;
    uint16_t tint;       /* FONT2: colour of the white pixels */
    uint16_t *px565;     /* RGBA32 with no transparent texel: the picture in
                            RGB565, made at update (the minimap) */
    bool opaque;
    uint32_t version;    /* RGBA32: its picture's number, another when it changes */
    bool tiled;          /* the map's sheet of 16x16 tiles (tile_cached) */
};

/* FONT2's black pixels (the glyphs' outline) drawn; off for the status
 * line's tooltips (war_imui.c), which have none. */
bool fsdl_font_outline = true;

uint16_t FRANK_RGB565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
}

/* a in 0..32: (src * a + dst * (32 - a)) / 32, all three channels at once. */
static inline uint16_t blend565(uint16_t src, uint16_t dst, uint32_t a) {
    uint32_t s = (src | (uint32_t)src << 16) & 0x07E0F81Fu;
    uint32_t d = (dst | (uint32_t)dst << 16) & 0x07E0F81Fu;
    uint32_t m = (d + (((s - d) * a) >> 5)) & 0x07E0F81Fu;
    return (uint16_t)(m | m >> 16);
}

SDL_Renderer *SDL_CreateRenderer(SDL_Window *w, const char *name) {
    (void)w; (void)name;
    the_renderer.fb = plat_backbuffer();
    the_renderer.a = 255;
    return &the_renderer;
}

void SDL_DestroyRenderer(SDL_Renderer *r) { (void)r; }

bool SDL_SetRenderLogicalPresentation(SDL_Renderer *r, int w, int h, SDL_RendererLogicalPresentation mode) {
    (void)r; (void)mode;
    return w == W && h == H;
}

bool SDL_SetRenderDrawColor(SDL_Renderer *r, uint8_t red, uint8_t g, uint8_t b, uint8_t a) {
    r->r = red; r->g = g; r->b = b; r->a = a;
    r->c565 = FRANK_RGB565(red, g, b);
    return true;
}

bool SDL_SetRenderDrawBlendMode(SDL_Renderer *r, SDL_BlendMode mode) {
    (void)r; (void)mode;   /* always BLEND in war1 */
    return true;
}

static void clear(SDL_Renderer *r);

/* ---- the panels kept ----
 * The frame is one buffer that keeps what was drawn. The game draws all of it
 * every frame: the map in its window, then the panels, the minimap, the text
 * and the pointer, mostly the same as before. FRANK_MapWindow, where the map
 * begins, keeps the map in its window; from FRANK_PanelsBegin on, what is
 * drawn is only listed. When the frame is presented the list is compared with
 * the last one's, and what lies where something came, went or changed is
 * drawn again; in the map's window, new under it, all of it. A frame that is
 * not made this way (a menu's, a scene's) is drawn as it comes. */
enum { OP_FILL, OP_FRAME, OP_LINE, OP_TEXTURE };
typedef struct {
    uint8_t kind, flip, a, alpha, outline, has_src, has_dst, opaque;
    uint16_t c565, tint;
    uint8_t mr, mg, mb, pad;
    SDL_FRect src, dst;
    SDL_Texture *t;
    const uint8_t *px;
    uint32_t version;
    int cx, cy, cw, ch;
} op_t;
typedef struct { uint32_t hash; int16_t x0, y0, x1, y1; } mark_t;
#define OPS 192
static op_t ops[OPS];
static mark_t marks[2][OPS];
static int nops, nlast = -1;        /* -1: the frame's panels are not the last list's */
static int cur_marks;
static bool clear_due, listing;
static struct { int x0, y0, x1, y1; } window;

static void clip_to(int x0, int y0, int x1, int y1) {
    clip.x0 = x0 < 0 ? 0 : x0, clip.y0 = y0 < 0 ? 0 : y0;
    clip.x1 = x1 > W ? W : x1, clip.y1 = y1 > H ? H : y1;
}

void fsdl_frame_lost(void) { nlast = -1; }

static void ops_flush(SDL_Renderer *r);

void FRANK_MapWindow(SDL_Renderer *r, int x, int y, int w, int h) {
    window.x0 = x, window.y0 = y, window.x1 = x + w, window.y1 = y + h;
    if (!clear_due || nlast < 0) {
        nlast = -1;                /* all of the panels again, over a cleared frame */
        if (clear_due) clear(r);
    }
    clear_due = false;
    clip_to(x, y, x + w, y + h);
    /* (the ground has see-through pixels: black, not the last frame's) */
    for (int j = clip.y0; j < clip.y1; j++) memset(r->fb + j * W + clip.x0, 0, (size_t)(clip.x1 - clip.x0) * 2);
}

void FRANK_PanelsBegin(SDL_Renderer *r) {
    (void)r;
    clip_to(0, 0, W, H);
    listing = true;
    nops = 0;
}

/* before anything is drawn: true, the operation is listed instead */
static op_t *op_new(SDL_Renderer *r, int kind) {
    if (!listing) {
        if (clear_due) clear(r), clear_due = false, nlast = -1;
        return NULL;
    }
    if (nops == OPS) {             /* too many to keep: as they come, from here */
        ops_flush(r);
        nlast = -1;
        return NULL;
    }
    op_t *o = &ops[nops];
    memset(o, 0, sizeof *o);
    o->kind = (uint8_t)kind;
    o->c565 = r->c565;
    o->a = r->a;
    return o;
}

static void op_done(op_t *o, int x0, int y0, int x1, int y1) {
    uint32_t h = 2166136261u;
    const uint32_t *w = (const uint32_t *)o;
    for (unsigned i = 0; i < sizeof *o / 4; i++) h = (h ^ w[i]) * 0x9E3779B1u, h ^= h >> 15;
    mark_t *m = &marks[cur_marks][nops++];
    m->hash = h;
    m->x0 = (int16_t)(x0 < 0 ? 0 : x0 > W ? W : x0), m->y0 = (int16_t)(y0 < 0 ? 0 : y0 > H ? H : y0);
    m->x1 = (int16_t)(x1 > W ? W : x1 < 0 ? 0 : x1), m->y1 = (int16_t)(y1 > H ? H : y1 < 0 ? 0 : y1);
}

bool SDL_RenderClear(SDL_Renderer *r) {
    (void)r;
    clear_due = true;
    listing = false;
    clip_to(0, 0, W, H);
    return true;
}

static void clear(SDL_Renderer *r) {
    uint32_t c = r->c565 | (uint32_t)r->c565 << 16;
    uint32_t *p = (uint32_t *)r->fb;
    for (int i = 0; i < W * H / 8; i++, p += 4) p[0] = c, p[1] = c, p[2] = c, p[3] = c;
}

bool SDL_RenderPresent(SDL_Renderer *r) {
    if (listing) ops_flush(r);
    if (clear_due) clear(r), clear_due = false, nlast = -1;
    uint16_t *const was = r->fb;
    r->fb = plat_present();
    if (r->fb != was) nlast = -1;
    return true;
}

/* Pixel edges of a float span, the way SDL rasterises: a pixel is covered
 * when its centre is inside. */
static inline int ifloor(float v) { const int i = (int)v; return i - (v < (float)i); }
static inline int iceil(float v) { const int i = (int)v; return i + (v > (float)i); }
static inline int edge(float v) { return ifloor(v + 0.5f); }


static void fill_span(SDL_Renderer *r, int x0, int x1, int y0, int y1) {
    if (x0 < clip.x0) x0 = clip.x0;
    if (y0 < clip.y0) y0 = clip.y0;
    if (x1 > clip.x1) x1 = clip.x1;
    if (y1 > clip.y1) y1 = clip.y1;
    if (x0 >= x1 || y0 >= y1 || r->a == 0) return;
    const uint16_t c = r->c565;
    if (r->a == 255) {
        for (int y = y0; y < y1; y++) {
            uint16_t *p = r->fb + y * W;
            for (int x = x0; x < x1; x++) p[x] = c;
        }
    } else {
        const uint32_t a = (r->a + 4u) >> 3;
        for (int y = y0; y < y1; y++) {
            uint16_t *p = r->fb + y * W;
            for (int x = x0; x < x1; x++) p[x] = blend565(c, p[x], a);
        }
    }
}

static void draw_fill(SDL_Renderer *r, const SDL_FRect *rc) {
    fill_span(r, edge(rc->x), edge(rc->x + rc->w), edge(rc->y), edge(rc->y + rc->h));
}

bool SDL_RenderFillRect(SDL_Renderer *r, const SDL_FRect *rc) {
    static const SDL_FRect all = {0, 0, W, H};
    if (!rc) rc = &all;
    op_t *o = op_new(r, OP_FILL);
    if (!o) return draw_fill(r, rc), true;
    o->dst = *rc;
    op_done(o, edge(rc->x), edge(rc->y), edge(rc->x + rc->w), edge(rc->y + rc->h));
    return true;
}

static void draw_frame(SDL_Renderer *r, const SDL_FRect *rc) {
    int x0 = edge(rc->x), y0 = edge(rc->y);
    int x1 = edge(rc->x + rc->w), y1 = edge(rc->y + rc->h);
    if (x1 <= x0 || y1 <= y0) return;
    fill_span(r, x0, x1, y0, y0 + 1);
    if (y1 - 1 > y0) fill_span(r, x0, x1, y1 - 1, y1);
    fill_span(r, x0, x0 + 1, y0 + 1, y1 - 1);
    if (x1 - 1 > x0) fill_span(r, x1 - 1, x1, y0 + 1, y1 - 1);
}

bool SDL_RenderRect(SDL_Renderer *r, const SDL_FRect *rc) {
    op_t *o = op_new(r, OP_FRAME);
    if (!o) return draw_frame(r, rc), true;
    o->dst = *rc;
    op_done(o, edge(rc->x), edge(rc->y), edge(rc->x + rc->w), edge(rc->y + rc->h));
    return true;
}

static void draw_line(SDL_Renderer *r, float fx1, float fy1, float fx2, float fy2) {
    int x0 = ifloor(fx1), y0 = ifloor(fy1);
    int x1 = ifloor(fx2), y1 = ifloor(fy2);
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        fill_span(r, x0, x0 + 1, y0, y0 + 1);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

bool SDL_RenderLine(SDL_Renderer *r, float x1, float y1, float x2, float y2) {
    op_t *o = op_new(r, OP_LINE);
    if (!o) return draw_line(r, x1, y1, x2, y2), true;
    o->dst = (SDL_FRect){x1, y1, x2, y2};
    const int ax = ifloor(x1), ay = ifloor(y1), bx = ifloor(x2), by = ifloor(y2);
    op_done(o, ax < bx ? ax : bx, ay < by ? ay : by, (ax > bx ? ax : bx) + 1, (ay > by ? ay : by) + 1);
    return true;
}

/* The map's 16x16 tiles: ground, roads, walls, trees and the fog's edges come
 * from one sheet in PSRAM, where each row of each tile waits for the memory
 * twice. The tiles on the screen are few kinds: they are kept in SRAM, as many
 * as the board has room for (frank_tile_room), the least lately drawn going
 * first. A sheet's tile is its number in rows of the sheet's width. */
#define TILE 16
#define TILES_MAX 56
#define TILE_KINDS 1024
static struct {
    const uint8_t *sheet;
    uint8_t (*px)[TILE * TILE];
    int n;
    const uint16_t *lut;           /* the sheet's colours, and a copy with the tiles */
    uint16_t *colour;
    bool solid[TILES_MAX];         /* no see-through pixel in it */
    uint8_t slot[TILE_KINDS];      /* a kind's slot + 1 */
    uint16_t kind[TILES_MAX];
    uint32_t used[TILES_MAX], now;
} tiles;

void *frank_tile_room(int *n, int size);

/* the tile's slot, its pixels there; -1: no room, or not one of the sheet's */
static FSDL_HOT int tile_cached(const uint8_t *sheet, int w, int tx, int ty) {
    const int kind = (ty / TILE) * (w / TILE) + tx / TILE;
    if (kind >= TILE_KINDS || tiles.n < 0) return -1;
    if (sheet != tiles.sheet) {
        if (!tiles.n) {
            tiles.n = TILES_MAX;
            tiles.px = frank_tile_room(&tiles.n, TILE * TILE);
            if (!tiles.px) return tiles.n = -1, -1;
            tiles.n -= 2;                         /* the last two: the colours */
            tiles.colour = (uint16_t *)tiles.px[tiles.n];
        }
        tiles.sheet = sheet;
        memset(tiles.slot, 0, sizeof tiles.slot);
        memset(tiles.used, 0, sizeof tiles.used);
    }
    tiles.now++;
    int k = tiles.slot[kind];
    if (k) return tiles.used[k - 1] = tiles.now, k - 1;
    k = 0;
    for (int i = 1; i < tiles.n; i++)
        if (tiles.used[i] < tiles.used[k]) k = i;
    if (tiles.used[k]) tiles.slot[tiles.kind[k]] = 0;
    tiles.used[k] = tiles.now;
    tiles.kind[k] = (uint16_t)kind;
    tiles.slot[kind] = (uint8_t)(k + 1);
    const uint8_t *s = sheet + ty * w + tx;
    for (int y = 0; y < TILE; y++, s += w) memcpy(tiles.px[k] + y * TILE, s, TILE);
    tiles.solid[k] = !memchr(tiles.px[k], 0, TILE * TILE);
    return k;
}

SDL_Texture *SDL_CreateTexture(SDL_Renderer *r, SDL_PixelFormat f, SDL_TextureAccess a, int w, int h) {
    (void)r; (void)a;
    SDL_Texture *t = (SDL_Texture *)calloc(1, sizeof(*t));
    if (!t) { last_error = "out of memory"; return NULL; }
    t->w = w; t->h = h; t->fmt = f;
    t->div = 1;
    t->cw = w; t->ch = h;
    t->alpha = 255;
    t->mr = t->mg = t->mb = 255;
    t->tint = 0xFFFF;
    return t;
}

static void ops_flush(SDL_Renderer *r);

void SDL_DestroyTexture(SDL_Texture *t) {
    if (listing) ops_flush(&the_renderer);
    nlast = -1;          /* its pixels may be another's at the same place */
    if (t) free(t->px565);
    free(t);
}

bool SDL_UpdateTexture(SDL_Texture *t, const void *rect, const void *pixels, int pitch) {
    (void)rect; (void)pitch;
    t->px = (const uint8_t *)pixels;
    /* the map's sheet: 16 tiles or more across, whole tiles, not cropped */
    t->tiled = t->fmt == SDL_PIXELFORMAT_INDEX8 && t->w >= 256 && t->h >= 128 && t->w % TILE == 0;
    if (t->px == tiles.sheet) tiles.sheet = NULL, tiles.lut = NULL;   /* its pixels may be others' now */
    if (t->fmt == SDL_PIXELFORMAT_RGBA32 && pixels) {
        for (int i = 0; listing && i < nops; i++)
            if (ops[i].t == t) ops_flush(&the_renderer), nlast = -1;    /* (not seen: its old picture is listed) */
        /* converted once here, not per texel at every draw */
        const uint8_t *q = (const uint8_t *)pixels;
        const int n = t->w * t->h;
        t->opaque = true;
        for (int i = 0; i < n && t->opaque; i++) t->opaque = q[i * 4 + 3] == 255;
        if (t->opaque && !t->px565) t->px565 = (uint16_t *)malloc((size_t)n * 2);
        static uint32_t versions;
        if (t->opaque && t->px565) {
            uint16_t changed = 0;
            for (int i = 0; i < n; i++, q += 4) {
                const uint16_t c = FRANK_RGB565(q[0], q[1], q[2]);
                changed |= c ^ t->px565[i];
                t->px565[i] = c;
            }
            if (changed || !t->version) t->version = ++versions;
        } else {
            t->opaque = false;
            t->version = ++versions;
        }
    }
    return true;
}

void FRANK_SetTextureLut(SDL_Texture *t, const uint16_t *lut) { t->lut = lut; }
void FRANK_SetTextureSourceDiv(SDL_Texture *t, int div) { t->div = div > 0 ? div : 1; }
void FRANK_SetTextureCrop(SDL_Texture *t, int x, int y, int w, int h) {
    t->cx = x; t->cy = y; t->cw = w; t->ch = h;
}

bool SDL_SetTextureScaleMode(SDL_Texture *t, SDL_ScaleMode m) { (void)t; (void)m; return true; }
bool SDL_SetTextureBlendMode(SDL_Texture *t, SDL_BlendMode m) { (void)t; (void)m; return true; }
bool SDL_SetTextureAlphaMod(SDL_Texture *t, uint8_t a) { t->alpha = a; return true; }

bool SDL_SetTextureColorMod(SDL_Texture *t, uint8_t r, uint8_t g, uint8_t b) {
    t->mr = r; t->mg = g; t->mb = b;
    t->tint = FRANK_RGB565(r, g, b);
    return true;
}

/* One texel to the frame. `a32` is the texture's alpha in 0..32. */
static inline void put(uint16_t *p, uint16_t c, uint32_t a32) {
    *p = a32 >= 32 ? c : blend565(c, *p, a32);
}

static FSDL_HOT bool render_texture(SDL_Renderer *r, SDL_Texture *t, const SDL_FRect *src,
                                    const SDL_FRect *dst, SDL_FlipMode flip) {
    if (!t->px || t->alpha == 0) return true;

    /* A whole tile of the map's sheet at its size, all of it in the window:
     * most of what is drawn. */
    if (t->tiled && t->alpha >= 252 && src && dst && flip == SDL_FLIP_NONE && src->w == TILE && src->h == TILE &&
        dst->w == TILE && dst->h == TILE) {
        const int tx = (int)src->x, ty = (int)src->y, x = edge(dst->x), y = edge(dst->y);
        if (!((tx | ty) & (TILE - 1)) && src->x == (float)tx && src->y == (float)ty && tx >= 0 && ty >= 0 && tx < t->w &&
            ty < t->h && x >= clip.x0 && y >= clip.y0 && x + TILE <= clip.x1 && y + TILE <= clip.y1) {
            const int k = tile_cached(t->px, t->w, tx, ty);
            if (k >= 0) {
                if (tiles.lut != t->lut) memcpy(tiles.colour, tiles.lut = t->lut, 512);
                const uint16_t *const L = tiles.colour;
                const uint32_t *p = (const uint32_t *)tiles.px[k];
                uint16_t *o = r->fb + y * W + x;
                if (tiles.solid[k]) {
                    for (int j = 0; j < TILE; j++, o += W)
                        for (int i = 0; i < TILE; i += 4) {
                            const uint32_t w = *p++;
                            const uint32_t lo = L[w & 0xFFu] | (uint32_t)L[(w >> 8) & 0xFFu] << 16;
                            const uint32_t hi = L[(w >> 16) & 0xFFu] | (uint32_t)L[w >> 24] << 16;
                            memcpy(o + i, &lo, 4);
                            memcpy(o + i + 2, &hi, 4);
                        }
                } else {
                    for (int j = 0; j < TILE; j++, o += W)
                        for (int i = 0; i < TILE; i += 4) {
                            const uint32_t w = *p++;
                            if (!w) continue;
                            if (w & 0xFFu) o[i] = L[w & 0xFFu];
                            if (w & 0xFF00u) o[i + 1] = L[(w >> 8) & 0xFFu];
                            if (w & 0xFF0000u) o[i + 2] = L[(w >> 16) & 0xFFu];
                            if (w >> 24) o[i + 3] = L[w >> 24];
                        }
                }
                return true;
            }
        }
    }

    /* Source rectangle in texel units. */
    const float div = (float)t->div;
    float sx = src ? src->x / div : 0, sy = src ? src->y / div : 0;
    float sw = src ? src->w / div : (float)t->w, sh = src ? src->h / div : (float)t->h;
    float dxf = dst ? dst->x : 0, dyf = dst ? dst->y : 0;
    float dwf = dst ? dst->w : (float)t->w, dhf = dst ? dst->h : (float)t->h;
    if (sw <= 0 || sh <= 0 || dwf <= 0 || dhf <= 0) return true;

    /* Font atlases: war1's glyph rectangles sit on fractional texels (its
     * atlas is in 8x units). Snap them to whole texels, keeping the scale,
     * so each glyph samples exactly its own pixels at 320x200. */
    if (t->div > 1) {
        const float kx = dwf / sw, ky = dhf / sh;
        const float x0 = floorf(sx + 0.5f), x1 = floorf(sx + sw + 0.5f);
        const float y0 = floorf(sy + 0.5f), y1 = floorf(sy + sh + 0.5f);
        if (x1 <= x0 || y1 <= y0) return true;
        sx = x0; sw = x1 - x0; dwf = sw * kx;
        sy = y0; sh = y1 - y0; dhf = sh * ky;
    }

    int x0 = edge(dxf), x1 = edge(dxf + dwf);
    int y0 = edge(dyf), y1 = edge(dyf + dhf);
    if (x1 <= x0 || y1 <= y0) return true;

    /* 16.16 steps: the rounded destination rectangle covers the whole
     * source rectangle (so a glyph or sprite never loses its first column
     * to a half-pixel position), sampled at destination pixel centres. */
    const float dw = (float)(x1 - x0), dh = (float)(y1 - y0);
    const int32_t stepx = (int32_t)(sw / dw * 65536.0f);
    const int32_t stepy = (int32_t)(sh / dh * 65536.0f);
    const int32_t u0 = (int32_t)((sx + 0.5f * sw / dw) * 65536.0f);
    const int32_t v0 = (int32_t)((sy + 0.5f * sh / dh) * 65536.0f);
    const int32_t srcx0 = ifloor(sx), srcy0 = ifloor(sy);
    const int32_t srcx1 = iceil(sx + sw), srcy1 = iceil(sy + sh);
    const bool fx = flip & SDL_FLIP_HORIZONTAL, fy = flip & SDL_FLIP_VERTICAL;

    int cx0 = x0 < clip.x0 ? clip.x0 : x0, cx1 = x1 > clip.x1 ? clip.x1 : x1;
    int cy0 = y0 < clip.y0 ? clip.y0 : y0, cy1 = y1 > clip.y1 ? clip.y1 : y1;
    if (cx0 >= cx1 || cy0 >= cy1) return true;

    const uint32_t a32 = (t->alpha + 4u) >> 3;
    if (a32 == 0) return true;
    const uint8_t *px = t->px;
    const uint16_t *lut = t->lut;
    const uint16_t tint = t->tint;

    /* Fast path: an opaque RGBA picture (the minimap), 1:1, uncropped. */
    if (t->fmt == SDL_PIXELFORMAT_RGBA32 && t->opaque && t->px565 && stepx == 65536 && stepy == 65536 &&
        !fx && !fy && t->mr == 255 && t->mg == 255 && t->mb == 255 &&
        t->cx == 0 && t->cy == 0 && t->cw == t->w && t->ch == t->h) {
        const int tx0 = (u0 >> 16) + (cx0 - x0);
        int xa = cx0, xb = cx1;
        if (tx0 < 0) xa -= tx0;
        if (tx0 + (xb - cx0) > t->w) xb = cx0 + t->w - tx0;
        if (xa >= xb) return true;
        for (int y = cy0; y < cy1; y++) {
            const int ty = (v0 >> 16) + (y - y0);
            if (ty < 0 || ty >= t->h) continue;
            const uint16_t *srow = t->px565 + ty * t->w + tx0 - cx0;
            uint16_t *out = r->fb + y * W;
            if (a32 >= 32)
                memcpy(out + xa, srow + xa, (size_t)(xb - xa) * 2);
            else
                for (int x = xa; x < xb; x++) out[x] = blend565(srow[x], out[x], a32);
        }
        return true;
    }

    /* Fast path: 1:1, no flip (terrain, units, fog, glyphs at native
     * size). The crop and the clip become one span per row. */
    if (stepx == 65536 && stepy == 65536 && !fx && !fy && t->fmt != SDL_PIXELFORMAT_RGBA32) {
        const int tx0 = (u0 >> 16) + (cx0 - x0) - t->cx;     /* texel of column cx0 */
        int xa = cx0, xb = cx1;
        if (tx0 < 0) xa -= tx0;
        if (tx0 + (xb - cx0) > t->cw) xb = cx0 + t->cw - tx0;
        if (xa >= xb) return true;
        int cw = t->cw, sheet_x = 0, sheet_y = 0;
        if (t->tiled && sw == TILE && sh == TILE && !(srcx0 % TILE) && !(srcy0 % TILE)) {
            const int k = tile_cached(px, cw, srcx0, srcy0);
            if (k >= 0) px = tiles.px[k], cw = TILE, sheet_x = srcx0, sheet_y = srcy0;
        }
        for (int y = cy0; y < cy1; y++) {
            const int ty = ((v0 >> 16) + (y - y0)) - t->cy;
            if (ty < 0 || ty >= t->ch) continue;
            const uint8_t *srow = px + (ty - sheet_y) * cw + tx0 - sheet_x - cx0;
            uint16_t *out = r->fb + y * W;
            if (t->fmt == SDL_PIXELFORMAT_INDEX8) {
                if (a32 >= 32) {
                    /* four texels a load (the texture is in PSRAM, behind
                     * the XIP cache: a load per texel waited on each) */
                    const uint16_t *const L = lut;
                    int x = xa;
                    for (; x < xb && ((uintptr_t)(srow + x) & 3u); x++) {
                        const uint8_t i = srow[x];
                        if (i) out[x] = L[i];
                    }
                    for (; x + 4 <= xb; x += 4) {
                        const uint32_t w = *(const uint32_t *)(srow + x);
                        if (!w) continue;
                        if (!((w - 0x01010101u) & ~w & 0x80808080u)) {   /* four of them opaque */
                            const uint32_t lo = L[w & 0xFFu] | (uint32_t)L[(w >> 8) & 0xFFu] << 16;
                            const uint32_t hi = L[(w >> 16) & 0xFFu] | (uint32_t)L[w >> 24] << 16;
                            memcpy(out + x, &lo, 4);
                            memcpy(out + x + 2, &hi, 4);
                            continue;
                        }
                        if (w & 0xFFu) out[x] = L[w & 0xFFu];
                        if (w & 0xFF00u) out[x + 1] = L[(w >> 8) & 0xFFu];
                        if (w & 0xFF0000u) out[x + 2] = L[(w >> 16) & 0xFFu];
                        if (w >> 24) out[x + 3] = L[w >> 24];
                    }
                    for (; x < xb; x++) {
                        const uint8_t i = srow[x];
                        if (i) out[x] = L[i];
                    }
                } else if (a32 == 16) {
                    /* the fog: half way to the texel, all channels at once */
                    for (int x = xa; x < xb; x++) {
                        const uint8_t i = srow[x];
                        if (i) {
                            const uint32_t c = lut[i], d = out[x];
                            out[x] = (uint16_t)(((c & 0xF7DEu) >> 1) + ((d & 0xF7DEu) >> 1));
                        }
                    }
                } else {
                    for (int x = xa; x < xb; x++) {
                        const uint8_t i = srow[x];
                        if (i) out[x] = blend565(lut[i], out[x], a32);
                    }
                }
            } else { /* FONT2 */
                for (int x = xa; x < xb; x++) {
                    const uint8_t i = srow[x];
                    if (i == 2 || (i == 1 && fsdl_font_outline)) put(&out[x], i == 1 ? 0 : tint, a32);
                }
            }
        }
        return true;
    }

    for (int y = cy0; y < cy1; y++) {
        int ty = (v0 + (y - y0) * stepy) >> 16;
        /* never sample outside the source rectangle (atlas neighbours) */
        if (ty < srcy0) ty = srcy0;
        if (ty > srcy1 - 1) ty = srcy1 - 1;
        if (fy) ty = (srcy0 + srcy1 - 1) - ty;
        ty -= t->cy;
        if (ty < 0 || ty >= t->ch) continue;
        uint16_t *out = r->fb + y * W;
        int32_t u = u0 + (cx0 - x0) * stepx;
        for (int x = cx0; x < cx1; x++, u += stepx) {
            int tx = u >> 16;
            if (tx < srcx0) tx = srcx0;
            if (tx > srcx1 - 1) tx = srcx1 - 1;
            if (fx) tx = (srcx0 + srcx1 - 1) - tx;
            tx -= t->cx;
            if (tx < 0 || tx >= t->cw) continue;
            switch (t->fmt) {
            case SDL_PIXELFORMAT_INDEX8: {
                uint8_t i = px[ty * t->cw + tx];
                if (i) put(&out[x], lut[i], a32);
                break;
            }
            case SDL_PIXELFORMAT_RGBA32: {
                const uint8_t *q = &px[(ty * t->cw + tx) * 4];
                if (q[3] == 0) break;
                uint32_t a = (q[3] * (uint32_t)t->alpha + 127) / 255;
                uint16_t c = t->mr == 255 && t->mg == 255 && t->mb == 255
                    ? FRANK_RGB565(q[0], q[1], q[2])
                    : FRANK_RGB565((uint8_t)(q[0] * t->mr / 255), (uint8_t)(q[1] * t->mg / 255),
                                   (uint8_t)(q[2] * t->mb / 255));
                put(&out[x], c, (a + 4u) >> 3);
                break;
            }
            case SDL_PIXELFORMAT_FONT2: {
                uint8_t i = px[ty * t->cw + tx];
                if (i == 2 || (i == 1 && fsdl_font_outline)) put(&out[x], i == 1 ? 0 : tint, a32);
                break;
            }
            }
        }
    }
    return true;
}

static bool texture_op(SDL_Renderer *r, SDL_Texture *t, const SDL_FRect *src, const SDL_FRect *dst, SDL_FlipMode flip) {
    op_t *o = op_new(r, OP_TEXTURE);
    if (!o) return render_texture(r, t, src, dst, flip);
    if (!t->px || t->alpha == 0) return true;
    o->c565 = 0, o->a = 0;
    o->t = t;
    o->px = t->px, o->version = t->version;
    o->alpha = t->alpha, o->tint = t->tint, o->mr = t->mr, o->mg = t->mg, o->mb = t->mb;
    o->cx = t->cx, o->cy = t->cy, o->cw = t->cw, o->ch = t->ch;
    o->opaque = t->opaque;
    o->flip = (uint8_t)flip;
    o->outline = fsdl_font_outline;
    if (src) o->src = *src, o->has_src = 1;
    o->dst = dst ? *dst : (SDL_FRect){0, 0, (float)t->w, (float)t->h};
    o->has_dst = 1;
    /* (a pixel more all round: a font's rectangle is moved to whole texels) */
    op_done(o, edge(o->dst.x) - 1, edge(o->dst.y) - 1, edge(o->dst.x + o->dst.w) + 2, edge(o->dst.y + o->dst.h) + 2);
    return true;
}

bool SDL_RenderTexture(SDL_Renderer *r, SDL_Texture *t, const SDL_FRect *src, const SDL_FRect *dst) {
    return texture_op(r, t, src, dst, SDL_FLIP_NONE);
}

bool SDL_RenderTextureRotated(SDL_Renderer *r, SDL_Texture *t, const SDL_FRect *src, const SDL_FRect *dst,
                              double angle, const SDL_FPoint *center, SDL_FlipMode flip) {
    (void)angle; (void)center;   /* war1 only flips */
    return texture_op(r, t, src, dst, flip);
}

/* the listed operations that touch the clip, drawn */
static void ops_draw(SDL_Renderer *r) {
    const uint16_t c565 = r->c565;
    const uint8_t a = r->a;
    const bool outline = fsdl_font_outline;
    const mark_t *m = marks[cur_marks];
    for (int i = 0; i < nops; i++, m++) {
        if (m->x0 >= clip.x1 || m->x1 <= clip.x0 || m->y0 >= clip.y1 || m->y1 <= clip.y0) continue;
        const op_t *o = &ops[i];
        r->c565 = o->c565;
        r->a = o->a;
        switch (o->kind) {
        case OP_FILL: draw_fill(r, &o->dst); break;
        case OP_FRAME: draw_frame(r, &o->dst); break;
        case OP_LINE: draw_line(r, o->dst.x, o->dst.y, o->dst.w, o->dst.h); break;
        default: {
            SDL_Texture t = *o->t;     /* as it was when it was listed */
            t.px = o->px;
            t.alpha = o->alpha, t.tint = o->tint, t.mr = o->mr, t.mg = o->mg, t.mb = o->mb;
            t.cx = o->cx, t.cy = o->cy, t.cw = o->cw, t.ch = o->ch;
            t.opaque = o->opaque;
            fsdl_font_outline = o->outline;
            render_texture(r, &t, o->has_src ? &o->src : NULL, &o->dst, (SDL_FlipMode)o->flip);
        }
        }
    }
    r->c565 = c565;
    r->a = a;
    fsdl_font_outline = outline;
}

/* a piece of the panels again, on black */
static void redraw(SDL_Renderer *r, int x0, int y0, int x1, int y1) {
    if (x0 >= x1 || y0 >= y1) return;
    clip_to(x0, y0, x1, y1);
    const uint16_t c565 = r->c565;
    const uint8_t a = r->a;
    r->c565 = 0, r->a = 255;
    fill_span(r, x0, x1, y0, y1);
    r->c565 = c565, r->a = a;
    ops_draw(r);
}

#define DIRTY 8
static mark_t dirty[DIRTY];
static int ndirty;

static int area(const mark_t *m) { return (m->x1 - m->x0) * (m->y1 - m->y0); }
static mark_t both(const mark_t *a, const mark_t *b) {
    mark_t m = *a;
    if (b->x0 < m.x0) m.x0 = b->x0;
    if (b->y0 < m.y0) m.y0 = b->y0;
    if (b->x1 > m.x1) m.x1 = b->x1;
    if (b->y1 > m.y1) m.y1 = b->y1;
    return m;
}
static void add_dirty(const mark_t *m) {
    if (m->x0 >= m->x1 || m->y0 >= m->y1) return;
    if (m->x0 >= window.x0 && m->y0 >= window.y0 && m->x1 <= window.x1 && m->y1 <= window.y1) return;   /* drawn anyway */
    int best = -1, cost = 1 << 30;
    for (int i = 0; i < ndirty; i++) {
        const mark_t u = both(&dirty[i], m);
        const int c = area(&u) - area(&dirty[i]) - area(m);
        if (c < cost) cost = c, best = i;
    }
    if (best >= 0 && (cost <= 64 || ndirty == DIRTY)) dirty[best] = both(&dirty[best], m);
    else dirty[ndirty++] = *m;
}

static void ops_flush(SDL_Renderer *r) {
    listing = false;
    const mark_t *now = marks[cur_marks], *old = marks[cur_marks ^ 1];
    ndirty = 0;
    if (nlast < 0) {
        dirty[ndirty++] = (mark_t){0, 0, 0, W, H};
    } else {
        /* the two lists side by side, in their order */
        int p = 0;
        for (int i = 0; i < nops; i++) {
            int q = p;
            while (q < nlast && q < p + 24 && old[q].hash != now[i].hash) q++;
            if (q < nlast && q < p + 24) {
                while (p < q) add_dirty(&old[p++]);
                p++;
            } else {
                add_dirty(&now[i]);
            }
        }
        while (p < nlast) add_dirty(&old[p++]);
    }
    clip_to(window.x0, window.y0, window.x1, window.y1);
    ops_draw(r);
    for (int i = 0; i < ndirty; i++) {
        const mark_t d = dirty[i];
        const int my0 = d.y0 > window.y0 ? d.y0 : window.y0, my1 = d.y1 < window.y1 ? d.y1 : window.y1;
        if (my0 >= my1 || d.x0 >= window.x1 || d.x1 <= window.x0) {     /* clear of the map's window */
            redraw(r, d.x0, d.y0, d.x1, d.y1);
            continue;
        }
        redraw(r, d.x0, d.y0, d.x1, d.y1 < window.y0 ? d.y1 : window.y0);
        redraw(r, d.x0, d.y0 > window.y1 ? d.y0 : window.y1, d.x1, d.y1);
        redraw(r, d.x0, my0, d.x1 < window.x0 ? d.x1 : window.x0, my1);
        redraw(r, d.x0 > window.x1 ? d.x0 : window.x1, my0, d.x1, my1);
    }
    clip_to(0, 0, W, H);
    cur_marks ^= 1;
    nlast = nops;
}
