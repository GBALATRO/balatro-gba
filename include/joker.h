/**
 * @file joker.h
 *
 * @brief Functions relative to the handling of Jokers
 */
#ifndef JOKER_H
#define JOKER_H

#include "card.h"
#include "game.h"
#include "graphic_utils.h"
#include "item.h"
#include "random.h"

#include <maxmod.h>

#define MAX_DEFINABLE_JOKERS 256

// Pack the enum into a u8 so that the Joker struct uses as little memory as possible
enum JokerRarity : u8
{
    COMMON_JOKER,
    UNCOMMON_JOKER,
    RARE_JOKER,
    LEGENDARY_JOKER,
    MAX_RARITIES
};

// Percent chance to get a joker of each rarity
// Note that this deviates slightly from the Balatro wiki to allow legendary
// jokers to appear without spectral cards implemented
#define COMMON_JOKER_CHANCE    70
#define UNCOMMON_JOKER_CHANCE  25
#define RARE_JOKER_CHANCE      5
#define LEGENDARY_JOKER_CHANCE 0

// These are the common Joker Events. Special Joker behaviour will be checked on a
// Joker per Joker basis (see if it's there, then do something, e.g. Pareidolia, Baseball Card)
enum JokerEvent
{
    JOKER_EVENT_ON_JOKER_CREATED, // Triggers only once when the Joker is created, mainly used for
                                  // data initialization
    JOKER_EVENT_ON_HAND_PLAYED,   // Triggers only once when the hand is played and before the cards
                                  // are scored
    JOKER_EVENT_ON_CARD_SCORED,   // Triggers when a played card scores (e.g. Walkie Talkie,
                                  // Fibonnacci...)
    JOKER_EVENT_ON_CARD_SCORED_END, // Triggers after the card has finishd scoring (e.g. retrigger
                                    // Jokers)
    JOKER_EVENT_ON_CARD_HELD,       // Triggers when going through held cards
    JOKER_EVENT_ON_CARD_HELD_END,   // Triggers after a held card finishes scoring (e.g. Mime)
    JOKER_EVENT_INDEPENDENT, // Joker will trigger normally, when Jokers are scored (e.g. base
                             // Joker)
    JOKER_EVENT_ON_HAND_SCORED_END, // Triggers when entire hand has finished scoring (e.g. food
                                    // Jokers)
    JOKER_EVENT_ON_HAND_DISCARDED,  // Triggers once when discarding a hand (e.g. Green Joker)
    JOKER_EVENT_ON_CARD_DISCARDED,  // Triggers for each discarded card (e.g. Hit the Road)
    JOKER_EVENT_ON_ROUND_END,       // Triggers at the end of the round (e.g. Rocket, Golden Joker)
    JOKER_EVENT_ON_BLIND_SELECTED,  // Triggers when selecting a blind (e.g. Dagger, Burglar,
                                    // Madness)
    JOKER_EVENT_ON_SHOP_REROLL,     // Triggers when rerolling the shop (e.g. Flash Card)
    JOKER_EVENT_ON_JOKER_ACQUIRED,  // Triggers on this Joker when added to owned Jokers
    JOKER_EVENT_ON_JOKER_REMOVED,   // Triggers on this Joker when removed from owned Jokers
    JOKER_EVENT_ON_JOKER_SOLD,      // Triggers on this Joker after it is sold (e.g. Invisible)
    JOKER_EVENT_ON_DEATH_PREVENT,   // Triggers when out of hands and below blind requirement (e.g.
                                    // Mr. Bones)
};

// These are flags that can be combined into a single u32 and returned by
// JokerEffect functions to indicate which fields of the output JokerEffect are valid

#define JOKER_EFFECT_FLAG_NONE          0
#define JOKER_EFFECT_FLAG_CHIPS         (1 << 0)
#define JOKER_EFFECT_FLAG_MULT          (1 << 1)
#define JOKER_EFFECT_FLAG_XMULT         (1 << 2)
#define JOKER_EFFECT_FLAG_MONEY         (1 << 3)
#define JOKER_EFFECT_FLAG_RETRIGGER     (1 << 4)
#define JOKER_EFFECT_FLAG_EXPIRE        (1 << 5)
#define JOKER_EFFECT_FLAG_MESSAGE       (1 << 6)
#define JOKER_EFFECT_FLAG_XMULT_TENTHS  (1 << 7)
#define JOKER_EFFECT_FLAG_PREVENT_DEATH (1 << 8)

