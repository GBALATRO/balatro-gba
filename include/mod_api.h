/**
 * @file mod_api.h
 *
 * @brief Public modding API bridge for GBAlatro static-library mods (`mods/<name>/`).
 *
 * Mod authors should include this header instead of wiring into internal registration
 * macros directly. If engine internals evolve, updating this bridge keeps mods compatible.
 */
#ifndef MOD_API_H
#define MOD_API_H

#include "card.h"
#include "game.h"
#include "game/round.h"
#include "game_variables.h"
#include "graphic_utils.h"
#include "hand.h"
#include "joker.h"
#include "list.h"
#include "mod.h"
#include "random.h"
#include "util.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/**
 * @brief Declare a mod Joker description callback with the standard engine signature.
 */
#define MOD_DECLARE_DESC(fn_name) static int fn_name(Joker* joker, Rect dest_rect)

/**
 * @brief Declare a mod Joker effect callback with the standard engine signature.
 */
#define MOD_DECLARE_EFFECT(fn_name)  \
    static u32 fn_name(              \
        Joker* joker,                \
        Card* scored_card,           \
        enum JokerEvent joker_event, \
        JokerEffect** joker_effect   \
    )

/**
 * @brief Early-return helper for effects that only trigger on a specific @ref JokerEvent.
 */
#define MOD_SCORE_ON_EVENT_ONLY(restricted_event, checked_event) \
    if ((checked_event) != (restricted_event))                   \
    {                                                            \
        return JOKER_EFFECT_FLAG_NONE;                           \
    }

/**
 * @brief Early-return helper for card-scoped Joker effects.
 */
#define MOD_SCORE_ON_EVENT_ONLY_WITH_CARD(scored_card, restricted_event, checked_event) \
    if ((checked_event) != (restricted_event) || (scored_card) == NULL)                 \
    {                                                                                   \
        return JOKER_EFFECT_FLAG_NONE;                                                  \
    }

/**
 * @brief Register a shop-rollable mod Joker into the `.jokers.50_mod.*` ROM section.
 *
 * @param sym         Unique C identifier within the current translation unit.
 * @param name        Null-terminated display name shown in description panels.
 * @param rarity      @ref JokerRarity value (`COMMON_JOKER`, `UNCOMMON_JOKER`, `RARE_JOKER`,
 *                    `LEGENDARY_JOKER`).
 * @param base_value  Base shop buy price in dollars.
 * @param tiles       Pointer to grit-generated 4bpp tile array (`*Tiles`).
 * @param pal         Pointer to grit-generated 16-color palette array (`*Pal`).
 * @param sheet_idx   0-based 32x32 frame index within @p tiles.
 * @param desc_fn     Description printer callback declared with @ref MOD_DECLARE_DESC.
 * @param effect_fn   Scoring callback declared with @ref MOD_DECLARE_EFFECT.
 */
#define MOD_REGISTER_JOKER( \
    sym,                    \
    name,                   \
    rarity,                 \
    base_value,             \
    tiles,                  \
    pal,                    \
    sheet_idx,              \
    desc_fn,                \
    effect_fn               \
)                           \
    REGISTER_JOKER(sym, name, rarity, base_value, tiles, pal, sheet_idx, desc_fn, effect_fn)

/**
 * @brief Register a shop-rollable mod Joker belonging to a toggleable modpack defined with
 *        @ref MOD_DEFINE_PACK. When the pack is disabled in the Mods menu, this Joker is
 *        excluded from the 256-slot active Joker bank.
 */
#define MOD_REGISTER_PACK_JOKER( \
    pack_sym,                    \
    sym,                         \
    name,                        \
    rarity,                      \
    base_value,                  \
    tiles,                       \
    pal,                         \
    sheet_idx,                   \
    desc_fn,                     \
    effect_fn                    \
)                                \
    REGISTER_JOKER_IN_SECTION(   \
        ".jokers.50_mod." #sym,  \
        sym,                     \
        name,                    \
        rarity,                  \
        base_value,              \
        false,                   \
        true,                    \
        tiles,                   \
        pal,                     \
        sheet_idx,               \
        MOD_PACK_REF(pack_sym),  \
        desc_fn,                 \
        effect_fn                \
    )

/**
 * @brief Extended registration macro for modpack Jokers with dynamic descriptions or
 *        non-rollable token behavior (`rollable_in_shop = false`).
 */
#define MOD_REGISTER_PACK_JOKER_EX( \
    pack_sym,                       \
    sym,                            \
    name,                           \
    rarity,                         \
    base_value,                     \
    is_desc_dynamic,                \
    rollable_in_shop,               \
    tiles,                          \
    pal,                            \
    sheet_idx,                      \
    desc_fn,                        \
    effect_fn                       \
)                                   \
    REGISTER_JOKER_IN_SECTION(      \
        ".jokers.50_mod." #sym,     \
        sym,                        \
        name,                       \
        rarity,                     \
        base_value,                 \
        is_desc_dynamic,            \
        rollable_in_shop,           \
        tiles,                      \
        pal,                        \
        sheet_idx,                  \
        MOD_PACK_REF(pack_sym),     \
        desc_fn,                    \
        effect_fn                   \
    )

