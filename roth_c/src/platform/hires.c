/* hires.c - see hires.h. The game thread fills the frames, the window thread shows them. */
#ifdef ROTH_STANDALONE

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "view_tables.h"
#include "engine.h"
#include "roth_host.h"
#include "hires.h"

/* drawn, flipped, published and being shown can all be different frames, and one more to write to */
#define FRAMES 5
static struct hires_frame s_frame[FRAMES];
static int s_want_w, s_want_core, s_want_h;                   /* window thread writes, game thread reads */
static int s_drawn = -1, s_flipped = -1;             /* game thread only */
static int s_published = -1, s_showing = -1;
static int s_writers, s_writes;                      /* the published picture: being changed now, times changed */

#define LOAD(v)     __atomic_load_n(&(v), __ATOMIC_SEQ_CST)
#define STORE(v, x) __atomic_store_n(&(v), (x), __ATOMIC_SEQ_CST)

static void scale3(int *w, int *core_w, int *h, int to, int from)
{
    *w = (int)((int64_t)*w * to / from);
    *core_w = (int)((int64_t)*core_w * to / from);
    *h = (int)((int64_t)*h * to / from);
}

void hires_request(int *w, int *core_w, int *h)
{
    if (*w > VIEW_MAX_W) scale3(w, core_w, h, VIEW_MAX_W, *w);
    if (*h > VIEW_MAX_H) scale3(w, core_w, h, VIEW_MAX_H, *h);
    *core_w &= ~7;
    *w = *w > *core_w + 7 ? (*w + 7) & ~7 : *core_w;  /* reach the window's edges */
    *h &= ~1;
    if (*core_w < 320 || *h < 200)
        *w = *core_w = *h = 0;
    if (*w && !s_frame[0].pixels) {
        uint8_t *all = calloc(FRAMES, VIEW_MAX_W * VIEW_MAX_H);
        if (!all) {
            *w = *core_w = *h = 0;
            return;
        }
        for (int i = FRAMES - 1; i >= 0; i--)
            s_frame[i].pixels = all + i * (VIEW_MAX_W * VIEW_MAX_H);
    }
    STORE(s_want_h, *h);
    STORE(s_want_core, *core_w);
    STORE(s_want_w, *w);
}

static struct hires_frame *free_frame(int *index)
{
    static uint32_t seq;
    int i = 0, published = LOAD(s_published), showing = LOAD(s_showing);
    while (i == s_drawn || i == s_flipped || i == published || i == showing)
        i++;
    s_frame[i].seq = ++seq;
    *index = i;
    return &s_frame[i];
}

/* Low detail (the 0 key, or blur while turning): the world was drawn at half size in the corner of its view
 * and the game enlarges it later. Do the same to the copy, without the redraw request that goes with it. */
static void enlarge_low_detail(uint8_t *base)
{
    enum { RECTS = 0x40 * 16 };
    static uint8_t rects[RECTS];
    int32_t frame = G32(VA_g_framebuffer_ptr), count = G32(VA_g_dirty_rect_count);
    if (G8(VA_g_view_scale_flags) == 0)
        return;
    memcpy(rects, (const void *)GADDR(VA_g_dirty_rects), RECTS);
    G32(VA_g_framebuffer_ptr) = (int32_t)(uintptr_t)base;
    blit_scaled_viewport_to_framebuffer();
    G32(VA_g_framebuffer_ptr) = frame;
    memcpy((void *)GADDR(VA_g_dirty_rects), rects, RECTS);
    G32(VA_g_dirty_rect_count) = count;
}

/* called by the engine when the world of a frame is drawn and nothing else is yet */
void host_world_view_drawn(void)
{
    int w = LOAD(s_want_w), core = LOAD(s_want_core), h = LOAD(s_want_h);
    s_drawn = -1;
    if (w <= 0 || h <= 0 || core <= 0 || core > w)            /* the three are written one by one */
        return;
    int doubled = G8(VA_g_hires_line_doubling_flag) != 0;
    int sw = G32(VA_g_screen_pitch), sh = G32(VA_g_screen_pitch + 4) << doubled;
    if (sw <= 0 || sh <= 0 || sw > ROTH_FB_MAXW || sh > ROTH_FB_MAXH)
        return;

    int i;
    struct hires_frame *f = free_frame(&i);
    f->sw = sw; f->sh = sh;
    f->vx = G32(VA_g_view_x); f->vy = G32(VA_g_view_y) << doubled;
    f->vw = G32(VA_g_view_w); f->vh = G32(VA_g_view_h) << doubled;
    if (f->vx != 0 || f->vw != sw)                    /* a reduced view has the game's border around it */
        w = core;
    f->w = w;   f->h = h;
    f->core_w = core;
    memcpy(f->base, (const void *)(uintptr_t)(uint32_t)G32(VA_g_framebuffer_ptr), (size_t)sw * sh);
    enlarge_low_detail(f->base);

    /* the timer tick moves the mouse by the size of the screen, which is changed during the draw */
    host_tick_hold();
    render_world_view_into(f->pixels, (uint32_t)w, (uint32_t)h, (uint32_t)core);
    host_tick_release();
    s_drawn = i;
}

