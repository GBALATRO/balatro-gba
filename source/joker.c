#include "joker.h"

#include "card.h"
#include "graphic_utils.h"
#include "item.h"
#include "mgba_logger.h"
#include "pool.h"
#include "random.h"
#include "util.h"

// Tiles and palettes
#include "card_rarity_pal_gfx.h"
#include "joker_gfx.h"

#include <maxmod.h>
#include <stdlib.h>
#include <string.h>
#include <tonc.h>

// what it was before (MAX_DEFINEABLE_JOKERS / JOKERS_PER_SPRITESHEET)
#define MAX_NUM_JOKERS_SPRITESHEETS 75

static const unsigned int* joker_gfxTiles[] = {
#define DEF_JOKER_GFX(idx) joker_gfx##idx##Tiles,
#include "../include/def_joker_gfx_table.h"
#undef DEF_JOKER_GFX
};
static const unsigned short* joker_gfxPal[] = {
#define DEF_JOKER_GFX(idx) joker_gfx##idx##Pal,
#include "def_joker_gfx_table.h"
#undef DEF_JOKER_GFX
};

// Track used layers for joker sprites
static bool s_used_layers[MAX_ACTIVE_JOKERS] = {false};

// Maps the spritesheet index to the palette bank index allocated to it.
// Spritesheets that were not allocated are
static int s_joker_spritesheet_pb_map[MAX_NUM_JOKERS_SPRITESHEETS];
static int s_joker_pb_num_sprite_users[JOKER_LAST_PB - JOKER_BASE_PB + 1] = {0};

BITSET_DEFINE(s_rollable_jokers_bitset, MAX_DEFINABLE_JOKERS)

// See linked issue for context of maps
// https://github.com/GBALATRO/balatro-gba/issues/274#issue-3685075538

// clang-format off
// Map of Joker ID -> Spritesheet idx
static const int JOKER_ID_TO_SPRITE_MAP[] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1, 1,
    2, 2,
    3, 3, 3, 3, 3,
    4, 4, 4, 4, 4,
    5, 5, 5, 5,
    6, 6, 6, 6,
    7, 7,
    8, 8,
    9,
    10,
    11,
    12,
    13,
    14,
    15,
    16,
    17,
};

// Map of Spritesheet idx -> first Joker ID in sheet
// This is used to determine the sprite index of a Joker's sprite
// within its spritesheet by substracting its ID to this starting ID.
// Notice how spritesheets with only one Joker have sequential starting IDs.
static const int SPRITESHEET_IDX_TO_STARTING_JOKER_ID[] = {
     0, 18, 20, 22, 27, 32, 36, 40, 42, 44,
    45, 46, 47, 48, 49, 50, 51, 52
};

// Lookup table of Joker Rarity strings. Used to display at the bottom of the description screen.
static const char* JOKER_RARITY_STRINGS_LUT[MAX_RARITIES] = {
    "Common", "Uncommon", "Rare", "Legendary"
};
// clang-format on

static int s_get_num_spritesheets(void);
static int s_joker_get_spritesheet_idx(u8 joker_id);
static int s_joker_get_sprite_idx_in_sheet(u8 joker_id, int spritesheet_idx);
static void s_joker_pb_add_sprite_user(int pb);
static void s_joker_pb_remove_sprite_user(int pb);
static int s_joker_pb_get_num_sprite_users(int joker_pb);
static int s_get_unused_joker_pb(void);
static int s_allocate_pb_if_needed(u8 joker_id);
static enum JokerRarity joker_get_random_rarity(enum RngSequence key);

void joker_init()
{
    // This should init once only so no need to free
    int num_spritesheets = s_get_num_spritesheets();

    for (int i = 0; i < num_spritesheets; i++)
    {
        s_joker_spritesheet_pb_map[i] = UNDEFINED;
    }
}

