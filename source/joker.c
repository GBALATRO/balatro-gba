#include "joker.h"

#include "card.h"
#include "graphic_utils.h"
#include "item.h"
#include "mgba_logger.h"
#include "mod.h"
#include "pool.h"
#include "random.h"
#include "util.h"

// Tiles and palettes
#include "card_rarity_pal_gfx.h"

#include <maxmod.h>
#include <stdlib.h>
#include <string.h>
#include <tonc.h>

#define NUM_JOKER_PBS (JOKER_LAST_PB - JOKER_BASE_PB + 1)

#define FNV1A_32_OFFSET_BASIS 2166136261u
#define FNV1A_32_PRIME        16777619u

// Linker-generated bounds of the `.jokers` ROM pointer table (see gba_cart.ld)
extern const JokerInfo* const __jokers_start[];
extern const JokerInfo* const __jokers_end[];

// Compacted active Joker bank (<= 256) containing base Jokers + enabled modpacks only.
// Disabled modpacks are excluded so toggling them off frees active bank slots.
static EWRAM_DATA const JokerInfo* s_active_jokers[MAX_DEFINABLE_JOKERS];
static size_t s_active_joker_count = 0;

static JokerEffect s_shared_joker_effect = {0};

// Track used layers for joker sprites
static bool s_used_layers[MAX_ACTIVE_JOKERS] = {false};

// Key active joker palette banks by unique ROM palette pointer so independent mods never collide
static const unsigned short* s_joker_pb_pal_ptr[NUM_JOKER_PBS] = {NULL};
static int s_joker_pb_num_sprite_users[NUM_JOKER_PBS] = {0};

BITSET_DEFINE(s_rollable_jokers_bitset, MAX_DEFINABLE_JOKERS)
BITSET_DEFINE(s_run_unlocked_jokers_bitset, MAX_DEFINABLE_JOKERS)
BITSET_DEFINE(s_run_banned_jokers_bitset, MAX_DEFINABLE_JOKERS)

static int s_allow_duplicate_jokers_count = 0;

// Lookup table of Joker Rarity strings. Used to display at the bottom of the description screen.
static const char* JOKER_RARITY_STRINGS_LUT[MAX_RARITIES] =
    {"Common", "Uncommon", "Rare", "Legendary"};

static u32 s_hash_joker_name(const char* name);
static void s_joker_pb_add_sprite_user(int pb);
static void s_joker_pb_remove_sprite_user(int pb);
static int s_joker_pb_get_num_sprite_users(int joker_pb);
static int s_get_unused_joker_pb(void);
static int s_allocate_pb_if_needed(const unsigned short* pal);
static enum JokerRarity joker_get_random_rarity(enum RngSequence key);

size_t get_joker_rom_registry_size(void)
{
    return (size_t)(__jokers_end - __jokers_start);
}

const JokerInfo* get_joker_rom_registry_entry(int rom_idx)
{
    if (rom_idx < 0 || (size_t)rom_idx >= get_joker_rom_registry_size())
    {
        return NULL;
    }
    return __jokers_start[rom_idx];
}

size_t joker_get_base_registry_count(void)
{
    size_t rom_count = get_joker_rom_registry_size();
    size_t base_count = 0;
    for (size_t i = 0; i < rom_count; i++)
    {
        const JokerInfo* info = __jokers_start[i];
        if (info != NULL && info->owner_mod == NULL)
        {
            base_count++;
        }
    }
    return base_count;
}

void joker_rebuild_active_registry(void)
{
    size_t rom_count = get_joker_rom_registry_size();
    s_active_joker_count = 0;

    // Pass 1: Vanilla and standalone Jokers (owner_mod == NULL) always keep fixed IDs 0..52+
    for (size_t i = 0; i < rom_count && s_active_joker_count < MAX_DEFINABLE_JOKERS; i++)
    {
        const JokerInfo* info = __jokers_start[i];
        if (info != NULL && info->owner_mod == NULL)
        {
            s_active_jokers[s_active_joker_count++] = info;
        }
    }

    // Pass 2: Append only Jokers belonging to currently enabled modpacks
    for (size_t i = 0; i < rom_count; i++)
    {
        const JokerInfo* info = __jokers_start[i];
        if (info == NULL || info->owner_mod == NULL || !mod_is_enabled_ptr(info->owner_mod))
        {
            continue;
        }

        if (s_active_joker_count >= MAX_DEFINABLE_JOKERS)
        {
            MGBA_FUNC_WARN(
                "Active joker bank reached MAX_DEFINABLE_JOKERS (%d); skipping '%s'",
                MAX_DEFINABLE_JOKERS,
                info->name != NULL ? info->name : "?"
            );
            break;
        }

        s_active_jokers[s_active_joker_count++] = info;
    }

    joker_reset_rollable_jokers();
}

