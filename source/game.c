#include "game.h"

#include "affine_background.h"
#include "affine_background_gfx.h"
#include "card.h"
#include "game/blind_select.h"
#include "game/game_over.h"
#include "game/main_menu.h"
#include "game/mods_menu.h"
#include "game/options_menu.h"
#include "game/round.h"
#include "game/round_end.h"
#include "game/run_setup.h"
#include "game/shop.h"
#include "game/splash_screen.h"
#include "game_variables.h"
#include "graphic_utils.h"
#include "hand.h"
#include "joker.h"
#include "layout.h"
#include "list.h"
#include "random.h"
#include "sprite.h"
#include "state_machine.h"
#include "timer.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

#define STRAIGHT_AND_FLUSH_SIZE_FOUR_FINGERS 4
#define STRAIGHT_AND_FLUSH_SIZE_DEFAULT      5

#define STARTING_ROUND 0
#define STARTING_ANTE  1
#define STARTING_MONEY 4
#define STARTING_SCORE 0

#define EXPIRE_ANIMATION_FRAME_COUNT 3

int deck_get_size(void);
static int deck_get_max_size(void);
static void deck_fill_cards_default(void);

// Consts

// clang-format off
// Rects                                        left     top     right   bottom
const static Rect OWNED_JOKERS_CONTAINER_RECT = {72,     10,     176,    42};

// Rects for TTE (in pixels)

// Score displayed in the same place as the hand type
static const Rect TEMP_SCORE_RECT             = {8,       64,     64,     72  }; 
static const Rect SCORE_RECT                  = {24,      48,     64,     56  };

static const Rect MONEY_TEXT_RECT             = {8,       120,    64,     128 };
static const Rect CHIPS_TEXT_RECT             = {8,       80,     32,     88  };
static const Rect MULT_TEXT_RECT              = {40,      80,     64,     88  };

// Rects with UNDEFINED are only used in tte_printf, they need to be fully defined
// to be used with tte_erase_rect_wrapper()
static const Rect HANDS_TEXT_RECT             = {16,      104,    UNDEFINED, UNDEFINED };
static const Rect DISCARDS_TEXT_RECT          = {48,      104,    64,        112       };
static const Rect DECK_SIZE_RECT              = {200,     152,    240,       160       };
static const Rect ROUND_TEXT_RECT             = {48,      144,    UNDEFINED, UNDEFINED };
static const Rect ANTE_TEXT_RECT              = {8,       144,    UNDEFINED, UNDEFINED };
// clang-format on

static const StateInfo state_info[] = {
#define DEF_STATE_INFO(stateEnum, init_fn, update_fn, exit_fn) \
    {.on_init = init_fn, .on_update = update_fn, .on_exit = exit_fn},
#include "../include/def_state_info_table.h"
#undef DEF_STATE_INFO
};

static StateMachine game_sm = STATE_MACHINE_DEFINE(state_info, GAME_STATE_MAX);

// Initialization of the global vars
// clang-format off
GameVariables g_game_vars = {
    .timer = 0,
    // Setting the seed to an invalid value so that the Run Setup screen knows we're not reusing a previous Run's seed
    .rng_info = {UNDEFINED, {0}},

    .score = 0, .chips = 0, .mult = 0,
    .hands = 0, .discards = 0,
    .money = 0, .hand_size = DEFAULT_HAND_SIZE,
    .ante = 0, .round = 0,
    .deck = DECK_TYPE_RED,
    .nb_played_hands = {0},

    .best_hand_score = 0,
    .nb_skipped_rounds = 0,
    .nb_unused_discards = 0,

    .current_blind = BLIND_TYPE_SMALL,
    .next_boss_blind = BLIND_TYPE_BIG,
    .blinds_states =
    {
        BLIND_STATE_CURRENT,
        BLIND_STATE_UPCOMING,
        BLIND_STATE_UPCOMING
    },

    .playing_blind_token = NULL,
    .round_end_blind_token = NULL,

    .game_speed = DEFAULT_GAME_SPEED,
    .music_volume = DEFAULT_MUSIC_VOLUME,
    .sound_volume = DEFAULT_SOUND_VOLUME,
};
// clang-format on

