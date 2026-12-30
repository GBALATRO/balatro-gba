/**
 * @file shop.c
 *
 * @brief Shop state functions implementation.
 */

#include "game/shop.h"

#include "audio_utils.h"
#include "background_shop_gfx.h"
#include "button.h"
#include "game.h"
#include "game/joker_row.h"
#include "game/pack_presentation.h"
#include "game_variables.h"
#include "joker.h"
#include "layout.h"
#include "list.h"
#include "mgba_logger.h"
#include "pack.h"
#include "random.h"
#include "save.h"
#include "skip_tag.h"
#include "soundbank.h"
#include "state_machine.h"
#include "timer.h"
#include "util.h"

#include <string.h>

// Timer defs
#define TM_END_GAME_SHOP_INTRO    12
#define TM_CREATE_SHOP_ITEMS_WAIT 1
#define TM_SHIFT_SHOP_ICON_WAIT   7
#define TM_SHOW_ITEM_DESC_WAIT    12
#define TM_HIDE_DECK_WAIT         5

// Pixel sized
#define ITEM_SHOP_SPACING         8
#define ITEM_SHOP_Y               71
#define PACK_SHOP_SPACING         4
#define PACK_SHOP_Y               112
#define OWNED_ITEMS_HIDE_Y_OFFSET 50

// Shop
#define REROLL_BASE_COST     5 // Base cost for rerolling the shop items
#define NEXT_ROUND_BTN_SEL_X 0

// Palette IDs
#define REROLL_BTN_PAL_IDX                     3
#define NEXT_ROUND_BTN_SELECTED_BORDER_PAL_IDX 5
#define SHOP_PANEL_SHADOW_PAL_IDX              6
#define REROLL_BTN_SELECTED_BORDER_PAL_IDX     7
#define SHOP_LIGHTS_1_PAL_IDX                  8
#define SHOP_LIGHTS_2_PAL_IDX                  14
#define NEXT_ROUND_BTN_PAL_IDX                 16
#define SHOP_LIGHTS_3_PAL_IDX                  17
#define SHOP_LIGHTS_4_PAL_IDX                  22
#define SHOP_BOTTOM_PANEL_BORDER_PAL_IDX       26
#define SHOP_DESC_RARITY_MAIN_COLOR_PAL_IDX    27
#define SHOP_DESC_RARITY_SHADOW_COLOR_PAL_IDX  28

#define SHOP_LIGHTS_1_CLR 0xFFFF
#define SHOP_LIGHTS_2_CLR 0x32BE
#define SHOP_LIGHTS_3_CLR 0x4B5F
#define SHOP_LIGHTS_4_CLR 0x5F9F

// clang-format off
// Positions in tiles
static const Rect     SHOP_ICON_FROM_RECT           = {  0, 26,  8, 26};
static const BG_POINT SHOP_ICON_TO_POS              = {  0,  0};
static const BG_POINT OWNED_ITEMS_PANEL_3X3_SRC_POS = { 29, 21};
static const Rect     OWNED_JOKERS_PANEL_RECT       = {  9,  1, 21,  5};
static const Rect     OWNED_CONSUMABLES_PANEL_RECT  = { 23,  1, 28,  5};
static const Rect     OWNED_ITEMS_PANEL_RECT        = {  9,  1, 28,  5};
static const Rect     OWNED_ITEMS_PANEL_ANIM_CLEAR  = {  9,  0, 28,  1};
static const Rect     ITEM_DESC_9_PTCH_TO_RECT      = {  9,  6, 28, 18};
static const NinePatchRect ITEM_DESC_9_PTCH_SRC = {
                                        .patch_rect = { 27, 25, 31, 31},
                                        .margins    = {  2,  3,  2,  3}
};
static const int      ITEM_DESC_MAX_TEXT_HEIGHT     = ITEM_DESC_9_PTCH_TO_RECT.bottom -
                                                      ITEM_DESC_9_PTCH_TO_RECT.top + 1 -
                                                      ITEM_DESC_9_PTCH_SRC.margins.top -
                                                      ITEM_DESC_9_PTCH_SRC.margins.bottom;
static const Rect     ITEM_DESC_TEXT_RECT           = { 11,  9, 26, 18};
static const Rect     ITEM_NAME_TEXT_RECT           = { 10,  7, 27,  7};

// Positions in pixels
static const int      SHOP_JOKER_SPRITES_INIT_Y   =  160;
static const BG_POINT ITEM_DESCRIPTION_SPRITE_POS = {135,   9};
static const Rect     SHOP_ITEMS_CONTAINER_RECT   = {114,  71, 190, 103 };
static const Rect     SHOP_PACKS_CONTAINER_RECT   = {138, PACK_SHOP_Y, 190, PACK_SHOP_Y + 32 };
static const Rect     SHOP_PRICES_TEXT_RECT       = { 72,  56, 192, 160 };
static const Rect     SHOP_ITEM_PRICES_TEXT_RECT  = {114,  71, 192, 120 };
static const Rect     SHOP_PACK_PRICES_TEXT_RECT  = {136, 144, 192, 160 };
static const Rect     SHOP_REROLL_RECT            = { 88,  96, 112, 104 };
// clang-format on

static void shop_items_container_update(SpriteContainer* shop_container);
static void shop_packs_container_update(SpriteContainer* packs_container);
static void shop_intro_items_set_init_pos(void);
static void shop_intro_packs_set_init_pos(void);

static SpriteContainer s_shop_items_container = {
    .contents_list = LIST_DEFAULT,
    .custom_update = shop_items_container_update,
    .pos = SHOP_ITEMS_CONTAINER_RECT,
    .orientation = LAYOUT_ORI_HORIZONTAL,
    .justification = LAYOUT_JUST_CENTER,
    .justification_ortho = LAYOUT_JUST_BEGIN,
    .sprite_local_visible_rect = CARD_SPRITE_LOCAL_RECT,
    .maximum_spacing = ITEM_SHOP_SPACING
};

static SpriteContainer s_shop_packs_container = {
    .contents_list = LIST_DEFAULT,
    .custom_update = shop_packs_container_update,
    .pos = SHOP_PACKS_CONTAINER_RECT,
    .orientation = LAYOUT_ORI_HORIZONTAL,
    .justification = LAYOUT_JUST_CENTER,
    .justification_ortho = LAYOUT_JUST_BEGIN,
    .sprite_local_visible_rect = PACK_SPRITE_LOCAL_RECT,
    .maximum_spacing = PACK_SHOP_SPACING
};

