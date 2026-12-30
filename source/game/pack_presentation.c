/**
 * @file pack_presentation.c
 *
 * @brief Non-blocking StateMachine for opening Booster Packs, choosing cards,
 *        managing owned Jokers, and integrating with the Shop description overlay.
 */
#include "game/pack_presentation.h"

#include "affine_background.h"
#include "audio_utils.h"
#include "background_shop_gfx.h"
#include "button.h"
#include "card.h"
#include "game.h"
#include "game/shop.h"
#include "graphic_utils.h"
#include "item_funcs.h"
#include "joker.h"
#include "layout.h"
#include "mgba_logger.h"
#include "random.h"
#include "skip_tag.h"
#include "soundbank.h"
#include "sprite_container.h"
#include "state_machine.h"
#include "util.h"

#include <stdio.h>
#include <string.h>

// Animation timings (in frames)
#define PACK_INTRO_SLIDE_FRAMES 13
#define PACK_OPEN_BURST_FRAMES  16
#define PACK_UI_SLIDE_FRAMES    6
#define PACK_TYPEWRITER_STEP    2
#define PACK_PICK_SHAKE_FRAMES  20
#define PACK_OUTRO_SLIDE_FRAMES 12

// Pack open center position (pixels)
#define PACK_CENTER_X 124
#define PACK_CENTER_Y 64

// Pack card Y heights (pixels)
#define PACK_CARD_REST_Y        70
#define PACK_CARD_HOVER_Y       62
#define PACK_CARD_SELECTED_Y    58
#define PACK_CARD_HOVER_SEL_Y   52
#define PACK_CARD_OFFSCREEN_Y   (160 + TILE_SIZE)
#define PACK_CARDS_MAX_SPACING  20
#define PACK_CARDS_TEXT_Y_TOP   48
#define PACK_CARDS_TEXT_Y_BOT   58
#define PACK_INFO_PANEL_LEFT    9
#define PACK_INFO_PANEL_RIGHT   24
#define PACK_INFO_PANEL_TOP     14
#define PACK_INFO_PANEL_BOTTOM  19
#define PACK_INFO_PANEL_WIDTH   (PACK_INFO_PANEL_RIGHT - PACK_INFO_PANEL_LEFT + 1)
#define PACK_INFO_PANEL_HEIGHT  (PACK_INFO_PANEL_BOTTOM - PACK_INFO_PANEL_TOP + 1)
#define PACK_INFO_CENTER_X      136
#define PACK_NAME_TEXT_Y        128
#define PACK_CHOOSE_TEXT_Y      142
#define PACK_CHOOSE_STR_BUF_LEN 24

// Palette indices in background_shop_gfx.png for pack panel & buttons
#define PACK_PANEL_SHADOW_PAL_IDX               6
#define PACK_PANEL_BORDER_PAL_IDX               26
#define PACK_SKIP_BTN_PAL_IDX                   1
#define PACK_SKIP_BTN_SELECTED_BORDER_PAL_IDX   29
#define PACK_SELECT_BTN_PAL_IDX                 30
#define PACK_SELECT_BTN_SELECTED_BORDER_PAL_IDX 32

// Source tile coordinates in background_shop_gfxMap
#define PACK_PANEL_SRC_TOP_ROW   19
#define PACK_PANEL_SRC_BODY_ROW  21
#define PACK_PANEL_SRC_LEFT_COL  9
#define PACK_PANEL_SRC_MID_COL   15
#define PACK_PANEL_SRC_RIGHT_COL 24

// clang-format off
static const Rect     PACK_CARDS_CONTAINER_RECT = { 78, PACK_CARD_REST_Y, 204, PACK_CARD_REST_Y + 32 };
// main_bg_se_clear_rect uses an exclusive bottom row, so +1 covers the inclusive bottom row
static const Rect     PACK_INFO_CLEAR_RECT      = { PACK_INFO_PANEL_LEFT, PACK_INFO_PANEL_TOP, PACK_INFO_PANEL_RIGHT, PACK_INFO_PANEL_BOTTOM + 1 };
static const Rect     PACK_SKIP_BTN_SRC_RECT    = { 26, 20, 28, 21 };
static const Rect     PACK_SELECT_BTN_SRC_RECT  = { 26, 22, 28, 23 };
static const BG_POINT PACK_SKIP_BTN_DEST        = { 26,  7 };
static const BG_POINT PACK_SELECT_BTN_DEST      = { 26, 10 };
static const Rect     PACK_BTNS_CLEAR_RECT      = { 26,  7, 28, 12 };
static const Rect     PACK_INFO_TEXT_ERASE_RECT = { 72, 112, 200, 160 };
static const Rect     PACK_CARDS_PRICE_RECT     = { 72,  96, 204, 112 };
static const Rect     PACK_OWNED_PRICE_RECT     = { 72, PACK_CARDS_TEXT_Y_TOP, 200, PACK_CARDS_TEXT_Y_BOT };
// clang-format on

enum PackPresState
{
    PACK_PRES_IDLE,
    PACK_PRES_INTRO_SLIDE_SHOP,
    PACK_PRES_OPEN_BURST,
    PACK_PRES_UI_SLIDE_UP,
    PACK_PRES_TYPEWRITER,
    PACK_PRES_INTERACTIVE,
    PACK_PRES_SUSPENDED,
    PACK_PRES_PICK_SHAKE,
    PACK_PRES_OUTRO_SLIDE_SHOP,
    PACK_PRES_STATE_MAX
};

