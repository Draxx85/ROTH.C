/* key_bindings.c - configurable movement/fire keys.
 *
 * The rest of src/engine reconstructs engine 3.925, whose movement keys are fixed. Engine 3.983
 * (the GOG release) reads them from ROTH.INI. This file adds that behavior:
 *
 *   read_roth_ini   0x263a0  sets the defaults, then takes every nonzero Key* value
 *   write_roth_ini  0x2625c  writes the Key* and Gamma lines after MouseSpeed
 *   held-key scan   0x129f6  walks the eight movement bindings, then the four fixed look keys
 *   keymap_dispatch 0x145c2  tests the fire binding before the shortcut table
 *   key menu        0x120e7  names of the keys that can be bound; 0x25a39 changes a binding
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
        G16(VA_g_gamma_level) = (uint16_t)gamma;
}

int key_bindings_format(char *out, int (*fmt)(char *, const char *, ...))
{
    const uint32_t *k = g_key_bindings;
    return fmt(out,
        "KeyFwrd=0x%x\r\nKeyBkwrd=0x%x\r\nKeyLeft=0x%x\r\nKeyRight=0x%x\r\nKeyWLeft=0x%x\r\n"
        "KeyWRight=0x%x\r\nKeyJump=0x%x\r\nKeyCrawl=0x%x\r\nKeyFire=0x%x\r\nGamma=0x%x\r\n",
        k[0], k[1], k[2], k[3], k[4], k[5], k[6], k[7], k[8],
        (uint32_t)G16(VA_g_gamma_level));
}

/* The keys 3.983 lets the player bind, with its names for them (0x708c2). Esc, the function keys
 * and the digits are not in the list; choosing one leaves the binding as it was. */
static const struct { uint8_t scancode; const char *name; } k_key_names[] = {
    { 0x10, "Q" }, { 0x11, "W" }, { 0x12, "E" }, { 0x13, "R" }, { 0x14, "T" }, { 0x15, "Y" },
    { 0x16, "U" }, { 0x18, "O" }, { 0x19, "P" }, { 0x1e, "A" }, { 0x1f, "S" }, { 0x20, "D" },
    { 0x21, "F" }, { 0x22, "G" }, { 0x24, "J" }, { 0x25, "K" }, { 0x26, "L" }, { 0x2c, "Z" },
    { 0x2d, "X" }, { 0x30, "B" }, { 0x31, "N" }, { 0x32, "M" }, { 0x1a, "[" }, { 0x1b, "]" },
    { 0x34, "Dot" }, { 0x2b, "Hash" }, { 0x33, "Comma" }, { 0x35, "Fwd-Slash" }, { 0x28, "@" },
    { 0x0c, "Minus" }, { 0x0d, "Plus" }, { 0x56, "Back-Slash" }, { 0x27, "Colon" },
    { 0x39, "Space" }, { 0x53, "Del" }, { 0x0e, "BackSpace" }, { 0x4b, "Crsr-Left" },
    { 0x4d, "Crsr-Right" }, { 0x48, "Crsr-Up" }, { 0x50, "Crsr-Down" }, { 0x1c, "Return" },
    { 0x1d, "Ctrl" }, { 0x45, "NumLock" }, { 0x37, "Pad-star" }, { 0x4a, "Pad-minus" },
    { 0x4e, "Pad-plus" }, { 0x52, "Insert" }, { 0x3a, "CapsLock" }, { 0x0f, "Tab" },
};

const char *key_binding_name(uint32_t scancode)
{
    for (unsigned i = 0; i < sizeof k_key_names / sizeof k_key_names[0]; i++)
        if (k_key_names[i].scancode == (uint8_t)scancode)
            return k_key_names[i].name;
    return NULL;
}

/* A movement action that already used the key loses it. Fire keeps its key, as in 3.983. */
void key_bindings_assign(uint32_t index, uint8_t scancode)
{
    if (key_binding_name(scancode) == NULL)
        return;
    for (int i = 0; i < KEYBIND_HELD_COUNT; i++)
        if (g_key_bindings[i] == scancode)
            g_key_bindings[i] = 0;
    g_key_bindings[index] = scancode;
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