enum GameShopStates
{
    GAME_SHOP_INTRO,
    GAME_SHOP_SKIP_TAGS,
    GAME_SHOP_ACTIVE,
    GAME_SHOP_PACK_OPEN,
    GAME_SHOP_SHOW_ITEM_DESC,
    GAME_SHOP_HIDE_ITEM_DESC,
    GAME_SHOP_EXIT,
    GAME_SHOP_MAX
};

static void shop_intro(void);
static void shop_redeem_skip_tags(void);
static void shop_process_user_input(void);
static void shop_pack_open_update(void);
static void shop_show_item_desc_on_init(void);
static void shop_show_item_desc_on_update(void);
static void shop_hide_item_desc_on_init(void);
static void shop_hide_item_desc_on_update(void);
static void shop_hide_item_desc_on_exit(void);
static void shop_outro(void);

// clang-format off
static const StateInfo shop_state_actions[GAME_SHOP_MAX] = {
    [GAME_SHOP_INTRO]          = STATE_INFO_UPDATE_FN_ONLY(shop_intro),
    [GAME_SHOP_SKIP_TAGS]      = STATE_INFO_UPDATE_FN_ONLY(shop_redeem_skip_tags),
    [GAME_SHOP_ACTIVE]         = STATE_INFO_UPDATE_FN_ONLY(shop_process_user_input),
    [GAME_SHOP_PACK_OPEN]      = STATE_INFO_UPDATE_FN_ONLY(shop_pack_open_update),
    [GAME_SHOP_SHOW_ITEM_DESC] = STATE_INFO_INIT_UPDATE_FN(
                                    shop_show_item_desc_on_init,
                                    shop_show_item_desc_on_update),
    [GAME_SHOP_HIDE_ITEM_DESC] = {.on_init   = shop_hide_item_desc_on_init,
                                  .on_update = shop_hide_item_desc_on_update,
                                  .on_exit   = shop_hide_item_desc_on_exit},
    [GAME_SHOP_EXIT]           = STATE_INFO_UPDATE_FN_ONLY(shop_outro),
};
// clang-format on

static StateMachine shop_sm = STATE_MACHINE_DEFINE(shop_state_actions, GAME_SHOP_MAX);

// Shop SelectionGrid

#define SHOP_GRID_OWNED_ROW    0
#define SHOP_GRID_FOR_SALE_ROW 1
#define SHOP_GRID_REROLL_ROW   2
#define SHOP_GRID_PACKS_ROW    3

static int shop_top_row_get_size(void);
static bool shop_top_row_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
);
static void shop_top_row_on_key_transit(SelectionGrid* selection_grid, Selection* selection);
static int shop_reroll_row_get_size(void);
static bool shop_reroll_row_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
);
static void shop_reroll_row_on_key_transit(SelectionGrid* selection_grid, Selection* selection);
static int shop_packs_row_get_size(void);
static bool shop_packs_row_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
);
static void shop_packs_row_on_key_transit(SelectionGrid* selection_grid, Selection* selection);

static const SelectionGridRow shop_selection_rows[] = {
    {0, jokers_sel_row_get_size,  jokers_sel_row_on_selection_changed,  jokers_sel_row_on_key_transit,  {.wrap = false, .has_h_exit_idx = false, .h_exit_idx = 0}},
    {1, shop_top_row_get_size,    shop_top_row_on_selection_changed,    shop_top_row_on_key_transit,    {.wrap = false, .has_h_exit_idx = false, .h_exit_idx = 0}},
    {2, shop_reroll_row_get_size, shop_reroll_row_on_selection_changed, shop_reroll_row_on_key_transit, {.wrap = false, .has_h_exit_idx = true, .h_exit_idx = 1} },
    {3, shop_packs_row_get_size,  shop_packs_row_on_selection_changed,  shop_packs_row_on_key_transit,  {.wrap = false, .has_h_exit_idx = false, .h_exit_idx = 0}},
};

static const Selection SHOP_INIT_SEL = {-1, 1};

static SelectionGrid shop_selection_grid = {
    shop_selection_rows,
    NUM_ELEM_IN_ARR(shop_selection_rows),
    SHOP_INIT_SEL
};

// Shop Buttons

static void next_round_on_pressed(void);
static void reroll_on_pressed(void);
static bool reroll_can_be_pressed(void);

// clang-format currently insists on making these two buttons inconsistent
// clang-format off
static const Button next_round_button = {
    NEXT_ROUND_BTN_SELECTED_BORDER_PAL_IDX, 
    NEXT_ROUND_BTN_PAL_IDX, 
    next_round_on_pressed, 
    NULL
};
// clang-format on
static const Button reroll_button = {
    REROLL_BTN_SELECTED_BORDER_PAL_IDX,
    REROLL_BTN_PAL_IDX,
    reroll_on_pressed,
    reroll_can_be_pressed
};

// Shop internal variables

static int s_timer;

static int s_reroll_cost = REROLL_BASE_COST;

// Variables relative to the Card we are showing the description of

static Item* s_description_item = NULL;
static FIXED s_description_item_original_x_pos = UNDEFINED;
static FIXED s_description_item_original_y_pos = UNDEFINED;
static int s_show_description_anim_progress = 0;
static enum GameShopStates s_desc_return_state = GAME_SHOP_ACTIVE;

Item* shop_get_description_item(void)
{
    return s_description_item;
}

int shop_get_reroll_cost(void)
{
    return s_reroll_cost;
}

void shop_set_reroll_cost(int cost)
{
    s_reroll_cost = cost;
}

void shop_print_reroll_cost(void)
{
    tte_erase_rect_wrapper(SHOP_REROLL_RECT);
    tte_printf(
        "#{P:%d,%d; cx:0x%X000}$%d",
        SHOP_REROLL_RECT.left,
        SHOP_REROLL_RECT.top,
        TTE_WHITE_PB,
        s_reroll_cost
    );
}

