#include "voucher.h"

#include "bitset.h"
#include "card_rarity_pal_gfx.h"
#include "game/common_ui.h"
#include "game/shop.h"
#include "game_variables.h"
#include "graphic_utils.h"
#include "mgba_logger.h"
#include "pool.h"
#include "sprite.h"
#include "util.h"
#include "voucher_gfx.h"

#include <string.h>
#include <tonc.h>

#define VOUCHERS_PER_SPRITESHEET      2
#define VOUCHER_RARITY_PAL_MAIN_IDX   13
#define VOUCHER_RARITY_PAL_SHADOW_IDX 14

#define CLEARANCE_SALE_DISCOUNT_PCT 25
#define LIQUIDATION_DISCOUNT_PCT    50
#define REROLL_VOUCHER_DISCOUNT     2

static const unsigned int* const s_voucher_gfx_tiles[] = {
#define DEF_VOUCHER_GFX(idx) voucher_gfx##idx##Tiles,
#include "def_voucher_gfx_table.h"
#undef DEF_VOUCHER_GFX
};

static const unsigned short* const s_voucher_gfx_pals[] = {
#define DEF_VOUCHER_GFX(idx) voucher_gfx##idx##Pal,
#include "def_voucher_gfx_table.h"
#undef DEF_VOUCHER_GFX
};

static const char VOUCHER_SUBTYPE_NAME[] = "Voucher";

static bool s_used_layers[MAX_ACTIVE_VOUCHERS] = {false};

BITSET_DEFINE(s_owned_vouchers_bitset, MAX_DEFINABLE_VOUCHERS)
BITSET_DEFINE(s_rollable_vouchers_bitset, MAX_DEFINABLE_VOUCHERS)

static int s_shop_voucher_id = UNDEFINED;
static s32 s_shop_voucher_ante = 0;

static void voucher_rebuild_rollable_pool(void)
{
    size_t registry_size = get_voucher_registry_size();
    bitset_clear(&s_rollable_vouchers_bitset);

    for (size_t i = 0; i < registry_size; i++)
    {
        if (bitset_get_idx(&s_owned_vouchers_bitset, (int)i))
            continue;

        const VoucherInfo* info = get_voucher_registry_entry((u8)i);
        if (info == NULL)
            continue;

        if (info->prereq_id == VOUCHER_NO_PREREQ ||
            bitset_get_idx(&s_owned_vouchers_bitset, info->prereq_id))
        {
            bitset_set_idx(&s_rollable_vouchers_bitset, (int)i, true);
        }
    }
}

void voucher_init(void)
{
    voucher_reset();
}

void voucher_reset(void)
{
    bitset_clear(&s_owned_vouchers_bitset);
    voucher_rebuild_rollable_pool();
    s_shop_voucher_id = UNDEFINED;
    s_shop_voucher_ante = 0;
}

bool voucher_is_owned(u8 voucher_id)
{
    if (voucher_id >= get_voucher_registry_size())
        return false;

    return bitset_get_idx(&s_owned_vouchers_bitset, voucher_id);
}

u32 voucher_get_owned_mask(void)
{
    return s_owned_vouchers_bitset.w[0];
}

int voucher_get_shop_id(void)
{
    return s_shop_voucher_id;
}

s32 voucher_get_shop_ante(void)
{
    return s_shop_voucher_ante;
}

bool voucher_needs_restock(s32 current_ante)
{
    return s_shop_voucher_ante != current_ante;
}

void voucher_set_shop_state(int voucher_id, s32 current_ante)
{
    s_shop_voucher_id = voucher_id;
    s_shop_voucher_ante = current_ante;
}

void voucher_clear_current_shop_voucher(void)
{
    s_shop_voucher_id = UNDEFINED;
}

