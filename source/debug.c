/**
 * @file debug.c
 *
 * @brief Optional compile-time debug menu and cheats implementation.
 */

#include "debug.h"

#ifdef DEBUG_MENU

#include "blind.h"
#include "game.h"
#include "game_variables.h"
#include "graphic_utils.h"
#include "item.h"
#include "joker.h"
#include "list.h"
#include "util.h"

#include <stdio.h>
#include <tonc.h>

// Visible GBA text tilemap dimensions (32-tile stride x 20 visible rows)
#define DEBUG_TTE_VISIBLE_TILES (SE_ROW_LEN * 20)

// Joker picker layout in 8x8 character rows (20 rows total on 240x160 GBA screen)
#define PICKER_HEADER_ROWS 2
#define PICKER_FOOTER_ROWS 1
#define PICKER_BODY_ROWS   (20 - PICKER_HEADER_ROWS - PICKER_FOOTER_ROWS)
#define PICKER_TEXT_X      8

#define DEBUG_MONEY_GRANT   100
#define DEBUG_SHORTCUT_KEYS (KEY_SELECT | KEY_A | KEY_B | KEY_L | KEY_DOWN)

static const Rect DEBUG_OVERLAY_RECT = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT};

static bool s_overlay_active = false;
static bool s_suppress_game_input = false;
static int s_picker_cursor = 0;
static int s_picker_scroll_top = 0;
static u16 s_saved_dispcnt = 0;
static EWRAM_DATA u16 s_saved_tte_se[DEBUG_TTE_VISIBLE_TILES];

static bool debug_is_in_run(void)
{
    enum GameState state = game_get_state();
    return state == GAME_STATE_ROUND || state == GAME_STATE_ROUND_END || state == GAME_STATE_SHOP ||
           state == GAME_STATE_BLIND_SELECT;
}

static void debug_picker_keep_cursor_visible(void)
{
    if (s_picker_cursor < s_picker_scroll_top)
    {
        s_picker_scroll_top = s_picker_cursor;
    }
    else if (s_picker_cursor >= s_picker_scroll_top + PICKER_BODY_ROWS)
    {
        s_picker_scroll_top = s_picker_cursor - PICKER_BODY_ROWS + 1;
    }
}

static void debug_picker_add_joker(int joker_id)
{
    if (is_joker_owned(joker_id))
    {
        return;
    }

    if (list_get_len(get_jokers_list()) >= MAX_JOKERS_HELD_SIZE)
    {
        return;
    }

    Joker* joker = joker_new((u8)joker_id);
    if (joker == NULL)
    {
        return;
    }

    JokerObject* joker_object = joker_object_new(joker);
    if (joker_object == NULL)
    {
        joker_destroy(&joker);
        return;
    }

    joker_object->x = int2fx(108);
    joker_object->y = int2fx(10);

    joker_set_rollable(joker_id, false);
    item_acquire((Item*)joker_object);
}

static void debug_draw_picker(void)
{
    tte_erase_rect_wrapper(DEBUG_OVERLAY_RECT);

    int total_jokers = (int)get_joker_registry_size();
    int owned_count = list_get_len(get_jokers_list());

    tte_printf("#{P:%d,%d; cx:0x%X000}== JOKER PICKER (%d) ==", 24, 0, TTE_WHITE_PB, total_jokers);
    tte_printf(
        "#{P:%d,%d; cx:0x%X000}UP/DN:Nav L/R:Pg A:Add B:Cls",
        PICKER_TEXT_X,
        TILE_SIZE,
        TTE_YELLOW_PB
    );

    int y = PICKER_HEADER_ROWS * TILE_SIZE;
    for (int i = 0; i < PICKER_BODY_ROWS; i++)
    {
        int joker_id = s_picker_scroll_top + i;
        if (joker_id >= total_jokers)
        {
            break;
        }

        const JokerInfo* info = get_joker_registry_entry(joker_id);
        const char* name = (info != NULL && info->name != NULL) ? info->name : "Unknown";
        bool owned = is_joker_owned(joker_id);
        bool selected = (joker_id == s_picker_cursor);

        char line[40];
        snprintf(
            line,
            sizeof(line),
            "%c %2d %-16.16s %s",
            selected ? '*' : ' ',
            joker_id,
            name,
            owned ? "[OWN]" : ""
        );

        int pb = TTE_WHITE_PB;
        if (selected && owned)
        {
            pb = TTE_YELLOW_PB;
        }
        else if (selected)
        {
            pb = TTE_RED_PB;
        }
        else if (owned)
        {
            pb = TTE_BLUE_PB;
        }

        tte_printf("#{P:%d,%d; cx:0x%X000}%s", PICKER_TEXT_X, y, pb, line);
        y += TILE_SIZE;
    }

    tte_printf(
        "#{P:%d,%d; cx:0x%X000}Slots: %d/%d  Money: $%ld",
        PICKER_TEXT_X,
        (20 - PICKER_FOOTER_ROWS) * TILE_SIZE,
        TTE_YELLOW_PB,
        owned_count,
        MAX_JOKERS_HELD_SIZE,
        g_game_vars.money
    );
}