Joker* joker_new(u8 id)
{
    if (id >= get_joker_registry_size())
    {
        MGBA_FUNC_ERROR("Invalid joker id %d", id);
        return NULL;
    }

    Joker* joker = POOL_GET(Joker);
    GBAL_RETURN_IF_NULL(joker, NULL);

    const JokerInfo* jinfo = get_joker_registry_entry(id);

    joker->id = id;
    joker->value = jinfo->base_value;
    joker->rarity = jinfo->rarity;
    joker->scoring_state = 0;
    joker->persistent_state = 0;

    // initialize persistent Joker data if needed
    JokerEffect* joker_effect = NULL;
    jinfo->joker_effect_func(joker, NULL, JOKER_EVENT_ON_JOKER_CREATED, &joker_effect);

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
    const JokerInfo* jinfo = get_joker_registry_entry(joker->id);
    if (!jinfo)
        return JOKER_EFFECT_FLAG_NONE;

    return jinfo->joker_effect_func(joker, scored_card, joker_event, joker_effect);
}

const char* joker_object_get_name(Item* joker_object)
{
    GBAL_RETURN_IF_NULL(joker_object, NULL);
    Joker* joker = ((JokerObject*)joker_object)->joker;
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

    return joker->value / 2;
}

// JokerObject methods
JokerObject* joker_object_new(Joker* joker)
{
    GBAL_RETURN_IF_NULL(joker, NULL);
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

    int tid_slot = sprite_type_alloc_tid_slot(JOKER_SPRITE);
    if (tid_slot == UNDEFINED)
    {
        MGBA_FUNC_ERROR("Cannot allocate new Joker Sprite");
        s_used_layers[layer] = false;
        sprite_object_destroy((SpriteObject*)joker_object);
        POOL_FREE(JokerObject, joker_object);
        return NULL;
    }

    int tile_index = tid_slot_to_tid(JOKER_SPRITE, tid_slot);
    int joker_spritesheet_idx = s_joker_get_spritesheet_idx(joker->id);
    int joker_idx = s_joker_get_sprite_idx_in_sheet(joker->id, joker_spritesheet_idx);
    int joker_pb = s_allocate_pb_if_needed(joker->id);
    Sprite* sprite = sprite_new(
        JOKER_SPRITE,
        ATTR0_SQUARE | ATTR0_4BPP | ATTR0_AFF,
        ATTR1_SIZE_32,
        tile_index,
        joker_pb,
        layer
    );
    if (sprite == NULL)
    {
        MGBA_FUNC_ERROR("Unexpected sprite == NULL");
        // TODO: Remove sprite user?
        if (s_joker_pb_get_num_sprite_users(joker_pb) == 0)
            s_joker_spritesheet_pb_map[joker_spritesheet_idx] = UNDEFINED;
        sprite_type_free_tid_slot(JOKER_SPRITE, tid_slot);
        s_used_layers[layer] = false;
        sprite_object_destroy((SpriteObject*)joker_object);
        POOL_FREE(JokerObject, joker_object);
        return NULL;
    }

    s_joker_pb_add_sprite_user(joker_pb);
    memcpy32(
        &tile_mem[TILE_MEM_OBJ_CHARBLOCK0_IDX][tile_index],
        &joker_gfxTiles[joker_spritesheet_idx][joker_idx * TILE_SIZE * JOKER_SPRITE_TILES],
        TILE_SIZE * JOKER_SPRITE_TILES
    );

    sprite_object_set_sprite((SpriteObject*)joker_object, sprite);
    return joker_object;
}