size_t get_joker_registry_size(void)
{
    return s_active_joker_count;
}

const JokerInfo* get_joker_registry_entry(int joker_id)
{
    if (joker_id < 0 || (size_t)joker_id >= s_active_joker_count)
    {
        return NULL;
    }
    return s_active_jokers[joker_id];
}

int joker_find_id_by_info(const JokerInfo* info)
{
    if (info == NULL)
    {
        return UNDEFINED;
    }

    for (size_t i = 0; i < s_active_joker_count; i++)
    {
        if (s_active_jokers[i] == info)
        {
            return (int)i;
        }
    }

    return UNDEFINED;
}

int joker_find_id_by_name(const char* name)
{
    if (name == NULL)
    {
        return UNDEFINED;
    }

    for (size_t i = 0; i < s_active_joker_count; i++)
    {
        const JokerInfo* info = s_active_jokers[i];
        if (info != NULL && info->name != NULL && strcmp(info->name, name) == 0)
        {
            return (int)i;
        }
    }

    return UNDEFINED;
}

static u32 s_hash_joker_name(const char* name)
{
    if (name == NULL)
    {
        return 0;
    }

    u32 hash = FNV1A_32_OFFSET_BASIS;
    while (*name != '\0')
    {
        hash ^= (u8)(*name++);
        hash *= FNV1A_32_PRIME;
    }

    return hash;
}

u32 joker_get_name_hash(int joker_id)
{
    const JokerInfo* info = get_joker_registry_entry(joker_id);
    if (info == NULL || info->name == NULL)
    {
        return 0;
    }

    return s_hash_joker_name(info->name);
}

int joker_resolve_saved_id(u32 saved_id, u32 saved_name_hash)
{
    if (saved_id < s_active_joker_count)
    {
        const JokerInfo* info = s_active_jokers[saved_id];
        if (info != NULL &&
            (saved_name_hash == 0 || s_hash_joker_name(info->name) == saved_name_hash))
        {
            return (int)saved_id;
        }
    }

    if (saved_name_hash != 0)
    {
        for (size_t i = 0; i < s_active_joker_count; i++)
        {
            const JokerInfo* info = s_active_jokers[i];
            if (info != NULL && s_hash_joker_name(info->name) == saved_name_hash)
            {
                return (int)i;
            }
        }
    }

    MGBA_FUNC_WARN(
        "Saved joker id %lu (hash 0x%08lX) not found in active registry",
        (unsigned long)saved_id,
        (unsigned long)saved_name_hash
    );
    return UNDEFINED;
}

JokerEffect* joker_get_shared_effect(void)
{
    s_shared_joker_effect = (JokerEffect){0};
    return &s_shared_joker_effect;
}

void joker_init(void)
{
    for (int i = 0; i < NUM_JOKER_PBS; i++)
    {
        s_joker_pb_pal_ptr[i] = NULL;
        s_joker_pb_num_sprite_users[i] = 0;
    }

    joker_rebuild_active_registry();
}

Joker* joker_new(u8 id)
{
    const JokerInfo* jinfo = get_joker_registry_entry(id);
    if (jinfo == NULL)
    {
        MGBA_FUNC_ERROR("Invalid joker id %d", id);
        return NULL;
    }

    Joker* joker = POOL_GET(Joker);
    GBAL_RETURN_IF_NULL(joker, NULL);

    joker->id = id;
    joker->value = jinfo->base_value;
    joker->rarity = jinfo->rarity;
    joker->scoring_state = 0;
    joker->persistent_state = 0;

    // initialize persistent Joker data if needed
    if (jinfo->joker_effect_func != NULL)
    {
        JokerEffect* joker_effect = NULL;
        jinfo->joker_effect_func(joker, NULL, JOKER_EVENT_ON_JOKER_CREATED, &joker_effect);
    }

    return joker;
}