/**
 * @brief Extended registration macro for standalone mod Jokers with dynamic descriptions or
 *        non-rollable token behavior (e.g. `rollable_in_shop = false`).
 */
#define MOD_REGISTER_JOKER_EX(  \
    sym,                        \
    name,                       \
    rarity,                     \
    base_value,                 \
    is_desc_dynamic,            \
    rollable_in_shop,           \
    tiles,                      \
    pal,                        \
    sheet_idx,                  \
    desc_fn,                    \
    effect_fn                   \
)                               \
    REGISTER_JOKER_IN_SECTION(  \
        ".jokers.50_mod." #sym, \
        sym,                    \
        name,                   \
        rarity,                 \
        base_value,             \
        is_desc_dynamic,        \
        rollable_in_shop,       \
        tiles,                  \
        pal,                    \
        sheet_idx,              \
        NULL,                   \
        desc_fn,                \
        effect_fn               \
    )

/**
 * @brief Obtain the static @ref JokerInfo pointer for a Joker registered in the same file.
 */
#define MOD_JOKER_INFO(sym) (&sym##_joker_info)

/**
 * @brief Zero and bind the shared temporary @ref JokerEffect buffer for an effect callback.
 */
static inline JokerEffect* mod_prepare_effect(JokerEffect** out_effect)
{
    JokerEffect* effect = joker_get_shared_effect();
    if (out_effect != NULL)
    {
        *out_effect = effect;
    }
    return effect;
}

/**
 * @brief Print centered Joker description text inside @p dest_rect using standard formatting.
 */
