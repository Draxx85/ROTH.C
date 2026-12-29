/* sdl_view.c - full screen, picture shape, filter and world size for the game window (see sdl_view.h).
 * Main thread only. */
#ifdef ROTH_STANDALONE

#include "sdl/sdl_view.h"
#include "common.h"

#include <stdio.h>
#include <string.h>

struct sdl_view g_view;

static const char *const k_shape_ini[VIEW_SHAPES] = { "wide", "4:3", "pixels", "stretch" };
static const char *const k_shape_note[VIEW_SHAPES] = {
    "Shape: wide", "Shape: 4:3 (original monitor)", "Shape: square pixels", "Shape: fill the window"
};
static const char *const k_filter_ini[VIEW_FILTERS] = { "sharp", "smooth", "pixels" };
static const char *const k_filter_note[VIEW_FILTERS] = {
    "Filter: sharp", "Filter: smooth", "Filter: raw pixels"
};

static const char *const k_world_ini[VIEW_WORLDS] = { "high", "1440", "1080", "720", "480", "original" };
static const int k_world_lines[VIEW_WORLDS] = { 0, 1440, 1080, 720, 480, 0 };
static const char *const k_world_note[VIEW_WORLDS] = {
    "3D world: window resolution", "3D world: 1440 lines", "3D world: 1080 lines", "3D world: 720 lines",
    "3D world: 480 lines", "3D world: original resolution"
};

#define NOTE_MS 2000
static char s_ini_path[1024];
static const char *s_note;
static Uint64 s_note_until;

static int find_name(const char *const *names, int count, const char *value, int fallback)
{
    for (int i = 0; i < count; i++)
        if (SDL_strcasecmp(names[i], value) == 0)
            return i;
    fprintf(stderr, "[sdl] rothc.ini: unknown value '%s'\n", value);
    return fallback;
}

void sdl_view_load(const char *game_dir)
{
    int n = snprintf(s_ini_path, sizeof s_ini_path, "%s/rothc.ini", game_dir);
    if (n < 0 || (size_t)n >= sizeof s_ini_path) {
        s_ini_path[0] = 0;
        return;
    }
    FILE *f = fopen(s_ini_path, "r");
    if (!f)
        return;
    char line[128], name[32], value[32];
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, " %31[A-Za-z] = %31[^ \t\r\n;]", name, value) != 2)
            continue;
        if (SDL_strcasecmp(name, "Fullscreen") == 0)
            g_view.fullscreen = SDL_strcasecmp(value, "on") == 0;
        else if (SDL_strcasecmp(name, "Shape") == 0)
            g_view.shape = find_name(k_shape_ini, VIEW_SHAPES, value, g_view.shape);
        else if (SDL_strcasecmp(name, "Filter") == 0)
            g_view.filter = find_name(k_filter_ini, VIEW_FILTERS, value, g_view.filter);
        else if (SDL_strcasecmp(name, "World") == 0)
            g_view.world = find_name(k_world_ini, VIEW_WORLDS, value, g_view.world);
    }
    fclose(f);
}

static void changed(const char *note)
{
    s_note = note;
    s_note_until = SDL_GetTicks() + NOTE_MS;

    FILE *f = s_ini_path[0] ? fopen(s_ini_path, "w") : NULL;
    if (!f) {
        fprintf(stderr, "[sdl] cannot save rothc.ini\n");
        return;
    }
    fprintf(f, "; Window settings. Alt+Enter: full screen, F11: shape, Shift+F11: filter, Ctrl+F11: 3D world\n"
               "Fullscreen=%s   ; on, off\n"
               "Shape=%s   ; wide, 4:3, pixels, stretch\n"
               "Filter=%s   ; sharp, smooth, pixels\n"
               "World=%s   ; high (window resolution), 1440, 1080, 720, 480 (lines), original\n",
            g_view.fullscreen ? "on" : "off", k_shape_ini[g_view.shape], k_filter_ini[g_view.filter],
            k_world_ini[g_view.world]);
    fclose(f);
}

enum { OPTION_FULLSCREEN, OPTION_SHAPE, OPTION_FILTER, OPTION_WORLD, OPTIONS };