enum PackFocusArea
{
    PACK_FOCUS_OWNED_JOKERS,
    PACK_FOCUS_CARDS,
    PACK_FOCUS_SKIP,
    PACK_FOCUS_SELECT
};

static void pack_pres_intro_update(void);
static void pack_pres_burst_on_init(void);
static void pack_pres_burst_update(void);
static void pack_pres_ui_slide_on_init(void);
static void pack_pres_ui_slide_update(void);
static void pack_pres_typewriter_on_init(void);
static void pack_pres_typewriter_update(void);
static void pack_pres_interactive_on_init(void);
static void pack_pres_interactive_update(void);
static void pack_pres_pick_shake_on_init(void);
static void pack_pres_pick_shake_update(void);
static void pack_pres_outro_on_init(void);
static void pack_pres_outro_update(void);

static void pack_skip_on_pressed(void);
static void pack_select_on_pressed(void);

// clang-format off
static const StateInfo s_pack_pres_states[PACK_PRES_STATE_MAX] = {
    [PACK_PRES_IDLE]             = STATE_INFO_UPDATE_FN_ONLY(noop),
    [PACK_PRES_INTRO_SLIDE_SHOP] = STATE_INFO_UPDATE_FN_ONLY(pack_pres_intro_update),
    [PACK_PRES_OPEN_BURST]       = STATE_INFO_INIT_UPDATE_FN(
                                       pack_pres_burst_on_init,
                                       pack_pres_burst_update),
    [PACK_PRES_UI_SLIDE_UP]      = STATE_INFO_INIT_UPDATE_FN(
                                       pack_pres_ui_slide_on_init,
                                       pack_pres_ui_slide_update),
    [PACK_PRES_TYPEWRITER]       = STATE_INFO_INIT_UPDATE_FN(
                                       pack_pres_typewriter_on_init,
                                       pack_pres_typewriter_update),
    [PACK_PRES_INTERACTIVE]      = STATE_INFO_INIT_UPDATE_FN(
                                       pack_pres_interactive_on_init,
                                       pack_pres_interactive_update),
    [PACK_PRES_SUSPENDED]        = STATE_INFO_UPDATE_FN_ONLY(noop),
    [PACK_PRES_PICK_SHAKE]       = STATE_INFO_INIT_UPDATE_FN(
                                       pack_pres_pick_shake_on_init,
                                       pack_pres_pick_shake_update),
    [PACK_PRES_OUTRO_SLIDE_SHOP] = STATE_INFO_INIT_UPDATE_FN(
                                       pack_pres_outro_on_init,
                                       pack_pres_outro_update),
};
// clang-format on

static StateMachine s_pack_pres_sm = STATE_MACHINE_DEFINE(s_pack_pres_states, PACK_PRES_STATE_MAX);

static const Button s_skip_button =
    {PACK_SKIP_BTN_SELECTED_BORDER_PAL_IDX, PACK_SKIP_BTN_PAL_IDX, pack_skip_on_pressed, NULL};

static const Button s_select_button = {
    PACK_SELECT_BTN_SELECTED_BORDER_PAL_IDX,
    PACK_SELECT_BTN_PAL_IDX,
    pack_select_on_pressed,
    NULL
};

static SpriteContainer s_pack_cards_container = {
    .contents_list = LIST_DEFAULT,
    .custom_update = NULL,
    .pos = PACK_CARDS_CONTAINER_RECT,
    .orientation = LAYOUT_ORI_HORIZONTAL,
    .justification = LAYOUT_JUST_CENTER,
    .justification_ortho = LAYOUT_JUST_BEGIN,
    .sprite_local_visible_rect = CARD_SPRITE_LOCAL_RECT,
    .maximum_spacing = PACK_CARDS_MAX_SPACING
};

static PackPresentationCallbacks s_callbacks = {0};
static PackObject* s_opening_pack = NULL;
static PackInfo s_pack_info = {0};
static int s_state_timer = 0;

// Saved palette entries restored when closing the pack
static u16 s_saved_bg_pal[AFFINE_BG_PAL_LEN];
static u16 s_saved_panel_border_clr = 0;
static u16 s_saved_panel_shadow_clr = 0;
static bool s_palettes_saved = false;

// Typewriter state
static char s_choose_str[PACK_CHOOSE_STR_BUF_LEN];
static int s_name_chars = 0;
static int s_choose_chars = 0;

// Interactive selection state
static enum PackFocusArea s_focus_area = PACK_FOCUS_CARDS;
static int s_card_cursor = 0;
static int s_last_card_cursor = 0;
static int s_owned_cursor = 0;
static int s_picks_remaining = 0;
static bool s_is_selected[MAX_PACK_CARDS] = {false};
static int s_selected_count = 0;

// Pending pick indices during PACK_PRES_PICK_SHAKE
static int s_pending_pick_indices[MAX_PACK_CARDS];
static int s_pending_pick_count = 0;

static void pack_pres_change_state(enum PackPresState next_state)
{
    s_state_timer = 0;
    state_machine_change_state(&s_pack_pres_sm, next_state);
}

