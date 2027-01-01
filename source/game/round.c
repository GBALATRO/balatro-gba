/**
 * @file round.c
 * @brief Data structures and implementation of functions relative to the Rounds we play
 */

#include "game/round.h"

#include "audio_utils.h"
#include "background_gfx.h"
#include "background_shop_gfx.h"
#include "button.h"
#include "game.h"
#include "game/common_ui.h"
#include "game/joker_row.h"
#include "graphic_utils.h"
#include "hand.h"
#include "joker.h"
#include "layout.h"
#include "list.h"
#include "mgba_logger.h"
#include "selection_grid.h"
#include "skip_tag.h"
#include "soundbank.h"
#include "timer.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>
#include <tonc.h>

/*******************************************************************************
 * CONSTS
 ******************************************************************************/

// Palette IDs
#define PLAY_HAND_BTN_PAL_IDX           6
#define PLAY_HAND_BTN_BORDER_PAL_IDX    7
#define DISCARD_BTN_PAL_IDX             13
#define DISCARD_BTN_BORDER_PAL_IDX      8
#define SORT_BTNS_PAL_IDX               9
#define SORT_BY_RANK_BTN_BORDER_PAL_IDX 22
#define SORT_BY_SUIT_BTN_BORDER_PAL_IDX 23
#define BLIND_BG_SHADOW_PAL_IDX         5
#define BLIND_BG_SECONDARY_PAL_IDX      18
#define BLIND_BG_PRIMARY_PAL_IDX        19

// Naming the stage where cards return from the discard pile to the deck "undiscard"
#define PITCH_STEP_DISCARD_SFX   64
#define PITCH_STEP_DRAW_SFX      24
#define PITCH_STEP_UNDISCARD_SFX (2 * PITCH_STEP_DRAW_SFX)

/* This needs to stay a power of 2 and small enough
 * for the lerping to be done before the next hand is drawn.
 */
#define NUM_SCORE_LERP_STEPS   16
#define TM_SCORE_LERP_INTERVAL 2

#define GAME_OWNED_JOKERS_SEL_Y 0
#define GAME_PLAYING_HAND_SEL_Y 1

// Owned Joker description overlay (reuses Shop 9-patch box tiles in free BG1 VRAM tail)
#define ROUND_DESC_SHOW_WAIT                8
#define ROUND_DESC_OWNED_HIDE_Y_OFFSET      60
#define ROUND_DESC_HAND_HIDE_Y              176
#define ROUND_DESC_PAL_BASE                 64
#define ROUND_DESC_PAL_END                  96
#define ROUND_DESC_MAX_UNIQUE_TILES         24
#define ROUND_DESC_MAX_BG1_8BPP_TILES       256
#define ROUND_DESC_RARITY_MAIN_SRC_PAL_IDX  27
#define ROUND_DESC_RARITY_SHAD_SRC_PAL_IDX  28
#define ROUND_DESC_PATCH_LEFT               27
#define ROUND_DESC_PATCH_TOP                25
#define ROUND_DESC_PATCH_WIDTH              5
#define ROUND_DESC_PATCH_HEIGHT             7
#define ROUND_DESC_PATCH_MARGIN_X           2
#define ROUND_DESC_PATCH_MARGIN_Y           3
#define ROUND_DESC_RIGHT_VIEWPORT_COL_START 9
#define ROUND_DESC_RIGHT_VIEWPORT_COLS      21
#define ROUND_DESC_VIEWPORT_ROWS            20

// Pixel sizes
#define CARD_FOCUSED_UNSEL_Y   10
#define CARD_UNFOCUSED_SEL_Y   15
#define CARD_FOCUSED_SEL_Y     20
#define SCORED_CARD_TEXT_Y     48
#define JOKER_SCORE_TEXT_Y     48
#define HELD_CARD_SCORE_TEXT_Y 108
#define MAX_CARD_SCORE_STR_LEN 2

// clang-format off

// Flaming score animation frames
#define SCORE_FLAMES_ANIM_FREQ  5 // animation will run at 12FPS
#define NUM_SCORE_FLAMES_FRAMES 8 // Chips and Mult flame frames are next to one another
#define SCORE_FLAME_FRAME_WIDTH 3 // so we only need to offset to get the next ones
static const Rect     SCORE_FLAME_RESET          = {26,      20,      28,     20};
static const Rect     SCORE_FLAME_FRAMES_START   = {26,      21,      28,     21};
static const BG_POINT SCORE_FLAME_CHIPS_POS      = {1,       9};
static const BG_POINT SCORE_FLAME_MULT_POS       = {5,       9};

/* Contains the shop icon/current blind etc. 
 * The difference between TOP_LEFT_PANEL_ANIM_RECT and TOP_LEFT_PANEL_RECT 
 * is due to an overlap between the bottom of the top left panel
 * and the top of the score panel in the tiles connecting them.
 * TOP_LEFT_PANEL_ANIM_RECT should be used for animations, 
 * TOP_LEFT_PANEL_RECT for copies etc. but mind the overlap
 */
static const BG_POINT TOP_LEFT_BLIND_TITLE_POINT = {0,       21};
static const Rect     BIG_BLIND_TITLE_SRC_RECT   = {0,       26,     8,      26 };
static const Rect     BOSS_BLIND_TITLE_SRC_RECT  = {0,       27,     8,      27 };

// Rects for TTE (in pixels)

// The rect for popping menu animations (round end, shop, blinds) 
// - extends beyond the visible screen to the end of the screenblock
// It includes both the target and source position rects. 
// This is because when popping, the target position is blank so we just animate 
// the whole rect so we don't have to track its position
static const Rect     HAND_BG_RECT_SELECTING     = {9,       11,     24,     17  };
static const Rect     HAND_SIZE_RECT_SELECT      = {120,     128,    160,    136 };
static const Rect     HAND_SIZE_RECT_PLAYING     = {120,     152,    160,    160 };
static const Rect     PLAYED_CARDS_SCORES_RECT   = {72,      48,     240,    56  };
static const Rect     HELD_CARDS_SCORES_RECT     = {72,      108,    240,    116 };

static const BG_POINT CARD_DRAW_POS              = {208,     110};
static const BG_POINT CARD_DISCARD_PNT           = {240,     70};
static const BG_POINT HAND_START_POS             = {120,     90};
static const BG_POINT HAND_PLAY_POS              = {120,     70};

static const Rect     ROUND_DESC_BOX_RECT        = {9,       6,      28,     18  };
static const int      ROUND_DESC_MAX_TEXT_HEIGHT = (18 - 6 + 1) - (ROUND_DESC_PATCH_MARGIN_Y * 2);
static const Rect     ROUND_DESC_NAME_TEXT_RECT  = {10,      7,      27,     7   };
static const Rect     ROUND_DESC_TEXT_RECT       = {11,      9,      26,     18  };
static const BG_POINT ROUND_DESC_SPRITE_POS      = {135,     9};
static const Rect     ROUND_RIGHT_VIEWPORT_RECT  = {9,       0,      29,     19  };
// clang-format on

/*******************************************************************************
 * Static forward declarations
 ******************************************************************************/

static void start_undiscarded_card_animation(CardObject** undiscarded_card_object);
static void finish_undiscarded_card_animation(CardObject** undiscarded_card_object);
static void play_draw_sfx(int num_steps);
static void play_discard_sfx(int num_steps);

/*******************************************************************************
 * ROUND SELECTIONGRID
 ******************************************************************************/

static int round_button_row_get_size(void);
static bool round_button_row_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
);
static void round_button_row_on_key_hit(SelectionGrid* selection_grid, Selection* selection);

static void round_hand_row_on_key_transit(SelectionGrid* selection_grid, Selection* selection);

static bool round_hand_row_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
);

static int round_hand_row_get_size(void);

static int hand_sel_idx_to_card_idx(int selection_index);

// clang-format off
static const SelectionGridRow game_round_selection_rows[] = {
    {
        0,
        jokers_sel_row_get_size,
        jokers_sel_row_on_selection_changed,
        jokers_sel_row_on_key_transit,
        {.wrap = false}
    },
    {
        1,
        round_hand_row_get_size,
        round_hand_row_on_selection_changed,
        round_hand_row_on_key_transit,
        {.wrap = true}
    },
    {
        2,
        round_button_row_get_size,
        round_button_row_on_selection_changed,
        round_button_row_on_key_hit,
        {.wrap = false}
    }
};
// clang-format on

static const Selection GAME_PLAYING_INIT_SEL = {0, 1};

static SelectionGrid game_round_selection_grid = {
    game_round_selection_rows,
    NUM_ELEM_IN_ARR(game_round_selection_rows),
    GAME_PLAYING_INIT_SEL
};

/*******************************************************************************
 * ROUND BUTTONS
 ******************************************************************************/

static void round_discard_on_pressed(void);
static void round_play_hand_on_pressed(void);
static void round_sort_by_rank_on_pressed(void);
static void round_sort_by_suit_on_pressed(void);

static bool can_discard_hand(void);
static bool can_play_hand(void);

// clang-format off
// Array of buttons by horizontal selection index (x)
static const Button game_round_buttons[] = {
    {PLAY_HAND_BTN_BORDER_PAL_IDX,    PLAY_HAND_BTN_PAL_IDX, round_play_hand_on_pressed,    can_play_hand   },
    {SORT_BY_RANK_BTN_BORDER_PAL_IDX, SORT_BTNS_PAL_IDX,     round_sort_by_rank_on_pressed, NULL            },
    {SORT_BY_SUIT_BTN_BORDER_PAL_IDX, SORT_BTNS_PAL_IDX,     round_sort_by_suit_on_pressed, NULL            },
    {DISCARD_BTN_BORDER_PAL_IDX,      DISCARD_BTN_PAL_IDX,   round_discard_on_pressed,      can_discard_hand},
};
// clang-format on

/*******************************************************************************
 * CARD PLAYING STATE
 ******************************************************************************/

enum PlayState
{
    PLAY_STARTING,
    PLAY_BEFORE_SCORING,
    PLAY_SCORING_CARDS,
    PLAY_SCORING_CARD_JOKERS,
    PLAY_SCORING_HELD_CARDS,
    PLAY_SCORING_INDEPENDENT_JOKERS,
    PLAY_SCORING_HAND_SCORED_END,
    PLAY_ENDING,
    PLAY_ENDED
};

static enum PlayState play_state = PLAY_STARTING;

/*******************************************************************************
 * INTERNAL VARIABLES
 ******************************************************************************/

// This is a stupid way to do this but I don't care
static const int HAND_SPACING_LUT[MAX_HAND_SIZE] =
    {28, 28, 28, 28, 27, 21, 18, 15, 13, 12, 10, 9, 9, 8, 8, 7};

// Stacks
static CardObject* s_played_hand[MAX_SELECTION_SIZE] = {NULL};
static int s_played_top = -1;

static Card* s_discard_pile[MAX_DECK_SIZE] = {NULL};
static int s_discard_top = -1;