static void next_value(SDL_Window *win, int option)
{
    switch (option) {
    case OPTION_FULLSCREEN:
        if (!SDL_SetWindowFullscreen(win, !g_view.fullscreen)) {
            fprintf(stderr, "[sdl] SDL_SetWindowFullscreen: %s\n", SDL_GetError());
            return;
        }
        g_view.fullscreen = !g_view.fullscreen;
        changed(g_view.fullscreen ? "Full screen" : "Window");
        break;
    case OPTION_SHAPE:
        g_view.shape = (g_view.shape + 1) % VIEW_SHAPES;
        changed(k_shape_note[g_view.shape]);
        break;
    case OPTION_FILTER:
        g_view.filter = (g_view.filter + 1) % VIEW_FILTERS;
        changed(k_filter_note[g_view.filter]);
        break;
    case OPTION_WORLD:
        g_view.world = (g_view.world + 1) % VIEW_WORLDS;
        changed(k_world_note[g_view.world]);
        break;
    }
}

/* The game thread asks, the window thread does it: only that one may touch the window. */
static int s_polled, s_request;                  /* request: option + 1, 0 = none */

void sdl_view_poll(SDL_Window *win)
{
    int request = __atomic_load_n(&s_request, __ATOMIC_SEQ_CST);
    if (request) {
        next_value(win, request - 1);
        s_note = NULL;                           /* the menu shows it */
        __atomic_store_n(&s_request, 0, __ATOMIC_SEQ_CST);
    }
    __atomic_store_n(&s_polled, 1, __ATOMIC_SEQ_CST);
}

int host_view_options(void)
{
    return __atomic_load_n(&s_polled, __ATOMIC_SEQ_CST) ? OPTIONS : 0;
}

void host_view_option_next(int option)
{
    __atomic_store_n(&s_request, option + 1, __ATOMIC_SEQ_CST);
}

int host_view_option_pending(void)
{
    return __atomic_load_n(&s_request, __ATOMIC_SEQ_CST) != 0;
}

int host_view_option_text(int option, char *text, int size)
{
    const char *value;
    switch (option) {
    case OPTION_FULLSCREEN: value = g_view.fullscreen ? "Full screen: on" : "Full screen: off"; break;
    case OPTION_SHAPE:      value = k_shape_note[g_view.shape];   break;
    case OPTION_FILTER:     value = k_filter_note[g_view.filter]; break;
    default:                value = k_world_note[g_view.world];   break;
    }
    return (int)SDL_strlcpy(text, value, (size_t)size);
}

int sdl_view_key(SDL_Window *win, const SDL_KeyboardEvent *key)
{
    static int enter_taken;                      /* the release belongs to the press we took */
    if (key->scancode == SDL_SCANCODE_RETURN) {
        if (!key->down) {
            int taken = enter_taken;
            enter_taken = 0;
            return taken;
        }
        if (key->repeat)
            return enter_taken;
        if (!(key->mod & SDL_KMOD_ALT))
            return 0;
        enter_taken = 1;
        next_value(win, OPTION_FULLSCREEN);
        return 1;
    }
    if (key->scancode == SDL_SCANCODE_F11) {
        if (key->down && !key->repeat)
            next_value(win, key->mod & SDL_KMOD_CTRL    ? OPTION_WORLD
                            : key->mod & SDL_KMOD_SHIFT ? OPTION_FILTER : OPTION_SHAPE);
        return 1;
    }
    return 0;
}

SDL_FRect sdl_view_rect(int out_w, int out_h, int aspect_w, int aspect_h)
{
    SDL_FRect r = { 0, 0, (float)out_w, (float)out_h };
    if (g_view.shape == VIEW_SHAPE_STRETCH || aspect_w <= 0 || aspect_h <= 0)
        return r;
    /* Every screen mode of the game filled a 4:3 monitor: 320x200 and 640x400 (16:10) as well as
     * the square-pixel ones. Other proportions are a bare movie frame, which keeps its own. */
    if (g_view.shape != VIEW_SHAPE_PIXELS &&
        aspect_w * 4 >= aspect_h * 5 && aspect_w * 10 <= aspect_h * 16) {
        aspect_w = 4;
        aspect_h = 3;
    }
    if ((int64_t)out_w * aspect_h > (int64_t)out_h * aspect_w)
        r.w = SDL_roundf((float)out_h * aspect_w / aspect_h);
    else
        r.h = SDL_roundf((float)out_w * aspect_h / aspect_w);
    r.x = SDL_floorf((out_w - r.w) / 2);
    r.y = SDL_floorf((out_h - r.h) / 2);
    return r;
}

static SDL_ScaleMode scale_mode(void)
{
    switch (g_view.filter) {
    case VIEW_FILTER_SMOOTH: return SDL_SCALEMODE_LINEAR;
    case VIEW_FILTER_PIXELS: return SDL_SCALEMODE_NEAREST;
    default:                 return SDL_SCALEMODE_PIXELART;   /* even pixels at any window size */
    }
}