static SpriteContainer s_owned_jokers_container = {
    .contents_list = LIST_DEFAULT,
    .custom_update = NULL,
    .pos = OWNED_JOKERS_CONTAINER_RECT,
    .orientation = LAYOUT_ORI_HORIZONTAL,
    .justification = LAYOUT_JUST_CENTER,
    .justification_ortho = LAYOUT_JUST_CENTER,
    .sprite_local_visible_rect = CARD_SPRITE_LOCAL_RECT,
    .maximum_spacing = 20 // Centering where 2 jokers roughly divide the row into 3 equal sections
};

static List s_discarded_items_list;
static List s_expired_jokers_list;

// Stacks
static Card* s_deck[MAX_DECK_SIZE] = {NULL};
static int s_deck_top = -1;

// Joker Special Variables
static int s_shortcut_joker_count = 0;

static int s_four_fingers_joker_count = 0;

static int s_hand_size_bonus = 0;

static int s_discards_bonus = 0;

static int s_smeared_suits_count = 0;

static int s_debt_limit = 0;

static int s_probability_doubler_count = 0;

void deck_push(Card* card)
{
    if (s_deck_top >= MAX_DECK_SIZE - 1)
        return;
    s_deck[++s_deck_top] = card;
}

Card* deck_pop(void)
{
    if (s_deck_top < 0)
        return NULL;
    return s_deck[s_deck_top--];
}

void display_ante(void)
{
    tte_printf(
        "#{P:%d,%d; cx:0x%X000}%ld#{cx:0x%X000}/%d",
        ANTE_TEXT_RECT.left,
        ANTE_TEXT_RECT.top,
        TTE_YELLOW_PB,
        g_game_vars.ante,
        TTE_WHITE_PB,
        MAX_ANTE
    );
}

void game_init()
{
    state_machine_remove(&game_sm);
    state_machine_register(&game_sm);
    // Initialize all jokers list once
    s_discarded_items_list = list_init();
    s_expired_jokers_list = list_init();
    // TODO: Move this to an initialization of the play scoring states

    s_shortcut_joker_count = 0;
    s_four_fingers_joker_count = 0;
    s_hand_size_bonus = 0;
    s_discards_bonus = 0;
    s_smeared_suits_count = 0;
    s_debt_limit = 0;
    s_probability_doubler_count = 0;
    joker_reset_allow_duplicates_sources();
    round_reset_hand_counts();

    shop_reset();

    g_game_vars.timer = TM_ZERO;
    g_game_vars.score = STARTING_SCORE;
    g_game_vars.chips = 0;
    g_game_vars.mult = 0;
    g_game_vars.hands = MAX_HANDS;
    g_game_vars.discards = MAX_DISCARDS;
    g_game_vars.money = STARTING_MONEY;
    g_game_vars.hand_size = DEFAULT_HAND_SIZE;
    g_game_vars.ante = STARTING_ANTE;
    g_game_vars.round = STARTING_ROUND;
    g_game_vars.deck = DECK_TYPE_RED;
    for (int i = 0; i < HAND_TYPE_MAX; i++)
        g_game_vars.nb_played_hands[i] = 0;
    g_game_vars.best_hand_score = 0;
    g_game_vars.nb_skipped_rounds = 0;
    g_game_vars.nb_unused_discards = 0;
    g_game_vars.current_blind = BLIND_TYPE_SMALL;
    g_game_vars.blinds_states[0] = BLIND_STATE_CURRENT;
    g_game_vars.blinds_states[1] = BLIND_STATE_UPCOMING;
    g_game_vars.blinds_states[2] = BLIND_STATE_UPCOMING;
}

void game_reset()
{
    while (list_get_len(&s_owned_jokers_container.contents_list) > 0)
    {
        JokerObject* joker_object = list_get_at_idx(&s_owned_jokers_container.contents_list, 0);
        remove_owned_joker(0);
        joker_object_destroy(&joker_object);
    }

    tte_erase_screen();

    // For some reason that I haven't figured out yet,
    // if I don't destroy the blind tokens they won't
    // show up on the next run.
    sprite_destroy(&g_game_vars.playing_blind_token);
    sprite_destroy(&g_game_vars.round_end_blind_token);

    container_clear_contents(&s_owned_jokers_container);
    list_clear(&s_discarded_items_list);
    list_clear(&s_expired_jokers_list);

    game_init();
    init_unbeaten_blinds_lists();

    display_round();
    display_score(g_game_vars.score);
    display_chips();
    display_mult();
    display_hands();
    display_discards();
    display_money();
    // Ante
    display_ante();

    affine_background_load_palette(affine_background_gfxPal);
}