// Keeping track of cards scored
static int s_scored_card_index = 0;
static bool s_retrigger = false;

// Keeping track of what Jokers are scored at each step
static ListItr s_joker_scored_itr;
static ListItr s_joker_card_scored_end_itr;
static ListItr s_joker_round_end_itr;

static u32 s_temp_score = 0; // This is the score that shows in the same spot as the hand type.
static bool s_score_flames_active = false;
static FIXED s_lerped_score = 0;
static FIXED s_lerped_temp_score = 0;

// discarded cards specific
EWRAM_DATA static bool s_sound_played = false;
EWRAM_DATA static bool s_discarded_card = false;

// These aren't totals, they are reset every time a set of cards is drawn, discarded, or played
EWRAM_DATA static int s_cards_drawn = 0;
EWRAM_DATA static int s_cards_played = 0;
EWRAM_DATA static int s_cards_discarded = 0;

// Hold-B owned Joker description state
static Item* s_desc_item = NULL;
static FIXED s_desc_item_orig_x = 0;
static FIXED s_desc_item_orig_y = 0;
static u32 s_desc_timer = 0;
static bool s_force_ui_text_redraw = false;

/*******************************************************************************
 * UTILS FUNCTIONS
 ******************************************************************************/

int get_played_top(void)
{
    return s_played_top;
}

int get_played_size(void)
{
    return s_played_top + 1;
}

/**
 * @brief Push a new card to play at the end of the associated array
 *
 * @param card_object the CardObject we just played
 */
static inline void played_push(CardObject* card_object)
{
    if (s_played_top >= MAX_SELECTION_SIZE - 1)
        return;
    s_played_hand[++s_played_top] = card_object;
}

int get_discard_top(void)
{
    return s_discard_top;
}

/**
 * @brief Push a new card to discard at the end of the associated array
 *
 * @param card_object the CardObject we just discarded
 *
 * @sa played_push
 */
static inline void discard_push(Card* card)
{
    if (s_discard_top >= MAX_DECK_SIZE - 1)
        return;
    s_discard_pile[++s_discard_top] = card;
}

/**
 * @brief Remove and recover the last discarded card
 *
 * @return pointer to the CardObject representing the last discarded card
 */
static inline Card* discard_pop()
{
    if (s_discard_top < 0)
        return NULL;
    return s_discard_pile[s_discard_top--];
}

int get_scored_card_index(void)
{
    return s_scored_card_index;
}

void set_retrigger(bool new_retrigger)
{
    s_retrigger = new_retrigger;
}

/**
 * @brief Outputs the distribution of ranks and suits in the played stack
 * @param ranks_out output - updated such as ranks_out[rank] is the number of cards of rank in the
 *                  played stack. Must be of size NUM_RANKS.
 * @param suits_out output - updated such as suits_out[suit] is the number of cards if suit in the
 *                  played stack. Must be of size NUM_SUITS
 */
GBAL_UNUSED
static void get_played_distribution(u8 ranks_out[NUM_RANKS], u8 suits_out[NUM_SUITS])
{
    for (int i = 0; i < NUM_RANKS; i++)
        ranks_out[i] = 0;
    for (int i = 0; i < NUM_SUITS; i++)
        suits_out[i] = 0;

    for (int i = 0; i <= s_played_top; i++)
    {
        /* The difference from get_hand_distribution() (not checking if card is selected)
         * is in line Balatro behavior,
         * see https://github.com/GBALATRO/balatro-gba/issues/341#issuecomment-3691363488
         */
        if (!s_played_hand[i])
            continue;
        ranks_out[s_played_hand[i]->card->rank]++;
        suits_out[s_played_hand[i]->card->suit]++;
    }
}

/*******************************************************************************
 * BACKGROUND MANIPULATION
 ******************************************************************************/

void round_change_background_selecting(void)
{
    tte_erase_rect_wrapper(HAND_SIZE_RECT_PLAYING);
    REG_WIN0V = (REG_WIN0V << 8) | 0x80; // Set window 0 top to 128

    if (get_current_background() == BG_CARD_PLAYING)
    {
        int offset = 11;
        memcpy16(
            &se_mem[MAIN_BG_SBB][SE_ROW_LEN * offset],
            &background_gfxMap[SE_ROW_LEN * offset],
            SE_ROW_LEN * 8
        );
    }
    else
    {
        toggle_windows(true, true); // Enable window 0 for the hand shadow

        // Load the tiles and palette
        // Background
        GRIT_CPY(pal_bg_mem, background_gfxPal);
        GRIT_CPY(&tile8_mem[MAIN_BG_CBB], background_gfxTiles);
        GRIT_CPY(&se_mem[MAIN_BG_SBB], background_gfxMap);

        if (g_game_vars.current_blind ==
            BLIND_TYPE_BIG) // Change text and palette depending on blind type
        {
            main_bg_se_copy_rect(BIG_BLIND_TITLE_SRC_RECT, TOP_LEFT_BLIND_TITLE_POINT);
        }
        else if (g_game_vars.current_blind >= BLIND_TYPE_BOSS)
        {
            main_bg_se_copy_rect(BOSS_BLIND_TITLE_SRC_RECT, TOP_LEFT_BLIND_TITLE_POINT);
        }

        // Copies the Blind item into the top left panel
        main_bg_se_copy_rect(TOP_LEFT_ITEM_SRC_RECT, TOP_LEFT_PANEL_POINT);

        // This would change the palette of the background to match the blind, but the backgroun
        // doesn't use the blind token's exact colors so a different approach is required
        memset16(
            &pal_bg_mem[BLIND_BG_PRIMARY_PAL_IDX],
            blind_get_color(g_game_vars.current_blind, BLIND_BACKGROUND_MAIN_COLOR_INDEX),
            1
        );
        memset16(
            &pal_bg_mem[BLIND_BG_SECONDARY_PAL_IDX],
            blind_get_color(g_game_vars.current_blind, BLIND_BACKGROUND_SECONDARY_COLOR_INDEX),
            1
        );
        memset16(
            &pal_bg_mem[BLIND_BG_SHADOW_PAL_IDX],
            blind_get_color(g_game_vars.current_blind, BLIND_BACKGROUND_SHADOW_COLOR_INDEX),
            1
        );

        for (int i = 0; i < NUM_ELEM_IN_ARR(game_round_buttons); i++)
        {
            button_set_highlight(&game_round_buttons[i], false);
        }
    }
}

void round_change_background_playing(void)
{
    if (get_current_background() != BG_CARD_SELECTING)
    {
        change_background(BG_CARD_SELECTING, false);
    }

    REG_WIN0V = (REG_WIN0V << 8) | 0xA0; // Set window 0 bottom to 160
    toggle_windows(true, true);

    for (int i = 0; i <= 2; i++)
    {
        main_bg_se_move_rect_1_tile_vert(HAND_BG_RECT_SELECTING, SCREEN_DOWN);
    }

    tte_erase_rect_wrapper(HAND_SIZE_RECT_SELECT);
}

/*******************************************************************************
 * BUTTONS IMPLEMENTATION
 ******************************************************************************/

/**
 * @brief Determines whether the "Discard" button can be pressed or not
 *
 * @return true if the hand can be discarded, false otherwise
 */
static bool can_discard_hand(void)
{
    return (
        g_game_vars.discards > 0 && get_hand_state() == HAND_SELECT &&
        hand_get_nb_selected_cards() > 0
    );
}

/**
 * @brief Determines whether the "Play" button can be pressed or not
 *
 * @return true if the hand can be played, false otherwise
 */
static bool can_play_hand(void)
{
    return (
        g_game_vars.hands > 0 && get_hand_state() == HAND_SELECT && hand_get_nb_selected_cards() > 0
    );
}

/**
 * @brief Triggers the discard of the currently selected cards in hand
 */
static inline void round_execute_discard(void)
{
    if (!can_discard_hand())
        return;

    set_hand_state(HAND_DISCARD);
    --g_game_vars.discards;
    display_discards();
    compute_hand_value_info();
}

/**
 * @brief "Discard" button implementation.
 */
static void round_discard_on_pressed(void)
{
    if (!can_discard_hand())
        return;

    round_execute_discard();

    // Move back to hand selection
    selection_grid_move_selection_vert(&game_round_selection_grid, -1);
}

/**
 * @brief "Rank" sorting button implementation.
 */
static void round_sort_by_rank_on_pressed(void)
{
    hand_change_sort(false);
}

/**
 * @brief "Suit" sorting button implementation.
 */
static void round_sort_by_suit_on_pressed(void)
{
    hand_change_sort(true);
}

/**
 * @brief Triggers the playing of the currently selected cards in hand
 */
static inline void round_execute_play_hand(void)
{
    if (!can_play_hand())
        return;

    set_hand_state(HAND_PLAY);

    --g_game_vars.hands;
    display_hands();

    g_game_vars.nb_played_hands[get_hand_type() - 1]++;
}

/**
 * @brief "Play" button implementation.
 */
static void round_play_hand_on_pressed(void)
{
    if (!can_play_hand())
        return;

    round_execute_play_hand();

    // Move back to hand selection
    selection_grid_move_selection_vert(&game_round_selection_grid, -1);
}

static int round_hand_row_get_size(void)
{
    return hand_nb_held_cards();
}

/*******************************************************************************
 * CARD MOVING LOGIC
 ******************************************************************************/

// true if and only if we are currently moving a card around
static bool s_moving_card = false;

// This will prevent us from moving cards around if we selected one
// by moving too fast after pressing the A button
static bool s_card_moved_too_fast = false;
static bool s_card_selected_instead_of_moved = false;

// After pressing A, if we press Left/Right too fast, we should select the card
// and change focus to the next one, instead of swapping them
// This should fix inputs sometimes not registering when quickly selecting cards
static const int CARD_SWAP_TIME_THRESHOLD = 6;
static int s_selection_hit_timer = UNDEFINED;

