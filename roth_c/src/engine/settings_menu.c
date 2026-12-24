/* settings_menu.c - the settings menus.
 *
 * The rest of src/engine reconstructs engine 3.925. Engine 3.983 (the GOG release) shows the same
 * six settings in the game and at the main menu, and adds gamma and key menus:
 *
 *   run_settings_submenu  0x2487c  Volume, Subtitles, Screen, Gamma, Input, Define movement keys
 *   screen_menu           0x24580  marks the current mode; leaving always applies the mode
 *   gamma_menu            0x2479a  one slider, applied while it moves
 *   key_menu              0x2456d  shown again after each change until it is closed
 *   menu_append_key_name  0x24c55  " : <key>" after the row text
 *   menu_assign_key       0x25a1e  "press a key" box, then the new binding
 *   run_movie_menu        0x248b3  Intro, Credits, Making of
 *
 * The Display menu, last in the settings, is new: the options of the window (sdl_view.c). */
#include "engine.h"
#include "common.h"
#include "key_bindings.h"
#include "settings_menu.h"

/* Message-box descriptors: title, body, icon | first row << 16, scroll, row count, then
 * {text, alternate text, value} per row. Text ids are in DBASE400.DAT. The menu code writes the
 * selected row and slider values back into them. */
#define ICON 0x2d8
#define BOX(title, icon, rows) (title), 0, (icon), 0, (rows)
#define ROW(text, value) (text), 0, (value)

static uint32_t s_settings_menu[] = {                         /* 0x71cac */
    BOX(0x2f, ICON, 6),
    ROW(0x12, 0), ROW(0x13, 0), ROW(0x2c, 0), ROW(0x6c, 0), ROW(0x30, 0), ROW(0x57, 0),
    ROW(MENU_OWN_TEXT, 0)                                     /* only counted when there is a window */
};
#define VIEW_ROW(option) ROW(MENU_OWN_TEXT + 1 + (option), 0)
static uint32_t s_display_menu[] = {
    BOX(MENU_OWN_TEXT, ICON, 0), VIEW_ROW(0), VIEW_ROW(1), VIEW_ROW(2), VIEW_ROW(3)
};
static uint32_t s_gamma_menu[] = {                            /* 0x71a54 */
    BOX(0x6c, ICON, 1), ROW(0x6b, 0x10000000u | MENU_ROW_GAMMA)
};
#define KEY_ROW(text, key) ROW(text, MENU_ROW_KEY | (MENU_FIRST_KEY + (key)))
static uint32_t s_key_menu[] = {                              /* 0x71a74 */
    BOX(0x57, ICON, 9),
    KEY_ROW(0x58, KEYBIND_FORWARD),     KEY_ROW(0x5b, KEYBIND_BACKWARD),
    KEY_ROW(0x59, KEYBIND_TURN_LEFT),   KEY_ROW(0x5a, KEYBIND_TURN_RIGHT),
    KEY_ROW(0x5c, KEYBIND_STRAFE_LEFT), KEY_ROW(0x5d, KEYBIND_STRAFE_RIGHT),
    KEY_ROW(0x5e, KEYBIND_FIRE),
    KEY_ROW(0x69, KEYBIND_JUMP),        KEY_ROW(0x6a, KEYBIND_CROUCH)
};
static uint32_t s_press_key_box[] = { BOX(0x57, ICON, 1), ROW(0x60, 0) };         /* 0x71a34 */
static uint32_t s_movie_menu[] = {                            /* 0x719dc; 0x400000 plays a record */
    BOX(0x48, 0x380, 3), ROW(0x4e, 0x400005), ROW(0x50, 0x400007), ROW(0x4f, 0x400006)
};

static uint32_t show_box(uint32_t *box, uint32_t flags)
{
    return show_message_box((uint32_t)(uintptr_t)box, flags);
}

/* The 3.925 screen box (desc 0x7196c) stays in use because its slider word is the view size that
 * read_roth_ini and set_7049a_from_71988 share. */
#define SCREEN_BOX    (VA_g_choice_selected_index + 0x5fc)
#define SCREEN_COUNT  (SCREEN_BOX + 0x10)
#define SCREEN_ROWS   (SCREEN_BOX + 0x14)
#define SCREEN_SLIDER (SCREEN_ROWS + 8)