void item_start_discard_animation(Item* item)
{
    item->tx = int2fx(ITEM_DISCARD_TARGET.x);
    item->ty = int2fx(ITEM_DISCARD_TARGET.y);
    list_push_back(&s_discarded_items_list, item);
}

static inline void discarded_items_update_loop(void)
{
    if (list_is_empty(&s_discarded_items_list))
    {
        return;
    }

    ListItr itr = list_itr_create(&s_discarded_items_list);
    Item* item;

    while ((item = list_itr_next(&itr)))
    {
        if (item->x == item->tx && item->y == item->ty)
        {
            list_itr_remove_current_node(&itr);
            item_dispose(&item);
        }
    }
}

bool joker_object_can_acquire(Item* joker_object)
{
    GBAL_RETURN_IF_NULL(joker_object, false);
    return (list_get_len(&s_owned_jokers_container.contents_list) < MAX_JOKERS_HELD_SIZE);
}

static inline void expired_jokers_update_loop(void)
{
    if (list_is_empty(&s_expired_jokers_list))
    {
        return;
    }

    ListItr itr = list_itr_create(&s_expired_jokers_list);
    JokerObject* joker_object;

    while ((joker_object = list_itr_next(&itr)))
    {
        // let just enough frames pass that we see it rotating and shrinking
        if (g_game_vars.timer % FRAMES(EXPIRE_ANIMATION_FRAME_COUNT) == 0)
        {
            // get joker idx
            int expired_joker_idx = 0;
            ListItr joker_itr = list_itr_create(&s_owned_jokers_container.contents_list);
            JokerObject* expired_joker;
            while ((expired_joker = list_itr_next(&joker_itr)) && expired_joker != joker_object)
            {
                expired_joker_idx++;
            }

            // Removing expired Jokers here, instead of immediately like ones we
            // sell or discard allow us to have a small shrink animation without
            // the other owned Jokers rearranging themselves to fill the newly
            // freed space, therefore obscuring the animation
            remove_owned_joker(expired_joker_idx);
            list_itr_remove_current_node(&itr);
            joker_object_destroy(&joker_object);
        }
    }
}

static inline void jokers_update_loop(void)
{
    expired_jokers_update_loop();
}

void game_update()
{
    rng_update();

    g_game_vars.timer++;

    jokers_update_loop();
    discarded_items_update_loop();

    state_machine_update();

    sprite_object_update_all();
}

void game_change_state(enum GameState new_game_state)
{
    g_game_vars.timer = TM_ZERO; // Reset the timer

    state_machine_change_state(&game_sm, new_game_state);
}

enum GameState game_get_state(void)
{
    return game_sm.state;
}

bool is_joker_owned(int joker_id)
{
    ListItr itr = list_itr_create(&s_owned_jokers_container.contents_list);
    JokerObject* joker;

    while ((joker = list_itr_next(&itr)))
    {
        if (joker->joker->id == joker_id)
        {
            return true;
        }
    }
    return false;
}

List* get_jokers_list(void)
{
    return &s_owned_jokers_container.contents_list;
}

SpriteContainer* get_jokers_sprite_container(void)
{
    return &s_owned_jokers_container;
}

List* get_expired_jokers_list(void)
{
    return &s_expired_jokers_list;
}

bool is_shortcut_joker_active(void)
{
    return s_shortcut_joker_count > 0;
}

int get_straight_and_flush_size(void)
{
    return s_four_fingers_joker_count > 0 ? STRAIGHT_AND_FLUSH_SIZE_FOUR_FINGERS
                                          : STRAIGHT_AND_FLUSH_SIZE_DEFAULT;
}

int game_get_base_hand_size(void)
{
    int base = DEFAULT_HAND_SIZE + s_hand_size_bonus;
    if (base < 1)
    {
        base = 1;
    }
    if (base > MAX_HAND_SIZE)
    {
        base = MAX_HAND_SIZE;
    }
    return base;
}