void voucher_restore_state(u32 owned_mask, int shop_voucher_id, s32 shop_voucher_ante)
{
    size_t registry_size = get_voucher_registry_size();

    bitset_clear(&s_owned_vouchers_bitset);
    for (size_t i = 0; i < registry_size; i++)
    {
        if (owned_mask & ((u32)1 << i))
        {
            bitset_set_idx(&s_owned_vouchers_bitset, (int)i, true);
        }
    }

    voucher_rebuild_rollable_pool();

    // Re-derive permanent run modifiers from owned Vouchers
    g_game_vars.shop_item_slots = DEFAULT_SHOP_ITEMS;
    if (voucher_is_owned(VOUCHER_OVERSTOCK))
        g_game_vars.shop_item_slots++;
    if (voucher_is_owned(VOUCHER_OVERSTOCK_PLUS))
        g_game_vars.shop_item_slots++;

    g_game_vars.max_hands = DEFAULT_MAX_HANDS;
    if (voucher_is_owned(VOUCHER_GRABBER))
        g_game_vars.max_hands++;
    if (voucher_is_owned(VOUCHER_NACHO_TONG))
        g_game_vars.max_hands++;
    g_game_vars.hands = g_game_vars.max_hands;

    g_game_vars.max_discards = DEFAULT_MAX_DISCARDS;
    if (voucher_is_owned(VOUCHER_WASTEFUL))
        g_game_vars.max_discards++;
    if (voucher_is_owned(VOUCHER_RECYCLOMANCY))
        g_game_vars.max_discards++;
    g_game_vars.discards = g_game_vars.max_discards;

    g_game_vars.max_jokers = DEFAULT_MAX_JOKERS;
    if (voucher_is_owned(VOUCHER_ANTIMATTER))
        g_game_vars.max_jokers++;

    shop_set_reroll_cost(shop_get_base_reroll_cost());

    if (shop_voucher_id >= 0 && (size_t)shop_voucher_id < registry_size &&
        !voucher_is_owned((u8)shop_voucher_id))
    {
        s_shop_voucher_id = shop_voucher_id;
    }
    else
    {
        s_shop_voucher_id = UNDEFINED;
    }
    s_shop_voucher_ante = shop_voucher_ante;
}

int voucher_get_shop_discount_percent(void)
{
    if (voucher_is_owned(VOUCHER_LIQUIDATION))
        return LIQUIDATION_DISCOUNT_PCT;

    if (voucher_is_owned(VOUCHER_CLEARANCE_SALE))
        return CLEARANCE_SALE_DISCOUNT_PCT;

    return 0;
}

int voucher_apply_shop_discount(int base_price)
{
    int discount = voucher_get_shop_discount_percent();
    if (discount == 0 || base_price <= 0)
        return base_price;

    int discounted = (base_price * (100 - discount)) / 100;
    return max(1, discounted);
}

int voucher_get_reroll_discount(void)
{
    int discount = 0;
    if (voucher_is_owned(VOUCHER_REROLL_SURPLUS))
        discount += REROLL_VOUCHER_DISCOUNT;
    if (voucher_is_owned(VOUCHER_REROLL_GLUT))
        discount += REROLL_VOUCHER_DISCOUNT;

    return discount;
}

bool voucher_has_rollable(void)
{
    return !bitset_is_empty(&s_rollable_vouchers_bitset);
}

int voucher_roll_id(enum RngSequence key)
{
    int num_rollable = bitset_num_set_bits(&s_rollable_vouchers_bitset);
    if (num_rollable <= 0)
        return UNDEFINED;

    int eligible_ids[VOUCHER_COUNT];
    int match_count = 0;

    BitsetItr itr = bitset_itr_create(&s_rollable_vouchers_bitset);
    int voucher_id = UNDEFINED;
    while ((voucher_id = bitset_itr_next(&itr)) != UNDEFINED && match_count < VOUCHER_COUNT)
    {
        eligible_ids[match_count++] = voucher_id;
    }

    if (match_count <= 0)
        return UNDEFINED;

    return eligible_ids[rng_get_u32(key) % match_count];
}

Voucher* voucher_new(u8 id)
{
    const VoucherInfo* info = get_voucher_registry_entry(id);
    if (info == NULL)
    {
        MGBA_FUNC_ERROR("Invalid voucher id %d", id);
        return NULL;
    }

    Voucher* voucher = POOL_GET(Voucher);
    GBAL_RETURN_IF_NULL(voucher, NULL);

    voucher->id = (enum VoucherId)id;
    voucher->base_cost = info->base_cost;

    return voucher;
}

void voucher_destroy(Voucher** voucher)
{
    GBAL_RETURN_IF_NULL(voucher, RET_NONE);
    POOL_FREE(Voucher, *voucher);
    *voucher = NULL;
}