static void debug_open_picker(void)
{
    s_overlay_active = true;
    s_saved_dispcnt = REG_DISPCNT;
    memcpy16(s_saved_tte_se, se_mem[TTE_SBB], DEBUG_TTE_VISIBLE_TILES);

    REG_DISPCNT &= ~(DCNT_OBJ | DCNT_BG1);
    debug_draw_picker();
}

static void debug_close_picker(void)
{
    s_overlay_active = false;
    s_suppress_game_input = true;
    memcpy16(se_mem[TTE_SBB], s_saved_tte_se, DEBUG_TTE_VISIBLE_TILES);
    REG_DISPCNT = s_saved_dispcnt;
}

static void debug_process_picker_input(void)
{
    int total_jokers = (int)get_joker_registry_size();
    bool needs_redraw = false;

    if (key_hit(KEY_B))
    {
        debug_close_picker();
        return;
    }

    if (total_jokers > 0)
    {
        if (key_hit(KEY_UP))
        {
            s_picker_cursor = (s_picker_cursor == 0) ? (total_jokers - 1) : (s_picker_cursor - 1);
            debug_picker_keep_cursor_visible();
            needs_redraw = true;
        }
        else if (key_hit(KEY_DOWN))
        {
            s_picker_cursor = (s_picker_cursor >= total_jokers - 1) ? 0 : (s_picker_cursor + 1);
            debug_picker_keep_cursor_visible();
            needs_redraw = true;
        }
        else if (key_hit(KEY_L))
        {
            s_picker_cursor = (s_picker_cursor - PICKER_BODY_ROWS + total_jokers) % total_jokers;
            debug_picker_keep_cursor_visible();
            needs_redraw = true;
        }
        else if (key_hit(KEY_R))
        {
            s_picker_cursor = (s_picker_cursor + PICKER_BODY_ROWS) % total_jokers;
            debug_picker_keep_cursor_visible();
            needs_redraw = true;
        }
        else if (key_hit(KEY_A))
        {
            debug_picker_add_joker(s_picker_cursor);
            needs_redraw = true;
        }
    }

    if (needs_redraw)
    {
        debug_draw_picker();
    }
}

void debug_on_game_start(void)
{
    if (DEBUG_START_MONEY >= 0)
    {
        g_game_vars.money = DEBUG_START_MONEY;
    }
}

bool debug_on_game_update(void)
{
    if (s_overlay_active)
    {
        debug_process_picker_input();
        return true;
    }

    if (debug_is_in_run() && key_is_down(KEY_SELECT))
    {
        if (key_hit(KEY_B))
        {
            s_suppress_game_input = true;
            debug_open_picker();
            return true;
        }

        if (key_hit(KEY_A))
        {
            s_suppress_game_input = true;
            g_game_vars.money += DEBUG_MONEY_GRANT;
            display_money();
            return true;
        }

        if (game_get_state() == GAME_STATE_ROUND)
        {
            if (key_hit(KEY_DOWN))
            {
                s_suppress_game_input = true;
                u32 req = blind_get_requirement(g_game_vars.current_blind, g_game_vars.ante);
                if (g_game_vars.score < req)
                {
                    g_game_vars.score = req;
                    display_score(g_game_vars.score);
                }
                return true;
            }

            if (key_hit(KEY_L))
            {
                s_suppress_game_input = true;
                g_game_vars.hands++;
                g_game_vars.discards++;
                display_hands();
                display_discards();
                return true;
            }
        }
    }

    if (s_suppress_game_input)
    {
        if (key_is_down(DEBUG_SHORTCUT_KEYS) || key_released(DEBUG_SHORTCUT_KEYS))
        {
            return true;
        }
        s_suppress_game_input = false;
    }

    return false;
}

void debug_on_round_init(void)
{
    if (DEBUG_FORCE_JOKER_ID >= 0)
    {
        debug_picker_add_joker(DEBUG_FORCE_JOKER_ID);
    }
}

bool debug_is_overlay_active(void)
{
    return s_overlay_active;
}

#endif // DEBUG_MENU
