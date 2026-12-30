/**
 * @file pack.c
 *
 * @brief Booster Pack registry, graphics loading, palette preservation, and ItemFuncs.
 */
#include "pack.h"

#include "game/common_ui.h"
#include "game/shop.h"
#include "graphic_utils.h"
#include "mgba_logger.h"
#include "pack_gfx.h"
#include "pool.h"
#include "util.h"

#include <stdio.h>
#include <string.h>

#define PACK_SPRITE_COPY_WORDS (TILE_SIZE * PACK_SPRITE_TILES)
#define PACK_DESC_BUF_LEN      128
#define PACK_RGB15(r, g, b)    ((COLOR)((r) | ((g) << 5) | ((b) << 10)))

static const unsigned int* const s_pack_gfx_tiles[] = {
#define DEF_PACK_GFX(idx) buffoon_packs_gfx##idx##Tiles,
#include "def_pack_gfx_table.h"
#undef DEF_PACK_GFX
};

static const unsigned short* const s_pack_gfx_pal[] = {
#define DEF_PACK_GFX(idx) buffoon_packs_gfx##idx##Pal,
#include "def_pack_gfx_table.h"
#undef DEF_PACK_GFX
};

// clang-format off
static const PackInfo s_pack_registry[PACK_ID_COUNT] = {
    [PACK_ID_BUFFOON_NORMAL] = {
        .id = PACK_ID_BUFFOON_NORMAL,
        .name = "Buffoon Pack",
        .type = PACK_TYPE_BUFFOON,
        .size = PACK_SIZE_NORMAL,
        .cost = 4,
        .cards_to_spawn = 2,
        .picks_allowed = 1,
        .weight = 120
    },
    [PACK_ID_BUFFOON_JUMBO] = {
        .id = PACK_ID_BUFFOON_JUMBO,
        .name = "Jumbo Buffoon",
        .type = PACK_TYPE_BUFFOON,
        .size = PACK_SIZE_JUMBO,
        .cost = 6,
        .cards_to_spawn = 4,
        .picks_allowed = 1,
        .weight = 60
    },
    [PACK_ID_BUFFOON_MEGA] = {
        .id = PACK_ID_BUFFOON_MEGA,
        .name = "Mega Buffoon",
        .type = PACK_TYPE_BUFFOON,
        .size = PACK_SIZE_MEGA,
        .cost = 8,
        .cards_to_spawn = 4,
        .picks_allowed = 2,
        .weight = 15
    },

    // Future Booster Pack families (data matches Balatro Wiki; disabled until sprites/items exist)
    [PACK_ID_STANDARD_NORMAL] = {
        .id = PACK_ID_STANDARD_NORMAL,
        .name = "Standard Pack",
        .type = PACK_TYPE_STANDARD,
        .size = PACK_SIZE_NORMAL,
        .cost = 4,
        .cards_to_spawn = 3,
        .picks_allowed = 1,
        .weight = 400
    },
    [PACK_ID_STANDARD_JUMBO] = {
        .id = PACK_ID_STANDARD_JUMBO,
        .name = "Jumbo Standard",
        .type = PACK_TYPE_STANDARD,
        .size = PACK_SIZE_JUMBO,
        .cost = 6,
        .cards_to_spawn = 5,
        .picks_allowed = 1,
        .weight = 200
    },
    [PACK_ID_STANDARD_MEGA] = {
        .id = PACK_ID_STANDARD_MEGA,
        .name = "Mega Standard",
        .type = PACK_TYPE_STANDARD,
        .size = PACK_SIZE_MEGA,
        .cost = 8,
        .cards_to_spawn = 5,
        .picks_allowed = 2,
        .weight = 50
    },
    [PACK_ID_ARCANA_NORMAL] = {
        .id = PACK_ID_ARCANA_NORMAL,
        .name = "Arcana Pack",
        .type = PACK_TYPE_ARCANA,
        .size = PACK_SIZE_NORMAL,
        .cost = 4,
        .cards_to_spawn = 3,
        .picks_allowed = 1,
        .weight = 400
    },
    [PACK_ID_ARCANA_JUMBO] = {
        .id = PACK_ID_ARCANA_JUMBO,
        .name = "Jumbo Arcana",
        .type = PACK_TYPE_ARCANA,
        .size = PACK_SIZE_JUMBO,
        .cost = 6,
        .cards_to_spawn = 5,
        .picks_allowed = 1,
        .weight = 200
    },
    [PACK_ID_ARCANA_MEGA] = {
        .id = PACK_ID_ARCANA_MEGA,
        .name = "Mega Arcana",
        .type = PACK_TYPE_ARCANA,
        .size = PACK_SIZE_MEGA,
        .cost = 8,
        .cards_to_spawn = 5,
        .picks_allowed = 2,
        .weight = 50
    },
    [PACK_ID_CELESTIAL_NORMAL] = {
        .id = PACK_ID_CELESTIAL_NORMAL,
        .name = "Celestial Pack",
        .type = PACK_TYPE_CELESTIAL,
        .size = PACK_SIZE_NORMAL,
        .cost = 4,
        .cards_to_spawn = 3,
        .picks_allowed = 1,
        .weight = 400
    },
    [PACK_ID_CELESTIAL_JUMBO] = {
        .id = PACK_ID_CELESTIAL_JUMBO,
        .name = "Jumbo Celestial",
        .type = PACK_TYPE_CELESTIAL,
        .size = PACK_SIZE_JUMBO,
        .cost = 6,
        .cards_to_spawn = 5,
        .picks_allowed = 1,
        .weight = 200
    },
    [PACK_ID_CELESTIAL_MEGA] = {
        .id = PACK_ID_CELESTIAL_MEGA,
        .name = "Mega Celestial",
        .type = PACK_TYPE_CELESTIAL,
        .size = PACK_SIZE_MEGA,
        .cost = 8,
        .cards_to_spawn = 5,
        .picks_allowed = 2,
        .weight = 50
    },
    [PACK_ID_SPECTRAL_NORMAL] = {
        .id = PACK_ID_SPECTRAL_NORMAL,
        .name = "Spectral Pack",
        .type = PACK_TYPE_SPECTRAL,
        .size = PACK_SIZE_NORMAL,
        .cost = 4,
        .cards_to_spawn = 2,
        .picks_allowed = 1,
        .weight = 60
    },
    [PACK_ID_SPECTRAL_JUMBO] = {
        .id = PACK_ID_SPECTRAL_JUMBO,
        .name = "Jumbo Spectral",
        .type = PACK_TYPE_SPECTRAL,
        .size = PACK_SIZE_JUMBO,
        .cost = 6,
        .cards_to_spawn = 4,
        .picks_allowed = 1,
        .weight = 30
    },
    [PACK_ID_SPECTRAL_MEGA] = {
        .id = PACK_ID_SPECTRAL_MEGA,
        .name = "Mega Spectral",
        .type = PACK_TYPE_SPECTRAL,
        .size = PACK_SIZE_MEGA,
        .cost = 8,
        .cards_to_spawn = 4,
        .picks_allowed = 2,
        .weight = 7
    },
};