static void pack_pres_draw_panel_at_offset(int row_offset)
{
    main_bg_se_clear_rect(PACK_INFO_CLEAR_RECT);

    SE top_left =
        background_shop_gfxMap[PACK_PANEL_SRC_TOP_ROW * SE_ROW_LEN + PACK_PANEL_SRC_LEFT_COL];
    SE top_mid =
        background_shop_gfxMap[PACK_PANEL_SRC_TOP_ROW * SE_ROW_LEN + PACK_PANEL_SRC_MID_COL];
    SE top_right =
        background_shop_gfxMap[PACK_PANEL_SRC_TOP_ROW * SE_ROW_LEN + PACK_PANEL_SRC_RIGHT_COL];

    SE body_left =
        background_shop_gfxMap[PACK_PANEL_SRC_BODY_ROW * SE_ROW_LEN + PACK_PANEL_SRC_LEFT_COL];
    SE body_mid =
        background_shop_gfxMap[PACK_PANEL_SRC_BODY_ROW * SE_ROW_LEN + PACK_PANEL_SRC_MID_COL];
    SE body_right =
        background_shop_gfxMap[PACK_PANEL_SRC_BODY_ROW * SE_ROW_LEN + PACK_PANEL_SRC_RIGHT_COL];

    for (int r = 0; r < PACK_INFO_PANEL_HEIGHT; r++)
    {
        int draw_y = PACK_INFO_PANEL_TOP + row_offset + r;
        if (draw_y < 0 || draw_y > PACK_INFO_PANEL_BOTTOM)
            continue;

        SE left_se = (r == 0) ? top_left : body_left;
        SE mid_se = (r == 0) ? top_mid : body_mid;
        SE right_se = (r == 0) ? top_right : body_right;

        se_mat[MAIN_BG_SBB][draw_y][PACK_INFO_PANEL_LEFT] = left_se;
        for (int c = PACK_INFO_PANEL_LEFT + 1; c < PACK_INFO_PANEL_RIGHT; c++)
        {
            se_mat[MAIN_BG_SBB][draw_y][c] = mid_se;
        }
        se_mat[MAIN_BG_SBB][draw_y][PACK_INFO_PANEL_RIGHT] = right_se;
    }
}

static void pack_pres_draw_buttons(void)
{
    int btn_w = rect_width(&PACK_SKIP_BTN_SRC_RECT);
    int btn_h = rect_height(&PACK_SKIP_BTN_SRC_RECT);

    for (int r = 0; r < btn_h; r++)
    {
        memcpy16(
            &se_mat[MAIN_BG_SBB][PACK_SKIP_BTN_DEST.y + r][PACK_SKIP_BTN_DEST.x],
            &background_shop_gfxMap
                [(PACK_SKIP_BTN_SRC_RECT.top + r) * SE_ROW_LEN + PACK_SKIP_BTN_SRC_RECT.left],
            btn_w
        );
        memcpy16(
            &se_mat[MAIN_BG_SBB][PACK_SELECT_BTN_DEST.y + r][PACK_SELECT_BTN_DEST.x],
            &background_shop_gfxMap
                [(PACK_SELECT_BTN_SRC_RECT.top + r) * SE_ROW_LEN + PACK_SELECT_BTN_SRC_RECT.left],
            btn_w
        );
    }
}

static void pack_pres_update_choose_str(void)
{
    snprintf(s_choose_str, sizeof(s_choose_str), "Choose %d", s_picks_remaining);
}

static void pack_pres_draw_info_text(int name_len, int choose_len)
{
    tte_erase_rect_wrapper(PACK_INFO_TEXT_ERASE_RECT);

    const char* name = (s_pack_info.name != NULL) ? s_pack_info.name : "";
    int full_name_len = (int)strlen(name);
    int full_choose_len = (int)strlen(s_choose_str);

    int name_x = PACK_INFO_CENTER_X - (full_name_len * TILE_SIZE) / 2;
    int choose_x = PACK_INFO_CENTER_X - (full_choose_len * TILE_SIZE) / 2;

    // Align to 8px tile boundary for clean TTE rendering
    name_x = (name_x + 4) & ~7;
    choose_x = (choose_x + 4) & ~7;

    if (name_len > 0)
    {
        tte_printf(
            "#{P:%d,%d; cx:0x%X000}%.*s",
            name_x,
            PACK_NAME_TEXT_Y,
            TTE_WHITE_PB,
            name_len,
            name
        );
    }
    if (choose_len > 0)
    {
        tte_printf(
            "#{P:%d,%d; cx:0x%X000}%.*s",
            choose_x,
            PACK_CHOOSE_TEXT_Y,
            TTE_YELLOW_PB,
            choose_len,
            s_choose_str
        );
    }
}

static void pack_pres_apply_theme_colors(void)
{
    const PackThemeColors* theme = pack_get_theme_colors(s_pack_info.type);
    affine_background_set_color(theme->bg_tint);
    pal_bg_mem[PACK_PANEL_BORDER_PAL_IDX] = theme->panel_border;
    pal_bg_mem[PACK_PANEL_SHADOW_PAL_IDX] = theme->panel_shadow;
}

static void pack_pres_restore_palettes(void)
{
    if (!s_palettes_saved)
        return;

    affine_background_load_palette(s_saved_bg_pal);
    pal_bg_mem[PACK_PANEL_BORDER_PAL_IDX] = s_saved_panel_border_clr;
    pal_bg_mem[PACK_PANEL_SHADOW_PAL_IDX] = s_saved_panel_shadow_clr;
    button_set_highlight(&s_skip_button, false);
    button_set_highlight(&s_select_button, false);
    s_palettes_saved = false;
}