void joker_destroy(Joker** joker)
{
    GBAL_RETURN_IF_NULL(joker, RET_NONE);
    POOL_FREE(Joker, *joker);
    *joker = NULL;
}

u32 joker_get_score_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    GBAL_RETURN_IF_NULL(joker, JOKER_EFFECT_FLAG_NONE);

    const JokerInfo* jinfo = get_joker_registry_entry(joker->id);
    if (jinfo == NULL || jinfo->joker_effect_func == NULL)
        return JOKER_EFFECT_FLAG_NONE;

    return jinfo->joker_effect_func(joker, scored_card, joker_event, joker_effect);
}

const char* joker_object_get_name(Item* joker_object)
{
    GBAL_RETURN_IF_NULL(joker_object, NULL);
    Joker* joker = ((JokerObject*)joker_object)->joker;
    GBAL_RETURN_IF_NULL(joker, NULL);
    const JokerInfo* info = get_joker_registry_entry(joker->id);
    GBAL_RETURN_IF_NULL(info, NULL);

    return info->name;
}

ItemDescSubtypeInfo joker_object_get_rarity_info(Item* joker_object)
{
    ItemDescSubtypeInfo subtype_info = ITEM_SUBTYPE_INFO_DEFAULT;

    GBAL_RETURN_IF_NULL(joker_object, subtype_info);
    GBAL_RETURN_IF_ASSERT_FAILS(joker_object->type == ITEM_TYPE_JOKER, subtype_info);

    Joker* joker = ((JokerObject*)joker_object)->joker;
    GBAL_RETURN_IF_NULL(joker, subtype_info);

    const JokerInfo* info = get_joker_registry_entry(joker->id);
    GBAL_RETURN_IF_NULL(info, subtype_info);

    u8 rarity = joker->rarity;
    if (rarity >= MAX_RARITIES)
    {
        MGBA_FUNC_ERROR(
            "Invalid Joker rarity value %d, should not exceed %d",
            rarity,
            MAX_RARITIES
        );
        return subtype_info;
    }

    // +1 to account for the mandatory transparency in Asperite color palettes
    u32 pal_base = 1 + 2 * rarity;
    subtype_info.main_color = card_rarity_pal_gfxPal[pal_base];       // even indices for shadows
    subtype_info.shadow_color = card_rarity_pal_gfxPal[pal_base + 1]; // odd ones for main colors
    subtype_info.name_str = JOKER_RARITY_STRINGS_LUT[rarity];

    return subtype_info;
}

int joker_get_buy_price(const Joker* joker)
{
    GBAL_RETURN_IF_NULL(joker, UNDEFINED);

    return joker->value;
}

int joker_get_sell_value(const Joker* joker)
{
    GBAL_RETURN_IF_NULL(joker, UNDEFINED);

    int sell_val = joker->value / 2;
    return (sell_val < 1) ? 1 : sell_val;
}