static const PackThemeColors s_pack_themes[PACK_TYPE_MAX] = {
    [PACK_TYPE_BUFFOON] = {
        .bg_tint = PACK_RGB15(28, 14, 4),
        .panel_border = PACK_RGB15(31, 19, 5),
        .panel_shadow = PACK_RGB15(18, 8, 1),
        .badge_main = PACK_RGB15(31, 17, 3),
        .badge_shadow = PACK_RGB15(20, 9, 1)
    },
    [PACK_TYPE_STANDARD] = {
        .bg_tint = PACK_RGB15(24, 5, 7),
        .panel_border = PACK_RGB15(31, 10, 10),
        .panel_shadow = PACK_RGB15(16, 3, 4),
        .badge_main = PACK_RGB15(28, 8, 8),
        .badge_shadow = PACK_RGB15(16, 3, 3)
    },
    [PACK_TYPE_ARCANA] = {
        .bg_tint = PACK_RGB15(14, 6, 24),
        .panel_border = PACK_RGB15(24, 14, 31),
        .panel_shadow = PACK_RGB15(11, 5, 18),
        .badge_main = PACK_RGB15(21, 11, 29),
        .badge_shadow = PACK_RGB15(12, 5, 18)
    },
    [PACK_TYPE_CELESTIAL] = {
        .bg_tint = PACK_RGB15(3, 10, 26),
        .panel_border = PACK_RGB15(8, 22, 31),
        .panel_shadow = PACK_RGB15(2, 11, 18),
        .badge_main = PACK_RGB15(4, 19, 28),
        .badge_shadow = PACK_RGB15(2, 10, 17)
    },
    [PACK_TYPE_SPECTRAL] = {
        .bg_tint = PACK_RGB15(3, 20, 12),
        .panel_border = PACK_RGB15(9, 27, 22),
        .panel_shadow = PACK_RGB15(2, 14, 11),
        .badge_main = PACK_RGB15(6, 17, 29),
        .badge_shadow = PACK_RGB15(3, 9, 18)
    },
};
// clang-format on