int voucher_get_buy_price(const Voucher* voucher)
{
    GBAL_RETURN_IF_NULL(voucher, UNDEFINED);
    return voucher_apply_shop_discount(voucher->base_cost);
}

VoucherObject* voucher_object_new(Voucher* voucher)
{
    GBAL_RETURN_IF_NULL(voucher, NULL);

    int sheet_idx = voucher->id / VOUCHERS_PER_SPRITESHEET;
    int frame_idx = voucher->id % VOUCHERS_PER_SPRITESHEET;

    if (sheet_idx < 0 || (size_t)sheet_idx >= NUM_ELEM_IN_ARR(s_voucher_gfx_tiles))
    {
        MGBA_FUNC_ERROR("Invalid voucher spritesheet index %d for id %d", sheet_idx, voucher->id);
        return NULL;
    }

    VoucherObject* voucher_object = POOL_GET(VoucherObject);
    GBAL_RETURN_IF_NULL(voucher_object, NULL);

    sprite_object_init((SpriteObject*)voucher_object);

    int layer = UNDEFINED;
    for (int i = MAX_ACTIVE_VOUCHERS - 1; i >= 0; i--)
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
        MGBA_FUNC_ERROR("No free Voucher Sprite layer");
        sprite_object_destroy((SpriteObject*)voucher_object);
        POOL_FREE(VoucherObject, voucher_object);
        return NULL;
    }

    voucher_object->voucher = voucher;
    voucher_object->type = ITEM_TYPE_VOUCHER;
    voucher_object->is_owned = false;

    Sprite* sprite = sprite_new(
        VOUCHER_SPRITE,
        ATTR0_SQUARE | ATTR0_4BPP | ATTR0_AFF,
        ATTR1_SIZE_32,
        VOUCHER_PB,
        layer
    );

    if (sprite == NULL)
    {
        MGBA_FUNC_ERROR("Failed to allocate sprite for Voucher %d", voucher->id);
        s_used_layers[layer] = false;
        sprite_object_destroy((SpriteObject*)voucher_object);
        POOL_FREE(VoucherObject, voucher_object);
        return NULL;
    }

    memcpy16(
        &pal_obj_mem[PAL_ROW_LEN * VOUCHER_PB],
        s_voucher_gfx_pals[sheet_idx],
        NUM_ELEM_IN_ARR(voucher_gfx0Pal)
    );
    memcpy32(
        &tile_mem[TILE_MEM_OBJ_CHARBLOCK0_IDX][sprite_get_tid(sprite)],
        &s_voucher_gfx_tiles[sheet_idx][frame_idx * TILE_SIZE * VOUCHER_SPRITE_TILES],
        TILE_SIZE * VOUCHER_SPRITE_TILES
    );

    sprite_object_set_sprite((SpriteObject*)voucher_object, sprite);
    return voucher_object;
}

void voucher_object_destroy(VoucherObject** voucher_object)
{
    if (voucher_object == NULL || *voucher_object == NULL)
        return;

    Sprite* sprite = sprite_object_get_sprite((SpriteObject*)(*voucher_object));
    if (sprite != NULL)
    {
        s16 layer = sprite_get_layer(sprite) - sprite_type_get_starting_layer(VOUCHER_SPRITE);
        if (layer >= 0 && layer < MAX_ACTIVE_VOUCHERS)
        {
            s_used_layers[layer] = false;
        }
    }

    sprite_object_destroy((SpriteObject*)(*voucher_object));
    voucher_destroy(&(*voucher_object)->voucher);
    POOL_FREE(VoucherObject, *voucher_object);
    *voucher_object = NULL;
}

Item* voucher_object_roll_new(enum RngSequence key)
{
    int voucher_id = voucher_roll_id(key);
    if (voucher_id == UNDEFINED)
        return NULL;

    Voucher* voucher = voucher_new((u8)voucher_id);
    GBAL_RETURN_IF_NULL(voucher, NULL);

    Item* voucher_object = (Item*)voucher_object_new(voucher);
    if (voucher_object == NULL)
    {
        MGBA_FUNC_ERROR("Failed to create VoucherObject of ID %d", voucher_id);
        voucher_destroy(&voucher);
        return NULL;
    }

    return voucher_object;
}

