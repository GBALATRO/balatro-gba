/**
 * @file round.h
 * @brief API relative to the Rounds we play
 */

#ifndef GAME_ROUND_H
#define GAME_ROUND_H

#include "hand.h"

#include <stdbool.h>
#include <tonc_types.h>

typedef struct JokerObject JokerObject;

/**
 * @brief Checks whether the score that would result from the current Chips and Mult exceeds the
 *         current Blind's score requirement, and applies the flaming effect if needed.
 */
void toggle_flaming_score(void);

/**
 * @brief Get the index of the last played card
 *
 * @return int
 */
int get_played_top(void);

/**
 * @brief Get the number of cards played
 *
 * @return int
 */
int get_played_size(void);

/**
 * @brief Get the index of the last discarded card
 *
 * @return int
 */
int get_discard_top(void);

/**
 * @brief Get the index of the card that is currently being scored
 *
 * @return int
 */
int get_scored_card_index(void);

/**
 * @brief Set whether the current card should get triggered again
 *
 * @param new_retrigger true if the card should trigger again, false if not
 */
void set_retrigger(bool new_retrigger);

/**
 * @brief Return how many times @p hand_type has been played during the current round.
 */
u32 round_get_hand_played_count(enum HandType hand_type);

/**
 * @brief Reset per-round played hand counters (called on run init and round init).
 */
void round_reset_hand_counts(void);

/**
 * @brief Returns true if the most recently played hand was tied for (or strictly) the player's
 *        most played poker hand of the run BEFORE that hand was counted (used by Obelisk).
 */
bool round_was_played_hand_most_played(void);

/**
 * @brief Returns true if any Joker triggered an ON_CARD_HELD effect on the currently evaluated
 *        held card (used by Mime).
 */
bool round_did_held_card_trigger(void);

/**
 * @brief Returns the number of face cards (respecting Pareidolia) discarded in the current
 *        discard batch (valid during JOKER_EVENT_ON_HAND_DISCARDED / ON_CARD_DISCARDED).
 */
int round_get_discarded_face_count(void);

/**
 * @brief Count cards of @p rank currently sitting in the played hand or discard pile.
 */
int round_count_played_and_discarded_rank(u8 rank);

/**
 * @brief Evaluate a single owned Joker for JOKER_EVENT_ON_ROUND_END during the Round End screen.
 *        Accumulates end-of-round money into @p out_money rather than paying immediately so
 *        Interest is calculated beforehand and the bonus appears on Cash Out.
 *
 * @return true if the Joker produced a visible effect, false otherwise.
 */
bool round_score_joker_end_of_round(JokerObject* joker_object, int* out_money);

/**
 * @brief Erase the Joker scoring popup text strip below the owned Jokers row.
 */
void round_clear_joker_score_text(void);

/**
 * @brief Change to the round card selection background
 */
void round_change_background_selecting(void);

/**
 * @brief Change to the round card playing background
 */
void round_change_background_playing(void);

/**
 * @brief Round state initialization
 */
void round_on_init(void);

/**
 * @brief Round state update
 */
void round_on_update(void);

#endif // GAME_ROUND_H