void sdl_view_world_size(SDL_Renderer *ren, int aspect_w, int aspect_h, int *w, int *core_w, int *h)
{
    int out_w, out_h;
    *w = *core_w = *h = 0;
    if (g_view.world == VIEW_WORLD_ORIGINAL || !SDL_GetCurrentRenderOutputSize(ren, &out_w, &out_h))
        return;
    SDL_FRect r = sdl_view_rect(out_w, out_h, aspect_w, aspect_h);
    *core_w = (int)r.w;
    *w = g_view.shape == VIEW_SHAPE_WIDE ? out_w : *core_w;
    *h = (int)r.h;
    int lines = k_world_lines[g_view.world];
    if (lines && *h > 0) {
        *core_w = (int)((int64_t)*core_w * lines / *h);
        *w = (int)((int64_t)*w * lines / *h);
        *h = lines;
    }
}

int sdl_view_side(SDL_Renderer *ren, int aspect_w, int aspect_h)
{
    int out_w, out_h;
    if (g_view.shape != VIEW_SHAPE_WIDE || !SDL_GetCurrentRenderOutputSize(ren, &out_w, &out_h))
        return 0;
    SDL_FRect r = sdl_view_rect(out_w, out_h, aspect_w, aspect_h);
    return r.w < 1 ? 0 : (int)(r.x * 65536 / r.w);
}

static SDL_Texture *s_pointer;
static SDL_FRect s_pointer_at;                   /* w = 0: not shown */

void sdl_view_pointer(SDL_Renderer *ren, const uint32_t *argb, int w, int h, SDL_FRect at)
{
    s_pointer_at.w = 0;
    if (!argb)
        return;
    if (!s_pointer || s_pointer->w != w || s_pointer->h != h) {
        SDL_DestroyTexture(s_pointer);
        s_pointer = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    }
    if (s_pointer && SDL_UpdateTexture(s_pointer, NULL, argb, w * 4))
        s_pointer_at = at;
}

void sdl_view_draw(SDL_Renderer *ren, SDL_Texture *world, int world_core, SDL_Texture *tex, int aspect_w, int aspect_h)
{
    int out_w, out_h;
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    if (!SDL_GetCurrentRenderOutputSize(ren, &out_w, &out_h) || out_w <= 0 || out_h <= 0)
        return;
    SDL_FRect dst = sdl_view_rect(out_w, out_h, aspect_w, aspect_h);
    if (world) {
        SDL_FRect all = dst;
        all.w = dst.w * world->w / world_core;
        all.x = dst.x - (all.w - dst.w) / 2;
        /* At window resolution it is at most a few pixels off. A smaller world is enlarged like the frame. */
        int enlarge = k_world_lines[g_view.world] && world->h < dst.h;
        SDL_SetTextureScaleMode(world, enlarge ? scale_mode() : SDL_SCALEMODE_LINEAR);
        SDL_RenderTexture(ren, world, NULL, &all);
    }
    SDL_SetTextureScaleMode(tex, scale_mode());
    SDL_RenderTexture(ren, tex, NULL, &dst);
    if (s_pointer_at.w > 0) {
        SDL_FRect at = { dst.x + s_pointer_at.x * dst.w, dst.y + s_pointer_at.y * dst.h,
                         s_pointer_at.w * dst.w, s_pointer_at.h * dst.h };
        SDL_SetTextureBlendMode(s_pointer, SDL_BLENDMODE_BLEND);
        /* SDL 3.4 without a graphics driver can crash when it smooths a small picture */
        const char *driver = SDL_GetRendererName(ren);
        int software = driver && strcmp(driver, SDL_SOFTWARE_RENDERER) == 0;
        SDL_SetTextureScaleMode(s_pointer, software ? SDL_SCALEMODE_NEAREST : scale_mode());
        SDL_RenderTexture(ren, s_pointer, NULL, &at);
    }

    if (s_note && SDL_GetTicks() < s_note_until) {
        float zoom = SDL_max(1.0f, SDL_floorf(out_h / 360.0f));
        SDL_FRect box = { 6, 6, SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * (float)strlen(s_note) + 8, 16 };
        SDL_SetRenderScale(ren, zoom, zoom);
        SDL_RenderFillRect(ren, &box);
        SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
        SDL_RenderDebugText(ren, box.x + 4, box.y + 4, s_note);
        SDL_SetRenderScale(ren, 1, 1);
    }
}

#endif /* ROTH_STANDALONE */