int voucher_object_get_buy_price(Item* voucher_object)
{
    GBAL_RETURN_IF_NULL(voucher_object, UNDEFINED);
    GBAL_RETURN_IF_ASSERT_FAILS(voucher_object->type == ITEM_TYPE_VOUCHER, UNDEFINED);

    return voucher_get_buy_price(((VoucherObject*)voucher_object)->voucher);
}

const char* voucher_object_get_name(Item* voucher_object)
{
    GBAL_RETURN_IF_NULL(voucher_object, NULL);
    GBAL_RETURN_IF_ASSERT_FAILS(voucher_object->type == ITEM_TYPE_VOUCHER, NULL);

    Voucher* voucher = ((VoucherObject*)voucher_object)->voucher;
    GBAL_RETURN_IF_NULL(voucher, NULL);

    const VoucherInfo* info = get_voucher_registry_entry(voucher->id);
    GBAL_RETURN_IF_NULL(info, NULL);

    return info->name;
}

ItemDescSubtypeInfo voucher_object_get_subtype_info(Item* voucher_object)
{
    ItemDescSubtypeInfo subtype_info = ITEM_SUBTYPE_INFO_DEFAULT;

    GBAL_RETURN_IF_NULL(voucher_object, subtype_info);
    GBAL_RETURN_IF_ASSERT_FAILS(voucher_object->type == ITEM_TYPE_VOUCHER, subtype_info);

    subtype_info.main_color = card_rarity_pal_gfxPal[VOUCHER_RARITY_PAL_MAIN_IDX];
    subtype_info.shadow_color = card_rarity_pal_gfxPal[VOUCHER_RARITY_PAL_SHADOW_IDX];
    subtype_info.name_str = VOUCHER_SUBTYPE_NAME;

    return subtype_info;
}

bool voucher_object_can_acquire(Item* voucher_object)
{
    GBAL_RETURN_IF_NULL(voucher_object, false);
    GBAL_RETURN_IF_ASSERT_FAILS(voucher_object->type == ITEM_TYPE_VOUCHER, false);

    Voucher* voucher = ((VoucherObject*)voucher_object)->voucher;
    GBAL_RETURN_IF_NULL(voucher, false);

    return !voucher_is_owned(voucher->id);
}

void voucher_object_redeem(Item* voucher_object)
{
    GBAL_RETURN_IF_NULL(voucher_object, RET_NONE);
    GBAL_RETURN_IF_ASSERT_FAILS(voucher_object->type == ITEM_TYPE_VOUCHER, RET_NONE);

    Voucher* voucher = ((VoucherObject*)voucher_object)->voucher;
    GBAL_RETURN_IF_NULL(voucher, RET_NONE);

    const VoucherInfo* info = get_voucher_registry_entry(voucher->id);
    GBAL_RETURN_IF_NULL(info, RET_NONE);

    bitset_set_idx(&s_owned_vouchers_bitset, voucher->id, true);
    voucher_rebuild_rollable_pool();

    if (info->on_redeem != NULL)
    {
        info->on_redeem();
    }
}

void voucher_object_dispose(Item** voucher_object_item)
{
    GBAL_RETURN_IF_NULL(voucher_object_item, RET_NONE);
    GBAL_RETURN_IF_NULL(*voucher_object_item, RET_NONE);
    GBAL_RETURN_IF_ASSERT_FAILS((*voucher_object_item)->type == ITEM_TYPE_VOUCHER, RET_NONE);

    VoucherObject* voucher_object = (VoucherObject*)(*voucher_object_item);
    voucher_object_destroy(&voucher_object);
    *voucher_object_item = NULL;
}

int voucher_object_print_description(Item* voucher_object_item, Rect dest_rect)
{
    GBAL_RETURN_IF_NULL(voucher_object_item, 0);
    GBAL_RETURN_IF_ASSERT_FAILS(voucher_object_item->type == ITEM_TYPE_VOUCHER, 0);

    VoucherObject* voucher_object = (VoucherObject*)voucher_object_item;
    GBAL_RETURN_IF_NULL(voucher_object->voucher, 0);

    const VoucherInfo* info = get_voucher_registry_entry(voucher_object->voucher->id);
    GBAL_RETURN_IF_NULL(info, 0);
    GBAL_RETURN_IF_NULL(info->print_desc, 0);

    return info->print_desc(voucher_object->voucher, dest_rect);
}