void game_add_hand_size_bonus(int delta)
{
    s_hand_size_bonus += delta;
    int next_size = g_game_vars.hand_size + delta;
    if (next_size < 1)
    {
        next_size = 1;
    }
    if (next_size > MAX_HAND_SIZE)
    {
        next_size = MAX_HAND_SIZE;
    }
    g_game_vars.hand_size = next_size;
}

int game_get_base_discards(void)
{
    int base = MAX_DISCARDS + s_discards_bonus;
    return (base < 0) ? 0 : base;
}

void game_add_discards_bonus(int delta)
{
    s_discards_bonus += delta;
    int next_discards = g_game_vars.discards + delta;
    if (next_discards < 0)
    {
        next_discards = 0;
    }
    g_game_vars.discards = next_discards;

    enum GameState state = game_get_state();
    if (state == GAME_STATE_SHOP || state == GAME_STATE_ROUND || state == GAME_STATE_ROUND_END ||
        state == GAME_STATE_BLIND_SELECT)
    {
        display_discards();
    }
}

void game_add_smeared_suits_source(int delta)
{
    s_smeared_suits_count += delta;
    if (s_smeared_suits_count < 0)
    {
        s_smeared_suits_count = 0;
    }
}

bool game_is_smeared_suits_active(void)
{
    return s_smeared_suits_count > 0;
}

bool card_suits_match(u8 suit_a, u8 suit_b)
{
    if (!game_is_smeared_suits_active())
    {
        return suit_a == suit_b;
    }

    bool a_is_red = (suit_a == HEARTS || suit_a == DIAMONDS);
    bool b_is_red = (suit_b == HEARTS || suit_b == DIAMONDS);
    return a_is_red == b_is_red;
}

bool game_destroy_random_other_joker(const Joker* excluded, enum RngSequence rng_seq)
{
    List* jokers = &s_owned_jokers_container.contents_list;
    int count = list_get_len(jokers);
    int candidates[MAX_JOKERS_HELD_SIZE];
    int num_candidates = 0;

    for (int i = 0; i < count && num_candidates < MAX_JOKERS_HELD_SIZE; i++)
    {
        JokerObject* obj = (JokerObject*)list_get_at_idx(jokers, i);
        if (obj != NULL && obj->joker != NULL && obj->joker != excluded)
        {
            candidates[num_candidates++] = i;
        }
    }

    if (num_candidates == 0)
    {
        return false;
    }

    int victim_idx = candidates[rng_get_u32(rng_seq) % num_candidates];
    JokerObject* victim = (JokerObject*)list_get_at_idx(jokers, victim_idx);
    if (victim == NULL)
    {
        return false;
    }

    sprite_object_erase_text_under((SpriteObject*)victim);
    remove_owned_joker(victim_idx);
    joker_object_destroy(&victim);
    sprite_object_list_sort_layers(jokers, false);
    return true;
}

bool game_destroy_joker_to_right(const Joker* self, int* out_sell_value)
{
    if (self == NULL)
    {
        return false;
    }

    List* jokers = &s_owned_jokers_container.contents_list;
    int count = list_get_len(jokers);
    for (int i = 0; i < count - 1; i++)
    {
        JokerObject* obj = (JokerObject*)list_get_at_idx(jokers, i);
        if (obj != NULL && obj->joker == self)
        {
            JokerObject* victim = (JokerObject*)list_get_at_idx(jokers, i + 1);
            if (victim == NULL || victim->joker == NULL)
            {
                return false;
            }

            if (out_sell_value != NULL)
            {
                *out_sell_value = joker_get_sell_value(victim->joker);
            }

            sprite_object_erase_text_under((SpriteObject*)victim);
            remove_owned_joker(i + 1);
            joker_object_destroy(&victim);
            sprite_object_list_sort_layers(jokers, false);
            return true;
        }
    }

    return false;
}

void game_add_debt_limit(int delta)
{
    s_debt_limit += delta;
    if (s_debt_limit < 0)
    {
        s_debt_limit = 0;
    }
}

int game_get_debt_limit(void)
{
    return s_debt_limit;
}

bool game_can_afford(int cost)
{
    return g_game_vars.money + s_debt_limit >= cost;
}