// JokerObject methods
JokerObject* joker_object_new(Joker* joker)
{
    GBAL_RETURN_IF_NULL(joker, NULL);

    const JokerInfo* info = get_joker_registry_entry(joker->id);
    GBAL_RETURN_IF_NULL(info, NULL);
    GBAL_RETURN_IF_NULL(info->tiles, NULL);

    JokerObject* joker_object = POOL_GET(JokerObject);
    GBAL_RETURN_IF_NULL(joker_object, NULL);

    sprite_object_init((SpriteObject*)joker_object);

    int layer = UNDEFINED;
    for (int i = MAX_ACTIVE_JOKERS - 1; i >= 0; i--)
    {
        if (!s_used_layers[i])
        {
            layer = i;
            s_used_layers[i] = true;
            break;
        }
    }

    if (layer == UNDEFINED)
    {
        MGBA_FUNC_ERROR("No free Joker Sprite layer");
        sprite_object_destroy((SpriteObject*)joker_object);
        POOL_FREE(JokerObject, joker_object);
        return NULL;
    }

    joker_object->joker = joker;
    joker_object->type = ITEM_TYPE_JOKER;
    joker_object->is_owned = false;

    int joker_pb = s_allocate_pb_if_needed(info->pal);
    Sprite* sprite = sprite_new(
        JOKER_SPRITE,
        ATTR0_SQUARE | ATTR0_4BPP | ATTR0_AFF,
        ATTR1_SIZE_32,
        joker_pb,
        layer
    );

    if (sprite == NULL)
    {
        MGBA_FUNC_ERROR("Failed to allocate sprite");
        if (s_joker_pb_get_num_sprite_users(joker_pb) == 0)
        {
            s_joker_pb_pal_ptr[joker_pb - JOKER_BASE_PB] = NULL;
        }
        s_used_layers[layer] = false;
        sprite_object_destroy((SpriteObject*)joker_object);
        POOL_FREE(JokerObject, joker_object);
        return NULL;
    }

    s_joker_pb_add_sprite_user(joker_pb);
    memcpy32(
        &tile_mem[TILE_MEM_OBJ_CHARBLOCK0_IDX][sprite_get_tid(sprite)],
        &info->tiles[info->sheet_idx * TILE_SIZE * JOKER_SPRITE_TILES],
        TILE_SIZE * JOKER_SPRITE_TILES
    );

    sprite_object_set_sprite((SpriteObject*)joker_object, sprite);
    return joker_object;
}

bool joker_object_refresh_gfx(JokerObject* joker_object, u8 new_sheet_idx)
{
    GBAL_RETURN_IF_NULL(joker_object, false);
    GBAL_RETURN_IF_NULL(joker_object->joker, false);

    Sprite* sprite = joker_object_get_sprite(joker_object);
    GBAL_RETURN_IF_NULL(sprite, false);

    const JokerInfo* info = get_joker_registry_entry(joker_object->joker->id);
    GBAL_RETURN_IF_NULL(info, false);
    GBAL_RETURN_IF_NULL(info->tiles, false);

    memcpy32(
        &tile_mem[TILE_MEM_OBJ_CHARBLOCK0_IDX][sprite_get_tid(sprite)],
        &info->tiles[new_sheet_idx * TILE_SIZE * JOKER_SPRITE_TILES],
        TILE_SIZE * JOKER_SPRITE_TILES
    );

    return true;
}

void joker_object_destroy(JokerObject** joker_object)
{
    if (joker_object == NULL || *joker_object == NULL)
        return;

    Sprite* sprite = joker_object_get_sprite(*joker_object);
    if (sprite != NULL)
    {
        s16 layer = sprite_get_layer(sprite) - sprite_type_get_starting_layer(JOKER_SPRITE);
        if (layer >= 0 && layer < MAX_ACTIVE_JOKERS)
        {
            s_used_layers[layer] = false;
        }
        int pb = sprite_get_pb(sprite);
        s_joker_pb_remove_sprite_user(pb);
        if (s_joker_pb_get_num_sprite_users(pb) == 0)
        {
            s_joker_pb_pal_ptr[pb - JOKER_BASE_PB] = NULL;
        }
    }

    sprite_object_destroy((SpriteObject*)(*joker_object));
    joker_destroy(&(*joker_object)->joker);
    POOL_FREE(JokerObject, *joker_object);
    *joker_object = NULL;
}

void joker_object_dispose(Item** joker_object_item)
{
    GBAL_RETURN_IF_NULL(joker_object_item, RET_NONE);
    GBAL_RETURN_IF_NULL(*joker_object_item, RET_NONE);
    GBAL_RETURN_IF_ASSERT_FAILS((*joker_object_item)->type == ITEM_TYPE_JOKER, RET_NONE);

    JokerObject* joker_object = (JokerObject*)(*joker_object_item);
    GBAL_RETURN_IF_NULL(joker_object->joker, RET_NONE);

    joker_set_rollable(joker_object->joker->id, true);

    joker_object_destroy(&joker_object);
    *joker_object_item = NULL;
}