static bool round_hand_row_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
)
{
    int prev_card_idx = UNDEFINED;
    int next_card_idx = UNDEFINED;

    // Do not use FRAMES(x) here as we are counting real frames ignoring game speed
    s_card_moved_too_fast = (s_selection_hit_timer != UNDEFINED) &&
                            (g_game_vars.timer - s_selection_hit_timer) < CARD_SWAP_TIME_THRESHOLD;

    if (prev_selection->y == GAME_PLAYING_HAND_SEL_Y)
    {
        prev_card_idx = hand_sel_idx_to_card_idx(prev_selection->x);
    }

    if (new_selection->y == GAME_PLAYING_HAND_SEL_Y)
    {
        next_card_idx = hand_sel_idx_to_card_idx(new_selection->x);
    }

    bool on_the_same_row = new_selection->y == prev_selection->y; // == GAME_PLAYING_HAND_SEL_Y

    if (on_the_same_row && key_is_down(KEY_CARD_SELECT) && !s_card_moved_too_fast &&
        !s_card_selected_instead_of_moved)
    {
        bool moved_by_one_tile = abs(new_selection->x - prev_selection->x) == 1;

        // Avoid swapping when selection wraps
        if (!moved_by_one_tile)
        {
            // Abort the selection if swapping so it doesn't wrap
            return false;
        }
        else
        {
            swap_cards_in_hand(prev_card_idx, next_card_idx);
            s_moving_card = true;

            /* Not calling sprite_object_set_focus() because focus is handled by
             * cards_in_hand_update_loop() based on the selection grid value...
             */
            play_sfx(
                SFX_CARD_FOCUS,
                MM_BASE_PITCH_RATE + rng_get_u32(RNG_SEQ_MISC) % CARD_FOCUS_SFX_PITCH_OFFSET_RANGE,
                SFX_DEFAULT_VOLUME
            );
        }
    }
    else
    {
        // select current card if we tried moving it too fast
        if (key_released(KEY_CARD_SELECT) || (s_card_moved_too_fast && !s_moving_card))
        {
            hand_select_card(prev_card_idx);
            s_card_selected_instead_of_moved = true;
        }
        if (next_card_idx != UNDEFINED)
        {
            /* Not calling sprite_object_set_focus() because focus is handled by
             * cards_in_hand_update_loop() based on the selection grid value...
             */
            play_sfx(
                SFX_CARD_FOCUS,
                MM_BASE_PITCH_RATE + rng_get_u32(RNG_SEQ_MISC) % CARD_FOCUS_SFX_PITCH_OFFSET_RANGE,
                SFX_DEFAULT_VOLUME
            );
        }
    }

    return true;
}

static void round_hand_row_on_key_transit(SelectionGrid* selection_grid, Selection* selection)
{
    if (key_hit(KEY_CARD_SELECT))
    {
        s_selection_hit_timer = g_game_vars.timer;
    }
    else if (key_released(KEY_CARD_SELECT))
    {
        if (!s_moving_card && !s_card_selected_instead_of_moved)
        {
            hand_select_card(hand_sel_idx_to_card_idx(selection->x));
        }
        s_moving_card = false;
        s_card_moved_too_fast = false;
        s_card_selected_instead_of_moved = false;
        s_selection_hit_timer = UNDEFINED;
    }
    else if (key_hit(KEY_CARDS_DESELECT))
    {
        hand_deselect_all_cards();
        compute_hand_value_info();
    }
    else if (key_hit(KEY_PLAY_HAND))
    {
        round_execute_play_hand();
    }
    else if (key_hit(KEY_DISCARD_HAND))
    {
        round_execute_discard();
    }
}

/*******************************************************************************
 * OTHER SELECTIONGRID IMPLEMENTATION
 ******************************************************************************/

static int round_button_row_get_size(void)
{
    return NUM_ELEM_IN_ARR(game_round_buttons);
}

static inline void round_button_set_highlight(int btn_idx, bool highlight)
{
    button_set_highlight(&game_round_buttons[btn_idx], highlight);
}

static bool round_button_row_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
)
{
    // The selection grid system only guarantees that the new selection is within bounds
    // but not the previous one...
    // As of writing (PR #348), this check is not strictly needed for this row but it is
    // left in, in case that ever changes. It can be reconsidered and removed.
    if (prev_selection->y == row_idx && prev_selection->x >= 0 &&
        prev_selection->x < round_button_row_get_size())
    {
        round_button_set_highlight(prev_selection->x, false);
    }

    if (new_selection->y == row_idx)
    {
        round_button_set_highlight(new_selection->x, true);
    }

    return true;
}

static void round_button_row_on_key_hit(SelectionGrid* selection_grid, Selection* selection)
{
    if (key_hit(KEY_CONFIRM))
    {
        button_press(&game_round_buttons[selection->x]);
    }
}

/**
 * @brief Converts a selection index from the selection grid into a card index within the hand array
 * @param selection_index The selection index from the selection grid.
 * @return The index within the hand stack array.
 * Note that the result is not valid if hand size is 0.
 */
static inline int hand_sel_idx_to_card_idx(int selection_index)
{
    // This is because the hand is drawn from right to left.
    // There is no particular reason for why that was done, it's just how it was done.
    // Maybe one day it can be reverted and made consistent so this conversion is not needed.
    return hand_nb_held_cards() - selection_index - 1;
}

static inline u8 round_desc_remap_pal_idx(
    u8 src_pal_idx,
    u8 pal_remap[64],
    int* next_pal,
    ItemDescSubtypeInfo subtype_info
)
{
    if (src_pal_idx == 0 || src_pal_idx >= 64)
    {
        return 0;
    }

    if (pal_remap[src_pal_idx] == 0 && *next_pal < ROUND_DESC_PAL_END)
    {
        pal_remap[src_pal_idx] = (u8)(*next_pal);
        COLOR clr = background_shop_gfxPal[src_pal_idx];
        if (src_pal_idx == ROUND_DESC_RARITY_MAIN_SRC_PAL_IDX)
        {
            clr = subtype_info.main_color;
        }
        else if (src_pal_idx == ROUND_DESC_RARITY_SHAD_SRC_PAL_IDX)
        {
            clr = subtype_info.shadow_color;
        }
        pal_bg_mem[(*next_pal)++] = clr;
    }

    return pal_remap[src_pal_idx];
}

static void round_desc_draw_panel(Item* item)
{
    const char* item_name = item_get_name(item);
    int name_pad = (rect_width(&ROUND_DESC_NAME_TEXT_RECT) - (int)strlen(item_name)) / 2;
    if (name_pad < 0)
    {
        name_pad = 0;
    }
    tte_printf(
        TTE_WHITE_TAG "#{P:%d,%d}%*s%s",
        ROUND_DESC_NAME_TEXT_RECT.left * TILE_SIZE,
        ROUND_DESC_NAME_TEXT_RECT.top * TILE_SIZE,
        name_pad,
        "",
        item_name
    );

    int nb_printed_lines = item_print_description(item, ROUND_DESC_TEXT_RECT);
    int desc_bottom_offset = ROUND_DESC_MAX_TEXT_HEIGHT - nb_printed_lines;

    ItemDescSubtypeInfo subtype_info = item_get_subtype_info(item);
    const char* subtype_str = subtype_info.name_str;
    int subtype_pad = (rect_width(&ROUND_DESC_TEXT_RECT) - (int)strlen(subtype_str)) / 2;
    if (subtype_pad < 0)
    {
        subtype_pad = 0;
    }
    tte_printf(
        TTE_WHITE_TAG "#{P:%d,%d}%*s%s",
        ROUND_DESC_TEXT_RECT.left * TILE_SIZE,
        (ROUND_DESC_TEXT_RECT.bottom - desc_bottom_offset - 1) * TILE_SIZE,
        subtype_pad,
        "",
        subtype_str
    );

    // Load the Shop 9-patch tiles into unused tail of BG1 charblock 1 with remapped palette
    // slots in pal_bg_mem[64..95] so the left Blind sidebar palette [0..63] stays untouched.
    const int base_tile = (int)(background_gfxTilesLen / sizeof(TILE8));
    const u8* src_tiles_bytes = (const u8*)background_shop_gfxTiles;
    u16 src_tids[ROUND_DESC_MAX_UNIQUE_TILES];
    int unique_count = 0;
    u8 pal_remap[64];
    memset(pal_remap, 0, sizeof(pal_remap));
    int next_pal = ROUND_DESC_PAL_BASE;

    SE patch_se[ROUND_DESC_PATCH_HEIGHT][ROUND_DESC_PATCH_WIDTH];
    for (int py = 0; py < ROUND_DESC_PATCH_HEIGHT; py++)
    {
        for (int px = 0; px < ROUND_DESC_PATCH_WIDTH; px++)
        {
            SE src_entry = background_shop_gfxMap
                [(ROUND_DESC_PATCH_TOP + py) * SE_ROW_LEN + (ROUND_DESC_PATCH_LEFT + px)];
            u16 src_tid = src_entry & SE_ID_MASK;
            u16 flips = src_entry & (SE_HFLIP | SE_VFLIP);

            int slot = UNDEFINED;
            for (int i = 0; i < unique_count; i++)
            {
                if (src_tids[i] == src_tid)
                {
                    slot = i;
                    break;
                }
            }

            if (slot == UNDEFINED)
            {
                if (unique_count >= ROUND_DESC_MAX_UNIQUE_TILES ||
                    base_tile + unique_count >= ROUND_DESC_MAX_BG1_8BPP_TILES)
                {
                    patch_se[py][px] = 0;
                    continue;
                }

                slot = unique_count++;
                src_tids[slot] = src_tid;
                const u8* src_tile = src_tiles_bytes + (size_t)src_tid * sizeof(TILE8);
                u16* dst16 = (u16*)&tile8_mem[MAIN_BG_CBB][base_tile + slot];
                for (int b = 0; b < (int)sizeof(TILE8); b += 2)
                {
                    u8 r0 = round_desc_remap_pal_idx(
                        src_tile[b],
                        pal_remap,
                        &next_pal,
                        subtype_info
                    );
                    u8 r1 = round_desc_remap_pal_idx(
                        src_tile[b + 1],
                        pal_remap,
                        &next_pal,
                        subtype_info
                    );
                    dst16[b / 2] = (u16)(r0 | (r1 << 8));
                }
            }

            patch_se[py][px] = (SE)((base_tile + slot) | flips);
        }
    }

    Rect dest = ROUND_DESC_BOX_RECT;
    dest.bottom -= desc_bottom_offset;
    for (int dy = dest.top; dy <= dest.bottom; dy++)
    {
        int py;
        if (dy - dest.top < ROUND_DESC_PATCH_MARGIN_Y)
        {
            py = dy - dest.top;
        }
        else if (dest.bottom - dy < ROUND_DESC_PATCH_MARGIN_Y)
        {
            py = (ROUND_DESC_PATCH_HEIGHT - 1) - (dest.bottom - dy);
        }
        else
        {
            py = ROUND_DESC_PATCH_MARGIN_Y;
        }

        for (int dx = dest.left; dx <= dest.right; dx++)
        {
            int px;
            if (dx - dest.left < ROUND_DESC_PATCH_MARGIN_X)
            {
                px = dx - dest.left;
            }
            else if (dest.right - dx < ROUND_DESC_PATCH_MARGIN_X)
            {
                px = (ROUND_DESC_PATCH_WIDTH - 1) - (dest.right - dx);
            }
            else
            {
                px = ROUND_DESC_PATCH_MARGIN_X;
            }

            se_mat[MAIN_BG_SBB][dy][dx] = patch_se[py][px];
        }
    }
}