void shop_reset(void)
{
    pack_presentation_reset();
    container_clear_contents(&s_shop_items_container);
    container_clear_contents(&s_shop_packs_container);
    joker_reset_rollable_jokers();
    pack_reset_run();
}

void shop_change_background(void)
{
    toggle_windows(false, true);

    GRIT_CPY(pal_bg_mem, background_shop_gfxPal);
    GRIT_CPY(&tile_mem[MAIN_BG_CBB], background_shop_gfxTiles);
    GRIT_CPY(&se_mem[MAIN_BG_SBB], background_shop_gfxMap);
    // Clear offscreen pack button source tiles from live SBB so DECK_ANIM_RECT never scrolls them
    main_bg_se_clear_rect((Rect){26, 20, 28, 24});

    // Set the outline colors for the shop background. This is used for the alternate shop
    // palettes when opening packs
    pal_bg_mem[SHOP_BOTTOM_PANEL_BORDER_PAL_IDX] = 0x213D;
    pal_bg_mem[SHOP_PANEL_SHADOW_PAL_IDX] = 0x10B4;

    // Reset the shop lights to correct colors
    pal_bg_mem[SHOP_LIGHTS_2_PAL_IDX] = SHOP_LIGHTS_2_CLR;
    pal_bg_mem[SHOP_LIGHTS_3_PAL_IDX] = SHOP_LIGHTS_3_CLR;
    pal_bg_mem[SHOP_LIGHTS_4_PAL_IDX] = SHOP_LIGHTS_4_CLR;
    pal_bg_mem[SHOP_LIGHTS_1_PAL_IDX] = SHOP_LIGHTS_1_CLR;

    // Disable the button highlight colors
    pal_bg_mem[REROLL_BTN_SELECTED_BORDER_PAL_IDX] = pal_bg_mem[REROLL_BTN_PAL_IDX];
    pal_bg_mem[NEXT_ROUND_BTN_SELECTED_BORDER_PAL_IDX] = pal_bg_mem[NEXT_ROUND_BTN_PAL_IDX];
}

void shop_on_init(void)
{
    pack_shop_palettes_save();
    shop_change_background();

    s_timer = TM_ZERO;

    state_machine_register(&shop_sm);
    state_machine_change_state(&shop_sm, GAME_SHOP_INTRO);

    skip_tag_process_start(SKIP_TAG_EVENT_ON_SHOP_INIT);

    // TODO: Change SHOP_INIT_SEL to the actual initial position and pass tribool 0?
    // The selection grid is initialized outside of bounds and moved
    // to trigger the selection change so the initial selection is visible
    shop_selection_grid.selection = SHOP_INIT_SEL;
    selection_grid_move_selection_horz(&shop_selection_grid, 1);
}

static void shop_redeem_skip_tags(void)
{
    if (skip_tag_process_get_proc_stage() == SKIP_TAG_PROCESS_STAGE_END)
    {
        s_timer = TM_ZERO;
        state_machine_change_state(&shop_sm, GAME_SHOP_ACTIVE);
    }
}

/**
 * @brief Create a shop top row item - jokers, consumables, and possibly playing cards
 * Currently only jokers are implemented.
 */
static Item* shop_create_top_row_item(void)
{
    // TODO: Randomize item type when consumables are implemented
    return item_roll_new(ITEM_TYPE_JOKER, RNG_SEQ_SHOP_ITEMS);
}

/**
 * @brief Setup for the lists of items we can purchase in the top row of the Shop.
 *        i.e. Jokers and consumables and possibly playing cards.
 */
static void shop_create_top_row_items(void)
{
    tte_erase_rect_wrapper(SHOP_ITEM_PRICES_TEXT_RECT);

    container_clear_contents(&s_shop_items_container);

    // Accumulate all new Items into a single List and add them all at the same time
    // This is done so the Container's update function is called only once, instead of after adding
    // each Item, which saves some compute time
    List new_shop_items = LIST_DEFAULT;

    for (int i = 0; i < MAX_SHOP_ITEMS; i++)
    {
        Item* item = shop_create_top_row_item();
        if (item == NULL)
        {
            MGBA_FUNC_ERROR("Failed to create top row item");
            continue;
        }

        list_push_back(&new_shop_items, (SpriteObject*)item);
    }

    container_append_list(&s_shop_items_container, &new_shop_items);
    shop_intro_items_set_init_pos();
}

static void shop_create_packs(void)
{
    tte_erase_rect_wrapper(SHOP_PACK_PRICES_TEXT_RECT);

    List* packs_list = &s_shop_packs_container.contents_list;
    ListItr itr = list_itr_create(packs_list);
    Item* existing;
    while ((existing = list_itr_next(&itr)))
    {
        item_dispose(&existing);
    }
    container_clear_contents(&s_shop_packs_container);

    List new_packs = LIST_DEFAULT;
    for (int i = 0; i < MAX_SHOP_PACKS; i++)
    {
        Item* pack = item_roll_new(ITEM_TYPE_PACK, RNG_SEQ_PACKS);
        if (pack == NULL)
        {
            MGBA_FUNC_ERROR("Failed to create shop booster pack");
            continue;
        }

        list_push_back(&new_packs, (SpriteObject*)pack);
    }

    container_append_list(&s_shop_packs_container, &new_packs);
    sprite_object_list_sort_layers(&s_shop_packs_container.contents_list, false);
    shop_intro_packs_set_init_pos();
}

static void shop_intro_items_set_init_pos(void)
{
    // The following function uses the Sprite's target position which has just been updated
    ListItr itr = list_itr_create(&s_shop_items_container.contents_list);
    Item* item;
    while ((item = list_itr_next(&itr)))
    {
        item->x = item->tx;
        item->y = int2fx(SHOP_JOKER_SPRITES_INIT_Y);
    }
}

static void shop_intro_packs_set_init_pos(void)
{
    ListItr itr = list_itr_create(&s_shop_packs_container.contents_list);
    Item* pack;
    while ((pack = list_itr_next(&itr)))
    {
        pack->x = pack->tx;
        pack->y = int2fx(SHOP_JOKER_SPRITES_INIT_Y);
    }
}

/**
 * @brief Intro sequence (menu and shop icon coming into frame)
 */