int joker_object_print_description(Item* joker_object_item, Rect dest_rect)
{
    GBAL_RETURN_IF_NULL(joker_object_item, 0);
    GBAL_RETURN_IF_ASSERT_FAILS(joker_object_item->type == ITEM_TYPE_JOKER, 0);

    JokerObject* joker_object = (JokerObject*)(joker_object_item);
    GBAL_RETURN_IF_NULL(joker_object->joker, 0);

    Joker* joker = joker_object->joker;
    const JokerInfo* info = get_joker_registry_entry(joker->id);
    GBAL_RETURN_IF_NULL(info, 0);
    GBAL_RETURN_IF_NULL(info->joker_print_desc, 0);

    return info->joker_print_desc(joker, dest_rect);
}

void joker_object_shake(JokerObject* joker_object, mm_word sound_id)
{
    sprite_object_shake((SpriteObject*)joker_object, sound_id);
}

int joker_object_get_buy_price(Item* joker_object)
{
    GBAL_RETURN_IF_NULL(joker_object, UNDEFINED);
    GBAL_RETURN_IF_ASSERT_FAILS(joker_object->type == ITEM_TYPE_JOKER, UNDEFINED);

    return joker_get_buy_price(((JokerObject*)joker_object)->joker);
}

int joker_object_get_sell_price(Item* joker_object)
{
    GBAL_RETURN_IF_NULL(joker_object, UNDEFINED);
    GBAL_RETURN_IF_ASSERT_FAILS(joker_object->type == ITEM_TYPE_JOKER, UNDEFINED);

    return joker_get_sell_value(((JokerObject*)joker_object)->joker);
}

void joker_object_add_to_owned(Item* joker_object)
{
    GBAL_RETURN_IF_NULL(joker_object, RET_NONE);
    GBAL_RETURN_IF_ASSERT_FAILS(joker_object->type == ITEM_TYPE_JOKER, RET_NONE);

    add_joker((JokerObject*)joker_object);
    sprite_object_list_sort_layers(get_jokers_list(), false);
}

static bool s_is_joker_shop_eligible(int joker_id)
{
    const JokerInfo* info = get_joker_registry_entry(joker_id);
    if (info == NULL || joker_id < 0 || joker_id >= MAX_DEFINABLE_JOKERS)
    {
        return false;
    }

    if (bitset_get_idx(&s_run_banned_jokers_bitset, joker_id))
    {
        return false;
    }

    return info->rollable_in_shop || bitset_get_idx(&s_run_unlocked_jokers_bitset, joker_id);
}

void joker_set_rollable(int joker_id, bool rollable)
{
    const JokerInfo* info = get_joker_registry_entry(joker_id);
    if (info == NULL || joker_id < 0 || joker_id >= MAX_DEFINABLE_JOKERS)
    {
        return;
    }

    if (rollable && !s_is_joker_shop_eligible(joker_id))
    {
        return;
    }

    bitset_set_idx(&s_rollable_jokers_bitset, joker_id, rollable);
}

void joker_unlock_in_shop(int joker_id)
{
    const JokerInfo* info = get_joker_registry_entry(joker_id);
    if (info == NULL || joker_id < 0 || joker_id >= MAX_DEFINABLE_JOKERS)
    {
        return;
    }

    bitset_set_idx(&s_run_unlocked_jokers_bitset, joker_id, true);
    if (!bitset_get_idx(&s_run_banned_jokers_bitset, joker_id) && !is_joker_owned(joker_id))
    {
        bitset_set_idx(&s_rollable_jokers_bitset, joker_id, true);
    }
}

void joker_ban_in_shop(int joker_id)
{
    if (joker_id < 0 || joker_id >= MAX_DEFINABLE_JOKERS)
    {
        return;
    }

    bitset_set_idx(&s_run_banned_jokers_bitset, joker_id, true);
    bitset_set_idx(&s_rollable_jokers_bitset, joker_id, false);
}

void joker_add_allow_duplicates_source(int delta)
{
    s_allow_duplicate_jokers_count += delta;
    if (s_allow_duplicate_jokers_count < 0)
    {
        s_allow_duplicate_jokers_count = 0;
    }
}

void joker_reset_allow_duplicates_sources(void)
{
    s_allow_duplicate_jokers_count = 0;
}

bool joker_duplicates_allowed(void)
{
    return s_allow_duplicate_jokers_count > 0;
}

/**
 * @brief Computes the number of Jokers we can currently roll in the Shop.
 *         The Jokers we own is taken into account and can't be rolled again.
 */