static void round_show_item_desc_start(Item* item)
{
    s_desc_item = item;
    s_desc_item_orig_x = item->tx;
    s_desc_item_orig_y = item->ty;
    s_desc_timer = 0;

    toggle_windows(false, false);
    main_bg_se_clear_rect(ROUND_RIGHT_VIEWPORT_RECT);
    tte_erase_rect_wrapper(PLAYING_SCREEN_RECT);

    ListItr itr = list_itr_create(get_jokers_list());
    Item* tmp_item;
    while ((tmp_item = (Item*)list_itr_next(&itr)))
    {
        if (tmp_item != s_desc_item)
        {
            tmp_item->ty -= int2fx(ROUND_DESC_OWNED_HIDE_Y_OFFSET);
        }
    }

    CardObject** hand = get_hand_array();
    for (int i = 0; i <= get_hand_top(); i++)
    {
        if (hand[i] != NULL)
        {
            hand[i]->ty = int2fx(ROUND_DESC_HAND_HIDE_Y);
        }
    }

    set_owned_skip_tags_moved_offscreen(true);

    s_desc_item->tx = int2fx(ROUND_DESC_SPRITE_POS.x);
    s_desc_item->ty = int2fx(ROUND_DESC_SPRITE_POS.y);
}

static void round_show_item_desc_close(void)
{
    tte_erase_rect_wrapper(PLAYING_SCREEN_RECT);

    for (int y = 0; y < ROUND_DESC_VIEWPORT_ROWS; y++)
    {
        memcpy16(
            &se_mat[MAIN_BG_SBB][y][ROUND_DESC_RIGHT_VIEWPORT_COL_START],
            &background_gfxMap[y * SE_ROW_LEN + ROUND_DESC_RIGHT_VIEWPORT_COL_START],
            ROUND_DESC_RIGHT_VIEWPORT_COLS
        );
    }

    toggle_windows(true, true);

    ListItr itr = list_itr_create(get_jokers_list());
    Item* tmp_item;
    while ((tmp_item = (Item*)list_itr_next(&itr)))
    {
        if (tmp_item != s_desc_item)
        {
            tmp_item->ty = int2fx(HELD_JOKERS_POS.y);
        }
    }

    s_desc_item->tx = s_desc_item_orig_x;
    s_desc_item->ty = s_desc_item_orig_y;

    set_owned_skip_tags_moved_offscreen(false);

    if (!key_is_down(KEY_CARD_SELECT))
    {
        sprite_object_print_price_under(
            (SpriteObject*)s_desc_item,
            item_get_sell_price(s_desc_item)
        );
    }

    s_desc_item = NULL;
    s_desc_timer = 0;
    s_force_ui_text_redraw = true;
}

static void round_show_item_desc_update(void)
{
    s_desc_timer++;

    if (s_desc_timer == ROUND_DESC_SHOW_WAIT)
    {
        round_desc_draw_panel(s_desc_item);
    }

    if (!key_held(KEY_SHOW_DESCRIPTION))
    {
        round_show_item_desc_close();
    }
}

static inline void round_process_hand_select_input(void)
{
    selection_grid_process_input(&game_round_selection_grid);

    if (game_round_selection_grid.selection.y == GAME_OWNED_JOKERS_SEL_Y &&
        !key_is_down(KEY_CARD_SELECT) && key_held(KEY_SHOW_DESCRIPTION))
    {
        Item* item = (Item*)list_get_at_idx(
            get_jokers_list(),
            game_round_selection_grid.selection.x
        );
        if (item != NULL)
        {
            round_show_item_desc_start(item);
        }
    }
}

static inline void card_in_hand_loop_handle_discard_and_shuffling(
    int card_idx,
    FIXED* hand_x,
    FIXED* hand_y,
    bool* break_loop
)
{
    if (get_hand_state() != HAND_DISCARD && get_hand_state() != HAND_SHUFFLING)
    {
        // Assumes hand_state is one of these
        return;
    }

    CardObject** hand = get_hand_array();

    *break_loop = false;
    if (card_object_is_selected(hand[card_idx]) || get_hand_state() == HAND_SHUFFLING)
    {
        if (!s_discarded_card)
        {
            *hand_x = int2fx(CARD_DISCARD_PNT.x);
            *hand_y = int2fx(CARD_DISCARD_PNT.y);

            if (!s_sound_played)
            {
                play_discard_sfx(s_cards_discarded);
                s_sound_played = true;
            }

            if (hand[card_idx]->x >= *hand_x)
            {
                discard_push(hand[card_idx]->card);

                // Remove discarded card from hand and shift the ones after it
                card_object_destroy(&hand[card_idx]);
                shift_null_card_to_end(card_idx);
                set_hand_top(get_hand_top() - 1);

                s_cards_discarded++;
                s_sound_played = false;
                g_game_vars.timer = TM_ZERO;

                // Protect against an edge case where `card_idx == hand_top` before discarding. In
                // that case, calling `shift_all_null_cards_to_end` cannot shift the discarded card,
                // and we end up with an element at `card_idx` that is still NULL.
                if (hand[card_idx] != NULL)
                {
                    *hand_y = hand[card_idx]->y;
                    *hand_x = hand[card_idx]->x;
                }
            }

            s_discarded_card = true;
        }
        else
        {
            if (get_hand_state() == HAND_DISCARD)
            {
                // Don't raise the card if we're mass discarding, it looks stupid.
                *hand_y -= int2fx(15);
            }
            else // hand_state == HAND_SHUFFLING
            {
                *hand_y += int2fx(24);
            }
            *hand_x = *hand_x + (int2fx(card_idx) - int2fx(get_hand_top()) / 2) *
                                    -HAND_SPACING_LUT[get_hand_top()];
        }
    }
    else
    {
        *hand_x = *hand_x + (int2fx(card_idx) - int2fx(get_hand_top()) / 2) *
                                -HAND_SPACING_LUT[get_hand_top()];
    }

    if (card_idx == 0 && s_discarded_card == false && g_game_vars.timer % FRAMES(10) == 0)
    {
        // This is never reached in the case of HAND_SHUFFLING. Not sure why but that's how it's
        // supposed to be.
        // NOTE: This makes it very important to reset s_cards_discarded (and possibly other
        // variables) in round_on_init, otherwise it accumulates and bad things happen (see #698)
        // This spaghetti should be untangled in #499 where these variables will be reset in
        // on_init() of states.
        set_hand_state(HAND_DRAW);
        s_sound_played = false;
        s_cards_discarded = 0;
        hand_set_nb_selected_cards(0);
        g_game_vars.timer = TM_ZERO;
        *break_loop = true;
        return;
    };
}

/**
 * @brief Play a discard sound effect pitch shifted by @p num_steps
 * @param num_steps Usually is the number of cards discarded.
 */
static inline void play_discard_sfx(int num_steps)
{
    // Clamp so it doesn't sound too low or worse, the number overflows.
    static const mm_hword MIN_PITCH_RATE = MM_BASE_PITCH_RATE / 2;
    play_sfx(
        SFX_CARD_DRAW,
        MAX(MM_BASE_PITCH_RATE - num_steps * PITCH_STEP_DISCARD_SFX, MIN_PITCH_RATE),
        SFX_DEFAULT_VOLUME
    );
}

/**
 * @brief Play a draw sound effect pitch shifted by @p num_steps
 * @param num_steps Usually is the number of cards drawn/played etc.
 */
static inline void play_draw_sfx(int num_steps)
{
    // Clamp so it doesn't sound too high or worse, the number overflows.
    static const mm_hword MAX_PITCH_RATE = MM_BASE_PITCH_RATE * 4;
    play_sfx(
        SFX_CARD_DRAW,
        MIN(MM_BASE_PITCH_RATE + num_steps * PITCH_STEP_DRAW_SFX, MAX_PITCH_RATE),
        SFX_DEFAULT_VOLUME
    );
}

static inline void select_flush_and_straight_cards_in_played_hand(void)
{
    // Special handling because Four Fingers might be active
    bool final_selection[MAX_SELECTION_SIZE] = {false};

    // Will be 4 if Four Fingers is in effect, otherwise 5
    int min_len = get_straight_and_flush_size();

    // if we have a flush in our hand
    if (get_hand_type() == FLUSH || get_hand_type() == STRAIGHT_FLUSH ||
        get_hand_type() == ROYAL_FLUSH)
    {
        bool flush_selection[MAX_HAND_SIZE] = {false};
        find_flush_in_played_cards(s_played_hand, s_played_top, min_len, flush_selection);
        // Add the results into the final selection
        for (int i = 0; i <= s_played_top; i++)
        {
            final_selection[i] = flush_selection[i];
        }
    }

    // If we have a straight in our hand
    if (get_hand_type() == STRAIGHT || get_hand_type() == STRAIGHT_FLUSH ||
        get_hand_type() == ROYAL_FLUSH)
    {
        bool straight_selection[MAX_HAND_SIZE] = {false};
        find_straight_in_played_cards(s_played_hand, s_played_top, min_len, straight_selection);
        // Add the results into the final selection
        for (int i = 0; i <= s_played_top; i++)
        {
            final_selection[i] = final_selection[i] || straight_selection[i];
        }
        // If Four Fingers is active, pairs can happen in a valid straight
        // If Four Fingers is not active, pairs are impossible so this will not affect things
        select_paired_cards_in_hand(s_played_hand, s_played_top, final_selection);
    }

    // Finally, set mark the cards as selected based final_selection
    for (int i = 0; i <= s_played_top; i++)
    {
        if (final_selection[i])
        {
            card_object_set_selected(s_played_hand[i], true);
        }
    }
}

static inline void select_all_five_cards_in_played_hand(void)
{
    for (int i = 0; i <= s_played_top; i++)
    {
        card_object_set_selected(s_played_hand[i], true);
    }
}

static inline void select_four_of_a_kind_cards_in_played_hand(void)
{
    int played_size = get_played_size();

    // find four cards with the same rank
    // If there are 5 cards selected we just need to find the one card that doesn't match, and
    // select the others
    if (played_size >= 5)
    {
        int unmatched_index = -1;

        for (int i = 0; i <= played_size; i++)
        {
            if (s_played_hand[i]->card->rank != s_played_hand[(i + 1) % played_size]->card->rank &&
                s_played_hand[i]->card->rank != s_played_hand[(i + 2) % played_size]->card->rank)
            {
                unmatched_index = i;
                break;
            }
        }

        for (int i = 0; i <= played_size; i++)
        {
            if (i != unmatched_index)
            {
                card_object_set_selected(s_played_hand[i], true);
            }
        }
    }
    else // If there are only 4 cards selected we know they match
    {
        for (int i = 0; i <= played_size; i++)
        {
            card_object_set_selected(s_played_hand[i], true);
        }
    }
}

static inline void select_three_of_a_kind_cards_in_played_hand(void)
{
    // find three cards with the same rank
    for (int i = 0; i <= s_played_top - 1; i++)
    {
        for (int j = i + 1; j <= s_played_top; j++)
        {
            if (s_played_hand[i]->card->rank == s_played_hand[j]->card->rank)
            {
                card_object_set_selected(s_played_hand[i], true);
                card_object_set_selected(s_played_hand[j], true);

                for (int k = j + 1; k <= s_played_top; k++)
                {
                    if (s_played_hand[i]->card->rank == s_played_hand[k]->card->rank &&
                        !card_object_is_selected(s_played_hand[k]))
                    {
                        card_object_set_selected(s_played_hand[k], true);
                        break;
                    }
                }

                break;
            }
        }

        if (card_object_is_selected(s_played_hand[i]))
            break;
    }
}