static void shop_intro()
{
    main_bg_se_copy_rect_1_tile_vert(POP_MENU_ANIM_RECT, SCREEN_UP);

    if (s_timer == TM_CREATE_SHOP_ITEMS_WAIT)
    {
        shop_create_top_row_items();
        shop_create_packs();
    }

    if (s_timer >= TM_SHIFT_SHOP_ICON_WAIT) // Shift the shop icon
    {
        int timer_offset = s_timer - 6;

        // TODO: Extract to generic function?
        for (int y = 0; y < timer_offset; y++)
        {
            Rect from = SHOP_ICON_FROM_RECT;
            from.top += y - timer_offset;
            from.bottom += y - timer_offset;

            BG_POINT to = SHOP_ICON_TO_POS;
            to.y = y;

            main_bg_se_copy_rect(from, to);
        }
    }

    if (s_timer == TM_END_GAME_SHOP_INTRO)
    {
        state_machine_change_state(&shop_sm, GAME_SHOP_SKIP_TAGS);
        s_timer = TM_ZERO; // Reset the timer

        // print initial reroll cost only when the panel is in place
        shop_print_reroll_cost();
    }
}

/**
 * @brief Computes the number of Jokers up for sale, aka the number of
 *         "buttons" there are on the top row of the Shop.
 */
static int shop_top_row_get_size(void)
{
    // + 1 to account for next round button
    return list_get_len(&s_shop_items_container.contents_list) + 1;
}

/**
 * @brief Called when pressing A on a Shop Joker to buy it.
 */
static inline void shop_buy_item(int shop_item_idx)
{
    Item* item = (Item*)list_get_at_idx(&s_shop_items_container.contents_list, shop_item_idx);

    g_game_vars.money -= item_get_buy_price(item);
    play_sfx(SFX_COIN1_MONEY_CHNG, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
    display_money();
    sprite_object_erase_text_under((SpriteObject*)item);
    sprite_object_set_focus((SpriteObject*)item, false);

    container_remove_at_idx(&s_shop_items_container, shop_item_idx);
    item_acquire(item);
}

static void shop_items_container_update(SpriteContainer* shop_container)
{
    tte_erase_rect_wrapper(SHOP_ITEM_PRICES_TEXT_RECT);
    ListItr itr = list_itr_create(&shop_container->contents_list);
    SpriteObject* item = NULL;
    while ((item = list_itr_next(&itr)))
        item_print_buy_price_under((Item*)item);
}

static void shop_print_pack_prices(void)
{
    tte_erase_rect_wrapper(SHOP_PACK_PRICES_TEXT_RECT);
    ListItr itr = list_itr_create(&s_shop_packs_container.contents_list);
    SpriteObject* pack = NULL;
    while ((pack = list_itr_next(&itr)))
    {
        FIXED orig_tx = pack->tx;
        FIXED orig_ty = pack->ty;
        // Round tx to nearest 8px tile column so TTE centers prices cleanly under both packs
        pack->tx = int2fx((fx2int(orig_tx) + (TILE_SIZE / 2)) & ~(TILE_SIZE - 1));
        pack->ty = int2fx(PACK_SHOP_Y);
        item_print_buy_price_under((Item*)pack);
        pack->tx = orig_tx;
        pack->ty = orig_ty;
    }
}

static void shop_packs_container_update(SpriteContainer* packs_container)
{
    (void)packs_container;
    if (pack_presentation_is_active())
        return;

    shop_print_pack_prices();
}

/**
 * @brief Handle button inputs for the "Next Round" button and shop Jokers.
 */
static void shop_top_row_on_key_transit(SelectionGrid* selection_grid, Selection* selection)
{
    if (!key_hit(KEY_CONFIRM))
        return;

    if (selection->x == NEXT_ROUND_BTN_SEL_X)
    {
        button_press(&next_round_button);
    }
    else
    {
        int shop_item_idx = selection->x - 1; // - 1 to account for next round button
        Item* item = (Item*)list_get_at_idx(&s_shop_items_container.contents_list, shop_item_idx);
        if (!item_can_acquire(item) || g_game_vars.money < item_get_buy_price(item))
        {
            return;
        }

        shop_buy_item(shop_item_idx);
        selection_grid_move_selection_horz(selection_grid, -1);
    }
}

/**
 * @brief Handle d-pad inputs for the "Next Round" button and shop Jokers' row.
 */
static bool shop_top_row_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
)
{
    List* shop_items_list = &s_shop_items_container.contents_list;
    // Moving down from top-row jokers jumps directly to Booster Packs when available
    if (new_selection->y > row_idx && prev_selection->x > 0)
    {
        int pack_count = shop_packs_row_get_size();
        if (pack_count <= 0)
            return false;

        int prev_joker_idx = prev_selection->x - 1;
        SpriteObject* prev_joker = (SpriteObject*)list_get_at_idx(shop_items_list, prev_joker_idx);
        sprite_object_set_focus(prev_joker, false);

        int target_pack_idx = (prev_joker_idx < pack_count) ? prev_joker_idx : (pack_count - 1);
        SpriteObject* target_pack =
            (SpriteObject*)list_get_at_idx(&s_shop_packs_container.contents_list, target_pack_idx);
        sprite_object_set_focus(target_pack, true);

        selection_grid->selection = (Selection){target_pack_idx, SHOP_GRID_PACKS_ROW};
        return false;
    }

    // The selection grid system only guarantees that the new selection is within bounds
    // but not the previous one...
    // This allows using INIT_SEL = {-1, 1} and move to set the initial selection in a hacky way...
    if (prev_selection->y == row_idx && prev_selection->x >= 0 &&
        prev_selection->x < shop_top_row_get_size())
    {
        if (prev_selection->x == NEXT_ROUND_BTN_SEL_X)
        {
            button_set_highlight(&next_round_button, false);
        }
        else
        {
            int idx = prev_selection->x - 1; // -1 to account for next round button
            SpriteObject* sprite_object = (SpriteObject*)list_get_at_idx(shop_items_list, idx);
            sprite_object_set_focus(sprite_object, false);
        }
    }

    if (new_selection->y == row_idx)
    {
        if (new_selection->x == NEXT_ROUND_BTN_SEL_X)
        {
            button_set_highlight(&next_round_button, true);
        }
        else
        {
            int idx = new_selection->x - 1; // -1 to account for next round button
            SpriteObject* sprite_object = (SpriteObject*)list_get_at_idx(shop_items_list, idx);
            sprite_object_set_focus(sprite_object, true);
        }
    }

    return true;
}