void game_add_probability_doubler_source(int delta)
{
    s_probability_doubler_count += delta;
    if (s_probability_doubler_count < 0)
    {
        s_probability_doubler_count = 0;
    }
}

u32 game_get_probability_numerator(u32 base_num)
{
    int shift = s_probability_doubler_count;
    if (shift <= 0)
    {
        return base_num;
    }
    if (shift > 16)
    {
        shift = 16;
    }
    return base_num << shift;
}

bool game_roll_probability(u32 base_num, u32 denom, enum RngSequence rng_seq)
{
    if (denom == 0)
    {
        return false;
    }

    u32 num = game_get_probability_numerator(base_num);
    u32 roll = rng_get_u32(rng_seq) % denom;
    return roll < num;
}

int game_count_full_deck_rank(u8 rank)
{
    int count = 0;

    for (int i = 0; i <= s_deck_top; i++)
    {
        if (s_deck[i] != NULL && s_deck[i]->rank == rank)
        {
            count++;
        }
    }

    CardObject** hand = get_hand_array();
    for (int i = 0; i <= get_hand_top(); i++)
    {
        if (hand[i] != NULL && hand[i]->card != NULL && hand[i]->card->rank == rank)
        {
            count++;
        }
    }

    count += round_count_played_and_discarded_rank(rank);
    return count;
}

bool game_duplicate_random_other_joker(const Joker* excluded, enum RngSequence rng_seq)
{
    List* jokers = &s_owned_jokers_container.contents_list;
    int count = list_get_len(jokers);
    if (count >= MAX_JOKERS_HELD_SIZE)
    {
        return false;
    }

    JokerObject* candidates[MAX_JOKERS_HELD_SIZE];
    int num_candidates = 0;

    for (int i = 0; i < count && num_candidates < MAX_JOKERS_HELD_SIZE; i++)
    {
        JokerObject* obj = (JokerObject*)list_get_at_idx(jokers, i);
        if (obj != NULL && obj->joker != NULL && obj->joker != excluded)
        {
            candidates[num_candidates++] = obj;
        }
    }

    if (num_candidates == 0)
    {
        return false;
    }

    JokerObject* target = candidates[rng_get_u32(rng_seq) % num_candidates];
    Joker* clone = joker_new(target->joker->id);
    if (clone == NULL)
    {
        return false;
    }

    // Preserve accumulated scaling stats unless duplicating another copy of the excluded Joker
    // (e.g. Invisible Joker duplicating another Invisible Joker resets its round counter to 0).
    if (excluded == NULL || clone->id != excluded->id)
    {
        clone->persistent_state = target->joker->persistent_state;
    }

    JokerObject* clone_obj = joker_object_new(clone);
    if (clone_obj == NULL)
    {
        joker_destroy(&clone);
        return false;
    }

    clone_obj->is_owned = true;
    clone_obj->x = int2fx(120);
    clone_obj->y = int2fx(0);
    joker_object_add_to_owned((Item*)clone_obj);
    return true;
}

void add_joker(JokerObject* joker_object)
{
    container_push_back(&s_owned_jokers_container, (SpriteObject*)joker_object);

    // TODO: Extract to on_joker_added() callback
    // In case the player gets multiple Four Fingers Jokers,
    // only change size when the first one is added
    if (joker_object->joker->id == FOUR_FINGERS_JOKER_ID)
    {
        s_four_fingers_joker_count++;
    }

    if (joker_object->joker->id == SHORTCUT_JOKER_ID)
    {
        s_shortcut_joker_count++;
    }

    JokerEffect* effect = NULL;
    joker_get_score_effect(joker_object->joker, NULL, JOKER_EVENT_ON_JOKER_ACQUIRED, &effect);
}

void remove_owned_joker(int owned_joker_idx)
{
    // TODO: Extract to on_joker_removed() callback
    JokerObject* joker_object =
        list_get_at_idx(&s_owned_jokers_container.contents_list, owned_joker_idx);
    u8 removed_id = joker_object->joker->id;

    // In case the player gets multiple Four Fingers Jokers,
    // and only reset the size when all of them have been removed
    if (removed_id == FOUR_FINGERS_JOKER_ID)
    {
        s_four_fingers_joker_count--;
    }

    if (removed_id == SHORTCUT_JOKER_ID)
    {
        s_shortcut_joker_count--;
    }

    JokerEffect* effect = NULL;
    joker_get_score_effect(joker_object->joker, NULL, JOKER_EVENT_ON_JOKER_REMOVED, &effect);

    container_remove_at_idx(&s_owned_jokers_container, owned_joker_idx);

    // Only return to the rollable pool if the player no longer owns any duplicate copy
    if (!is_joker_owned(removed_id))
    {
        joker_set_rollable(removed_id, true);
    }
}