static inline void select_two_pair_cards_in_played_hand(void)
{
    // find two pairs of cards with the same rank
    int i;

    for (i = 0; i <= s_played_top - 1; i++)
    {
        for (int j = i + 1; j <= s_played_top; j++)
        {
            if (s_played_hand[i]->card->rank == s_played_hand[j]->card->rank)
            {
                card_object_set_selected(s_played_hand[i], true);
                card_object_set_selected(s_played_hand[j], true);

                break;
            }
        }

        if (card_object_is_selected(s_played_hand[i]))
            break;
    }

    for (; i <= s_played_top - 1; i++) // Find second pair
    {
        for (int j = i + 1; j <= s_played_top; j++)
        {
            if (s_played_hand[i]->card->rank == s_played_hand[j]->card->rank &&
                !card_object_is_selected(s_played_hand[i]) &&
                !card_object_is_selected(s_played_hand[j]))
            {
                card_object_set_selected(s_played_hand[i], true);
                card_object_set_selected(s_played_hand[j], true);
                break;
            }
        }
    }
}

static inline void select_pair_cards_in_played_hand(void)
{
    // find two cards with the same rank
    for (int i = 0; i <= s_played_top - 1; i++)
    {
        for (int j = i + 1; j <= s_played_top; j++)
        {
            if (s_played_hand[i]->card->rank == s_played_hand[j]->card->rank)
            {
                card_object_set_selected(s_played_hand[i], true);
                card_object_set_selected(s_played_hand[j], true);
                break;
            }
        }

        if (card_object_is_selected(s_played_hand[i]))
            break;
    }
}

static inline void select_highcard_cards_in_played_hand(void)
{
    // find the card with the highest rank in the hand
    int highest_rank_index = 0;

    for (int i = 0; i <= s_played_top; i++)
    {
        if (s_played_hand[i]->card->rank > s_played_hand[highest_rank_index]->card->rank)
        {
            highest_rank_index = i;
        }
    }

    card_object_set_selected(s_played_hand[highest_rank_index], true);
}

/**
 * @brief Determines if the round is over, be it because we lost or won the round.
 *
 * @return true if the round is over, false if we can still play.
 */
static inline bool round_is_over(void)
{
    return g_game_vars.hands == 0 ||
           g_game_vars.score >= blind_get_requirement(g_game_vars.current_blind, g_game_vars.ante);
}

static inline void round_process_input_and_state(void)
{
    if (get_hand_state() == HAND_TAGS)
    {
        // We're checking for scoring Tags in a general way here, but only the Juggler can
        // really apply on round start
        if (skip_tag_process_get_proc_stage() == SKIP_TAG_PROCESS_STAGE_END)
        {
            set_hand_state(HAND_DRAW);
            g_game_vars.timer = TM_ZERO;
        }
    }
    else if (get_hand_state() == HAND_SELECT)
    {
        round_process_hand_select_input();
    }
    else if (play_state == PLAY_ENDING)
    {
        if (g_game_vars.mult > 0)
        {
            // protect against score overflow
            s_temp_score = u32_protected_mult(g_game_vars.chips, g_game_vars.mult);
            s_lerped_temp_score = int2fx(s_temp_score);
            s_lerped_score = int2fx(g_game_vars.score);

            if (s_temp_score > g_game_vars.best_hand_score)
                g_game_vars.best_hand_score = s_temp_score;

            display_temp_score(s_temp_score);

            g_game_vars.chips = 0;
            g_game_vars.mult = 0;
            display_mult();
            display_chips();

            static const int SCORE_CALC_SFX_PITCH_SHIFT = -102; // -10% OF MM_BASE_PITCH_RATE
            static const int SCORE_CALC_SFX_VOLUME = 204;       // 80% MM_SFX_FULL_VOLUME

            // The chips calculation SFX is the same as button
            play_sfx(
                SFX_BUTTON,
                MM_BASE_PITCH_RATE + SCORE_CALC_SFX_PITCH_SHIFT,
                SCORE_CALC_SFX_VOLUME
            );
        }
    }
    else if (play_state == PLAY_ENDED && g_game_vars.timer % FRAMES(TM_SCORE_LERP_INTERVAL) == 0)
    {
        /* Using fixed point in case the score is lower than NUM_SCORE_LERP_STEPS and then
         * then the division rounds it down to 0 and it's never added to the total.
         * The operation is equivalent to
         * fxdiv(int2fx(temp_score * g_game_vars.game_speed), int2fx(NUM_SCORE_LERP_STEPS))
         */
        s_lerped_temp_score -= int2fx(s_temp_score * g_game_vars.game_speed) / NUM_SCORE_LERP_STEPS;
        s_lerped_score += int2fx(s_temp_score * g_game_vars.game_speed) / NUM_SCORE_LERP_STEPS;

        if (s_lerped_temp_score > 0)
        {
            // Set the score display first because it's more important
            // in case there isn't enough time within the frame to display both
            display_score(fx2uint(s_lerped_score));
            display_temp_score(fx2uint(s_lerped_temp_score));
        }
        else
        {
            g_game_vars.score = u32_protected_add(g_game_vars.score, s_temp_score);
            s_temp_score = 0;
            s_lerped_temp_score = 0;
            s_lerped_score = 0;

            erase_temp_score();
            display_score(g_game_vars.score);
        }
    }
}

/**
 * @brief Draw the next card at the top of the Deck and play a little Sprite animation to position
 *         it in our hand.
 */
static inline void card_draw(void)
{
    if (get_deck_top() < 0 || get_hand_top() >= g_game_vars.hand_size - 1 ||
        get_hand_top() >= MAX_HAND_SIZE - 1)
        return;

    Card* card = deck_pop();
    CardObject* card_object = card_object_new(card);

    if (card_object == NULL)
    {
        MGBA_FUNC_ERROR("Failed to create card_object for drawn card");
        deck_push(card); // Get back in there
        return;
    }

    const FIXED deck_x = int2fx(CARD_DRAW_POS.x);
    const FIXED deck_y = int2fx(CARD_DRAW_POS.y);

    card_object->x = deck_x;
    card_object->y = deck_y;

    set_hand_top(get_hand_top() + 1);
    get_hand_array()[get_hand_top()] = card_object;

    card_object_set_sprite(card_object, get_hand_top());

    // Sort the hand after drawing a card
    sort_cards();

    play_draw_sfx(s_cards_drawn);
}

static inline void round_process_card_draw(void)
{
    if (get_hand_state() == HAND_DRAW && s_cards_drawn < g_game_vars.hand_size)
    {
        if (g_game_vars.timer % FRAMES(10) == 0) // Draw a card every 10 frames
        {
            s_cards_drawn++;
            card_draw();
        }
    }
    else if (get_hand_state() == HAND_DRAW)
    {
        set_hand_state(HAND_SELECT); // Change the hand state to select after drawing all the cards
        s_cards_drawn = 0;
        g_game_vars.timer = TM_ZERO;
    }
}

static inline enum GameState check_game_over_state(void)
{
    if (g_game_vars.score >= blind_get_requirement(g_game_vars.current_blind, g_game_vars.ante))
    {
        if (g_game_vars.current_blind > BLIND_TYPE_BIG && g_game_vars.ante >= MAX_ANTE)
            return GAME_STATE_WIN;
    }
    else if (g_game_vars.hands == 0)
        return GAME_STATE_LOSE;

    return GAME_STATE_UNDEFINED;
}

static inline void round_undiscard_loop(void)
{
    // Discarded cards loop (mainly for shuffling)
    if (hand_nb_held_cards() == 0 && get_hand_state() == HAND_SHUFFLING && s_discard_top >= -1 &&
        g_game_vars.timer > FRAMES(10))
    {
        // Bybass card shuffling if the game is over (be it win or lose)
        enum GameState game_over_state = check_game_over_state();
        if (game_over_state != GAME_STATE_UNDEFINED)
        {
            Card* discarded_card = NULL;
            while ((discarded_card = discard_pop()))
                deck_push(discarded_card);
            game_change_state(game_over_state);
            return;
        }

        // Change the background to the round end background. This is how it works in Balatro, so
        // I'm doing it this way too.
        change_background(BG_ROUND_END, false);

        // We take each discarded card and put it back into the deck with a short animation
        static CardObject* undiscarded_card_object = NULL;
        if (s_discard_top >= 0 && undiscarded_card_object == NULL)
        {
            start_undiscarded_card_animation(&undiscarded_card_object);
        }
        else if (undiscarded_card_object->y >= undiscarded_card_object->ty)
        {
            finish_undiscarded_card_animation(&undiscarded_card_object);
        }

        // If there are no more discarded cards, stop shuffling
        // After HAND_SHUFFLING the round is over
        if (s_discard_top == -1 && undiscarded_card_object == NULL)
        {
            if (g_game_vars.current_blind > BLIND_TYPE_BIG)
            {
                set_blind_beaten(g_game_vars.next_boss_blind, true);
                g_game_vars.ante++;
                display_ante();
            }

            game_change_state(GAME_STATE_ROUND_END);
        }
    }
}

// @p undiscarded_card_object needs to be a pointer to pointer so destroy works properly
static inline void start_undiscarded_card_animation(CardObject** undiscarded_card_object)
{
    Card* undiscarded_card = discard_pop();
    *undiscarded_card_object = card_object_new(undiscarded_card);
    if (*undiscarded_card_object == NULL)
    {
        MGBA_FUNC_ERROR("Failed to create CardObject for undiscarded card");
        deck_push(undiscarded_card);
        return;
    }

    // Set the sprite for the discarded card object. Reuse Id 0 to save a sprite
    card_object_set_sprite_face_down(*undiscarded_card_object, g_game_vars.deck, 0);
    if ((*undiscarded_card_object)->sprite == NULL)
    {
        MGBA_FUNC_ERROR("Failed to set sprite for undiscarded card");
        card_object_destroy(undiscarded_card_object);

        // Skip the animation and push directly into the deck.
        deck_push(undiscarded_card);
        return;
    }

    sprite_object_reset_transform((SpriteObject*)*undiscarded_card_object);

    (*undiscarded_card_object)->tx = int2fx(204);
    (*undiscarded_card_object)->ty = int2fx(112);
    (*undiscarded_card_object)->x = int2fx(240);
    (*undiscarded_card_object)->y = int2fx(80);
}

// @p undiscarded_card_object needs to be a pointer to pointer so destroy works properly
static inline void finish_undiscarded_card_animation(CardObject** undiscarded_card_object)
{
    GBAL_RETURN_IF_NULL(undiscarded_card_object, RET_NONE);
    GBAL_RETURN_IF_NULL(*undiscarded_card_object, RET_NONE);
    deck_push((*undiscarded_card_object)->card);
    card_object_destroy(undiscarded_card_object);

    // TODO: Pitch should be dynamic by how many cards were undiscarded
    play_sfx(SFX_CARD_DRAW, MM_BASE_PITCH_RATE + PITCH_STEP_UNDISCARD_SFX, SFX_DEFAULT_VOLUME);
}