static int s_side;
struct hires_pointer g_hires_pointer;

void hires_pointer_side(int side)
{
    STORE(s_side, side);
}

int32_t host_pointer_side(void)
{
    return (int32_t)((int64_t)G32(VA_g_screen_pitch) * LOAD(s_side) >> 16);
}

/* What is under the pointer beside the game's frame: looked up in the large world as it was drawn last. */
void host_world_view_pick(int32_t x, int32_t y)
{
    if (s_drawn < 0)
        return;
    const struct hires_frame *f = &s_frame[s_drawn];
    int lines = G32(VA_g_screen_pitch + 4);
    if (f->w == f->core_w || f->sw != G32(VA_g_screen_pitch) || lines <= 0 || y < 0 || y >= lines)
        return;
    int at_x = (f->w - f->core_w) / 2 + (int)floor((double)x * f->core_w / f->sw), at_y = y * f->h / lines;
    if (at_x < 0 || at_x >= f->w)
        return;
    host_tick_hold();
    render_world_view_pick(f->pixels, (uint32_t)f->w, (uint32_t)f->h, (uint32_t)f->core_w, (uint32_t)at_x, (uint32_t)at_y);
    host_tick_release();
}

/* the inventory turns the view grey and stops drawing the world: do the same to the large one */
void host_world_view_greyed(const uint8_t *lut)
{
    if (s_drawn < 0)
        return;
    int i;
    const struct hires_frame *from = &s_frame[s_drawn];
    struct hires_frame *f = free_frame(&i);
    uint32_t seq = f->seq;
    uint8_t *pixels = f->pixels;
    *f = *from;
    f->seq = seq;
    f->pixels = pixels;
    for (int y = f->vy; y < f->vy + f->vh; y++)
        for (int x = f->vx; x < f->vx + f->vw; x++)
            f->base[y * f->sw + x] = lut[f->base[y * f->sw + x]];
    for (size_t p = 0, n = (size_t)f->w * f->h; p < n; p++)
        pixels[p] = lut[from->pixels[p]];
    s_drawn = i;
}

void hires_flip(void)
{
    if (s_drawn >= 0)
        s_flipped = s_drawn;
    if (LOAD(s_want_w) <= 0)
        s_flipped = -1;
}

/* A tick can interrupt the game thread while that publishes a movie frame, so writers are counted. */
void hires_publish_begin(void)
{
    __atomic_add_fetch(&s_writers, 1, __ATOMIC_SEQ_CST);
}

void hires_publish_end(void)
{
    __atomic_add_fetch(&s_writes, 1, __ATOMIC_SEQ_CST);
    __atomic_sub_fetch(&s_writers, 1, __ATOMIC_SEQ_CST);
}

int hires_picture(void)
{
    return LOAD(s_writers) ? -1 : LOAD(s_writes) & 0x7fffffff;
}

void hires_publish(int with_world)
{
    STORE(s_published, with_world ? s_flipped : -1);
}

const struct hires_frame *hires_acquire(void)
{
    int i;
    do {
        i = LOAD(s_published);
        STORE(s_showing, i);
    } while (i != LOAD(s_published));                 /* the game thread leaves s_showing alone */
    return i < 0 ? NULL : &s_frame[i];
}

