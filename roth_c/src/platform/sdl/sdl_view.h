/* sdl_view.h - how the finished frame is shown in the window: full screen, picture shape, filter.
 * The choices are kept in rothc.ini in the game directory; the game rewrites ROTH.INI itself. */
#ifndef ROTH_SDL_VIEW_H
#define ROTH_SDL_VIEW_H

#include <SDL3/SDL.h>

enum { VIEW_SHAPE_4_3, VIEW_SHAPE_PIXELS, VIEW_SHAPE_STRETCH, VIEW_SHAPES };
enum { VIEW_FILTER_SHARP, VIEW_FILTER_SMOOTH, VIEW_FILTER_PIXELS, VIEW_FILTERS };

struct sdl_view { int fullscreen, shape, filter; };
extern struct sdl_view g_view;

void sdl_view_load(const char *game_dir);

/* Alt+Enter: full screen, F11: shape, Shift+F11: filter. Returns 1 for events the game must not see. */
int sdl_view_key(SDL_Window *win, const SDL_KeyboardEvent *key);

/* Where to draw a frame meant to be shown as aspect_w:aspect_h in an out_w x out_h window. */
SDL_FRect sdl_view_rect(int out_w, int out_h, int aspect_w, int aspect_h);

/* Clear, draw the frame and, for a moment after a change, the name of the new setting. */
void sdl_view_draw(SDL_Renderer *ren, SDL_Texture *tex, int aspect_w, int aspect_h);

#endif