// Jokers in the game
#define BASIC_JOKER_ID        0 // AKA "Joker" or "Jimbo"
#define STENCIL_JOKER_ID      15
#define SHORTCUT_JOKER_ID     48
#define BRAINSTORM_JOKER_ID   41
#define PAREIDOLIA_JOKER_ID   46
#define FOUR_FINGERS_JOKER_ID 50
#define BLUEPRINT_JOKER_ID    52

typedef struct Joker
{
    u8 id; // Unique ID for the joker, used to identify different jokers
    u8 value;
    enum JokerRarity rarity;

    // General purpose values that are interpreted differently for each Joker (scaling, last
    // retriggered card, etc...)
    s32 scoring_state;
    s32 persistent_state;
} Joker;

typedef struct JokerObject
{
    Item; // First member struct inheritance
    Joker* joker;
} JokerObject;

typedef struct // These jokers are triggered after the played hand has finished scoring.
{
    u32 chips;
    u32 mult;
    u32 xmult;
    u32 xmult_tenths; // Fixed-point XMult in tenths (e.g. 15 = X1.5, 12 = X1.2)
    int money;
    bool retrigger; // Retrigger played hand (e.g. "Dusk" joker, even though on the wiki it says "On
                    // Scored" it makes more sense to have it here)
    bool expire;    // Will make the Joker expire/destry itself if true (i.e. Bananas and fully
                    // consumed Food Jokers)
    char* message;  // Used to send custom messages e.g. "Extinct!" or "Again!"
} JokerEffect;

// JokerEffectFuncs take in a joker that will be scored, a scored_card that is not NULL when related
// to the given joker_event, and output a joker_effect storing the effects of the scored joker They
// return a set of flags indicating what fields of the joker_effect are valid to access
typedef u32 (*JokerEffectFunc)(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
);

typedef int (*JokerDescFunc)(Joker* joker, Rect dest_rect);

struct ModInfo;

typedef struct
{
    const char* name;
    enum JokerRarity rarity;
    u8 base_value;
    u8 sheet_idx;
    bool is_desc_dynamic; // Is the little variable description at the bottom dynamic?
                          // Only used by the Misprint joker for now
    bool rollable_in_shop;
    const unsigned int* tiles;
    const unsigned short* pal;
    const struct ModInfo* owner_mod; // NULL for vanilla / standalone Jokers
    JokerDescFunc joker_print_desc;
    JokerEffectFunc joker_effect_func;
} JokerInfo;

/**
 * @brief Register a Joker into a named `.jokers.*` ROM linker section.
 *
 * The linker script sorts `.jokers.*` lexicographically so vanilla jokers
 * (`.jokers.00_vanilla.*`) keep fixed IDs while mod jokers (`.jokers.50_mod.*`)
 * append deterministically after them.
 */
#define REGISTER_JOKER_IN_SECTION(                    \
    section_name,                                     \
    sym,                                              \
    name_,                                            \
    rarity_,                                          \
    base_value_,                                      \
    is_desc_dynamic_,                                 \
    rollable_in_shop_,                                \
    tiles_,                                           \
    pal_,                                             \
    sheet_idx_,                                       \
    owner_mod_,                                       \
    desc_func_,                                       \
    effect_func_                                      \
)                                                     \
    static const JokerInfo sym##_joker_info = {       \
        .name = (name_),                              \
        .rarity = (rarity_),                          \
        .base_value = (base_value_),                  \
        .sheet_idx = (sheet_idx_),                    \
        .is_desc_dynamic = (is_desc_dynamic_),        \
        .rollable_in_shop = (rollable_in_shop_),      \
        .tiles = (tiles_),                            \
        .pal = (pal_),                                \
        .owner_mod = (owner_mod_),                    \
        .joker_print_desc = (desc_func_),             \
        .joker_effect_func = (effect_func_),          \
    };                                                \
    static const JokerInfo* const sym##_joker_reg_ptr \
        __attribute__((section(section_name), used)) = &sym##_joker_info

/**
 * @brief Register a standalone shop-rollable mod Joker into `.jokers.50_mod.*`.
 */