void joker_object_destroy(JokerObject** joker_object)
{
    if (joker_object == NULL || *joker_object == NULL)
        return;

    s16 layer = sprite_get_layer(joker_object_get_sprite(*joker_object)) -
                sprite_type_get_starting_layer(JOKER_SPRITE);
    s_used_layers[layer] = false;
    s_joker_pb_remove_sprite_user(sprite_get_pb(joker_object_get_sprite(*joker_object)));
    if (s_joker_pb_get_num_sprite_users((sprite_get_pb(joker_object_get_sprite(*joker_object)))) ==
        0)
    {
        s_joker_spritesheet_pb_map[s_joker_get_spritesheet_idx((*joker_object)->joker->id)] =
            UNDEFINED;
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

void joker_set_rollable(int joker_id, bool rollable)
{
    bitset_set_idx(&s_rollable_jokers_bitset, joker_id, rollable);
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
    int num_jokers = get_joker_registry_size();

    bitset_clear(&s_rollable_jokers_bitset);
    for (int i = 0; i < num_jokers; i++)
    {
        bitset_set_idx(&s_rollable_jokers_bitset, i, true);
    }
}

int joker_roll_id(enum JokerRarity joker_rarity, enum RngSequence key)
{
    // Now determine how many jokers are available based on the rarity
    int jokers_avail_size = get_num_rollable_jokers();
    int fallback_joker_id = BASIC_JOKER_ID;

    if (jokers_avail_size == 0)
    {
        MGBA_FUNC_WARN("Absolutely no rollable jokers left");
        return fallback_joker_id;
    }

    int matching_joker_ids[jokers_avail_size];
    int match_count = 0;

    BitsetItr itr = bitset_itr_create(&s_rollable_jokers_bitset);

    int joker_id = fallback_joker_id;
    while ((joker_id = bitset_itr_next(&itr)) != UNDEFINED)
    {
        const JokerInfo* info = get_joker_registry_entry(joker_id);
        if (info->rarity == joker_rarity)
        {
            matching_joker_ids[match_count++] = joker_id;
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

static int s_get_num_spritesheets()
{
    return MAX_NUM_JOKERS_SPRITESHEETS;
}

static int s_joker_get_spritesheet_idx(u8 joker_id)
{
    return JOKER_ID_TO_SPRITE_MAP[joker_id];
}

static int s_joker_get_sprite_idx_in_sheet(u8 joker_id, int spritesheet_idx)
{
    return joker_id - SPRITESHEET_IDX_TO_STARTING_JOKER_ID[JOKER_ID_TO_SPRITE_MAP[joker_id]];
}

static void s_joker_pb_add_sprite_user(int pb)
{
    s_joker_pb_num_sprite_users[pb - JOKER_BASE_PB]++;
}

static void s_joker_pb_remove_sprite_user(int pb)
{
    int num_sprite_users = s_joker_pb_num_sprite_users[pb - JOKER_BASE_PB];
    s_joker_pb_num_sprite_users[pb - JOKER_BASE_PB] = max(0, num_sprite_users - 1);
}

static int s_joker_pb_get_num_sprite_users(int joker_pb)
{
    return s_joker_pb_num_sprite_users[joker_pb - JOKER_BASE_PB];
}

static int s_get_unused_joker_pb()
{
    for (int i = 0; i < NUM_ELEM_IN_ARR(s_joker_pb_num_sprite_users); i++)
    {
        if (s_joker_pb_num_sprite_users[i] == 0)
        {
            return (i + JOKER_BASE_PB);
        }
    }

    return UNDEFINED;
}

static int s_allocate_pb_if_needed(u8 joker_id)
{
    int joker_spritesheet_idx = s_joker_get_spritesheet_idx(joker_id);
    int joker_pb = s_joker_spritesheet_pb_map[joker_spritesheet_idx];
    if (joker_pb != UNDEFINED)
    {
        // Already allocated
        return joker_pb;
    }

    // Allocate a new palette
    joker_pb = s_get_unused_joker_pb();

    if (joker_pb == UNDEFINED)
    {
        // Ran out of palettes, default to base and pray
        joker_pb = JOKER_BASE_PB;
    }
    else
    {
        s_joker_spritesheet_pb_map[joker_spritesheet_idx] = joker_pb;
        memcpy16(
            &pal_obj_mem[PAL_ROW_LEN * joker_pb],
            joker_gfxPal[joker_spritesheet_idx],
            NUM_ELEM_IN_ARR(joker_gfx0Pal)
        );
    }

    return joker_pb;
}
