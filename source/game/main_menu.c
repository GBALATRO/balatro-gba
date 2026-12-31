#include "game/main_menu.h"

#include "affine_background.h"
#include "audio_utils.h"
#include "background_main_menu_gfx.h"
#include "button.h"
#include "card.h"
#include "game.h"
#include "game/common_ui.h"
#include "game_variables.h"
#include "graphic_utils.h"
#include "mgba_logger.h"
#include "selection_grid.h"
#include "soundbank.h"
#include "sprite.h"
#include "version.h"

#include <tonc.h>
#include <tonc_math.h>
#include <tonc_memdef.h>

#define PLAY_BUTTON_MAIN_COLOR_PID    1
#define PLAY_BUTTON_OUTLINE_PID       2
#define OPTIONS_BUTTON_MAIN_COLOR_PID 3
#define OPTIONS_BUTTON_OUTLINE_PID    4
#define MODS_BUTTON_MAIN_COLOR_PID    160
#define MODS_BUTTON_OUTLINE_PID       161

enum MainButtons
{
    PLAY_BTN_IDX,
    OPTIONS_BTN_IDX,
    MODS_BTN_IDX,
    MAIN_MENU_NB_BTN
};

// Pixel sizes
#define MAIN_MENU_ACE_T_X 88
#define MAIN_MENU_ACE_T_Y 26

// clang-format off
static const BG_POINT GBALATRO_VERSION_TEXT_POS  = {0, 152};
static const Rect     GBALATRO_VERSION_TEXT_RECT = {0, 152, 240, 160};
// clang-format on

// Define SelectionGrid for the main menu buttons

static int main_menu_return_row_size(void);
static bool main_menu_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
);
static void main_menu_on_key_transit(SelectionGrid* selection_grid, Selection* selection);

static void play_on_pressed(void);
static void options_on_pressed(void);
static void mods_on_pressed(void);

// clang-format off
static const SelectionGridRow main_menu_selection_rows[] = {
    {
        0,
        main_menu_return_row_size,
        main_menu_on_selection_changed,
        main_menu_on_key_transit,
        {.wrap = false}
    },
};

static const Button main_menu_buttons[] = {
    {PLAY_BUTTON_OUTLINE_PID,    PLAY_BUTTON_MAIN_COLOR_PID,    play_on_pressed,    NULL},
    {OPTIONS_BUTTON_OUTLINE_PID, OPTIONS_BUTTON_MAIN_COLOR_PID, options_on_pressed, NULL},
    {MODS_BUTTON_OUTLINE_PID,    MODS_BUTTON_MAIN_COLOR_PID,    mods_on_pressed,    NULL},
};

static SelectionGrid main_menu_selection_grid = {
    main_menu_selection_rows,
    1,
    {0, 0}
};
// clang-format on

// Main menu sprite - the ace of spades
static CardObject* s_main_menu_ace = NULL;

// Keep track of last highlighted button
static enum MainButtons s_last_highlighted_button = PLAY_BTN_IDX;

void main_menu_change_background(void)
{
    toggle_windows(false, false);

    tte_erase_screen();
    GRIT_CPY(pal_bg_mem, background_main_menu_gfxPal);
    GRIT_CPY(&tile_mem[MAIN_BG_CBB], background_main_menu_gfxTiles);
    GRIT_CPY(&se_mem[MAIN_BG_SBB], background_main_menu_gfxMap);

    // Disable all button highlight colors
    for (int i = 0; i < MAIN_MENU_NB_BTN; i++)
    {
        button_set_highlight(&main_menu_buttons[i], false);
    }
}

static inline void create_main_menu_ace(void);

void main_menu_on_init(void)
{
    affine_background_change_background(AFFINE_BG_MAIN_MENU);
    change_background(BG_MAIN_MENU, true);
    create_main_menu_ace();

    // Select last highlighted button, Play button by default.
    // e.g. if we return from the options menu, we want the Options button to be highlighted.
    Selection sel_init = {s_last_highlighted_button, 0};
    main_menu_selection_grid.selection = sel_init;

    // Highlight current button
    button_set_highlight(&main_menu_buttons[main_menu_selection_grid.selection.x], true);
}

