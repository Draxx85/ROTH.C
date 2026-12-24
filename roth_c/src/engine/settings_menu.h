/* settings_menu.h - settings menus from engine 3.983 (see settings_menu.c). */
#ifndef ROTH_SETTINGS_MENU_H
#define ROTH_SETTINGS_MENU_H
#include <stdint.h>

/* Message-box row flags added in 3.983. The row's low byte is an index into the settings table:
 * 1-4 are the subtitle toggles, 5 and up are the key bindings. */
#define MENU_ROW_KEY    0x00200000u      /* shows a key name; choosing the row waits for a new key */
#define MENU_ROW_GAMMA  0x00100000u      /* slider row that sets gamma */
#define MENU_FIRST_KEY  5u

/* Text ids from here on are not in the game's files: menu_own_text writes them. */
#define MENU_OWN_TEXT   0x10000u

uint32_t run_settings_submenu(uint32_t default_ret);
void     run_movie_menu(void);
void hide_making_of_movie(void);
uint32_t menu_append_key_name(char *text, uint32_t len, uint32_t row_value);
void     menu_assign_key(uint32_t row_value);
uint32_t menu_own_text(char *text, uint32_t size, uint32_t id);   /* returns the length with the terminator */

#endif