static inline int get_num_rollable_jokers(void)
{
    return bitset_num_set_bits(&s_rollable_jokers_bitset);
}

/**
 * @brief Returns true if we can't roll any Joker
 */
static inline bool no_rollable_jokers(void)
{
    return bitset_is_empty(&s_rollable_jokers_bitset);
}

GBAL_UNUSED
static inline bool joker_is_rollable(int joker_id)
{
    return bitset_get_idx(&s_rollable_jokers_bitset, joker_id);
}

void joker_reset_rollable_jokers(void)
{
    size_t num_jokers = get_joker_registry_size();
    if (num_jokers > MAX_DEFINABLE_JOKERS)
    {
        MGBA_FUNC_WARN(
            "Registered jokers (%u) exceed MAX_DEFINABLE_JOKERS (%d)",
            (unsigned)num_jokers,
            MAX_DEFINABLE_JOKERS
        );
        num_jokers = MAX_DEFINABLE_JOKERS;
    }

    bitset_clear(&s_rollable_jokers_bitset);
    bitset_clear(&s_run_unlocked_jokers_bitset);
    bitset_clear(&s_run_banned_jokers_bitset);
    for (size_t i = 0; i < num_jokers; i++)
    {
        const JokerInfo* info = get_joker_registry_entry((int)i);
        if (info != NULL && info->rollable_in_shop)
        {
            bitset_set_idx(&s_rollable_jokers_bitset, (int)i, true);
        }
    }

    mod_notify_run_reset();
}

int joker_roll_id(enum JokerRarity joker_rarity, enum RngSequence key)
{
    int fallback_joker_id = BASIC_JOKER_ID;

    if (joker_duplicates_allowed())
    {
        size_t reg_size = get_joker_registry_size();
        if (reg_size == 0)
        {
            return fallback_joker_id;
        }

        u8 matching_joker_ids[MAX_DEFINABLE_JOKERS];
        int match_count = 0;

        for (size_t i = 0; i < reg_size && i < MAX_DEFINABLE_JOKERS; i++)
        {
            const JokerInfo* info = get_joker_registry_entry((int)i);
            if (info != NULL && info->rarity == joker_rarity && s_is_joker_shop_eligible((int)i))
            {
                matching_joker_ids[match_count++] = (u8)i;
            }
        }

        if (match_count <= 0)
        {
            MGBA_FUNC_WARN("No duplicate-eligible joker id of rarity %d", joker_rarity);
            return fallback_joker_id;
        }

        return matching_joker_ids[rng_get_u32(key) % match_count];
    }

    // Now determine how many jokers are available based on the rarity
    int jokers_avail_size = get_num_rollable_jokers();

    if (jokers_avail_size == 0)
    {
        MGBA_FUNC_WARN("Absolutely no rollable jokers left");
        return fallback_joker_id;
    }

    u8 matching_joker_ids[jokers_avail_size];
    int match_count = 0;

    BitsetItr itr = bitset_itr_create(&s_rollable_jokers_bitset);

    int joker_id = fallback_joker_id;
    while ((joker_id = bitset_itr_next(&itr)) != UNDEFINED)
    {
        const JokerInfo* info = get_joker_registry_entry(joker_id);
        if (info != NULL && info->rarity == joker_rarity)
        {
            matching_joker_ids[match_count++] = (u8)joker_id;
        }
    }

    if (match_count <= 0)
    {
        MGBA_FUNC_WARN("No rollable joker id of rarity %d", joker_rarity);
        return fallback_joker_id;
    }

    return matching_joker_ids[rng_get_u32(key) % match_count];
}

Item* joker_object_roll_new(enum RngSequence key)
{
    int joker_id = 0;
#ifdef TEST_JOKER_ID0 // Allow defining an ID for a joker to always appear in shop and be tested
    if (joker_is_rollable(TEST_JOKER_ID0))
    {
        joker_id = TEST_JOKER_ID0;
    }
    else
#endif
#ifdef TEST_JOKER_ID1
        if (joker_is_rollable(TEST_JOKER_ID1))
    {
        joker_id = TEST_JOKER_ID1;
    }
    else
#endif
    {
        joker_id = joker_roll_id(joker_get_random_rarity(key), key);
    }

    Joker* joker = joker_new(joker_id);
    GBAL_RETURN_IF_NULL(joker, NULL);

    Item* joker_object = (Item*)joker_object_new(joker);
    if (joker_object == NULL)
    {
        MGBA_FUNC_ERROR("Failed to create JokerObject of ID %d", joker_id);
        joker_destroy(&joker);
        return NULL;
    }

    joker_set_rollable(joker_id, false);

    return joker_object;
}