static inline void create_main_menu_ace(void)
{
    Card* main_menu_ace_card = card_new(SPADES, ACE); // By Motorhead
    GBAL_RETURN_IF_NULL(main_menu_ace_card, RET_NONE);

    s_main_menu_ace = card_object_new(main_menu_ace_card);
    if (s_main_menu_ace == NULL)
    {
        MGBA_FUNC_ERROR("Failed to allocate main menu ace CardObject");
        card_destroy(&main_menu_ace_card);
        return;
    }

    card_object_set_sprite(s_main_menu_ace, 0);
    if (s_main_menu_ace->sprite == NULL)
    {
        MGBA_FUNC_ERROR("Failed to set sprite for main menu ace");
        card_destroy(&main_menu_ace_card);
        card_object_destroy(&s_main_menu_ace);
        return;
    }

    s_main_menu_ace->sprite->obj->attr0 |= ATTR0_AFF_DBL;
    s_main_menu_ace->tscale = float2fx(0.8f);
    sprite_object_position((SpriteObject*)s_main_menu_ace, MAIN_MENU_ACE_T_X, MAIN_MENU_ACE_T_Y);
}

void main_menu_on_update(void)
{
    // Not checking for NULL for performance because this is called every frame, but be warned.
    s_main_menu_ace->trotation = lu_sin((g_game_vars.timer << 8) / 2) / 3;

    selection_grid_process_input(&main_menu_selection_grid);
}

void main_menu_on_exit(void)
{
    // Save selected button
    s_last_highlighted_button = main_menu_selection_grid.selection.x;

    // Normally I would just cache these and hide/unhide but I didn't feel like dealing with
    // defining a layer for it
    card_destroy(&s_main_menu_ace->card);
    card_object_destroy(&s_main_menu_ace);
}

// Implement SelectionGrid handler functions

static int main_menu_return_row_size(void)
{
    return MAIN_MENU_NB_BTN;
}

static bool main_menu_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
)
{
    if (prev_selection->x >= 0 && prev_selection->x < MAIN_MENU_NB_BTN)
    {
        button_set_highlight(&main_menu_buttons[prev_selection->x], false);
    }

    play_sfx(SFX_BUTTON, MM_BASE_PITCH_RATE, BUTTON_SFX_VOLUME);
    button_set_highlight(&main_menu_buttons[new_selection->x], true);

    return true;
}

static void main_menu_on_key_transit(SelectionGrid* selection_grid, Selection* selection)
{
    // DEBUG: toggle git hash display by pressing L+R+START+SELECT
    static bool combo_pressed = false;
    static bool show_version = false;
    if (key_is_down(KEY_START) && key_is_down(KEY_SELECT) && key_is_down(KEY_L) &&
        key_is_down(KEY_R))
    {
        if (!combo_pressed)
        {
            show_version = !show_version;
            if (show_version)
            {
                tte_printf(
                    "#{P:%d,%d; cx:0x%X000}%s",
                    GBALATRO_VERSION_TEXT_POS.x,
                    GBALATRO_VERSION_TEXT_POS.y,
                    TTE_WHITE_PB,
                    gbalatro_version
                );
            }
            else
            {
                tte_erase_rect_wrapper(GBALATRO_VERSION_TEXT_RECT);
            }
        }

        combo_pressed = true;
    }
    else
    {
        combo_pressed = false;
    }

    if (key_hit(KEY_CONFIRM))
    {
        button_press(&main_menu_buttons[selection->x]);
    }
}

static void play_on_pressed(void)
{
    game_change_state(GAME_STATE_RUN_SETUP);
}

static void options_on_pressed(void)
{
    game_change_state(GAME_STATE_OPTIONS_MENU);
}

static void mods_on_pressed(void)
{
    game_change_state(GAME_STATE_MODS_MENU);
}