static bool s_used_slots[MAX_SHOP_PACKS] = {false};
static bool s_first_shop_pack_spawned = false;
static u8 s_last_normal_art_variant = 1;
static u16 s_saved_shop_obj_pals[MAX_SHOP_PACKS][PAL_ROW_LEN];
static bool s_shop_pals_saved = false;

static bool pack_is_implemented(const PackInfo* info)
{
    if (info == NULL)
        return false;

    return info->type == PACK_TYPE_BUFFOON;
}

static int pack_get_gfx_idx(const Pack* pack)
{
    const PackInfo* info = pack_get_info(pack->id);
    if (info == NULL)
        return 0;

    switch (info->size)
    {
        case PACK_SIZE_JUMBO:
            return 2;
        case PACK_SIZE_MEGA:
            return 3;
        case PACK_SIZE_NORMAL:
        default:
            return (pack->art_variant & 1);
    }
}

static int pack_slot_to_pb(u8 slot_idx)
{
    return (slot_idx == 0) ? PACK_0_PB : PACK_1_PB;
}

void pack_init(void)
{
    pack_reset_run();
}

void pack_reset_run(void)
{
    for (int i = 0; i < MAX_SHOP_PACKS; i++)
    {
        s_used_slots[i] = false;
    }

    s_first_shop_pack_spawned = false;
    s_last_normal_art_variant = 1;
}

void pack_shop_palettes_save(void)
{
    if (s_shop_pals_saved)
        return;

    memcpy16(s_saved_shop_obj_pals[0], &pal_obj_mem[PAL_ROW_LEN * PACK_0_PB], PAL_ROW_LEN);
    memcpy16(s_saved_shop_obj_pals[1], &pal_obj_mem[PAL_ROW_LEN * PACK_1_PB], PAL_ROW_LEN);
    s_shop_pals_saved = true;
}

void pack_shop_palettes_restore(void)
{
    if (!s_shop_pals_saved)
        return;

    memcpy16(&pal_obj_mem[PAL_ROW_LEN * PACK_0_PB], s_saved_shop_obj_pals[0], PAL_ROW_LEN);
    memcpy16(&pal_obj_mem[PAL_ROW_LEN * PACK_1_PB], s_saved_shop_obj_pals[1], PAL_ROW_LEN);
    s_shop_pals_saved = false;
}

bool pack_is_first_shop_spawned(void)
{
    return s_first_shop_pack_spawned;
}

void pack_set_first_shop_spawned(bool spawned)
{
    s_first_shop_pack_spawned = spawned;
}

const PackInfo* pack_get_info(u8 pack_id)
{
    if (pack_id >= PACK_ID_COUNT)
        return NULL;

    return &s_pack_registry[pack_id];
}

const PackThemeColors* pack_get_theme_colors(enum PackType type)
{
    if ((int)type < 0 || type >= PACK_TYPE_MAX)
        return &s_pack_themes[PACK_TYPE_BUFFOON];

    return &s_pack_themes[type];
}

u8 pack_roll_id(enum RngSequence key)
{
    if (!s_first_shop_pack_spawned)
    {
        s_first_shop_pack_spawned = true;
        return PACK_ID_BUFFOON_NORMAL;
    }

    u32 total_weight = 0;
    for (int i = 0; i < PACK_ID_COUNT; i++)
    {
        if (pack_is_implemented(&s_pack_registry[i]))
        {
            total_weight += s_pack_registry[i].weight;
        }
    }

    if (total_weight == 0)
        return PACK_ID_BUFFOON_NORMAL;

    u32 roll = rng_get_u32(key) % total_weight;
    u32 acc = 0;

    for (int i = 0; i < PACK_ID_COUNT; i++)
    {
        if (!pack_is_implemented(&s_pack_registry[i]))
            continue;

        acc += s_pack_registry[i].weight;
        if (roll < acc)
            return s_pack_registry[i].id;
    }

    return PACK_ID_BUFFOON_NORMAL;
}