static void pack_pres_refresh_visuals(void)
{
    int card_count = list_get_len(&s_pack_cards_container.contents_list);
    int owned_count = list_get_len(get_jokers_list());

    // Update pack cards target heights and show sell values beneath sellable pack items
    tte_erase_rect_wrapper(PACK_CARDS_PRICE_RECT);
    for (int i = 0; i < card_count; i++)
    {
        Item* card = (Item*)list_get_at_idx(&s_pack_cards_container.contents_list, i);
        if (card == NULL)
            continue;

        bool hovered = (s_focus_area == PACK_FOCUS_CARDS && s_card_cursor == i);
        bool selected = (i < MAX_PACK_CARDS && s_is_selected[i]);

        if (hovered)
            s_last_card_cursor = i;

        int target_y = PACK_CARD_REST_Y;
        if (hovered && selected)
        {
            target_y = PACK_CARD_HOVER_SEL_Y;
        }
        else if (selected)
        {
            target_y = PACK_CARD_SELECTED_Y;
        }
        else if (hovered)
        {
            target_y = PACK_CARD_HOVER_Y;
        }
        else if ((s_focus_area == PACK_FOCUS_SKIP || s_focus_area == PACK_FOCUS_SELECT) &&
                 s_selected_count == 0 && s_last_card_cursor == i)
        {
            target_y = PACK_CARD_HOVER_Y;
        }

        card->ty = int2fx(target_y);

        ItemFuncs* funcs = get_item_type_funcs(card->type);
        if (funcs != NULL && funcs->get_sell_price != NULL)
        {
            int sell_price = funcs->get_sell_price(card);
            if (sell_price != UNDEFINED)
            {
                FIXED orig_tx = card->tx;
                FIXED orig_ty = card->ty;
                card->tx = int2fx((fx2int(orig_tx) + (TILE_SIZE / 2)) & ~(TILE_SIZE - 1));
                card->ty = int2fx(PACK_CARD_REST_Y);
                sprite_object_print_price_under((SpriteObject*)card, sell_price);
                card->tx = orig_tx;
                card->ty = orig_ty;
            }
        }
    }

    // Update SKIP / SELECT button highlights
    button_set_highlight(&s_skip_button, s_focus_area == PACK_FOCUS_SKIP);
    button_set_highlight(&s_select_button, s_focus_area == PACK_FOCUS_SELECT);

    // Update Owned Jokers focus & sell price display
    tte_erase_rect_wrapper(PACK_OWNED_PRICE_RECT);
    for (int i = 0; i < owned_count; i++)
    {
        JokerObject* owned_joker = (JokerObject*)list_get_at_idx(get_jokers_list(), i);
        if (owned_joker == NULL)
            continue;

        bool focused = (s_focus_area == PACK_FOCUS_OWNED_JOKERS && s_owned_cursor == i);
        sprite_object_set_focus((SpriteObject*)owned_joker, focused);
        if (focused && !key_is_down(KEY_CARD_SELECT))
        {
            sprite_object_print_price_under(
                (SpriteObject*)owned_joker,
                joker_object_get_sell_price((Item*)owned_joker)
            );
        }
    }
}

static void pack_pres_dispose_remaining_cards(void)
{
    List* list = &s_pack_cards_container.contents_list;
    ListItr itr = list_itr_create(list);
    Item* item;
    while ((item = list_itr_next(&itr)))
    {
        item_dispose(&item);
    }
    container_clear_contents(&s_pack_cards_container);
}

static void pack_pres_spawn_cards(void)
{
    pack_pres_dispose_remaining_cards();

    int count = s_pack_info.cards_to_spawn;
    if (count > MAX_PACK_CARDS)
        count = MAX_PACK_CARDS;

    List new_cards = LIST_DEFAULT;

    for (int i = 0; i < count; i++)
    {
        Item* card = NULL;
        switch (s_pack_info.type)
        {
            case PACK_TYPE_BUFFOON:
                card = item_roll_new(ITEM_TYPE_JOKER, RNG_SEQ_PACK_CONTENTS);
                break;
            default:
                break;
        }

        if (card == NULL)
        {
            MGBA_FUNC_ERROR("Failed to roll pack card %d for pack type %d", i, s_pack_info.type);
            continue;
        }

        list_push_back(&new_cards, (SpriteObject*)card);
    }

    container_append_list(&s_pack_cards_container, &new_cards);
    sprite_object_list_sort_layers(&s_pack_cards_container.contents_list, false);

    // Start all spawned cards at the opened pack center so they fan outward smoothly
    ListItr itr = list_itr_create(&s_pack_cards_container.contents_list);
    Item* card;
    while ((card = list_itr_next(&itr)))
    {
        card->x = int2fx(PACK_CENTER_X);
        card->y = int2fx(PACK_CENTER_Y);
    }
}

static void pack_pres_intro_update(void)
{
    if (s_state_timer < PACK_INTRO_SLIDE_FRAMES)
    {
        main_bg_se_move_rect_1_tile_vert(POP_MENU_ANIM_RECT, SCREEN_DOWN);
        s_state_timer++;
        return;
    }

    pack_pres_change_state(PACK_PRES_OPEN_BURST);
}

static void pack_pres_burst_on_init(void)
{
    if (s_opening_pack != NULL)
    {
        sprite_object_shake((SpriteObject*)s_opening_pack, SFX_CARD_SELECT);
    }
}

static void pack_pres_burst_update(void)
{
    s_state_timer++;
    if (s_state_timer < PACK_OPEN_BURST_FRAMES)
        return;

    pack_object_destroy(&s_opening_pack);
    pack_pres_spawn_cards();
    pack_pres_change_state(PACK_PRES_UI_SLIDE_UP);
}