/**
 * @brief Get size of the row with the "Reroll" button
 *
 * @returns Always 1, because there is only the "Reroll" button on that row.
 */
static int shop_reroll_row_get_size()
{
    return 1;
}

/**
 * @brief Handle d-pad inputs for the "Reroll" button's row.
 */
static bool shop_reroll_row_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
)
{
    if (row_idx == prev_selection->y)
    {
        button_set_highlight(&reroll_button, false);

        if (new_selection->y == SHOP_GRID_FOR_SALE_ROW && new_selection->x != NEXT_ROUND_BTN_SEL_X)
        {
            int idx = new_selection->x - 1;
            SpriteObject* sprite_object =
                (SpriteObject*)list_get_at_idx(&s_shop_items_container.contents_list, idx);
            sprite_object_set_focus(sprite_object, true);
        }
    }
    else if (row_idx == new_selection->y)
    {
        button_set_highlight(&reroll_button, true);
    }

    return true;
}

/**
 * @brief Reroll items up for sale in the Shop.
 *         Reroll cost will go up by a rate that increases by 1 each reroll.
 */
static inline void shop_reroll(void)
{
    g_game_vars.money -= s_reroll_cost;
    play_sfx(SFX_COIN1_MONEY_CHNG, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
    display_money(); // Update the money display

    List* shop_items_list = &s_shop_items_container.contents_list;
    ListItr itr = list_itr_create(shop_items_list);
    Item* item;

    while ((item = list_itr_next(&itr)))
    {
        if (item != NULL && item->type == ITEM_TYPE_JOKER)
        {
            item_dispose(&item);
        }
    }

    list_clear(shop_items_list);
    *shop_items_list = list_init();

    shop_create_top_row_items();

    itr = list_itr_create(shop_items_list);

    SpriteObject* item_sprite_object;
    while ((item_sprite_object = list_itr_next(&itr)))
    {
        if (item_sprite_object != NULL)
        {
            item_sprite_object->y = item_sprite_object->ty;

            sprite_object_shake(item_sprite_object, UNDEFINED);
        }
    }

    s_reroll_cost++;
    shop_print_reroll_cost();
}

/**
 * @brief Handle button inputs for the "Reroll" button's row.
 */
static void shop_reroll_row_on_key_transit(SelectionGrid* selection_grid, Selection* selection)
{
    if (!key_hit(KEY_CONFIRM))
    {
        return;
    }

    button_press(&reroll_button);
}

static int shop_packs_row_get_size(void)
{
    return list_get_len(&s_shop_packs_container.contents_list);
}

static bool shop_packs_row_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
)
{
    List* packs_list = &s_shop_packs_container.contents_list;

    // Moving up from Booster Packs jumps directly to top-row Shop Jokers when available
    if (prev_selection->y == row_idx && new_selection->y == SHOP_GRID_REROLL_ROW)
    {
        int joker_count = list_get_len(&s_shop_items_container.contents_list);
        if (joker_count > 0)
        {
            SpriteObject* prev_pack = (SpriteObject*)list_get_at_idx(packs_list, prev_selection->x);
            sprite_object_set_focus(prev_pack, false);

            int target_joker_idx =
                (prev_selection->x < joker_count) ? prev_selection->x : (joker_count - 1);
            SpriteObject* target_joker = (SpriteObject*)
                list_get_at_idx(&s_shop_items_container.contents_list, target_joker_idx);
            sprite_object_set_focus(target_joker, true);

            selection_grid->selection = (Selection){target_joker_idx + 1, SHOP_GRID_FOR_SALE_ROW};
            return false;
        }
    }

    if (prev_selection->y == row_idx && prev_selection->x >= 0 &&
        prev_selection->x < list_get_len(packs_list))
    {
        SpriteObject* prev_pack = (SpriteObject*)list_get_at_idx(packs_list, prev_selection->x);
        sprite_object_set_focus(prev_pack, false);
    }

    if (new_selection->y == row_idx && new_selection->x >= 0 &&
        new_selection->x < list_get_len(packs_list))
    {
        SpriteObject* new_pack = (SpriteObject*)list_get_at_idx(packs_list, new_selection->x);
        sprite_object_set_focus(new_pack, true);
    }

    return true;
}