static int ui_mask(const struct hires_frame *f, const uint8_t *pixels, uint8_t *ui, int *area)
{
    int w = f->sw, x1 = f->vx + f->vw, y1 = f->vy + f->vh, lit = 0, kept = 0;
    memset(ui, 0xff, (size_t)w * f->sh);
    for (int y = f->vy; y < y1; y++)
        for (int i = y * w + f->vx, end = y * w + x1; i < end; i++) {
            int same = pixels[i] == f->base[i], nonzero = f->base[i] != 0;
            ui[i] = same ? 0 : 0xff;
            lit += nonzero;
            kept += same & nonzero;
        }
    if (kept * 20 < lit)
        return 0;
    /* A picture over the world can match it here and there by chance: a pixel is world only if at least
     * half of the pixels around it are. In place, so bit 0 keeps the first answer. */
    for (int y = f->vy + 1; y < y1 - 1; y++)
        for (int i = y * w + f->vx + 1, end = y * w + x1 - 1; i < end; i++) {
            if (ui[i])
                continue;
            int n = (ui[i - w - 1] & 1) + (ui[i - w] & 1) + (ui[i - w + 1] & 1) + (ui[i - 1] & 1) +
                    (ui[i + 1] & 1) + (ui[i + w - 1] & 1) + (ui[i + w] & 1) + (ui[i + w + 1] & 1);
            if (n > 4)
                ui[i] = 0xfe;
        }
    for (int y = f->vy; y < y1; y++)
        for (int i = y * w + f->vx, end = y * w + x1; i < end; i++)
            ui[i] = ui[i] ? 0xff : 0;

    /* The black inside of a panel over a black part of the world matches too. Such an area is closed off
     * by UI and has nothing but black in it: join connected world pixels and drop the ones without light. */
    enum { SEEN = 1 };
    for (int y = f->vy; y < y1; y++)
        for (int i = y * w + f->vx, end = y * w + x1; i < end; i++) {
            if (ui[i])
                continue;
            int size = 0, light = 0;
            area[size++] = i;
            ui[i] = SEEN;
            for (int k = 0; k < size; k++) {
                int p = area[k], px = p % w, py = p / w;
                light += f->base[p] != 0;
                if (px > f->vx && !ui[p - 1])     { ui[p - 1] = SEEN; area[size++] = p - 1; }
                if (px < x1 - 1 && !ui[p + 1])    { ui[p + 1] = SEEN; area[size++] = p + 1; }
                if (py > f->vy && !ui[p - w])     { ui[p - w] = SEEN; area[size++] = p - w; }
                if (py < y1 - 1 && !ui[p + w])    { ui[p + w] = SEEN; area[size++] = p + w; }
            }
            if (light <= size / 256)
                for (int k = 0; k < size; k++)
                    ui[area[k]] = 0xff;
        }
    for (int i = 0, n = w * f->sh; i < n; i++)
        ui[i] = ui[i] == SEEN ? 0 : 0xff;
    return 1;
}

int hires_ui_mask(const struct hires_frame *f, const uint8_t *pixels, uint8_t *ui)
{
    static int area[ROTH_FB_MAX];
    return ui_mask(f, pixels, ui, area);
}

/* Game thread, for a screenshot: the finished frame with its large world, as the window shows it but without
 * filtering. NULL if there is no large world. To be freed. */
uint8_t *host_large_picture(uint32_t *w, uint32_t *h)
{
    const uint8_t *pixels = (const uint8_t *)(uintptr_t)(uint32_t)G32(VA_g_framebuffer_ptr);
    const struct hires_frame *f = s_flipped < 0 ? NULL : &s_frame[s_flipped];
    if (f == NULL || f->sw != G32(VA_g_screen_pitch) || f->sh != G32(VA_g_screen_height))
        return NULL;
    size_t small = (size_t)f->sw * f->sh, large = (size_t)f->w * f->h;
    uint8_t *out = malloc(large), *ui = malloc(small);
    int *area = malloc(small * sizeof *area);
    if (out && ui && area && ui_mask(f, pixels, ui, area)) {
        int side = (f->w - f->core_w) / 2;
        memcpy(out, f->pixels, large);
        for (int y = 0; y < f->h; y++)
            for (int x = 0; x < f->core_w; x++) {
                int i = y * f->sh / f->h * f->sw + x * f->sw / f->core_w;
                if (ui[i])
                    out[(size_t)y * f->w + side + x] = pixels[i];
            }
        *w = (uint32_t)f->w;
        *h = (uint32_t)f->h;
    } else {
        free(out);
        out = NULL;
    }
    free(ui);
    free(area);
    return out;
}

#endif /* ROTH_STANDALONE */