#define REGISTER_JOKER(         \
    sym,                        \
    name_,                      \
    rarity_,                    \
    base_value_,                \
    tiles_,                     \
    pal_,                       \
    sheet_idx_,                 \
    desc_func_,                 \
    effect_func_                \
)                               \
    REGISTER_JOKER_IN_SECTION(  \
        ".jokers.50_mod." #sym, \
        sym,                    \
        name_,                  \
        rarity_,                \
        base_value_,            \
        false,                  \
        true,                   \
        tiles_,                 \
        pal_,                   \
        sheet_idx_,             \
        NULL,                   \
        desc_func_,             \
        effect_func_            \
    )

const JokerInfo* get_joker_registry_entry(int joker_id);
size_t get_joker_registry_size(void);

/**
 * @brief Total number of Jokers linked into the ROM `.jokers` section (including disabled packs).
 */
size_t get_joker_rom_registry_size(void);

/**
 * @brief Retrieve a raw ROM `.jokers` entry by ROM index, or NULL if out of bounds.
 */
const JokerInfo* get_joker_rom_registry_entry(int rom_idx);

/**
 * @brief Number of base/unowned Jokers (`owner_mod == NULL`) always present in the active bank.
 */
size_t joker_get_base_registry_count(void);

/**
 * @brief Rebuild the compacted active Joker bank (`<= MAX_DEFINABLE_JOKERS`) from base Jokers
 *        plus currently enabled modpacks, excluding disabled modpacks entirely.
 */
void joker_rebuild_active_registry(void);

/**
 * @brief Find a registered Joker's runtime ID from its static @ref JokerInfo pointer.
 *
 * @param info Pointer to the registered @ref JokerInfo entry.
 * @return Registry ID (`0..size-1`), or `UNDEFINED` if not found.
 */
int joker_find_id_by_info(const JokerInfo* info);

/**
 * @brief Find a registered Joker's runtime ID by its display name.
 *
 * @param name Null-terminated Joker name to look up.
 * @return Registry ID (`0..size-1`), or `UNDEFINED` if not found.
 */
int joker_find_id_by_name(const char* name);

/**
 * @brief Compute a deterministic 32-bit FNV-1a hash of a registered Joker's name.
 *
 * @param joker_id Registry ID of the Joker.
 * @return 32-bit hash, or `0` if @p joker_id is invalid.
 */
u32 joker_get_name_hash(int joker_id);

/**
 * @brief Resolve a saved Joker ID against the currently linked Joker registry.
 *
 * Validates @p saved_id using @p saved_name_hash and falls back to scanning by hash
 * if mods were added, removed, or reordered since the save was written.
 *
 * @param saved_id Saved registry ID.
 * @param saved_name_hash Saved 32-bit FNV-1a hash of the Joker's name.
 * @return Resolved registry ID, or `UNDEFINED` if the Joker is no longer linked.
 */
int joker_resolve_saved_id(u32 saved_id, u32 saved_name_hash);

/**
 * @brief Zero and return the shared temporary @ref JokerEffect buffer for effect callbacks.
 *
 * @return Pointer to a zero-initialized @ref JokerEffect struct.
 */
JokerEffect* joker_get_shared_effect(void);

void joker_init(void);

Joker* joker_new(u8 id);
void joker_destroy(Joker** joker);

// Unique effects like "Four Fingers" or "Credit Card" will be hard coded into game.c with a
// conditional check for the joker ID from the players owned jokers game.c should probably be
// restructured so most of the variables in it are moved to some sort of global variable header file
// so they can be easily accessed and modified for the jokers
u32 joker_get_score_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
);

/**
 * @brief Returns the sell value of the joker
 * @param joker Pointer to the joker - if NULL returns UNDEFINED
 * @return UNDEFINED if error occurred, the joker's sell value otherwise
 */
int joker_get_sell_value(const Joker* joker);

/**
 * @brief Returns the buy price of the joker
 * @param joker Pointer to the joker - if NULL returns UNDEFINED
 * @return UNDEFINED if error occurred, the joker's sell value otherwise
 */
int joker_get_buy_price(const Joker* joker);

/**
 * @brief Get Joker name
 *
 * @param joker_object the Joker we want to get the name of
 * @return const string containing the name of the Joker, NULL if joker data is invalid
 */
const char* joker_object_get_name(Item* joker_object);

/**
 * @brief Get Joker rarity name and associated panel color.
 *
 * @param joker_object pointer to a JokerObject we need the rarity's info of
 * @return struct containing values of all info on this Joker's rarity
 *
 * @sa item_get_subtype_info
 */