static void pack_pres_ui_slide_on_init(void)
{
    pack_pres_draw_buttons();
    button_set_highlight(&s_skip_button, false);
    button_set_highlight(&s_select_button, false);
}

static void pack_pres_ui_slide_update(void)
{
    int offset = (PACK_UI_SLIDE_FRAMES - 1) - s_state_timer;
    if (offset < 0)
        offset = 0;

    pack_pres_draw_panel_at_offset(offset);
    s_state_timer++;

    if (s_state_timer >= PACK_UI_SLIDE_FRAMES)
    {
        pack_pres_change_state(PACK_PRES_TYPEWRITER);
    }
}

static void pack_pres_typewriter_on_init(void)
{
    s_name_chars = 0;
    s_choose_chars = 0;
    pack_pres_update_choose_str();
    play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
}

static void pack_pres_typewriter_update(void)
{
    int full_name_len = (int)strlen(s_pack_info.name);
    int full_choose_len = (int)strlen(s_choose_str);

    if (key_hit(KEY_CONFIRM | KEY_SHOW_DESCRIPTION | KEY_DIR))
    {
        s_name_chars = full_name_len;
        s_choose_chars = full_choose_len;
        pack_pres_draw_info_text(s_name_chars, s_choose_chars);
        pack_pres_change_state(PACK_PRES_INTERACTIVE);
        return;
    }

    if (s_state_timer % PACK_TYPEWRITER_STEP == 0)
    {
        if (s_name_chars < full_name_len)
        {
            s_name_chars++;
        }
        else if (s_choose_chars < full_choose_len)
        {
            s_choose_chars++;
        }

        pack_pres_draw_info_text(s_name_chars, s_choose_chars);

        if (s_name_chars >= full_name_len && s_choose_chars >= full_choose_len)
        {
            pack_pres_change_state(PACK_PRES_INTERACTIVE);
            return;
        }
    }

    s_state_timer++;
}

static void pack_pres_interactive_on_init(void)
{
    int count = list_get_len(&s_pack_cards_container.contents_list);
    if (count <= 0)
    {
        pack_pres_change_state(PACK_PRES_OUTRO_SLIDE_SHOP);
        return;
    }

    if (s_card_cursor >= count)
        s_card_cursor = count - 1;
    if (s_card_cursor < 0)
        s_card_cursor = 0;

    pack_pres_refresh_visuals();
}

static void pack_pres_handle_owned_input(void)
{
    List* owned_list = get_jokers_list();
    int owned_count = list_get_len(owned_list);

    if (owned_count <= 0)
    {
        s_focus_area = PACK_FOCUS_CARDS;
        pack_pres_refresh_visuals();
        return;
    }

    if (key_hit(KEY_CARD_SELECT))
    {
        JokerObject* cur = (JokerObject*)list_get_at_idx(owned_list, s_owned_cursor);
        if (cur != NULL)
            sprite_object_erase_text_under((SpriteObject*)cur);
    }
    else if (key_released(KEY_CARD_SELECT))
    {
        pack_pres_refresh_visuals();
    }

    if (key_hit(KEY_LEFT) && s_owned_cursor > 0)
    {
        int prev_idx = s_owned_cursor;
        s_owned_cursor--;
        if (key_is_down(KEY_CARD_SELECT))
        {
            container_swap(
                get_jokers_sprite_container(),
                (unsigned int)prev_idx,
                (unsigned int)s_owned_cursor
            );
            sprite_object_swap_layers(
                list_get_at_idx(owned_list, prev_idx),
                list_get_at_idx(owned_list, s_owned_cursor)
            );
        }
        play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
        pack_pres_refresh_visuals();
        return;
    }

    if (key_hit(KEY_RIGHT) && s_owned_cursor < owned_count - 1)
    {
        int prev_idx = s_owned_cursor;
        s_owned_cursor++;
        if (key_is_down(KEY_CARD_SELECT))
        {
            container_swap(
                get_jokers_sprite_container(),
                (unsigned int)prev_idx,
                (unsigned int)s_owned_cursor
            );
            sprite_object_swap_layers(
                list_get_at_idx(owned_list, prev_idx),
                list_get_at_idx(owned_list, s_owned_cursor)
            );
        }
        play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
        pack_pres_refresh_visuals();
        return;
    }

    if (key_hit(KEY_DOWN))
    {
        s_focus_area = PACK_FOCUS_CARDS;
        play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
        pack_pres_refresh_visuals();
        return;
    }

    if (key_hit(KEY_SELL))
    {
        Item* sold = (Item*)list_get_at_idx(owned_list, s_owned_cursor);
        if (sold != NULL)
        {
            sprite_object_erase_text_under((SpriteObject*)sold);
            sprite_object_set_focus((SpriteObject*)sold, false);
            item_sell(sold);
            sprite_object_list_sort_layers(owned_list, false);
            remove_owned_joker(s_owned_cursor);
            display_money();

            owned_count = list_get_len(owned_list);
            if (owned_count <= 0)
            {
                s_focus_area = PACK_FOCUS_CARDS;
                s_owned_cursor = 0;
            }
            else if (s_owned_cursor >= owned_count)
            {
                s_owned_cursor = owned_count - 1;
            }

            pack_pres_refresh_visuals();
        }
    }
}

