/* screenshot.c: the 3.983 F12 screenshot, absent from 3.925.
 *
 *   save_screenshot  0x27b2a  picks the file name
 *   write_bmp        0x27974  8-bit BMP of the back buffer, bottom row first
 *
 * Difference from 3.983: it only uses the names roth0 to roth9, starts at 0 in every run and overwrites
 * older pictures; this skips names that already exist. With a larger world on, the picture has its size.
 */
#include <stdlib.h>
#include "common.h"
#include "screenshot.h"

#define BMP_HEADER 0x436u                 /* 14 + 40 bytes of headers, 256 palette entries */
#define BMP_BUFFER 0x1280                 /* holds the headers, later up to 0x1000 bytes and one row */

static void put32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }

static void write_bmp(const char *name)
{
    ensure_das_cache_heap_space(BMP_BUFFER);
    uint32_t handle = pool_alloc_handle((uint32_t *)(uintptr_t)(uint32_t)G32(VA_g_das_cache_heap_handle), BMP_BUFFER);
    if (handle == 0) return;
    const uint8_t *picture = (const uint8_t *)(uintptr_t)(uint32_t)G32(VA_g_framebuffer_ptr);
    uint8_t *large = NULL;
    uint8_t *buf = *(uint8_t **)(uintptr_t)handle;
    uint32_t pitch = (uint32_t)G32(VA_g_screen_pitch), height = (uint32_t)G32(VA_g_screen_height);
#ifdef ROTH_STANDALONE
    large = host_large_picture(&pitch, &height);
    if (large != NULL) picture = large;
#endif

    memset(buf, 0, BMP_HEADER);
    buf[0] = 'B'; buf[1] = 'M';
    put32(buf + 0x02, pitch * height + BMP_HEADER);
    put32(buf + 0x0a, BMP_HEADER);
    put32(buf + 0x0e, 0x28);
    put32(buf + 0x12, pitch);
    put32(buf + 0x16, height);
    buf[0x1a] = 1;                        /* planes */
    buf[0x1c] = 8;                        /* bits per pixel */
    put32(buf + 0x22, pitch * height);
    put32(buf + 0x2e, 0x100);
    const uint8_t *rgb = (const uint8_t *)(uintptr_t)(uint32_t)G32(VA_g_palette_rgb_ptr);
    for (int i = 0; i < 0x100; i++, rgb += 3) {
        buf[0x36 + i * 4] = (uint8_t)(rgb[2] << 2);
        buf[0x37 + i * 4] = (uint8_t)(rgb[1] << 2);
        buf[0x38 + i * 4] = (uint8_t)(rgb[0] << 2);
    }

    uint32_t file = dos_open_file((uint32_t)(uintptr_t)name, 1);
    if (file != 0) {
        if (dos_write_items((uint32_t)(uintptr_t)buf, BMP_HEADER, 1, file) == 1) {
            const uint8_t *row = picture + pitch * height;
            uint32_t n = 0;
            for (uint32_t y = 0; y < height; y++) {
                row -= pitch;
                if (large != NULL) {          /* its rows can be longer than the buffer */
                    dos_write_items((uint32_t)(uintptr_t)row, pitch, 1, file);
                    continue;
                }
                memcpy(buf + n, row, pitch);
                n += pitch;
                if (n > 0x1000 || (y + 1 == height && n != 0)) {
                    dos_write_items((uint32_t)(uintptr_t)buf, n, 1, file);
                    n = 0;
                }
            }
        }
        dos_close_handle(file);
    }
    free(large);
    pool_free_handle((uint32_t *)(uintptr_t)(uint32_t)G32(VA_g_das_cache_heap_handle), (uint32_t *)(uintptr_t)handle);
}

void save_screenshot(void)
{
    static uint32_t next;
    char name[0x14];
    for (; next < 10000; next++) {        /* roth9999.bmp is the last 8.3 name */
        roth_sprintf(name, "roth%d.bmp", (int)next);
        uint32_t taken = dos_open_file((uint32_t)(uintptr_t)name, 0);
        if (taken == 0) {
            write_bmp(name);
            next++;
            return;
        }
        dos_close_handle(taken);
    }
}