Pack* pack_new(u8 pack_id, u8 art_variant)
{
    if (pack_get_info(pack_id) == NULL)
    {
        MGBA_FUNC_ERROR("Invalid pack id %d", pack_id);
        return NULL;
    }

    Pack* pack = POOL_GET(Pack);
    GBAL_RETURN_IF_NULL(pack, NULL);

    pack->id = pack_id;
    pack->art_variant = art_variant;
    pack->slot_idx = 0;

    return pack;
}

void pack_destroy(Pack** pack)
{
    GBAL_RETURN_IF_NULL(pack, RET_NONE);
    POOL_FREE(Pack, *pack);
    *pack = NULL;
}

PackObject* pack_object_new(Pack* pack)
{
    GBAL_RETURN_IF_NULL(pack, NULL);

    int slot = UNDEFINED;
    for (int i = 0; i < MAX_SHOP_PACKS; i++)
    {
        if (!s_used_slots[i])
        {
            slot = i;
            s_used_slots[i] = true;
            break;
        }
    }

    if (slot == UNDEFINED)
    {
        MGBA_FUNC_ERROR("No free Booster Pack slot");
        return NULL;
    }

    PackObject* pack_object = POOL_GET(PackObject);
    if (pack_object == NULL)
    {
        s_used_slots[slot] = false;
        return NULL;
    }

    sprite_object_init((SpriteObject*)pack_object);

    pack->slot_idx = (u8)slot;
    pack_object->pack = pack;
    pack_object->type = ITEM_TYPE_PACK;
    pack_object->is_owned = false;

    int pb = pack_slot_to_pb(pack->slot_idx);
    int gfx_idx = pack_get_gfx_idx(pack);

    Sprite* sprite =
        sprite_new(PACK_SPRITE, ATTR0_SQUARE | ATTR0_4BPP | ATTR0_AFF, ATTR1_SIZE_32, pb, slot);
    if (sprite == NULL)
    {
        MGBA_FUNC_ERROR("Failed to allocate Booster Pack sprite");
        s_used_slots[slot] = false;
        sprite_object_destroy((SpriteObject*)pack_object);
        POOL_FREE(PackObject, pack_object);
        return NULL;
    }

    memcpy16(&pal_obj_mem[PAL_ROW_LEN * pb], s_pack_gfx_pal[gfx_idx], PAL_ROW_LEN);
    memcpy32(
        &tile_mem[TILE_MEM_OBJ_CHARBLOCK0_IDX][sprite_get_tid(sprite)],
        s_pack_gfx_tiles[gfx_idx],
        PACK_SPRITE_COPY_WORDS
    );

    sprite_object_set_sprite((SpriteObject*)pack_object, sprite);
    return pack_object;
}

void pack_object_destroy(PackObject** pack_object)
{
    if (pack_object == NULL || *pack_object == NULL)
        return;

    Pack* pack = (*pack_object)->pack;
    if (pack != NULL && pack->slot_idx < MAX_SHOP_PACKS)
    {
        s_used_slots[pack->slot_idx] = false;
    }

    sprite_object_destroy((SpriteObject*)(*pack_object));
    pack_destroy(&(*pack_object)->pack);
    POOL_FREE(PackObject, *pack_object);
    *pack_object = NULL;
}

Item* pack_object_roll_new(enum RngSequence key)
{
    u8 pack_id = pack_roll_id(key);
    u8 art_variant = 0;

    const PackInfo* info = pack_get_info(pack_id);
    if (info != NULL && info->size == PACK_SIZE_NORMAL)
    {
        // Alternate Normal Buffoon artwork so two Normal packs in the same shop look distinct
        art_variant = (u8)(1 - (s_last_normal_art_variant & 1));
        s_last_normal_art_variant = art_variant;
    }

    Pack* pack = pack_new(pack_id, art_variant);
    GBAL_RETURN_IF_NULL(pack, NULL);

    PackObject* pack_object = pack_object_new(pack);
    if (pack_object == NULL)
    {
        MGBA_FUNC_ERROR("Failed to create PackObject for pack ID %d", pack_id);
        pack_destroy(&pack);
        return NULL;
    }

    return (Item*)pack_object;
}

int pack_object_get_buy_price(Item* item)
{
    GBAL_RETURN_IF_NULL(item, UNDEFINED);
    GBAL_RETURN_IF_ASSERT_FAILS(item->type == ITEM_TYPE_PACK, UNDEFINED);

    PackObject* pack_object = (PackObject*)item;
    GBAL_RETURN_IF_NULL(pack_object->pack, UNDEFINED);

    const PackInfo* info = pack_get_info(pack_object->pack->id);
    GBAL_RETURN_IF_NULL(info, UNDEFINED);

    return info->cost;
}