ItemDescSubtypeInfo joker_object_get_rarity_info(Item* joker_object);

JokerObject* joker_object_new(Joker* joker);
void joker_object_destroy(JokerObject** joker_object);

/**
 * @brief Reload a JokerObject's tile data from a different frame in its spritesheet.
 *
 * @param joker_object Target JokerObject whose sprite tiles should be updated.
 * @param new_sheet_idx 0-based sprite index within the Joker's tiles array.
 * @return true on success, false if inputs or graphics data are invalid.
 */
bool joker_object_refresh_gfx(JokerObject* joker_object, u8 new_sheet_idx);

// This doesn't actually score anything, it just performs an animation and plays a sound effect
void joker_object_shake(JokerObject* joker_object, mm_word sound_id);

/**
 * @brief Returns the buy price of the joker object.
 *
 * @param joker_object the joker object whose price to return.
 *
 * @return UNDEFINED in case of error, the buy price of the joker otherwise.
 */
int joker_object_get_buy_price(Item* joker_object);

/**
 * @brief Returns the sell price of the joker object.
 *
 * @param joker_object the joker object whose price to return.
 *
 * @return UNDEFINED in case of error, the sell price of the joker otherwise.
 */
int joker_object_get_sell_price(Item* joker_object);

// TODO: Move to an owned_jokers.c/.h file?
/**
 * @brief Add a Joker to the list of owned Jokers and place it in the joker row.
 *
 * @param joker_object The JokerObject to add cast to Item*
 */
void joker_object_add_to_owned(Item* joker_object);

/**
 * @brief Destroy a JokerObject item, free its resources, and make it available to be rolled.
 *
 * @param joker_object Pointer to the JokerObject Item* to destroy; set to NULL.
 */
void joker_object_dispose(Item** joker_object);

/**
 * @brief Print the description of the requested Joker centered within the specified Rect
 *
 * @param joker_object Joker to print the description of
 * @param dest_rect Rectangular region the description must fit in. In case the text is too big, it
 *                   will overflow downwards while still respecting left and right boundaries.
 *
 * @return the number of lines the description was actually printed on
 */
int joker_object_print_description(Item* joker_object, Rect dest_rect);

/**
 * @brief Rolls a random Joker among the available ones of a certain rarity
 *
 * @param joker_rarity the rarity of the joker we want to roll
 * @param key to the RNG sequence used
 *
 * @return rolled Joker ID, defaults to @ref BASIC_JOKER_ID if there are no rollable jokers
 *         of @p joker_rarity
 */
int joker_roll_id(enum JokerRarity joker_rarity, enum RngSequence key);

/**
 * @brief Set whether a Joker is available to be rolled for the shop, packs, etc.
 *
 * @param joker_id The ID of the joker whose availability to set.
 * @param rollable true to make it rollable, false otherwise.
 */
void joker_set_rollable(int joker_id, bool rollable);

/**
 * @brief Unlock a normally non-rollable Joker (e.g. Cavendish) in the shop for the rest of this
 *        run and mark it rollable immediately unless currently banned or owned.
 */
void joker_unlock_in_shop(int joker_id);

/**
 * @brief Permanently ban a Joker (e.g. extinct Gros Michel) from the shop for the rest of this run.
 */
void joker_ban_in_shop(int joker_id);

/**
 * @brief Increment or decrement the active count of duplicate-joker sources (e.g. Showman).
 */
void joker_add_allow_duplicates_source(int delta);

/**
 * @brief Reset duplicate-joker source counter (called on new run init).
 */
void joker_reset_allow_duplicates_sources(void);

/**
 * @brief Returns true if duplicate Jokers are currently allowed to appear in shop rolls.
 */
bool joker_duplicates_allowed(void);

/**
 * @brief Reset rollable jokers to include all jokers in the registry.
 */
void joker_reset_rollable_jokers(void);

/**
 * @brief Roll and create a new JokerObject item.
 *
 * @param key to the RNG sequence that will be used to roll the Joker ID.
 *
 * @return Newly created `Item*` (JokerObject) or NULL if none available.
 */
Item* joker_object_roll_new(enum RngSequence key);

Sprite* joker_object_get_sprite(JokerObject* joker_object);

#endif // JOKER_H