/**
 * @brief Get a random rarity a Joker will be rolled from
 *
 * @param key to the RNG sequence used
 * @return a random Joker rarity
 */
static inline enum JokerRarity joker_get_random_rarity(enum RngSequence key)
{
    enum JokerRarity joker_rarity = 0;
    int rarity_roll = rng_get_u32(key) % 100;
    if (rarity_roll < COMMON_JOKER_CHANCE)
    {
        joker_rarity = COMMON_JOKER;
    }
    else if (rarity_roll < COMMON_JOKER_CHANCE + UNCOMMON_JOKER_CHANCE)
    {
        joker_rarity = UNCOMMON_JOKER;
    }
    else if (rarity_roll < COMMON_JOKER_CHANCE + UNCOMMON_JOKER_CHANCE + RARE_JOKER_CHANCE)
    {
        joker_rarity = RARE_JOKER;
    }
    else if (rarity_roll < COMMON_JOKER_CHANCE + UNCOMMON_JOKER_CHANCE + RARE_JOKER_CHANCE +
                               LEGENDARY_JOKER_CHANCE)
    {
        joker_rarity = LEGENDARY_JOKER;
    }

    return joker_rarity;
}

Sprite* joker_object_get_sprite(JokerObject* joker_object)
{
    if (joker_object == NULL)
        return NULL;
    return sprite_object_get_sprite((SpriteObject*)joker_object);
}

static void s_joker_pb_add_sprite_user(int pb)
{
    int pb_idx = pb - JOKER_BASE_PB;
    if (pb_idx < 0 || pb_idx >= NUM_JOKER_PBS)
        return;

    s_joker_pb_num_sprite_users[pb_idx]++;
}

static void s_joker_pb_remove_sprite_user(int pb)
{
    int pb_idx = pb - JOKER_BASE_PB;
    if (pb_idx < 0 || pb_idx >= NUM_JOKER_PBS)
        return;

    int num_sprite_users = s_joker_pb_num_sprite_users[pb_idx];
    s_joker_pb_num_sprite_users[pb_idx] = max(0, num_sprite_users - 1);
}

static int s_joker_pb_get_num_sprite_users(int joker_pb)
{
    int pb_idx = joker_pb - JOKER_BASE_PB;
    if (pb_idx < 0 || pb_idx >= NUM_JOKER_PBS)
        return 0;

    return s_joker_pb_num_sprite_users[pb_idx];
}

static int s_get_unused_joker_pb(void)
{
    for (int i = 0; i < NUM_JOKER_PBS; i++)
    {
        if (s_joker_pb_num_sprite_users[i] == 0)
        {
            return (i + JOKER_BASE_PB);
        }
    }

    return UNDEFINED;
}

static int s_allocate_pb_if_needed(const unsigned short* pal)
{
    if (pal == NULL)
    {
        return JOKER_BASE_PB;
    }

    // Reuse an active palette bank already loaded with this exact ROM palette
    for (int i = 0; i < NUM_JOKER_PBS; i++)
    {
        if (s_joker_pb_num_sprite_users[i] > 0 && s_joker_pb_pal_ptr[i] == pal)
        {
            return (i + JOKER_BASE_PB);
        }
    }

    // Allocate a free palette bank
    int joker_pb = s_get_unused_joker_pb();
    if (joker_pb == UNDEFINED)
    {
        MGBA_FUNC_WARN("Ran out of joker palette banks, defaulting to JOKER_BASE_PB");
        return JOKER_BASE_PB;
    }

    s_joker_pb_pal_ptr[joker_pb - JOKER_BASE_PB] = pal;
    memcpy16(&pal_obj_mem[PAL_ROW_LEN * joker_pb], pal, PAL_ROW_LEN);

    return joker_pb;
}