static inline void select_cards_in_played_hand(void)
{
    switch (get_hand_type()) // select the cards that apply to the hand type
    {
        case NONE:
            break;
        case HIGH_CARD:
            select_highcard_cards_in_played_hand();
            break;
        case PAIR:
            select_pair_cards_in_played_hand();
            break;
        case TWO_PAIR:
            select_two_pair_cards_in_played_hand();
            break;
        case THREE_OF_A_KIND:
            select_three_of_a_kind_cards_in_played_hand();
            break;
        case FOUR_OF_A_KIND:
            select_four_of_a_kind_cards_in_played_hand();
            break;
        case STRAIGHT:
            /* FALL THROUGH */
        case FLUSH:
            /* FALL THROUGH */
        case STRAIGHT_FLUSH:
            /* FALL THROUGH */
        case ROYAL_FLUSH:
            select_flush_and_straight_cards_in_played_hand();
            break;
        case FULL_HOUSE:
            /* FALL THROUGH */
        case FIVE_OF_A_KIND:
            /* FALL THROUGH */
        case FLUSH_HOUSE:
            /* FALL THROUGH */
        case FLUSH_FIVE: // Select all played cards in the hand
            select_all_five_cards_in_played_hand();
            break;
    }
}

static inline void cards_in_hand_update_loop(void)
{
    int selected_card_idx = hand_sel_idx_to_card_idx(game_round_selection_grid.selection.x);

    // TODO: Break this function up into smaller ones, Gods be good
    // Start from the end of the hand and work backwards because that's how Balatro does it
    CardObject** hand = get_hand_array();

    for (int i = get_hand_top(); i >= 0; i--)
    {
        if (hand[i] != NULL)
        {
            FIXED hand_x = int2fx(HAND_START_POS.x);
            FIXED hand_y = int2fx(HAND_START_POS.y);

            switch (get_hand_state())
            {
                case HAND_TAGS:
                    // Nothing to do here
                    break;
                case HAND_DRAW:
                    hand_x = hand_x + (int2fx(i) - int2fx(get_hand_top()) / 2) *
                                          -HAND_SPACING_LUT[get_hand_top()];
                    break;
                case HAND_SELECT:
                    bool is_focused =
                        (i == selected_card_idx &&
                         game_round_selection_grid.selection.y == GAME_PLAYING_HAND_SEL_Y);

                    if (is_focused && !card_object_is_selected(hand[i]))
                    {
                        hand_y -= int2fx(CARD_FOCUSED_UNSEL_Y);
                    }
                    else if (!is_focused && card_object_is_selected(hand[i]))
                    {
                        hand_y -= int2fx(CARD_UNFOCUSED_SEL_Y);
                    }
                    else if (is_focused && card_object_is_selected(hand[i]))
                    {
                        hand_y -= int2fx(CARD_FOCUSED_SEL_Y);
                    }
                    if (i != selected_card_idx && hand[i]->y > hand_y)
                    {
                        hand[i]->y = hand_y;
                        // Set target y to match y. Ensures target is updated even when vy becomes
                        // 0, preventing immediate snap back.
                        hand[i]->ty = hand_y;
                        hand[i]->vy = 0;
                    }

                    hand_x = hand_x + (int2fx(i) - int2fx(get_hand_top()) / 2) *
                                          -HAND_SPACING_LUT[get_hand_top()]; // TODO: Change this
                                                                             // later to reference a
                                                                             // 2D LUT of positions
                    break;
                case HAND_SHUFFLING:
                    /* FALL THROUGH */
                case HAND_DISCARD: // TODO: Add sound
                    bool break_loop;
                    card_in_hand_loop_handle_discard_and_shuffling(
                        i,
                        &hand_x,
                        &hand_y,
                        &break_loop
                    );
                    if (break_loop)
                        break;

                    break;
                case HAND_PLAY:
                    hand_x = hand_x + (int2fx(i) - int2fx(get_hand_top()) / 2) *
                                          -HAND_SPACING_LUT[get_hand_top()];
                    hand_y += int2fx(24);

                    if (card_object_is_selected(hand[i]) && s_discarded_card == false &&
                        g_game_vars.timer % FRAMES(10) == 0)
                    {
                        card_object_set_selected(hand[i], false);
                        played_push(hand[i]);
                        sprite_destroy(&hand[i]->sprite);
                        hand[i] = NULL;
                        shift_all_null_cards_to_end();

                        play_draw_sfx(s_cards_played);

                        set_hand_top(get_hand_top() - 1);
                        hand_set_nb_selected_cards(hand_get_nb_selected_cards() - 1);
                        s_cards_played++;

                        s_discarded_card = true;
                    }

                    if (i == 0 && s_discarded_card == false && g_game_vars.timer % FRAMES(10) == 0)
                    {
                        set_hand_state(HAND_PLAYING);
                        s_cards_played = 0;
                        hand_set_nb_selected_cards(0);
                        g_game_vars.timer = TM_ZERO;
                        s_scored_card_index = get_played_size();

                        select_cards_in_played_hand();
                    }

                    break;
                case HAND_PLAYING:
                    // Don't need to do anything here, just wait for the player to select cards
                    hand_x = hand_x + (int2fx(i) - int2fx(get_hand_top()) / 2) *
                                          -HAND_SPACING_LUT[get_hand_top()];
                    hand_y += int2fx(24);
                    break;
            }

            hand[i]->tx = hand_x;
            hand[i]->ty = hand_y;
        }
    }
}

static inline void round_ui_text_update(void)
{
    static int s_last_hand_size = UNDEFINED;
    static int s_last_hand_max_size = UNDEFINED;
    static int s_last_deck_size = UNDEFINED;

    if (g_game_vars.timer == 1 || s_force_ui_text_redraw ||
        s_last_hand_size != hand_nb_held_cards() ||
        s_last_hand_max_size != g_game_vars.hand_size || s_last_deck_size != deck_get_size())
    {
        s_force_ui_text_redraw = false;
        // TODO: Clean this code up a bit
        // Print hand size/max size at correct height depending on background state
        switch (get_current_background())
        {
            case BG_CARD_SELECTING:
                tte_printf(
                    "#{P:%d,%d; cx:0x%X000}%2d/%-2ld",
                    HAND_SIZE_RECT_SELECT.left,
                    HAND_SIZE_RECT_SELECT.top,
                    TTE_WHITE_PB,
                    hand_nb_held_cards(),
                    g_game_vars.hand_size
                );
                break;

            case BG_CARD_PLAYING:
                tte_printf(
                    "#{P:%d,%d; cx:0x%X000}%2d/%-2ld",
                    HAND_SIZE_RECT_PLAYING.left,
                    HAND_SIZE_RECT_PLAYING.top,
                    TTE_WHITE_PB,
                    hand_nb_held_cards(),
                    g_game_vars.hand_size
                );
                break;

            default:
                break;
        }

        // Deck size/max size
        display_deck_size_max();

        s_last_hand_size = hand_nb_held_cards();
        s_last_hand_max_size = g_game_vars.hand_size;
        s_last_deck_size = deck_get_size();
    }
}

void toggle_flaming_score(void)
{
    u32 curr_score = u32_protected_mult(g_game_vars.chips, g_game_vars.mult);
    u32 required_score = blind_get_requirement(g_game_vars.current_blind, g_game_vars.ante);
    if (curr_score >= required_score && !s_score_flames_active)
    {
        // start flaming score
        s_score_flames_active = true;
        return;
    }
    if (curr_score < required_score && s_score_flames_active)
    {
        // stop flaming score and clear rect
        s_score_flames_active = false;

        Rect reset_rect = SCORE_FLAME_RESET;
        main_bg_se_copy_rect(reset_rect, SCORE_FLAME_CHIPS_POS);
        reset_rect.left += SCORE_FLAME_FRAME_WIDTH;
        reset_rect.right += SCORE_FLAME_FRAME_WIDTH;
        main_bg_se_copy_rect(reset_rect, SCORE_FLAME_MULT_POS);
    }
}

static inline void round_process_flaming_score(void)
{
    static u8 flame_score_frame = 0;

    if (s_score_flames_active)
    {
        if (g_game_vars.timer % SCORE_FLAMES_ANIM_FREQ == 0)
        {
            Rect frame_rect = SCORE_FLAME_FRAMES_START;
            flame_score_frame = (flame_score_frame + 1) % NUM_SCORE_FLAMES_FRAMES;

            // chips flame (blue)
            frame_rect.top += flame_score_frame;
            frame_rect.bottom += flame_score_frame;
            main_bg_se_copy_rect(frame_rect, SCORE_FLAME_CHIPS_POS);

            // mult flame (red)
            frame_rect.left += SCORE_FLAME_FRAME_WIDTH;
            frame_rect.right += SCORE_FLAME_FRAME_WIDTH;
            main_bg_se_copy_rect(frame_rect, SCORE_FLAME_MULT_POS);
        }
    }
}

/*******************************************************************************
 * CARD/JOKER SCORING LOGIC
 ******************************************************************************/

static void joker_scoring_increment_text_cursor(int* cursor_pos_x)
{
    GBAL_RETURN_IF_NULL(cursor_pos_x, RET_NONE);

    // + 1 For space
    const int joker_score_display_offset_px = (MAX_CARD_SCORE_STR_LEN + 1) * TTE_CHAR_SIZE;
    *cursor_pos_x += joker_score_display_offset_px;
}

