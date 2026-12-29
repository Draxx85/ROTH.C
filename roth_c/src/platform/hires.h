/* hires.h - the 3D world at window resolution, under the game's own frame.
 *
 * The game draws its 640x480 (or smaller) frame as always: world first, then the UI over it. Right after
 * the world, the game thread keeps a copy of that frame and draws the same world again, larger. Pixels of
 * the finished frame that no longer match the copy are UI. The window shows the large world and, over it,
 * only those pixels, so text and panels keep the size and shape of the original frame. */
#ifndef ROTH_HIRES_H
#define ROTH_HIRES_H

#include <stdint.h>
#include "shared_fb.h"

struct hires_frame {
    uint32_t seq;                    /* different for every drawn frame */
    int w, h;                        /* the large world */
    int core_w;                      /* its middle columns that belong to the game's frame; the rest is extra view */
    int sw, sh;                      /* the game's frame */
    int vx, vy, vw, vh;              /* its 3D view; everything outside is UI */
    uint8_t base[ROTH_FB_MAX];       /* the game's frame just after its world was drawn */
    uint8_t *pixels;                 /* w * h palette indexes */
};

/* Window thread. Ask for worlds of this size (0 = none), core_w of it for the game's own frame and the rest
 * beside it; returns the size that will be drawn. */
void hires_request(int *w, int *core_w, int *h);
/* Window thread. The large world that belongs to the published frame, or NULL. Valid until the next call. */
const struct hires_frame *hires_acquire(void);
/* Window thread. The number of the published picture, or -1 while it changes. The same number before and after
 * reading it means that the pixels, the palette and the large world belong together. */
int hires_picture(void);
/* ui[i] = 0xff where the published frame shows UI, 0 where it shows the world. Returns 0 when the frame
 * has nothing left of the world (a movie, a full-screen picture). */
int hires_ui_mask(const struct hires_frame *f, const uint8_t *pixels, uint8_t *ui);

/* The mouse pointer where it reaches beyond the left or right edge of the frame; inside, it is part of the frame. */
struct hires_pointer {
    int w, h;                        /* w = 0: there is none */
    int x, y, line_h;                /* top left, in pixels of the frame; lines of the frame per line of the pointer */
    uint8_t pixels[32 * 32];         /* w * h palette indexes, 0 is clear */
};
extern struct hires_pointer g_hires_pointer;   /* changes with the published picture */
/* Window thread. Room for the pointer at each side of the frame, 65536 = the width of the frame. */
void hires_pointer_side(int side);
int32_t host_pointer_side(void);     /* the same in pixels of the frame, for the game thread */

/* Game thread. Everything that changes the published picture goes between begin and end. */
void hires_publish_begin(void);
void hires_publish_end(void);
void hires_flip(void);               /* the finished frame was taken over for publishing */
void hires_publish(int with_world);  /* a frame is being published: the flipped one, or something else */

#endif
