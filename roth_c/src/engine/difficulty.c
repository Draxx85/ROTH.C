/* difficulty.c - combat and adventure difficulty.
 *
 * The rest of src/engine reconstructs engine 3.925, which has no combat difficulty: its damage
 * equals Hard. Engine 3.983 (the GOG release) added the following:
 *
 *   select_difficulty          0x2475c  two menus shown when a new game starts
 *   apply_reduced_damage...    0x32086  damage to the player: half on Easy, double on Very hard
 *   update_dynamic_entities    0x42a68  damage to enemies: double on Easy and Normal
 *   write/read_player_state    0x3e0d0 / 0x3e170  both settings share the word at +0x2e
 *   show_game_status           0x1e5f8  the F8 message
 *
 * Adventure difficulty is 3.925's F3 object-select flag: 0 picks objects automatically (Easy),
 * 1 leaves it to the player (Hard). 3.983 keeps it in the byte after combat difficulty. */
#include "engine.h"
#include "common.h"
#include "difficulty.h"

/* Text ids in DBASE400.DAT. */
#define TEXT_EASY       0x54u
#define TEXT_NORMAL     0x55u
#define TEXT_HARD       0x56u
#define TEXT_VERY_HARD  0x61u
#define TEXT_COMBAT     0x6du
#define TEXT_ADVENTURE  0x6eu

/* 3.983 starts at 0 and relies on the menu. Hard keeps 3.925's damage if a game starts without it. */
uint8_t g_combat_difficulty = DIFFICULTY_HARD;

/* Message-box descriptors 0x71c3c and 0x71c80: title, body, style | first row << 16, scroll,
 * row count, then {text, alternate text, flags} per row. The menu code updates them. */
static uint32_t s_combat_menu[] = {
    TEXT_COMBAT, 0, 0x000202d8, 0, 4,
    TEXT_EASY, 0, 0,  TEXT_NORMAL, 0, 0,  TEXT_HARD, 0, 0,  TEXT_VERY_HARD, 0, 0
};
static uint32_t s_adventure_menu[] = {
    TEXT_ADVENTURE, 0, 0x000002d8, 0, 2,
    TEXT_EASY, 0, 0,  TEXT_HARD, 0, 0
};

uint32_t difficulty_scale_damage_to_player(uint32_t damage)
{
    if (g_combat_difficulty == DIFFICULTY_EASY)      damage >>= 1;    /* 0x32098 */
    if (g_combat_difficulty == DIFFICULTY_VERY_HARD) damage += damage; /* 0x3209f */
    return damage;
}

int32_t difficulty_scale_damage_to_enemy(int32_t damage)
{
    return (int8_t)g_combat_difficulty > DIFFICULTY_NORMAL ? damage : damage * 2;  /* 0x42a68 */
}

uint16_t difficulty_save_word(void)
{
    return (uint16_t)(g_combat_difficulty | (G8(VA_g_object_select_easy_flag) << 8));
}

/* Saves written by 3.925 hold the top half of the height here: 0, which reads as Easy exactly as
 * it does in 3.983, or 0xffff. The latter is no valid setting, so it becomes Hard. */
void difficulty_load_word(uint16_t word)
{
    if ((word & 0xff) > DIFFICULTY_VERY_HARD || (word >> 8) > 1)
        word = DIFFICULTY_HARD;
    g_combat_difficulty = (uint8_t)word;
    G32(VA_g_object_select_easy_flag) = word >> 8;
}

/* Cancelling the first menu selects Hard; cancelling the second selects Easy. */
void select_difficulty(void)
{
    uint32_t choice = show_message_box((uint32_t)(uintptr_t)s_combat_menu, 0);
    g_combat_difficulty = choice == 0 ? DIFFICULTY_HARD : (uint8_t)(choice - 1);
    choice = show_message_box((uint32_t)(uintptr_t)s_adventure_menu, 0);
    G8(VA_g_object_select_easy_flag) = choice == 2;
}

static char *append(char *out, const char *text)
{
    while ((*out = *text++) != 0) out++;
    return out;
}

static char *append_setting(char *out, uint32_t title, uint32_t value)
{
    char text[0x80];
    out = append(out, "^^");
    resolve_dbase100_text((uint32_t)(uintptr_t)text, sizeof text, title, 0);
    out = append(out, text);
    out = append(out, " : ");
    resolve_dbase100_text((uint32_t)(uintptr_t)text, sizeof text, value, 0);
    return append(out, text);
}

void show_game_status(void)
{
    char message[0x400], screen[0x80];
    uint32_t combat = TEXT_EASY;
    if (g_combat_difficulty == DIFFICULTY_NORMAL)    combat = TEXT_NORMAL;
    if (g_combat_difficulty == DIFFICULTY_HARD)      combat = TEXT_HARD;
    if (g_combat_difficulty == DIFFICULTY_VERY_HARD) combat = TEXT_VERY_HARD;

    char *out = append(message, (const char *)GADDR(VA_g_version_string));
    out = append_setting(out, TEXT_COMBAT, combat);
    out = append_setting(out, TEXT_ADVENTURE,
                         G8(VA_g_object_select_easy_flag) == 1 ? TEXT_HARD : TEXT_EASY);
    roth_sprintf(screen, "^^Screen : %D x %D",
                 (uint32_t)G32(VA_g_screen_pitch), (uint32_t)G32(VA_g_screen_pitch + 0x8));
    append(out, screen);
    show_timed_message(message);
}