// This scores the joker and returns true if it was scored successfully
// card_object = NULL means the joker_event does not concern a particular Card, i.e. Independend or
// On_Blind_Selected as opposed to events that concern a particular card, i.e. On_Card_Scored or
// On_Card_Held
static bool joker_object_score(
    JokerObject* joker_object,
    CardObject* card_object,
    enum JokerEvent joker_event
)
{
    GBAL_RETURN_IF_NULL(joker_object, false);

    JokerEffect* joker_effect = NULL;
    u32 effect_flags_ret =
        joker_get_score_effect(joker_object->joker, card_object->card, joker_event, &joker_effect);

    if (effect_flags_ret == JOKER_EFFECT_FLAG_NONE)
    {
        return false;
    }

    if (effect_flags_ret & JOKER_EFFECT_FLAG_RETRIGGER)
    {
        set_retrigger(joker_effect->retrigger);
    }

    int cursorPosX = TILE_SIZE; // Offset of one tile to better center the text on the card
    int cursorPosY = 0;
    if (joker_event == JOKER_EVENT_ON_CARD_HELD)
    {
        // display the text on top of the card instead of below the Joker for Held Cards effects
        // scored_card cannot be NULL here because of the joker event
        cursorPosX += fx2int(card_object->x);
        cursorPosY = HELD_CARD_SCORE_TEXT_Y;
    }
    else
    {
        cursorPosX += fx2int(joker_object->x);
        cursorPosY = JOKER_SCORE_TEXT_Y;
    }

    mm_word sfx_id;
    if (effect_flags_ret & JOKER_EFFECT_FLAG_CHIPS)
    {
        g_game_vars.chips = u32_protected_add(g_game_vars.chips, joker_effect->chips);
        tte_printf(
            "#{P:%d,%d; cx:0x%X000;}+%lu",
            cursorPosX,
            cursorPosY,
            TTE_BLUE_PB,
            joker_effect->chips
        );
        joker_scoring_increment_text_cursor(&cursorPosX);
        sfx_id = SFX_CHIPS_GENERIC; // The joker chips effect is "generic"
    }
    if (effect_flags_ret & JOKER_EFFECT_FLAG_MULT)
    {
        g_game_vars.mult = u32_protected_add(g_game_vars.mult, joker_effect->mult);
        tte_printf(
            "#{P:%d,%d; cx:0x%X000;}+%lu",
            cursorPosX,
            cursorPosY,
            TTE_RED_PB,
            joker_effect->mult
        );
        joker_scoring_increment_text_cursor(&cursorPosX);
        sfx_id = SFX_MULT;
    }
    // if xmult is zero, DO NOT multiply by it
    if (effect_flags_ret & JOKER_EFFECT_FLAG_XMULT && joker_effect->xmult > 0)
    {
        g_game_vars.mult = u32_protected_mult(g_game_vars.mult, joker_effect->xmult);
        tte_printf(
            "#{P:%d,%d; cx:0x%X000;}X%lu",
            cursorPosX,
            cursorPosY,
            TTE_RED_PB,
            joker_effect->xmult
        );
        joker_scoring_increment_text_cursor(&cursorPosX);
        sfx_id = SFX_XMULT;
    }
    if (effect_flags_ret & JOKER_EFFECT_FLAG_MONEY)
    {
        g_game_vars.money += joker_effect->money;
        tte_printf(
            "#{P:%d,%d; cx:0x%X000;}%d$",
            cursorPosX,
            cursorPosY,
            TTE_YELLOW_PB,
            joker_effect->money
        );
        joker_scoring_increment_text_cursor(&cursorPosX);
        // TODO: play_sfx(COIN3_ACCUM)...
    }
    // custom message for Jokers (including retriggers where Jokers will say "Again!")
    // joker_effect->message will have been set if the Joker had anything custom to say
    if (effect_flags_ret & JOKER_EFFECT_FLAG_MESSAGE)
    {
        tte_printf(
            "#{P:%d,%d; cx:0x%X000;}%s",
            cursorPosX,
            cursorPosY,
            TTE_WHITE_PB,
            joker_effect->message
        );
    }
    // this will start the Joker expire animation
    if (effect_flags_ret & JOKER_EFFECT_FLAG_EXPIRE && joker_effect->expire)
    {
        joker_object_shake(joker_object, UNDEFINED);
        list_push_back(get_expired_jokers_list(), joker_object);
    }

    // Update displays
    display_chips();
    display_mult();
    display_money();

    joker_object_shake(joker_object, sfx_id);

    return true;
}

/**
 * @brief Iterate over the Jokers List until we encounter one that scores for the specified event.
 *
 * @param starting_joker_itr iterator for the owned Jokers List
 * @param card_object card currently scored, can be NULL for some joker_event
 * @param joker_event the event we are scoring the Jokers for
 *
 * @return true if a scoring Joker was encountered, false if not
 * @sa JokerEvent
 */
static bool check_and_score_joker_for_event(
    ListItr* starting_joker_itr,
    CardObject* card_object,
    enum JokerEvent joker_event
)
{
    JokerObject* joker;

    while ((joker = list_itr_next(starting_joker_itr)))
    {
        if (joker_object_score(joker, card_object, joker_event))
        {
            return true;
        }
    }
    return false;
}

static inline void play_starting_played_cards_update(int played_idx)
{
    // Protect against out of bounds read in `s_played_hand` array
    bool card_selected =
        (s_played_top < s_scored_card_index)
            ? false
            : card_object_is_selected(s_played_hand[s_played_top - s_scored_card_index]);

    if (played_idx == s_played_top && (g_game_vars.timer % FRAMES(10) == 0 || !card_selected) &&
        g_game_vars.timer > FRAMES(40))
    {
        s_scored_card_index--;

        if (s_scored_card_index == 0)
        {
            s_joker_scored_itr = list_itr_create(get_jokers_list());
            g_game_vars.timer = TM_ZERO;
            play_state = PLAY_BEFORE_SCORING;
        }
    }

    s_played_hand[played_idx]->tx =
        int2fx(HAND_PLAY_POS.x) +
        (int2fx(s_played_top - played_idx) - int2fx(s_played_top) / 2) * -27;
    s_played_hand[played_idx]->ty = int2fx(HAND_PLAY_POS.y);

    card_selected = card_object_is_selected(s_played_hand[played_idx]);
    if (card_selected && s_played_top - played_idx >= s_scored_card_index)
    {
        s_played_hand[played_idx]->ty -= int2fx(10);
    }
}

/**
 * @brief Returns true if the Jokers scoring loop has returned early for event
 *         JOKER_EVENT_ON_HAND_PLAYED.
 *
 * @return bool
 * @sa check_and_score_joker_for_event
 */
static inline bool play_before_scoring_cards_update(void)
{
    // Activate Jokers with an effect just before the hand is scored
    if (check_and_score_joker_for_event(&s_joker_scored_itr, NULL, JOKER_EVENT_ON_HAND_PLAYED))
    {
        return true;
    }

    play_state = PLAY_SCORING_CARDS;
    return false;
}

/**
 * @brief Score all played cards in order, then Jokers after each one.
 *
 * @return true if the Cards scoring loop has returned early.
 */
static inline bool play_scoring_cards_update(void)
{
    if (g_game_vars.timer % FRAMES(30) == 0 && g_game_vars.timer > FRAMES(40))
    {
        // We are about to score played Cards.
        // Start from the current card index
        // and seek the next scoring card
        while (s_scored_card_index <= s_played_top &&
               !card_object_is_selected(s_played_hand[s_scored_card_index]))
        {
            s_scored_card_index++;
        }

        // go to the next state if there are no cards left to score
        if (s_scored_card_index > s_played_top)
        {
            // reuse these variables for held cards
            s_joker_scored_itr = list_itr_create(get_jokers_list());
            s_scored_card_index = get_hand_top();

            play_state = PLAY_SCORING_HELD_CARDS;

            return false;
        }

        tte_erase_rect_wrapper(PLAYED_CARDS_SCORES_RECT);

        CardObject* scored_card_object = s_played_hand[s_scored_card_index];

        if (card_object_is_selected(scored_card_object))
        {
            // Offset of 1 tile to keep the text on the card
            tte_set_pos(fx2int(scored_card_object->x) + TILE_SIZE, SCORED_CARD_TEXT_Y);

            // Set text color to blue from background memory
            tte_set_special(TTE_BLUE_PB * TTE_SPECIAL_PB_MULT_OFFSET);

            u8 card_value = card_get_value(scored_card_object->card);

            // Write the score to a character buffer variable
            char score_buffer[INT_MAX_DIGITS + 2]; // for '+' and null terminator
            snprintf(score_buffer, sizeof(score_buffer), "+%hhu", card_value);
            tte_write(score_buffer);

            sprite_object_shake((SpriteObject*)scored_card_object, SFX_CHIPS_CARD);

            // Relocated card scoring logic here
            g_game_vars.chips = u32_protected_add(g_game_vars.chips, card_value);
            display_chips();

            // Allow Joker scoring
            s_joker_scored_itr = list_itr_create(get_jokers_list());
            s_joker_card_scored_end_itr = list_itr_create(get_jokers_list());
        }

        play_state = PLAY_SCORING_CARD_JOKERS;
        return true;
    }

    return false;
}

/**
 * @brief Activate Jokers for event JOKER_EVENT_ON_CARD_SCORED_END for the previous scored card, if
 *         any.
 *
 * @return true if the Joker scoring loop has returned early
 * @sa check_and_score_joker_for_event
 */
static inline bool play_scoring_card_jokers_update(void)
{
    if (g_game_vars.timer % FRAMES(30) == 0 && g_game_vars.timer > FRAMES(40))
    {
        tte_erase_rect_wrapper(PLAYED_CARDS_SCORES_RECT);

        // since we sought the next scoring card index in the previous state,
        // scored_card_index is guaranteed to be a scoring card
        if (check_and_score_joker_for_event(
                &s_joker_scored_itr,
                s_played_hand[s_scored_card_index],
                JOKER_EVENT_ON_CARD_SCORED
            ))
        {
            return true;
        }

        // Trigger all Jokers that have an effect when a card finishes scoring
        // (e.g. retriggers) after activating all the other scored_card Jokers normally
        if (check_and_score_joker_for_event(
                &s_joker_card_scored_end_itr,
                s_played_hand[s_scored_card_index],
                JOKER_EVENT_ON_CARD_SCORED_END
            ))
        {
            // If we just scored a retrigger, return early and go back to the
            // previous state score the same card again without incrementing
            // scored_card_index to score the current card again
            if (s_retrigger)
            {
                s_retrigger = false;
                play_state = PLAY_SCORING_CARDS;
            }
            return true;
        }

        // increment index to start seeking the next scoring card from the next card
        s_scored_card_index++;
        play_state = PLAY_SCORING_CARDS;
    }

    return false;
}

/**
 * @brief Activate Jokers for event JOKER_EVENT_ON_CARD_HELD for the previous scored card, if any.
 *
 * @return true if the Joker scoring loop has returned early
 * @sa check_and_score_joker_for_event
 */
static inline bool play_scoring_held_cards_update(int played_idx)
{
    if (played_idx == 0 && (g_game_vars.timer % FRAMES(30) == 0) && g_game_vars.timer > FRAMES(40))
    {
        tte_erase_rect_wrapper(HELD_CARDS_SCORES_RECT);

        CardObject** hand = get_hand_array();

        // Go through all held cards and see if they activate Jokers
        for (; s_scored_card_index >= 0; s_scored_card_index--)
        {
            if (check_and_score_joker_for_event(
                    &s_joker_scored_itr,
                    hand[s_scored_card_index],
                    JOKER_EVENT_ON_CARD_HELD
                ))
            {
                sprite_object_shake((SpriteObject*)hand[s_scored_card_index], SFX_CARD_SELECT);
                return true;
            }
            s_joker_scored_itr = list_itr_create(get_jokers_list());
        }

        s_scored_card_index = 0;
        s_joker_round_end_itr = list_itr_create(get_jokers_list());
        play_state = PLAY_SCORING_INDEPENDENT_JOKERS;
    }

    return false;
}

/**
 * @brief Score Jokers normally for event JOKER_EVENT_INDEPENDENT.
 *
 * @return true if the Joker scoring loop has returned early
 * @sa check_and_score_joker_for_event
 */
