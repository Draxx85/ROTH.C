/* key_bindings.c - configurable movement/fire keys.
 *
 * The rest of src/engine reconstructs engine 3.925, whose movement keys are fixed. Engine 3.983
 * (the GOG release) reads them from ROTH.INI. This file adds that behavior:
 *
 *   read_roth_ini   0x263a0  sets the defaults, then takes every nonzero Key* value
 *   write_roth_ini  0x2625c  writes the Key* and Gamma lines after MouseSpeed
 *   held-key scan   0x129f6  walks the eight movement bindings, then the four fixed look keys
 *   keymap_dispatch 0x145c2  tests the fire binding before the shortcut table
 *
 * 3.983 also dropped eight 3.925 shortcuts from the table, which freed W, F and Space for
 * movement. They are kept here, but give way when their key is bound. */
#include "engine.h"
#include "common.h"
#include "key_bindings.h"

/* ROTH.INI record offsets produced by the template below. */
#define INI_KEYS   0x20u
#define INI_GAMMA  0x44u

static const uint32_t k_defaults[KEYBIND_COUNT] = {
    0x48, 0x50, 0x4b, 0x4d,      /* arrows: forward, backward, turn left, turn right */
    0x33, 0x34,                  /* , and . : strafe left, strafe right */
    0x1e, 0x2c, 0x1d             /* A: jump, Z: crouch, Ctrl: fire */
};

uint32_t g_key_bindings[KEYBIND_COUNT] = {
    0x48, 0x50, 0x4b, 0x4d, 0x33, 0x34, 0x1e, 0x2c, 0x1d
};

/* The 3.925 engine does not load a saved gamma level. Carry the value through a save unchanged. */
static uint32_t s_ini_gamma;

const char g_roth_ini_template[] =
    "SPEECHSUB=A;SPEECHAUD=A;MOVIESUB=A;MOVIEAUD=A;VIDEOMODE=L;VIEWSIZE=S;SOUNDFXVOL=S;"
    "SPEECHVOL=S;MOVIEVOL=S;MUSICVOL=S;MOUSESPEED=S;KEYFWRD=L;KEYBKWRD=L;KEYLEFT=L;KEYRIGHT=L;"
    "KEYWLEFT=L;KEYWRIGHT=L;KEYJUMP=L;KEYCRAWL=L;KEYFIRE=L;GAMMA=L;";

void key_bindings_reset(void)
{
    for (int i = 0; i < KEYBIND_COUNT; i++)
        g_key_bindings[i] = k_defaults[i];
}

/* A missing or zero field keeps the default (0x26555-0x265d6). */
void key_bindings_load(const uint8_t *ini_record)
{
    const uint32_t *keys = (const uint32_t *)(const void *)(ini_record + INI_KEYS);
    for (int i = 0; i < KEYBIND_COUNT; i++)
        if (keys[i] != 0)
            g_key_bindings[i] = keys[i];
    uint32_t gamma = *(const uint32_t *)(const void *)(ini_record + INI_GAMMA);
    if (gamma <= 0x10)                                        /* 0x265dc */
        s_ini_gamma = gamma;
}

int key_bindings_format(char *out, int (*fmt)(char *, const char *, ...))
{
    const uint32_t *k = g_key_bindings;
    return fmt(out,
        "KeyFwrd=0x%x\r\nKeyBkwrd=0x%x\r\nKeyLeft=0x%x\r\nKeyRight=0x%x\r\nKeyWLeft=0x%x\r\n"
        "KeyWRight=0x%x\r\nKeyJump=0x%x\r\nKeyCrawl=0x%x\r\nKeyFire=0x%x\r\nGamma=0x%x\r\n",
        k[0], k[1], k[2], k[3], k[4], k[5], k[6], k[7], k[8], s_ini_gamma);
}

/* True when the shortcut table's entry for this key must not run: the fixed Ctrl fire entry,
 * which the fire binding replaces, and a 3.925-only shortcut whose key is now bound. Enter is
 * also absent from the 3.983 table, but 3.925 needs it to accept dialogue choices. */
int key_bindings_hides_shortcut(uint8_t scancode)
{
    switch (scancode) {
    case 0x1d:                                                /* Ctrl: fire */
        return 1;
    case 0x11: case 0x14: case 0x21: case 0x26:               /* W, T, F, L */
    case 0x30: case 0x31: case 0x32: case 0x39:               /* B, N, M, Space */
        for (int i = 0; i < KEYBIND_COUNT; i++)
            if ((uint8_t)g_key_bindings[i] == scancode)
                return 1;
        return 0;
    default:
        return 0;
    }
}
