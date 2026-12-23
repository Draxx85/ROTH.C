/* difficulty.h - difficulty settings from engine 3.983 (see difficulty.c). */
#ifndef ROTH_DIFFICULTY_H
#define ROTH_DIFFICULTY_H
#include <stdint.h>

enum { DIFFICULTY_EASY, DIFFICULTY_NORMAL, DIFFICULTY_HARD, DIFFICULTY_VERY_HARD };

#define MENU_ROW_SELECT_DIFFICULTY 0x02000004u   /* message-box row: open settings case 4 */

extern uint8_t g_combat_difficulty;              /* 3.983 0x84244 */

uint32_t difficulty_scale_damage_to_player(uint32_t damage);
int32_t  difficulty_scale_damage_to_enemy(int32_t damage);
uint16_t difficulty_save_word(void);
void     difficulty_load_word(uint16_t word);
void     select_difficulty(void);
void     show_game_status(void);

#endif