const char* pack_object_get_name(Item* item)
{
    GBAL_RETURN_IF_NULL(item, NULL);
    GBAL_RETURN_IF_ASSERT_FAILS(item->type == ITEM_TYPE_PACK, NULL);

    PackObject* pack_object = (PackObject*)item;
    GBAL_RETURN_IF_NULL(pack_object->pack, NULL);

    const PackInfo* info = pack_get_info(pack_object->pack->id);
    GBAL_RETURN_IF_NULL(info, NULL);

    return info->name;
}

ItemDescSubtypeInfo pack_object_get_subtype_info(Item* item)
{
    ItemDescSubtypeInfo subtype_info = ITEM_SUBTYPE_INFO_DEFAULT;

    GBAL_RETURN_IF_NULL(item, subtype_info);
    GBAL_RETURN_IF_ASSERT_FAILS(item->type == ITEM_TYPE_PACK, subtype_info);

    PackObject* pack_object = (PackObject*)item;
    GBAL_RETURN_IF_NULL(pack_object->pack, subtype_info);

    const PackInfo* info = pack_get_info(pack_object->pack->id);
    GBAL_RETURN_IF_NULL(info, subtype_info);

    const PackThemeColors* theme = pack_get_theme_colors(info->type);
    subtype_info.main_color = theme->badge_main;
    subtype_info.shadow_color = theme->badge_shadow;
    subtype_info.name_str = "Booster";

    return subtype_info;
}

bool pack_object_can_acquire(Item* item)
{
    GBAL_RETURN_IF_NULL(item, false);
    GBAL_RETURN_IF_ASSERT_FAILS(item->type == ITEM_TYPE_PACK, false);

    // Packs can always be opened even with full Joker slots so players can inspect, sell, or skip
    return true;
}

void pack_object_acquire(Item* item)
{
    GBAL_RETURN_IF_NULL(item, RET_NONE);
    GBAL_RETURN_IF_ASSERT_FAILS(item->type == ITEM_TYPE_PACK, RET_NONE);

    shop_open_pack((PackObject*)item);
}

void pack_object_dispose(Item** item)
{
    GBAL_RETURN_IF_NULL(item, RET_NONE);
    GBAL_RETURN_IF_NULL(*item, RET_NONE);
    GBAL_RETURN_IF_ASSERT_FAILS((*item)->type == ITEM_TYPE_PACK, RET_NONE);

    PackObject* pack_object = (PackObject*)(*item);
    pack_object_destroy(&pack_object);
    *item = NULL;
}

int pack_object_print_description(Item* item, Rect dest_rect)
{
    GBAL_RETURN_IF_NULL(item, 0);
    GBAL_RETURN_IF_ASSERT_FAILS(item->type == ITEM_TYPE_PACK, 0);

    PackObject* pack_object = (PackObject*)item;
    GBAL_RETURN_IF_NULL(pack_object->pack, 0);

    const PackInfo* info = pack_get_info(pack_object->pack->id);
    GBAL_RETURN_IF_NULL(info, 0);

    const char* card_kind_tag = TTE_YELLOW_TAG "Joker";
    switch (info->type)
    {
        case PACK_TYPE_STANDARD:
            card_kind_tag = TTE_BLUE_TAG "Playing";
            break;
        case PACK_TYPE_ARCANA:
            card_kind_tag = TTE_PURPLE_TAG "Tarot";
            break;
        case PACK_TYPE_CELESTIAL:
            card_kind_tag = TTE_BLUE_TAG "Planet";
            break;
        case PACK_TYPE_SPECTRAL:
            card_kind_tag = TTE_DARK_BLUE_TAG "Spectral";
            break;
        case PACK_TYPE_BUFFOON:
        default:
            break;
    }

    char desc_buf[PACK_DESC_BUF_LEN];
    snprintf(
        desc_buf,
        sizeof(desc_buf),
        TTE_BLACK_TAG "Choose " TTE_YELLOW_TAG "%u" TTE_BLACK_TAG " of up to " TTE_YELLOW_TAG
                      "%u %s " TTE_BLACK_TAG "cards",
        info->picks_allowed,
        info->cards_to_spawn,
        card_kind_tag
    );

    return tte_printf_justified_in_rect(desc_buf, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}