static void pack_skip_on_pressed(void)
{
    pack_pres_change_state(PACK_PRES_OUTRO_SLIDE_SHOP);
}

static void pack_select_on_pressed(void)
{
    int count = list_get_len(&s_pack_cards_container.contents_list);
    if (count <= 0)
        return;

    // QoL: if nothing was explicitly toggled, default to the last hovered card
    if (s_selected_count == 0 && s_last_card_cursor >= 0 && s_last_card_cursor < count)
    {
        s_is_selected[s_last_card_cursor] = true;
        s_selected_count = 1;
    }

    if (s_selected_count <= 0)
        return;

    // Determine how many selected cards can currently be acquired
    int max_acquirable = s_picks_remaining;
    if (s_pack_info.type == PACK_TYPE_BUFFOON)
    {
        int space_available = MAX_OWNED_JOKERS - list_get_len(get_jokers_list());
        if (space_available < 0)
            space_available = 0;
        if (space_available < max_acquirable)
            max_acquirable = space_available;
    }

    int picks_to_make = (s_selected_count < max_acquirable) ? s_selected_count : max_acquirable;

    if (picks_to_make <= 0)
    {
        // Inventory full: shake selected cards as visual feedback so player can sell or skip
        for (int i = 0; i < count && i < MAX_PACK_CARDS; i++)
        {
            if (s_is_selected[i])
            {
                Item* card = (Item*)list_get_at_idx(&s_pack_cards_container.contents_list, i);
                if (card != NULL)
                    sprite_object_shake((SpriteObject*)card, SFX_CARD_SELECT);
            }
        }
        return;
    }

    s_pending_pick_count = 0;
    for (int i = 0; i < count && i < MAX_PACK_CARDS; i++)
    {
        if (s_is_selected[i])
        {
            s_pending_pick_indices[s_pending_pick_count++] = i;
            if (s_pending_pick_count >= picks_to_make)
                break;
        }
    }

    pack_pres_change_state(PACK_PRES_PICK_SHAKE);
}