int get_deck_top(void)
{
    return s_deck_top;
}

int get_num_discards_remaining(void)
{
    return g_game_vars.discards;
}

int get_num_hands_remaining(void)
{
    return g_game_vars.hands;
}

void display_money()
{
    Rect money_text_rect = MONEY_TEXT_RECT;
    tte_erase_rect_wrapper(MONEY_TEXT_RECT);

    char money_str_buff[INT_MAX_DIGITS + 3]; // + 3 for "-", "$" sign, and null terminator
    if (g_game_vars.money < 0)
    {
        snprintf(money_str_buff, sizeof(money_str_buff), "-$%ld", -g_game_vars.money);
    }
    else
    {
        snprintf(money_str_buff, sizeof(money_str_buff), "$%ld", g_game_vars.money);
    }

    // Bias left so the number is centered and the "$" sign is on the left
    update_text_rect_to_center_str(&money_text_rect, money_str_buff, SCREEN_LEFT);

    tte_printf(
        "#{P:%d,%d; cx:0x%X000}%s",
        money_text_rect.left,
        money_text_rect.top,
        TTE_YELLOW_PB,
        money_str_buff
    );
}

void display_chips(void)
{
    Rect chips_text_rect = CHIPS_TEXT_RECT;

    // In case of overflow, the rect overflow left by 1 char
    Rect chips_text_overflow_rect = chips_text_rect;
    chips_text_overflow_rect.left -= TTE_CHAR_SIZE;
    tte_erase_rect_wrapper(chips_text_overflow_rect);

    char chips_str_buff[UINT_MAX_DIGITS + 1];
    truncate_uint_to_suffixed_str(
        g_game_vars.chips,
        rect_width(&chips_text_rect) / TTE_CHAR_SIZE,
        chips_str_buff
    );

    update_text_rect_to_right_align_str(&chips_text_rect, chips_str_buff, OVERFLOW_LEFT);

    tte_printf(
        "#{P:%d,%d; cx:0x%X000;}%s",
        chips_text_rect.left,
        chips_text_rect.top,
        TTE_WHITE_PB,
        chips_str_buff
    );
    toggle_flaming_score();
}

void display_mult(void)
{
    Rect mult_text_overflow_rect = MULT_TEXT_RECT;
    // In case of overflow the rect will overflow right by 1 char
    mult_text_overflow_rect.right += TTE_CHAR_SIZE;
    tte_erase_rect_wrapper(mult_text_overflow_rect);

    char mult_str_buff[UINT_MAX_DIGITS + 1];
    truncate_uint_to_suffixed_str(
        g_game_vars.mult,
        rect_width(&MULT_TEXT_RECT) / TTE_CHAR_SIZE,
        mult_str_buff
    );

    tte_printf(
        "#{P:%d,%d; cx:0x%X000;}%s",
        MULT_TEXT_RECT.left,
        MULT_TEXT_RECT.top,
        TTE_WHITE_PB,
        mult_str_buff
    );

    toggle_flaming_score();
}

void display_deck_size_max(void)
{
    // TODO: the text will overflow if deck max size exceeds 99,
    // we will need a fix at some point for this
    tte_erase_rect_wrapper(DECK_SIZE_RECT);
    tte_printf(
        "#{P:%d,%d; cx:0x%X000}%d/%d",
        DECK_SIZE_RECT.left,
        DECK_SIZE_RECT.top,
        TTE_WHITE_PB,
        deck_get_size(),
        deck_get_max_size()
    );
}

// Returns true if the card is *considered* a face card
bool card_is_face(Card* card)
{
    // Card is a face card, or Pareidolia is present
    return (
        card->rank == JACK || card->rank == QUEEN || card->rank == KING ||
        is_joker_owned(PAREIDOLIA_JOKER_ID)
    );
}