static inline bool play_scoring_independent_jokers_update(int played_idx)
{
    if (played_idx == 0 && (g_game_vars.timer % FRAMES(30) == 0) && g_game_vars.timer > FRAMES(40))
    {

        tte_erase_rect_wrapper(PLAYED_CARDS_SCORES_RECT);

        if (check_and_score_joker_for_event(&s_joker_scored_itr, NULL, JOKER_EVENT_INDEPENDENT))
        {
            return true;
        }

        // Reset the scored card index to past the top of the played stack
        s_scored_card_index = get_played_size();

        play_state = PLAY_SCORING_HAND_SCORED_END;
    }

    return false;
}

/**
 * @brief Trigger all Jokers for event JOKER_EVENT_ON_HAND_SCORED_END once they are done scoring.
 *
 * @return true if the Joker scoring loop has returned early
 * @sa check_and_score_joker_for_event
 */
static inline bool play_scoring_hand_scored_end_update(int played_idx)
{
    if (played_idx == 0 && (g_game_vars.timer % FRAMES(30) == 0) && g_game_vars.timer > FRAMES(40))
    {

        tte_erase_rect_wrapper(PLAYED_CARDS_SCORES_RECT);

        bool scored = check_and_score_joker_for_event(
            &s_joker_round_end_itr,
            NULL,
            JOKER_EVENT_ON_HAND_SCORED_END
        );

        if (scored)
        {
            return true;
        }

        g_game_vars.timer = TM_ZERO;
        play_state = PLAY_ENDING;
    }

    return false;
}

/**
 * @brief This is the reverse of PLAY_STARTING. The cards get reset back to their neutral position
 *         sequentially.
 *
 * @param played_idx index of the card currently considered
 */
static inline void play_ending_played_cards_update(int played_idx)
{
    // Same protection against out of bounds access as `play_starting_played_cards_update`
    bool card_selected =
        (s_played_top < s_scored_card_index)
            ? false
            : card_object_is_selected(s_played_hand[s_played_top - s_scored_card_index]);

    if (played_idx == s_played_top && (g_game_vars.timer % FRAMES(10) == 0 || !card_selected) &&
        g_game_vars.timer > FRAMES(40))
    {
        s_scored_card_index--;

        /* SFX_CHIPS_ACCUM has been pitch shifted to perserve high frequencies in downsampling.
         * Now it needs to be pitch shifted back to the original frequency.
         */
        int static const CHIPS_ACCUM_SFX_PITCH_RATIO = 2;

        if (s_scored_card_index == 0)
        {
            play_sfx(
                SFX_CHIPS_ACCUM,
                CHIPS_ACCUM_SFX_PITCH_RATIO * MM_BASE_PITCH_RATE,
                SFX_DEFAULT_VOLUME
            );
            g_game_vars.timer = TM_ZERO;
            play_state = PLAY_ENDED;
        }
    }

    if (card_object_is_selected(s_played_hand[played_idx]) &&
        s_played_top - played_idx >= s_scored_card_index)
    {
        s_played_hand[played_idx]->ty = int2fx(HAND_PLAY_POS.y);
    }
}

/**
 * @brief Returns true if the card at index played_idx has been discarded. Basically a copy of
 *         HAND_DISCARD.
 *
 * @param played_idx the index of the played card being considered.
 *
 * @return bool
 */
static bool play_ended_played_cards_update(int played_idx)
{
    if (!s_discarded_card && g_game_vars.timer > FRAMES(40))
    {
        // play the sound only once per card, when it is pushed off-screen to the right
        if (!s_sound_played)
        {
            play_discard_sfx(s_cards_discarded);
            s_sound_played = true;
        }

        // card has exited the screen, now discard it and set it to NULL
        if (s_played_hand[played_idx]->x >= int2fx(CARD_DISCARD_PNT.x))
        {
            discard_push(s_played_hand[played_idx]->card); // Push the card to the discard pile
            card_object_destroy(&s_played_hand[played_idx]);

            s_cards_discarded++;
            s_sound_played = false; // Allow for the sound for the next card to be played

            // we reached hand_top, all cards have been discarded
            if (played_idx == s_played_top)
            {
                if (round_is_over())
                {
                    set_hand_state(HAND_SHUFFLING);
                }
                else
                {
                    set_hand_state(HAND_DRAW);
                }

                play_state = PLAY_STARTING;
                s_cards_discarded = 0;
                hand_set_nb_selected_cards(0);
                s_played_top = -1; // Reset the played stack
                s_scored_card_index = 0;
                s_joker_scored_itr = list_itr_create(get_jokers_list());
                g_game_vars.timer = TM_ZERO;
            }

            return true; // return early to avoid accessing played[played_idx] == NULL
        }

        // put target X position off screen to the right
        s_played_hand[played_idx]->tx = int2fx(CARD_DISCARD_PNT.x);
        s_discarded_card = true;
    }

    return false;
}

static inline void played_cards_update_loop(void)
{
    // So this one is a bit fucking weird because I have to work kinda backwards for everything
    // because of the order of the pushed cards from the hand to the play stack (also crazy that the
    // company that published Balatro is called "Playstack" and this is a play stack, but I digress)
    for (int played_idx = 0; played_idx <= s_played_top; played_idx++)
    {
        if (s_played_hand[played_idx] == NULL)
        {
            continue;
        }

        if (sprite_object_get_sprite((SpriteObject*)s_played_hand[played_idx]) == NULL)
        {
            // Offset the index so played cards don't overlap with the hand
            // and for example get overwritten when it the hand is reordered
            card_object_set_sprite(s_played_hand[played_idx], MAX_HAND_SIZE + played_idx);
        }

        switch (play_state)
        {
            case PLAY_STARTING:

                play_starting_played_cards_update(played_idx);
                break;

            case PLAY_BEFORE_SCORING:

                if (play_before_scoring_cards_update())
                {
                    return;
                }
                break;

            case PLAY_SCORING_CARDS:

                if (play_scoring_cards_update())
                {
                    return;
                }
                break;

            case PLAY_SCORING_CARD_JOKERS:

                if (play_scoring_card_jokers_update())
                {
                    return;
                }
                break;

            case PLAY_SCORING_HELD_CARDS:

                if (play_scoring_held_cards_update(played_idx))
                {
                    return;
                }
                break;

            case PLAY_SCORING_INDEPENDENT_JOKERS:

                if (play_scoring_independent_jokers_update(played_idx))
                {
                    return;
                }
                break;

            case PLAY_SCORING_HAND_SCORED_END:

                if (play_scoring_hand_scored_end_update(played_idx))
                {
                    return;
                }
                break;

            case PLAY_ENDING:

                play_ending_played_cards_update(played_idx);
                break;

            case PLAY_ENDED:

                if (play_ended_played_cards_update(played_idx))
                {
                    // we continue here instead of returning for performance
                    // to instantly go to the next card to discard at played_idx+1,
                    // instead of  starting over from index 0 and going up
                    // to that card again
                    continue;
                }
                break;
        }

        s_played_hand[played_idx]->tscale = FIX_ONE;
    }
}

/*******************************************************************************
 * FOUND STATE FUNCTIONS
 ******************************************************************************/

void round_on_init(void)
{
    s_joker_scored_itr = list_itr_create(get_jokers_list());

    set_hand_state(HAND_TAGS);

    hand_set_nb_selected_cards(0);
    s_cards_drawn = 0;
    s_cards_discarded = 0;
    s_cards_played = 0;
    s_desc_item = NULL;
    s_desc_timer = 0;
    s_force_ui_text_redraw = false;

    sprite_destroy(&g_game_vars.playing_blind_token);
    g_game_vars.playing_blind_token = blind_token_new(
        g_game_vars.current_blind,
        CUR_BLIND_TOKEN_POS.x,
        CUR_BLIND_TOKEN_POS.y,
        PLAYING_BLIND_TOKEN_LAYER
    );

    if (g_game_vars.playing_blind_token == NULL)
    {
        MGBA_FUNC_ERROR("Failed to create round playing blind token");
    }

    sprite_destroy(&g_game_vars.round_end_blind_token);
    g_game_vars.round_end_blind_token =
        blind_token_new(g_game_vars.current_blind, 81, 86, ROUND_END_BLIND_TOKEN_LAYER);
    if (g_game_vars.round_end_blind_token == NULL)
    {
        MGBA_FUNC_ERROR("Failed to create round end blind token");
    }

    if (g_game_vars.round_end_blind_token != NULL)
    {
        // Hide the blind token sprite for now and display it at round end
        sprite_hide(g_game_vars.round_end_blind_token);
    }

    Rect blind_req_text_rect = BLIND_REQ_TEXT_RECT;
    u32 blind_requirement = blind_get_requirement(g_game_vars.current_blind, g_game_vars.ante);

    char blind_req_str_buff[UINT_MAX_DIGITS + 1];

    truncate_uint_to_suffixed_str(
        blind_requirement,
        rect_width(&BLIND_REQ_TEXT_RECT) / TTE_CHAR_SIZE,
        blind_req_str_buff
    );

    // Update text rect for right alignment AFTER shortening the number
    update_text_rect_to_right_align_str(&blind_req_text_rect, blind_req_str_buff, OVERFLOW_RIGHT);

    tte_printf(
        "#{P:%d,%d; cx:0x%X000}%s",
        blind_req_text_rect.left,
        blind_req_text_rect.top,
        TTE_RED_PB,
        blind_req_str_buff
    );
    tte_printf(
        "#{P:%d,%d; cx:0x%X000}$%d",
        BLIND_REWARD_RECT.left,
        BLIND_REWARD_RECT.top,
        TTE_YELLOW_PB,
        blind_get_reward(g_game_vars.current_blind)
    ); // Blind reward

    deck_shuffle(); // Shuffle the deck at the start of the round

    skip_tag_process_start(SKIP_TAG_EVENT_ON_ROUND_START);

    /* Note that since cards_in_hand_update_loop() handles card highlight there's no need
     * to call a selection changed callback to highlight the initial card, this wouldn't work
     * otherwise or for the buttons.
     */
    game_round_selection_grid.selection = GAME_PLAYING_INIT_SEL;
}

void round_on_update(void)
{
    if (s_desc_item != NULL)
    {
        round_show_item_desc_update();
        round_process_flaming_score();
        return;
    }

    // Background logic (thissss might be moved to the card'ssss logic later. I'm a sssssnake)
    if (get_hand_state() == HAND_TAGS || get_hand_state() == HAND_DRAW ||
        get_hand_state() == HAND_DISCARD || get_hand_state() == HAND_SELECT)
    {
        change_background(BG_CARD_SELECTING, false);
    }
    else if (get_hand_state() != HAND_SHUFFLING)
    {
        change_background(BG_CARD_PLAYING, false);
    }

    round_process_input_and_state();
    if (s_desc_item != NULL)
    {
        return;
    }

    // Card logic

    round_process_card_draw();

    round_undiscard_loop();

    s_discarded_card = false;

    cards_in_hand_update_loop();
    played_cards_update_loop();

    round_ui_text_update();

    // animate score flames if we exceed the score requirement
    round_process_flaming_score();
}