static void pack_pres_interactive_update(void)
{
    if (s_focus_area == PACK_FOCUS_OWNED_JOKERS)
    {
        pack_pres_handle_owned_input();
        return;
    }

    int count = list_get_len(&s_pack_cards_container.contents_list);
    int owned_count = list_get_len(get_jokers_list());

    if (s_focus_area == PACK_FOCUS_CARDS)
    {
        if (key_hit(KEY_LEFT) && s_card_cursor > 0)
        {
            s_card_cursor--;
            play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
            pack_pres_refresh_visuals();
            return;
        }

        if (key_hit(KEY_RIGHT))
        {
            if (s_card_cursor < count - 1)
            {
                s_card_cursor++;
            }
            else
            {
                s_focus_area = PACK_FOCUS_SELECT;
            }
            play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
            pack_pres_refresh_visuals();
            return;
        }

        if (key_hit(KEY_UP) && owned_count > 0)
        {
            s_focus_area = PACK_FOCUS_OWNED_JOKERS;
            s_owned_cursor = (s_card_cursor < owned_count) ? s_card_cursor : (owned_count - 1);
            play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
            pack_pres_refresh_visuals();
            return;
        }

        if (key_hit(KEY_SELL) && s_card_cursor >= 0 && s_card_cursor < count)
        {
            Item* card =
                (Item*)list_get_at_idx(&s_pack_cards_container.contents_list, s_card_cursor);
            ItemFuncs* funcs = (card != NULL) ? get_item_type_funcs(card->type) : NULL;
            if (card != NULL && funcs != NULL && funcs->get_sell_price != NULL)
            {
                tte_erase_rect_wrapper(PACK_CARDS_PRICE_RECT);
                sprite_object_set_focus((SpriteObject*)card, false);
                container_remove_at_idx(&s_pack_cards_container, (unsigned int)s_card_cursor);
                item_sell(card);

                s_picks_remaining--;
                for (int i = 0; i < MAX_PACK_CARDS; i++)
                    s_is_selected[i] = false;
                s_selected_count = 0;

                int remaining_cards = list_get_len(&s_pack_cards_container.contents_list);
                if (s_picks_remaining <= 0 || remaining_cards <= 0)
                {
                    pack_pres_change_state(PACK_PRES_OUTRO_SLIDE_SHOP);
                    return;
                }

                if (s_card_cursor >= remaining_cards)
                    s_card_cursor = remaining_cards - 1;
                s_last_card_cursor = s_card_cursor;
                pack_pres_update_choose_str();
                pack_pres_draw_info_text((int)strlen(s_pack_info.name), (int)strlen(s_choose_str));
                pack_pres_refresh_visuals();
                return;
            }
        }

        if (key_hit(KEY_CONFIRM) && s_card_cursor >= 0 && s_card_cursor < count &&
            s_card_cursor < MAX_PACK_CARDS)
        {
            if (s_is_selected[s_card_cursor])
            {
                s_is_selected[s_card_cursor] = false;
                s_selected_count--;
                play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
                pack_pres_refresh_visuals();
            }
            else if (s_selected_count < s_picks_remaining)
            {
                s_is_selected[s_card_cursor] = true;
                s_selected_count++;
                play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
                if (s_selected_count == s_picks_remaining)
                {
                    s_focus_area = PACK_FOCUS_SELECT;
                }
                pack_pres_refresh_visuals();
            }
            else if (s_picks_remaining == 1)
            {
                for (int i = 0; i < MAX_PACK_CARDS; i++)
                    s_is_selected[i] = false;
                s_is_selected[s_card_cursor] = true;
                s_selected_count = 1;
                s_focus_area = PACK_FOCUS_SELECT;
                play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
                pack_pres_refresh_visuals();
            }
            else
            {
                Item* hovered =
                    (Item*)list_get_at_idx(&s_pack_cards_container.contents_list, s_card_cursor);
                if (hovered != NULL)
                    sprite_object_shake((SpriteObject*)hovered, SFX_CARD_SELECT);
            }
        }
        return;
    }

    // PACK_FOCUS_SKIP or PACK_FOCUS_SELECT
    if (key_hit(KEY_LEFT))
    {
        s_focus_area = PACK_FOCUS_CARDS;
        s_card_cursor = count - 1;
        play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
        pack_pres_refresh_visuals();
        return;
    }

    if (key_hit(KEY_UP))
    {
        if (s_focus_area == PACK_FOCUS_SELECT)
        {
            s_focus_area = PACK_FOCUS_SKIP;
            play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
            pack_pres_refresh_visuals();
        }
        else if (s_focus_area == PACK_FOCUS_SKIP && owned_count > 0)
        {
            s_focus_area = PACK_FOCUS_OWNED_JOKERS;
            s_owned_cursor = owned_count - 1;
            play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
            pack_pres_refresh_visuals();
        }
        return;
    }

    if (key_hit(KEY_DOWN) && s_focus_area == PACK_FOCUS_SKIP)
    {
        s_focus_area = PACK_FOCUS_SELECT;
        play_sfx(SFX_CARD_SELECT, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
        pack_pres_refresh_visuals();
        return;
    }

    if (key_hit(KEY_CONFIRM))
    {
        if (s_focus_area == PACK_FOCUS_SKIP)
        {
            button_press(&s_skip_button);
        }
        else if (s_focus_area == PACK_FOCUS_SELECT)
        {
            button_press(&s_select_button);
        }
    }
}

static void pack_pres_pick_shake_on_init(void)
{
    tte_erase_rect_wrapper(PACK_CARDS_PRICE_RECT);
    for (int i = 0; i < s_pending_pick_count; i++)
    {
        Item* card = (Item*)
            list_get_at_idx(&s_pack_cards_container.contents_list, s_pending_pick_indices[i]);
        if (card != NULL)
        {
            sprite_object_shake((SpriteObject*)card, (i == 0) ? SFX_CARD_SELECT : UNDEFINED);
        }
    }
}

static void pack_pres_pick_shake_update(void)
{
    s_state_timer++;
    if (s_state_timer < PACK_PICK_SHAKE_FRAMES)
        return;

    // Remove back-to-front so indices stay valid and acquire each chosen card
    for (int i = s_pending_pick_count - 1; i >= 0; i--)
    {
        int idx = s_pending_pick_indices[i];
        Item* card = (Item*)list_get_at_idx(&s_pack_cards_container.contents_list, idx);
        container_remove_at_idx(&s_pack_cards_container, (unsigned int)idx);
        if (card != NULL)
        {
            sprite_object_set_focus((SpriteObject*)card, false);
            item_acquire(card);
        }
    }

    s_picks_remaining -= s_pending_pick_count;
    s_pending_pick_count = 0;
    for (int i = 0; i < MAX_PACK_CARDS; i++)
        s_is_selected[i] = false;
    s_selected_count = 0;

    int remaining_cards = list_get_len(&s_pack_cards_container.contents_list);
    if (s_picks_remaining <= 0 || remaining_cards <= 0)
    {
        pack_pres_change_state(PACK_PRES_OUTRO_SLIDE_SHOP);
        return;
    }

    pack_pres_update_choose_str();
    pack_pres_draw_info_text((int)strlen(s_pack_info.name), (int)strlen(s_choose_str));
    s_focus_area = PACK_FOCUS_CARDS;
    s_card_cursor = 0;
    s_last_card_cursor = 0;
    pack_pres_change_state(PACK_PRES_INTERACTIVE);
}

static void pack_pres_outro_on_init(void)
{
    // Clear focus & sell price on any owned jokers and pack cards
    tte_erase_rect_wrapper(PACK_OWNED_PRICE_RECT);
    tte_erase_rect_wrapper(PACK_CARDS_PRICE_RECT);
    ListItr owned_itr = list_itr_create(get_jokers_list());
    JokerObject* owned_j;
    while ((owned_j = list_itr_next(&owned_itr)))
    {
        sprite_object_set_focus((SpriteObject*)owned_j, false);
    }

    pack_pres_dispose_remaining_cards();
    pack_pres_restore_palettes();

    // Clear pack UI & text and restore offscreen Shop panel map for smooth slide-up
    tte_erase_rect_wrapper(PACK_INFO_TEXT_ERASE_RECT);
    main_bg_se_clear_rect(PACK_INFO_CLEAR_RECT);
    main_bg_se_clear_rect(PACK_BTNS_CLEAR_RECT);

    int width = rect_width(&POP_MENU_ANIM_RECT);
    for (int y = POP_MENU_ANIM_RECT.top; y <= POP_MENU_ANIM_RECT.bottom; y++)
    {
        memcpy16(
            &se_mat[MAIN_BG_SBB][y][POP_MENU_ANIM_RECT.left],
            &background_shop_gfxMap[y * SE_ROW_LEN + POP_MENU_ANIM_RECT.left],
            width
        );
    }

    set_owned_skip_tags_moved_offscreen(false);

    if (s_callbacks.on_outro_start != NULL)
    {
        s_callbacks.on_outro_start();
    }
}

static void pack_pres_outro_update(void)
{
    if (s_state_timer < PACK_OUTRO_SLIDE_FRAMES)
    {
        main_bg_se_copy_rect_1_tile_vert(POP_MENU_ANIM_RECT, SCREEN_UP);
        s_state_timer++;
        return;
    }

    void (*on_complete)(void) = s_callbacks.on_complete;
    s_callbacks = (PackPresentationCallbacks){0};

    pack_pres_change_state(PACK_PRES_IDLE);
    state_machine_remove(&s_pack_pres_sm);
    if (on_complete != NULL)
    {
        on_complete();
    }
}

bool pack_presentation_start(PackObject* pack_object, const PackPresentationCallbacks* callbacks)
{
    GBAL_RETURN_IF_NULL(pack_object, false);
    GBAL_RETURN_IF_NULL(pack_object->pack, false);

    const PackInfo* info = pack_get_info(pack_object->pack->id);
    GBAL_RETURN_IF_NULL(info, false);

    s_opening_pack = pack_object;
    s_pack_info = *info;
    s_callbacks = (callbacks != NULL) ? *callbacks : (PackPresentationCallbacks){0};

    s_picks_remaining = s_pack_info.picks_allowed;
    s_focus_area = PACK_FOCUS_CARDS;
    s_card_cursor = 0;
    s_last_card_cursor = 0;
    s_owned_cursor = 0;
    s_selected_count = 0;
    s_pending_pick_count = 0;
    for (int i = 0; i < MAX_PACK_CARDS; i++)
        s_is_selected[i] = false;

    // Save background & panel border palettes before applying pack theme
    if (!s_palettes_saved)
    {
        memcpy16(s_saved_bg_pal, &pal_bg_mem[AFFINE_BG_PB], AFFINE_BG_PAL_LEN);
        s_saved_panel_border_clr = pal_bg_mem[PACK_PANEL_BORDER_PAL_IDX];
        s_saved_panel_shadow_clr = pal_bg_mem[PACK_PANEL_SHADOW_PAL_IDX];
        s_palettes_saved = true;
    }
    pack_pres_apply_theme_colors();

    // Clear owned joker focus before entering pack screen
    tte_erase_rect_wrapper(PACK_OWNED_PRICE_RECT);
    ListItr owned_itr = list_itr_create(get_jokers_list());
    JokerObject* owned_j;
    while ((owned_j = list_itr_next(&owned_itr)))
    {
        sprite_object_set_focus((SpriteObject*)owned_j, false);
    }

    set_owned_skip_tags_moved_offscreen(true);

    // Move opening pack smoothly toward center screen
    sprite_object_set_focus((SpriteObject*)s_opening_pack, false);
    s_opening_pack->tx = int2fx(PACK_CENTER_X);
    s_opening_pack->ty = int2fx(PACK_CENTER_Y);

    state_machine_register(&s_pack_pres_sm);
    pack_pres_change_state(PACK_PRES_INTRO_SLIDE_SHOP);
    return true;
}

bool pack_presentation_is_active(void)
{
    return s_pack_pres_sm.registered && s_pack_pres_sm.state != PACK_PRES_IDLE;
}

bool pack_presentation_is_interactive(void)
{
    return s_pack_pres_sm.registered && s_pack_pres_sm.state == PACK_PRES_INTERACTIVE;
}

Item* pack_presentation_get_focused_item(void)
{
    if (!pack_presentation_is_interactive())
        return NULL;

    if (s_focus_area == PACK_FOCUS_CARDS)
    {
        return (Item*)list_get_at_idx(&s_pack_cards_container.contents_list, s_card_cursor);
    }

    if (s_focus_area == PACK_FOCUS_OWNED_JOKERS)
    {
        return (Item*)list_get_at_idx(get_jokers_list(), s_owned_cursor);
    }

    return NULL;
}

void pack_presentation_suspend_for_desc(Item* desc_item)
{
    pack_pres_change_state(PACK_PRES_SUSPENDED);
    main_bg_se_clear_rect(PACK_INFO_CLEAR_RECT);
    main_bg_se_clear_rect(PACK_BTNS_CLEAR_RECT);

    ListItr itr = list_itr_create(&s_pack_cards_container.contents_list);
    Item* card;
    while ((card = list_itr_next(&itr)))
    {
        if (card != desc_item)
            card->ty = int2fx(PACK_CARD_OFFSCREEN_Y);
    }
}

void pack_presentation_resume_from_desc(void)
{
    pack_pres_apply_theme_colors();
    pack_pres_draw_panel_at_offset(0);
    pack_pres_draw_buttons();
    pack_pres_draw_info_text((int)strlen(s_pack_info.name), (int)strlen(s_choose_str));
    pack_pres_change_state(PACK_PRES_INTERACTIVE);
}

void pack_presentation_reset(void)
{
    if (s_opening_pack != NULL)
    {
        pack_object_destroy(&s_opening_pack);
    }

    pack_pres_dispose_remaining_cards();
    pack_pres_restore_palettes();
    s_callbacks = (PackPresentationCallbacks){0};
    if (s_pack_pres_sm.registered)
    {
        state_machine_change_state(&s_pack_pres_sm, PACK_PRES_IDLE);
        state_machine_remove(&s_pack_pres_sm);
    }
}
