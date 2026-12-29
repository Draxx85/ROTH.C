/* sdl_view.h - how the finished frame is shown in the window: full screen, picture shape, filter,
 * and the resolution of the 3D world.
 * The choices are kept in rothc.ini in the game directory; the game rewrites ROTH.INI itself. */
#ifndef ROTH_SDL_VIEW_H
#define ROTH_SDL_VIEW_H

#include <SDL3/SDL.h>

/* wide: the frame at 4:3 with more of the world at the sides of a wider window */
enum { VIEW_SHAPE_WIDE, VIEW_SHAPE_4_3, VIEW_SHAPE_PIXELS, VIEW_SHAPE_STRETCH, VIEW_SHAPES };
/* high: as many lines as the window shows; a number: that many lines, scaled to the window */
enum {
    VIEW_WORLD_HIGH, VIEW_WORLD_1440, VIEW_WORLD_1080, VIEW_WORLD_720, VIEW_WORLD_480, VIEW_WORLD_ORIGINAL,
    VIEW_WORLDS
};
enum { VIEW_FILTER_SHARP, VIEW_FILTER_SMOOTH, VIEW_FILTER_PIXELS, VIEW_FILTERS };

struct sdl_view { int fullscreen, shape, filter, world; };
extern struct sdl_view g_view;

void sdl_view_load(const char *game_dir);

/* Alt+Enter: full screen, F11: shape, Shift+F11: filter, Ctrl+F11: world. Returns 1 for events the game must not see. */
int sdl_view_key(SDL_Window *win, const SDL_KeyboardEvent *key);

/* Each round of the window loop: carry out what the game's Display menu asked for (host_view_option_*). */
void sdl_view_poll(SDL_Window *win);

/* Where to draw a frame meant to be shown as aspect_w:aspect_h in an out_w x out_h window. */
SDL_FRect sdl_view_rect(int out_w, int out_h, int aspect_w, int aspect_h);

/* The size to draw the world at: core_w x h has the proportions of a frame of this shape on screen now, w is
 * more when the world goes on at its sides. All 0 when the world is to stay as the game draws it. */
void sdl_view_world_size(SDL_Renderer *ren, int aspect_w, int aspect_h, int *w, int *core_w, int *h);

/* The room beside the frame at each side that belongs to the picture, 65536 = the width of the frame. */
int sdl_view_side(SDL_Renderer *ren, int aspect_w, int aspect_h);

/* The mouse pointer for the next sdl_view_draw, which puts it over everything: w x h pixels, shown at `at`, where the
 * frame goes from 0 to 1 in both directions. argb = NULL: none. */
void sdl_view_pointer(SDL_Renderer *ren, const uint32_t *argb, int w, int h, SDL_FRect at);

/* Clear, draw the large world (if any), the frame over it and, for a moment after a change, the name of
 * the new setting. With a world, the frame is transparent wherever it shows no UI and lies
 * over the middle world_core columns of it. */
void sdl_view_draw(SDL_Renderer *ren, SDL_Texture *world, int world_core, SDL_Texture *tex, int aspect_w, int aspect_h);

#endif