static void shop_packs_row_on_key_transit(SelectionGrid* selection_grid, Selection* selection)
{
    (void)selection_grid;
    if (!key_hit(KEY_CONFIRM))
        return;

    int pack_idx = selection->x;
    Item* pack = (Item*)list_get_at_idx(&s_shop_packs_container.contents_list, pack_idx);
    if (pack == NULL || !item_can_acquire(pack) || g_game_vars.money < item_get_buy_price(pack))
    {
        return;
    }

    g_game_vars.money -= item_get_buy_price(pack);
    play_sfx(SFX_COIN1_MONEY_CHNG, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
    display_money();
    sprite_object_set_focus((SpriteObject*)pack, false);
    tte_erase_rect_wrapper(SHOP_PACK_PRICES_TEXT_RECT);

    container_remove_at_idx(&s_shop_packs_container, (unsigned int)pack_idx);
    item_acquire(pack);
}

static void shop_pack_on_outro_start(void)
{
    ListItr itr = list_itr_create(&s_shop_items_container.contents_list);
    Item* item;
    while ((item = list_itr_next(&itr)))
    {
        item->ty = int2fx(ITEM_SHOP_Y);
    }

    itr = list_itr_create(&s_shop_packs_container.contents_list);
    while ((item = list_itr_next(&itr)))
    {
        item->ty = int2fx(PACK_SHOP_Y);
    }
}

static void shop_pack_on_complete(void)
{
    // Re-sync selection grid in case the bought pack emptied the pack row
    int remaining_packs = shop_packs_row_get_size();
    if (shop_selection_grid.selection.y == SHOP_GRID_PACKS_ROW)
    {
        if (remaining_packs <= 0)
        {
            shop_selection_grid.selection = (Selection){0, SHOP_GRID_REROLL_ROW};
            button_set_highlight(&reroll_button, true);
        }
        else
        {
            if (shop_selection_grid.selection.x >= remaining_packs)
                shop_selection_grid.selection.x = remaining_packs - 1;
            SpriteObject* focused_pack = (SpriteObject*)list_get_at_idx(
                &s_shop_packs_container.contents_list,
                shop_selection_grid.selection.x
            );
            sprite_object_set_focus(focused_pack, true);
        }
    }

    // Reprint Shop prices, Pack prices, Reroll cost, and Deck counter
    ListItr itr = list_itr_create(&s_shop_items_container.contents_list);
    Item* item;
    while ((item = list_itr_next(&itr)))
    {
        item_print_buy_price_under(item);
    }

    shop_print_pack_prices();
    shop_print_reroll_cost();
    display_deck_size_max();

    s_timer = TM_ZERO;
    state_machine_change_state(&shop_sm, GAME_SHOP_ACTIVE);
}

void shop_open_pack(PackObject* pack_object)
{
    GBAL_RETURN_IF_NULL(pack_object, RET_NONE);

    tte_erase_rect_wrapper(SHOP_PRICES_TEXT_RECT);

    // Slide Shop Jokers and any remaining unopened Pack offscreen
    ListItr itr = list_itr_create(&s_shop_items_container.contents_list);
    Item* item;
    while ((item = list_itr_next(&itr)))
    {
        sprite_object_set_focus((SpriteObject*)item, false);
        item->ty = int2fx(SHOP_JOKER_SPRITES_INIT_Y + TILE_SIZE);
    }

    itr = list_itr_create(&s_shop_packs_container.contents_list);
    while ((item = list_itr_next(&itr)))
    {
        sprite_object_set_focus((SpriteObject*)item, false);
        item->ty = int2fx(SHOP_JOKER_SPRITES_INIT_Y + TILE_SIZE);
    }

    PackPresentationCallbacks cbs = {
        .on_outro_start = shop_pack_on_outro_start,
        .on_complete = shop_pack_on_complete
    };

    if (pack_presentation_start(pack_object, &cbs))
    {
        s_timer = TM_ZERO;
        state_machine_change_state(&shop_sm, GAME_SHOP_PACK_OPEN);
    }
    else
    {
        pack_object_destroy(&pack_object);
    }
}

static void shop_pack_open_update(void)
{
    Item* desc_item = pack_presentation_get_focused_item();
    if (desc_item != NULL && key_held(KEY_SHOW_DESCRIPTION))
    {
        s_desc_return_state = GAME_SHOP_PACK_OPEN;
        s_description_item = desc_item;
        s_description_item_original_x_pos = s_description_item->tx;
        s_description_item_original_y_pos = s_description_item->ty;

        pack_presentation_suspend_for_desc(s_description_item);

        s_timer = TM_ZERO;
        state_machine_change_state(&shop_sm, GAME_SHOP_SHOW_ITEM_DESC);
    }
}

static void next_round_on_pressed(void)
{
    // Go to next blind selection game state
    state_machine_change_state(&shop_sm, GAME_SHOP_EXIT);
    s_timer = TM_ZERO;
    s_reroll_cost = REROLL_BASE_COST;

    pal_bg_mem[NEXT_ROUND_BTN_SELECTED_BORDER_PAL_IDX] = pal_bg_mem[SHOP_PANEL_SHADOW_PAL_IDX];
}

static void reroll_on_pressed(void)
{
    shop_reroll();
}

static bool reroll_can_be_pressed(void)
{
    return g_game_vars.money >= s_reroll_cost;
}

/**
 * @brief Handle user inputs logic in the Shop though a SelectionGrid.
 */
static void shop_process_user_input(void)
{
    selection_grid_process_input(&shop_selection_grid);

    static Item* new_description_item = NULL;

    // Determine the Item we would show the description of
    switch (shop_selection_grid.selection.y)
    {
        case SHOP_GRID_OWNED_ROW:
        {
            new_description_item =
                list_get_at_idx(get_jokers_list(), shop_selection_grid.selection.x);
            break;
        }

        case SHOP_GRID_FOR_SALE_ROW:
        {
            new_description_item = (shop_selection_grid.selection.x > 0)
                                     ? list_get_at_idx(
                                           &s_shop_items_container.contents_list,
                                           shop_selection_grid.selection.x - 1
                                       )
                                     : NULL;
            break;
        }

        case SHOP_GRID_PACKS_ROW:
        {
            new_description_item = list_get_at_idx(
                &s_shop_packs_container.contents_list,
                shop_selection_grid.selection.x
            );
            break;
        }

            // TODO: handle Consumables and Vouchers when implemented

        default:
        {
            new_description_item = NULL;
            break;
        }
    }

    // Show description of selected card when pressing B
    if (new_description_item != NULL && key_held(KEY_SHOW_DESCRIPTION))
    {
        s_desc_return_state = GAME_SHOP_ACTIVE;
        s_description_item = new_description_item;
        s_description_item_original_x_pos = s_description_item->tx;
        s_description_item_original_y_pos = s_description_item->ty;

        s_timer = TM_ZERO;
        state_machine_change_state(&shop_sm, GAME_SHOP_SHOW_ITEM_DESC);
    }
}

static void shop_show_item_desc_on_init(void)
{
    // This starts at 0, then gets incremented up to TM_SHOW_ITEM_DESC_WAIT. Will be used to
    // revert the animation if the B button is released midway through it
    s_show_description_anim_progress = 0;

    // Erase shop/round text
    tte_erase_rect_wrapper(PLAYING_SCREEN_RECT);

    // Move all other Sprites offscreen

    Item* tmp_item = NULL;

    // Owned Jokers
    ListItr itr = list_itr_create(get_jokers_list());
    while ((tmp_item = (Item*)list_itr_next(&itr)))
    {
        if (tmp_item != s_description_item)
            tmp_item->ty -= int2fx(OWNED_ITEMS_HIDE_Y_OFFSET);
    }

    if (s_desc_return_state == GAME_SHOP_ACTIVE)
    {
        // Shop Jokers
        itr = list_itr_create(&s_shop_items_container.contents_list);
        while ((tmp_item = (Item*)list_itr_next(&itr)))
        {
            if (tmp_item != s_description_item)
                tmp_item->ty = int2fx(SHOP_JOKER_SPRITES_INIT_Y + TILE_SIZE);
        }

        // Shop Booster Packs
        itr = list_itr_create(&s_shop_packs_container.contents_list);
        while ((tmp_item = (Item*)list_itr_next(&itr)))
        {
            if (tmp_item != s_description_item)
                tmp_item->ty = int2fx(SHOP_JOKER_SPRITES_INIT_Y + TILE_SIZE);
        }

        set_owned_skip_tags_moved_offscreen(true);
    }

    // Set description_card new target position

    s_description_item->tx = int2fx(ITEM_DESCRIPTION_SPRITE_POS.x);
    s_description_item->ty = int2fx(ITEM_DESCRIPTION_SPRITE_POS.y);
}

static void shop_show_item_desc_on_update(void)
{
    if (s_timer <= TM_SHOW_ITEM_DESC_WAIT)
    {
        s_show_description_anim_progress++;

        // Hide Deck (last frames only)
        if (TM_SHOW_ITEM_DESC_WAIT - s_timer < TM_HIDE_DECK_WAIT)
            main_bg_se_move_rect_1_tile_vert(DECK_ANIM_RECT, SCREEN_DOWN);
        // Hide shop panel (already offscreen when inspecting inside an open Booster Pack)
        if (s_desc_return_state == GAME_SHOP_ACTIVE)
            main_bg_se_move_rect_1_tile_vert(POP_MENU_ANIM_RECT, SCREEN_DOWN);
        // Hide Owned Cards panels
        main_bg_se_move_rect_1_tile_vert(OWNED_ITEMS_PANEL_RECT, SCREEN_UP);
    }

    // Anim end
    else if (s_timer == TM_SHOW_ITEM_DESC_WAIT + 1)
    {
        // Print the Item's name
        const char* item_name = item_get_name(s_description_item);
        tte_printf(
            TTE_WHITE_TAG "#{P:%d,%d}%*s%s",
            ITEM_NAME_TEXT_RECT.left * TILE_SIZE,
            ITEM_NAME_TEXT_RECT.top * TILE_SIZE,
            (rect_width(&ITEM_NAME_TEXT_RECT) - strlen(item_name)) / 2,
            "",
            item_name
        );

        // Compute needed space for the description and print it
        int nb_printed_lines = item_print_description(s_description_item, ITEM_DESC_TEXT_RECT);
        int desc_bottom_offset = ITEM_DESC_MAX_TEXT_HEIGHT - nb_printed_lines;

        // Print Rarity/Type and change the panel's color before drawing it so the color is already
        // set, in case there is any lag
        ItemDescSubtypeInfo item_subtype_info = item_get_subtype_info(s_description_item);
        const char* subtype_str = item_subtype_info.name_str;
        tte_printf(
            TTE_WHITE_TAG "#{P:%d,%d}%*s%s",
            ITEM_DESC_TEXT_RECT.left * TILE_SIZE,
            (ITEM_DESC_TEXT_RECT.bottom - desc_bottom_offset - 1) * TILE_SIZE,
            (rect_width(&ITEM_DESC_TEXT_RECT) - strlen(subtype_str)) / 2,
            "",
            subtype_str
        );

        pal_bg_mem[SHOP_DESC_RARITY_MAIN_COLOR_PAL_IDX] = item_subtype_info.main_color;
        pal_bg_mem[SHOP_DESC_RARITY_SHADOW_COLOR_PAL_IDX] = item_subtype_info.shadow_color;

        // Draw description panel
        Rect actual_dest_rect = ITEM_DESC_9_PTCH_TO_RECT;
        actual_dest_rect.bottom -= desc_bottom_offset;
        main_bg_se_copy_expand_9_patch(actual_dest_rect, &ITEM_DESC_9_PTCH_SRC);
    }

    // Actively wait for the B button to be released
    if (!key_held(KEY_SHOW_DESCRIPTION))
    {
        s_timer = TM_ZERO;
        state_machine_change_state(&shop_sm, GAME_SHOP_HIDE_ITEM_DESC);
    }
}

static void shop_hide_item_desc_on_init(void)
{
    // Erase shop text and Joker Description frame if we had time to draw them
    if (s_show_description_anim_progress >= TM_SHOW_ITEM_DESC_WAIT)
    {
        main_bg_se_clear_rect(ITEM_DESC_9_PTCH_TO_RECT);
    }
    // Or clear the owned cards' panel that haven't finished moving up
    else
    {
        main_bg_se_clear_rect(OWNED_ITEMS_PANEL_ANIM_CLEAR);
    }

    tte_erase_rect_wrapper(PLAYING_SCREEN_RECT);

    // Redraw Jokers/Consumables frames
    main_bg_se_copy_expand_3x3_rect(OWNED_JOKERS_PANEL_RECT, OWNED_ITEMS_PANEL_3X3_SRC_POS);
    main_bg_se_copy_expand_3x3_rect(OWNED_CONSUMABLES_PANEL_RECT, OWNED_ITEMS_PANEL_3X3_SRC_POS);

    // Move Sprites back to their positions

    Item* tmp_item = NULL;

    // Owned Items
    ListItr itr = list_itr_create(get_jokers_list());
    while ((tmp_item = (Item*)list_itr_next(&itr)))
    {
        if (tmp_item != s_description_item)
            tmp_item->ty = int2fx(HELD_JOKERS_POS.y);
    }

    if (s_desc_return_state == GAME_SHOP_ACTIVE)
    {
        // Shop Jokers
        itr = list_itr_create(&s_shop_items_container.contents_list);
        while ((tmp_item = (Item*)list_itr_next(&itr)))
        {
            if (tmp_item != s_description_item)
                tmp_item->ty = int2fx(ITEM_SHOP_Y);
        }

        // Shop Booster Packs
        itr = list_itr_create(&s_shop_packs_container.contents_list);
        while ((tmp_item = (Item*)list_itr_next(&itr)))
        {
            if (tmp_item != s_description_item)
                tmp_item->ty = int2fx(PACK_SHOP_Y);
        }

        set_owned_skip_tags_moved_offscreen(false);
    }

    s_description_item->tx = s_description_item_original_x_pos;
    s_description_item->ty = s_description_item_original_y_pos;
}

static void shop_hide_item_desc_on_update(void)
{
    if (s_timer <= s_show_description_anim_progress)
    {
        // Show Deck (last frames only)
        if (s_show_description_anim_progress > TM_HIDE_DECK_WAIT &&
            s_timer < (s_show_description_anim_progress - (TM_HIDE_DECK_WAIT + 1)))
        {
            main_bg_se_move_rect_1_tile_vert(DECK_ANIM_RECT, SCREEN_UP);
        }
        // Show menu panel when returning to the Shop shelf
        if (s_desc_return_state == GAME_SHOP_ACTIVE)
            main_bg_se_move_rect_1_tile_vert(POP_MENU_ANIM_RECT, SCREEN_UP);
    }

    // Last anim frame (no need to wait for the Joker to have stopped for this):
    else if (s_timer == s_show_description_anim_progress + 1)
    {
        s_timer = TM_ZERO;
        state_machine_change_state(&shop_sm, s_desc_return_state);
    }
}

static void shop_hide_item_desc_on_exit(void)
{
    // Print Deck size that was erased
    display_deck_size_max();

    if (s_desc_return_state == GAME_SHOP_PACK_OPEN)
    {
        s_description_item = NULL;
        pack_presentation_resume_from_desc();
        return;
    }

    // TODO: Do the following in a less hacky way

    // Need to account for the description_card being selected if it came from the shop.
    // Temporarily lower the target position of the Item so that the price is printed in the
    // appropriate place
    if (!item_is_owned(s_description_item) && s_description_item->type != ITEM_TYPE_PACK)
        s_description_item->ty += int2fx(TILE_SIZE);

    // Print price under shop Jokers
    Item* item = NULL;
    ListItr itr = list_itr_create(&s_shop_items_container.contents_list);
    while ((item = list_itr_next(&itr)))
    {
        item_print_buy_price_under(item);
    }

    // Revert what we just did so the Item still appears selected
    if (!item_is_owned(s_description_item) && s_description_item->type != ITEM_TYPE_PACK)
        s_description_item->ty -= int2fx(TILE_SIZE);

    shop_print_pack_prices();
    shop_print_reroll_cost();

    // if we are NOT pressing A, print the price under the description card if it's a card we own.
    if (!key_held(KEY_CONFIRM) && item_is_owned(s_description_item))
    {
        sprite_object_print_price_under(
            (SpriteObject*)s_description_item,
            item_get_sell_price(s_description_item)
        );
    }

    s_description_item = NULL;
}

/**
 * @brief Outro sequence substate update.
 *         This makes the menu and shop icon go out of frame.
 */
static void shop_outro(void)
{
    // Shift the shop panel
    main_bg_se_move_rect_1_tile_vert(POP_MENU_ANIM_RECT, SCREEN_DOWN);

    main_bg_se_copy_rect_1_tile_vert(TOP_LEFT_PANEL_ANIM_RECT, SCREEN_UP);

    if (s_timer == 1)
    {
        tte_erase_rect_wrapper(SHOP_PRICES_TEXT_RECT); // Erase the shop prices text

        ListItr itr = list_itr_create(&s_shop_items_container.contents_list);
        SpriteObject* shop_item;
        while ((shop_item = list_itr_next(&itr)))
        {
            if (shop_item != NULL)
            {
                shop_item->ty = int2fx(160);
            }
        }

        itr = list_itr_create(&s_shop_packs_container.contents_list);
        while ((shop_item = list_itr_next(&itr)))
        {
            if (shop_item != NULL)
            {
                shop_item->ty = int2fx(160);
            }
        }

        reset_top_left_panel_bottom_row();
    }
    else if (s_timer == 2)
    {
        // TODO: make heads or tails of what's going on here and replace
        // magic numbers.
        int y = 5;
        memset16(&se_mat[MAIN_BG_SBB][y - 1][0], 0x0001, 1);
        memset16(&se_mat[MAIN_BG_SBB][y - 1][1], 0x0002, 7);
        memset16(&se_mat[MAIN_BG_SBB][y - 1][8], SE_HFLIP | 0x0001, 1);
    }

    if (s_timer >= MENU_POP_OUT_ANIM_FRAMES)
    {
        game_change_state(GAME_STATE_BLIND_SELECT);
    }
}

/**
 * @brief Cycling shop lights animation substate update.
 */
static inline void shop_lights_anim_frame(void)
{
    // Shift palette around the border of the shop icon
    COLOR shifted_palette[4];
    shifted_palette[0] = pal_bg_mem[SHOP_LIGHTS_2_PAL_IDX];
    shifted_palette[1] = pal_bg_mem[SHOP_LIGHTS_3_PAL_IDX];
    shifted_palette[2] = pal_bg_mem[SHOP_LIGHTS_4_PAL_IDX];
    shifted_palette[3] = pal_bg_mem[SHOP_LIGHTS_1_PAL_IDX];

    // Circularly shift the palette
    int last = shifted_palette[3];

    for (int i = 3; i > 0; --i)
    {
        shifted_palette[i] = shifted_palette[i - 1];
    }

    shifted_palette[0] = last;

    // Copy the shifted palette to the next 4 slots
    pal_bg_mem[SHOP_LIGHTS_2_PAL_IDX] = shifted_palette[0];
    pal_bg_mem[SHOP_LIGHTS_3_PAL_IDX] = shifted_palette[1];
    pal_bg_mem[SHOP_LIGHTS_4_PAL_IDX] = shifted_palette[2];
    pal_bg_mem[SHOP_LIGHTS_1_PAL_IDX] = shifted_palette[3];
}

void shop_on_update(void)
{
    s_timer++;

    if (s_timer % 20 == 0)
    {
        shop_lights_anim_frame();
    }
}

void shop_on_exit(void)
{
    pack_presentation_reset();

    List* shop_items_list = &s_shop_items_container.contents_list;
    ListItr itr = list_itr_create(shop_items_list);
    Item* item;

    while ((item = list_itr_next(&itr)))
    {
        item_dispose(&item);
    }

    list_clear(shop_items_list);

    List* shop_packs_list = &s_shop_packs_container.contents_list;
    itr = list_itr_create(shop_packs_list);
    while ((item = list_itr_next(&itr)))
    {
        item_dispose(&item);
    }

    list_clear(shop_packs_list);
    pack_shop_palettes_restore();

    state_machine_remove(&shop_sm);
}