static inline int mod_print_desc(const char* text, Rect dest_rect)
{
    return tte_printf_justified_in_rect(text, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

/**
 * @brief Look up a mod Joker's runtime registry ID from its @ref MOD_JOKER_INFO pointer.
 */
static inline int mod_find_joker_id_by_info(const JokerInfo* info)
{
    return joker_find_id_by_info(info);
}

/**
 * @brief Look up any registered Joker's runtime ID by display name.
 */
static inline int mod_find_joker_id_by_name(const char* name)
{
    return joker_find_id_by_name(name);
}

/**
 * @brief Total number of Jokers currently active in the compacted Joker bank (`<= 256`).
 */
static inline size_t mod_get_joker_count(void)
{
    return get_joker_registry_size();
}

/**
 * @brief Total number of toggleable modpacks linked in the ROM.
 */
static inline size_t mod_get_pack_count(void)
{
    return mod_get_count();
}

/**
 * @brief Return true if a specific modpack pointer is currently enabled.
 */
static inline bool mod_is_pack_enabled(const ModInfo* pack)
{
    return mod_is_enabled_ptr(pack);
}

/**
 * @brief Retrieve a registered Joker's metadata by runtime ID.
 */
static inline const JokerInfo* mod_get_joker_info(int joker_id)
{
    return get_joker_registry_entry(joker_id);
}

/**
 * @brief Swap a live JokerObject's tiles to another frame in its spritesheet.
 */
static inline bool mod_joker_refresh_gfx(JokerObject* joker_object, u8 new_sheet_idx)
{
    return joker_object_refresh_gfx(joker_object, new_sheet_idx);
}

/**
 * @brief Returns true if @p joker is a copying Joker (Blueprint or Brainstorm).
 *        Scaling / destructive Jokers should skip permanent state mutation when copied.
 */
static inline bool mod_is_copy_joker(const Joker* joker)
{
    return joker != NULL && (joker->id == BLUEPRINT_JOKER_ID || joker->id == BRAINSTORM_JOKER_ID);
}

/**
 * @brief Unlock a normally non-rollable Joker in the shop for the rest of the current run.
 */
static inline void mod_unlock_joker_in_shop(int joker_id)
{
    joker_unlock_in_shop(joker_id);
}

/**
 * @brief Permanently ban a Joker from appearing in the shop for the rest of the current run.
 */
static inline void mod_ban_joker_in_shop(int joker_id)
{
    joker_ban_in_shop(joker_id);
}

/**
 * @brief Add or remove a duplicate-joker allowance source (e.g. Showman).
 */
static inline void mod_add_allow_duplicates_source(int delta)
{
    joker_add_allow_duplicates_source(delta);
}

/**
 * @brief Add or remove a permanent base hand-size bonus (e.g. Juggler: +1, Merry Andy: -1).
 */
static inline void mod_add_hand_size_bonus(int delta)
{
    game_add_hand_size_bonus(delta);
}

/**
 * @brief Add or remove a permanent per-round discards bonus (e.g. Merry Andy: +3 / -3).
 */
static inline void mod_add_discards_bonus(int delta)
{
    game_add_discards_bonus(delta);
}

/**
 * @brief Add or remove a smeared-suits source (Hearts==Diamonds, Spades==Clubs).
 */
static inline void mod_add_smeared_suits_source(int delta)
{
    game_add_smeared_suits_source(delta);
}

/**
 * @brief Returns true if smeared suits are currently active.
 */
static inline bool mod_is_smeared_suits_active(void)
{
    return game_is_smeared_suits_active();
}

/**
 * @brief Compare two card suits respecting smeared suits if active.
 */
static inline bool mod_card_suits_match(u8 suit_a, u8 suit_b)
{
    return card_suits_match(suit_a, suit_b);
}

/**
 * @brief Destroy a random owned Joker other than @p excluded using @p rng_seq.
 */
static inline bool mod_destroy_random_other_joker(const Joker* excluded, enum RngSequence rng_seq)
{
    return game_destroy_random_other_joker(excluded, rng_seq);
}

/**
 * @brief Destroy the owned Joker immediately to the right of @p self, optionally returning
 *        its sell value in @p out_sell_value (e.g. Ceremonial Dagger).
 */
static inline bool mod_destroy_joker_to_right(const Joker* self, int* out_sell_value)
{
    return game_destroy_joker_to_right(self, out_sell_value);
}

/**
 * @brief Duplicate a random owned Joker other than @p excluded (if a slot is free).
 */
static inline bool mod_duplicate_random_other_joker(const Joker* excluded, enum RngSequence rng_seq)
{
    return game_duplicate_random_other_joker(excluded, rng_seq);
}

/**
 * @brief Add or remove spending debt allowance in dollars (e.g. Credit Card: +20 / -20).
 */
static inline void mod_add_debt_limit(int delta)
{
    game_add_debt_limit(delta);
}

/**
 * @brief Return the current maximum debt allowance in dollars.
 */
static inline int mod_get_debt_limit(void)
{
    return game_get_debt_limit();
}

/**
 * @brief Return true if the player can afford @p cost accounting for debt allowance.
 */
static inline bool mod_can_afford(int cost)
{
    return game_can_afford(cost);
}

/**
 * @brief Add or remove a probability-doubling source (e.g. Oops! All 6s).
 */
static inline void mod_add_probability_doubler_source(int delta)
{
    game_add_probability_doubler_source(delta);
}

/**
 * @brief Return the scaled numerator for a listed probability (e.g. 1 -> 2 with one doubler).
 */
static inline u32 mod_get_probability_numerator(u32 base_num)
{
    return game_get_probability_numerator(base_num);
}

/**
 * @brief Roll a listed probability (base_num in denom) respecting probability doublers.
 */
static inline bool mod_roll_probability(u32 base_num, u32 denom, enum RngSequence rng_seq)
{
    return game_roll_probability(base_num, denom, rng_seq);
}

/**
 * @brief Return how many times @p hand_type has been played during the current round.
 */
static inline u32 mod_get_round_hand_played_count(enum HandType hand_type)
{
    return round_get_hand_played_count(hand_type);
}

/**
 * @brief Returns true if the current played hand was tied for the run's most played poker hand
 *        before it was counted.
 */
static inline bool mod_was_played_hand_most_played(void)
{
    return round_was_played_hand_most_played();
}

/**
 * @brief Returns true if any Joker triggered ON_CARD_HELD on the current held card.
 */
static inline bool mod_did_held_card_trigger(void)
{
    return round_did_held_card_trigger();
}

/**
 * @brief Returns the number of face cards (respecting Pareidolia) discarded in the current
 *        discard batch (valid during ON_HAND_DISCARDED / ON_CARD_DISCARDED).
 */
static inline int mod_get_discarded_face_count(void)
{
    return round_get_discarded_face_count();
}

/**
 * @brief Count cards of @p rank across the player's entire full deck (draw, hand, played, discard).
 */
static inline int mod_count_full_deck_rank(u8 rank)
{
    return game_count_full_deck_rank(rank);
}

/**
 * @brief Read a boolean modpack config option by pack pointer and 0-based option index.
 */
static inline bool mod_get_cfg_bool(const ModInfo* pack, int opt_idx)
{
    return mod_config_get_value_ptr(pack, opt_idx) != 0;
}

/**
 * @brief Read an integer or choice-index modpack config option by pack pointer and option index.
 */
static inline s8 mod_get_cfg_int(const ModInfo* pack, int opt_idx)
{
    return mod_config_get_value_ptr(pack, opt_idx);
}

#endif // MOD_API_H