static uint32_t screen_menu(void)
{
    static const struct { uint8_t mode, text, marked_text; uint32_t mode_word; } k_modes[] = {
        { 0x66, 0x37, 0x62, 0 }, { 0x64, 0x38, 0x63, 0 }, { 0x65, 0x39, 0x64, 0 },
        { 1, 0x3a, 0x65, VA_g_vesa_scale_and_mode_table + 0x36 },
        { 2, 0x3b, 0x66, VA_g_vesa_scale_and_mode_table + 0x40 },
        { 7, 0x3c, 0x67, VA_g_vesa_scale_and_mode_table + 0x72 },
        { 8, 0x3d, 0x68, VA_g_vesa_scale_and_mode_table + 0x7c },
    };
    if (G8(VA_g_vesa_mode_table_built) == 2)
        G8(VA_g_vesa_mode_table_built) = 0;
    if (G8(VA_g_vesa_mode_table_built) == 0) {
        uint32_t box = show_message_box((uint32_t)GADDR(VA_g_choice_selected_index + 0x584), 0x20);
        init_video_mode_table_once();
        free_das_cache_handle_if(box);
    }

    uint32_t rows = 1;                                        /* row 0 is the view size slider */
    for (uint32_t i = 0; i < sizeof k_modes / sizeof k_modes[0]; i++) {
        if (k_modes[i].mode_word != 0 && G16(k_modes[i].mode_word) == 0)
            continue;                                         /* the display does not offer it */
        uint32_t row = SCREEN_ROWS + rows++ * 0xc;
        G32(row) = G32(VA_g_selected_video_mode) == k_modes[i].mode ? k_modes[i].marked_text
                                                                    : k_modes[i].text;
        G32(row + 8) = k_modes[i].mode;
    }
    G32(SCREEN_COUNT) = (int32_t)rows;
    G16(SCREEN_SLIDER) = (uint16_t)((0x10u - G8(VA_g_cfg_das2_arg + 0x1be)) << 4);

    uint32_t choice = show_message_box((uint32_t)GADDR(SCREEN_BOX), 0x10);
    /* 3.983 takes any result as a row: Enter on the slider stores the slider value as the mode, and
     * M, which returns the movie gallery code 0x7d0, stores whatever lies far past the list. */
    if (choice > 1 && choice <= rows) {
        uint32_t mode = (uint32_t)G32(SCREEN_ROWS + (choice - 1) * 0xc + 8) & 0xffff;
        G32(VA_g_selected_video_mode) = (int32_t)mode;
        if ((mode == 7 || mode == 8) && (uint32_t)G32(VA_g_framebuffer_bytes) < 0x3e800) {
            show_message_box((uint32_t)GADDR(VA_g_choice_selected_index + 0x5dc), 0);
            return 0x603e9;                                   /* needs a restart */
        }
    }
    return 0x503e9;                                           /* apply the mode */
}

static void gamma_menu(void)
{
    uint32_t *value = &s_gamma_menu[7];
    *value = (*value & 0xffff0000u) | ((uint32_t)G16(VA_g_gamma_level) << 4);
    show_box(s_gamma_menu, 0x10);
}

static void key_menu(void)
{
    while (show_box(s_key_menu, 0) != 0)
        ;
}

uint32_t menu_own_text(char *text, uint32_t size, uint32_t id)
{
    if (id != MENU_OWN_TEXT)
        return (uint32_t)host_view_option_text((int)(id - MENU_OWN_TEXT - 1), text, (int)size) + 1;
    strcpy(text, "Display settings");
    return sizeof "Display settings";
}

/* Shown again after each change until it is closed. */
static void display_menu(void)
{
    uint32_t choice;
    s_display_menu[4] = (uint32_t)host_view_options();
    while ((choice = show_box(s_display_menu, 0)) != 0) {
        if (choice > s_display_menu[4])                       /* M returns a code of its own */
            continue;
        host_view_option_next((int)choice - 1);
        uint16_t start = G16(VA_g_frame_tick_counter);        /* going full screen takes a moment */
        while (host_view_option_pending() && (uint16_t)(G16(VA_g_frame_tick_counter) - start) < 140) {
            update_frame_time_scale();
            service_audio_sequence();
        }
    }
}

uint32_t run_settings_submenu(uint32_t default_ret)
{
    for (;;) {
        s_settings_menu[4] = host_view_options() != 0 ? 7 : 6;
        switch (show_box(s_settings_menu, 0)) {
        case 0: return default_ret;
        case 1: show_message_box((uint32_t)GADDR(VA_g_mouse_speed + 0x11c), 0x10); break;
        case 2:                                               /* shown again after each toggle */
            while (show_message_box((uint32_t)GADDR(VA_g_mouse_speed + 0xd8), 0) == 0xfffffffcu)
                ;
            break;
        case 3: return screen_menu();
        case 4: gamma_menu(); break;
        case 5: show_message_box((uint32_t)GADDR(VA_g_choice_selected_index + 0x670), 0x10); break;
        case 6: key_menu(); break;
        case 7: display_menu(); break;
        }
    }
}

/* NOMAKING in ROTH.RES (0x24562): the last row goes */
void hide_making_of_movie(void)
{
    s_movie_menu[4] = 2;
}

void run_movie_menu(void)
{
    show_box(s_movie_menu, 0);
}

/* len counts the terminator, as resolve_dbase100_text returns it; so does the result. */
uint32_t menu_append_key_name(char *text, uint32_t len, uint32_t row_value)
{
    const char *name = key_binding_name(g_key_bindings[(row_value & 0xff) - MENU_FIRST_KEY]);
    if (name == NULL)
        return len;
    strcpy(text + len - 1, " : ");
    strcpy(text + len + 2, name);
    return len + 3 + (uint32_t)strlen(name);
}

void menu_assign_key(uint32_t row_value)
{
    uint32_t box = show_box(s_press_key_box, 0x20);
    uint8_t key;
    do {                                                      /* 3.983 only polls the key ring */
        update_frame_time_scale();
        service_audio_sequence();
        key = input_ring_dequeue();
    } while (key == 0);
    key_bindings_assign((row_value & 0xff) - MENU_FIRST_KEY, key);
    free_das_cache_handle_if(box);
}