void display_temp_score(u32 value)
{
    char temp_score_str_buff[UINT_MAX_DIGITS + 1];
    Rect temp_score_rect = TEMP_SCORE_RECT;
    truncate_uint_to_suffixed_str(
        value,
        rect_width(&temp_score_rect) / TTE_CHAR_SIZE,
        temp_score_str_buff
    );
    update_text_rect_to_center_str(&temp_score_rect, temp_score_str_buff, SCREEN_RIGHT);

    tte_erase_rect_wrapper(TEMP_SCORE_RECT);
    tte_printf(
        "#{P:%d,%d; cx:0x%X000}%s",
        temp_score_rect.left,
        temp_score_rect.top,
        TTE_WHITE_PB,
        temp_score_str_buff
    );
}

void erase_temp_score(void)
{
    tte_erase_rect_wrapper(TEMP_SCORE_RECT);
}

void display_score(u32 value)
{
    Rect score_rect = SCORE_RECT;
    // Clear the existing text before redrawing
    tte_erase_rect_wrapper(SCORE_RECT);

    char score_str_buff[UINT_MAX_DIGITS + 1];

    truncate_uint_to_suffixed_str(value, rect_width(&score_rect) / TTE_CHAR_SIZE, score_str_buff);
    update_text_rect_to_center_str(&score_rect, score_str_buff, SCREEN_RIGHT);

    tte_printf(
        "#{P:%d,%d; cx:0x%X000}%s",
        score_rect.left,
        score_rect.top,
        TTE_WHITE_PB,
        score_str_buff
    );
}

void display_round(void)
{
    // tte_erase_rect_wrapper(ROUND_TEXT_RECT);
    tte_printf(
        "#{P:%d,%d; cx:0x%X000}%ld",
        ROUND_TEXT_RECT.left,
        ROUND_TEXT_RECT.top,
        TTE_YELLOW_PB,
        g_game_vars.round
    );
}

void display_hands(void)
{
    tte_printf(
        "#{P:%d,%d; cx:0x%X000}%ld",
        HANDS_TEXT_RECT.left,
        HANDS_TEXT_RECT.top,
        TTE_BLUE_PB,
        g_game_vars.hands
    );
}

void display_discards(void)
{
    tte_erase_rect_wrapper(DISCARDS_TEXT_RECT);
    tte_printf(
        "#{P:%d,%d; cx:0x%X000}%ld",
        DISCARDS_TEXT_RECT.left,
        DISCARDS_TEXT_RECT.top,
        TTE_RED_PB,
        g_game_vars.discards
    );
}

int deck_get_size(void)
{
    return s_deck_top + 1;
}

static int deck_get_max_size(void)
{
    // This is the max amount of cards that the player currently has in their possession
    return get_hand_top() + get_played_top() + s_deck_top + get_discard_top() + 4;
}

void deck_shuffle(void)
{
    for (int i = s_deck_top; i > 0; i--)
    {
        int j = rng_get_u32(RNG_SEQ_CARD_SHUFFLE) % (i + 1);
        Card* temp = s_deck[i];
        s_deck[i] = s_deck[j];
        s_deck[j] = temp;
    }
}

/**
 * @brief Fills the deck with the default standard 52 cards
 * Later on this can be replaced with a more dynamic system
 * that allows for different decks and card types.
 */
static inline void deck_fill_cards_default(void)
{
    for (int suit = 0; suit < NUM_SUITS; suit++)
    {
        for (int rank = 0; rank < NUM_RANKS; rank++)
        {
            Card* card = card_new(suit, rank);

            // Fully abort if a card is NULL because it means there's an issue
            // and there's no point trying to fill the rest of the deck
            GBAL_RETURN_IF_NULL(card, RET_NONE);

            deck_push(card);
        }
    }
}

void game_start(void)
{
    affine_background_change_background(AFFINE_BG_GAME);
    tte_colors_setup();

    g_game_vars.hands = MAX_HANDS;
    g_game_vars.discards = MAX_DISCARDS;

    deck_fill_cards_default();

    display_deck_size_max();

    display_round();
    display_score(g_game_vars.score);

    display_chips();
    display_mult();

    display_hands();
    display_discards();

    display_money();
    display_ante();

    game_change_state(GAME_STATE_BLIND_SELECT);
}
