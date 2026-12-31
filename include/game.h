#ifndef GAME_H
#define GAME_H

#include "game_variables.h"
#include "item.h"
#include "sprite_container.h"

#include <tonc.h>

#define MAX_DECK_SIZE        52
#define MAX_JOKERS_HELD_SIZE 5 // This doesn't account for negatives right now.
#define MAX_SHOP_ITEMS       2 // TODO: Make this dynamic
#define FRAMES(x)            (((x) + (g_game_vars.game_speed) - 1) / (g_game_vars.game_speed))

// TODO: Can make these dynamic to support interest-related jokers and vouchers
#define MAX_INTEREST   5
#define INTEREST_PER_5 1

// Input bindings

#define KEY_CONFIRM          KEY_A // Not using tonc's KEY_ACCEPT because it includes SELECT
#define KEY_CARD_SELECT      KEY_CONFIRM
#define KEY_CARDS_DESELECT   KEY_CANCEL // From tonc
#define KEY_PEEK_DECK        KEY_L      // TODO: Not implemented, remove?
#define KEY_PAUSE_GAME       KEY_START  // TODO: Not implemented, remove?
#define KEY_SHOW_DESCRIPTION KEY_B
#define KEY_SELL             KEY_L
#define KEY_TAB_LEFT         KEY_L
#define KEY_TAB_RIGHT        KEY_R

// Using these buttons for play and discard hand to match the position of the on-screen buttons
#define KEY_PLAY_HAND KEY_L
// Same value as KEY_SELL - okay because they are activated on different rows

#define KEY_DISCARD_HAND KEY_R

struct List;
typedef struct List List;

// Utility functions for other files
typedef struct CardObject CardObject;
typedef struct Card Card;
typedef struct Joker Joker;
typedef struct JokerObject JokerObject;

// Enum value names in ../include/def_state_info_table.h
enum GameState
{
#define DEF_STATE_INFO(stateEnum, on_init, on_update, on_exit) stateEnum,
#include "def_state_info_table.h"
#undef DEF_STATE_INFO
    GAME_STATE_MAX,
    GAME_STATE_UNDEFINED
};

// Game functions
void game_init(void);

/**
 * @brief Called when exiting the Game Over screen (both win or lose) to reset game variables
 *         and start a fresh new run.
 *
 * WARNING: This function is currently only meant to be called from the "GAME_OVER" state
 * and shouldn't be called from other states, otherwise some data such as shop jokers
 * may not be properly reset.
 */
void game_reset(void);

void game_update(void);
void game_change_state(enum GameState new_game_state);
enum GameState game_get_state(void);

bool is_joker_owned(int joker_id);
bool joker_object_can_acquire(Item* item);
bool card_is_face(Card* card);
void add_joker(JokerObject* joker_object);
void remove_owned_joker(int owned_joker_idx);
List* get_jokers_list(void);
SpriteContainer* get_jokers_sprite_container(void);
List* get_expired_jokers_list(void);

/**
 * @brief Starts the discard animation for the item, destroying it when it ends
 * @param item The discarded item
 */
void item_start_discard_animation(Item* item);

int deck_get_size(void);
int get_deck_top(void);
void deck_push(Card* card);
Card* deck_pop(void);
void deck_shuffle(void);
int get_num_discards_remaining(void);
int get_num_hands_remaining(void);

void display_deck_size_max(void);
void display_chips(void);
void display_mult(void);
void display_money(void);
void display_ante(void);

// joker specific functions
bool is_shortcut_joker_active(void);
int get_straight_and_flush_size(void);
int game_get_base_hand_size(void);
void game_add_hand_size_bonus(int delta);
int game_get_base_discards(void);
void game_add_discards_bonus(int delta);
void game_add_smeared_suits_source(int delta);
bool game_is_smeared_suits_active(void);
bool card_suits_match(u8 suit_a, u8 suit_b);
bool game_destroy_random_other_joker(const Joker* excluded, enum RngSequence rng_seq);
bool game_destroy_joker_to_right(const Joker* self, int* out_sell_value);
bool game_duplicate_random_other_joker(const Joker* excluded, enum RngSequence rng_seq);
void game_add_debt_limit(int delta);
int game_get_debt_limit(void);
bool game_can_afford(int cost);
void game_add_probability_doubler_source(int delta);
u32 game_get_probability_numerator(u32 base_num);
bool game_roll_probability(u32 base_num, u32 denom, enum RngSequence rng_seq);
int game_count_full_deck_rank(u8 rank);

void game_start(void);

void display_round(void);
void display_hands(void);
void display_discards(void);
void display_temp_score(u32 value);
void erase_temp_score(void);
void display_score(u32 value);

#endif // GAME_H
