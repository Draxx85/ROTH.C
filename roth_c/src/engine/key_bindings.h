/* key_bindings.h - configurable movement/fire keys from engine 3.983 (see key_bindings.c). */
#ifndef ROTH_KEY_BINDINGS_H
#define ROTH_KEY_BINDINGS_H
#include <stdint.h>

/* Same order as the nine dwords at 3.983 0x84260 and as the Key* fields of ROTH.INI. */
enum {
    KEYBIND_FORWARD, KEYBIND_BACKWARD, KEYBIND_TURN_LEFT, KEYBIND_TURN_RIGHT,
    KEYBIND_STRAFE_LEFT, KEYBIND_STRAFE_RIGHT, KEYBIND_JUMP, KEYBIND_CROUCH,
    KEYBIND_FIRE,
    KEYBIND_COUNT,
    KEYBIND_HELD_COUNT = KEYBIND_FIRE        /* the first eight are per-frame held keys */
};

extern uint32_t g_key_bindings[KEYBIND_COUNT];   /* set-1 make scancodes */
extern const char g_roth_ini_template[];         /* 3.983 keyword template (0x762ef) */

void key_bindings_reset(void);
void key_bindings_load(const uint8_t *ini_record);
int  key_bindings_format(char *out, int (*fmt)(char *, const char *, ...));
int  key_bindings_hides_shortcut(uint8_t scancode);
const char *key_binding_name(uint32_t scancode); /* NULL when the key cannot be bound */
void key_bindings_assign(uint32_t index, uint8_t scancode);

#endif
