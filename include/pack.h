/**
 * @file pack.h
 *
 * @brief Booster Pack definitions, item interface, and shop palette management.
 */
#ifndef PACK_H
#define PACK_H

#include "item.h"
#include "random.h"
#include "sprite.h"

#include <stdbool.h>
#include <tonc.h>

/**
 * @brief Categories of Booster Packs matching Balatro.
 */
enum PackType
{
    PACK_TYPE_BUFFOON,
    PACK_TYPE_STANDARD,
    PACK_TYPE_ARCANA,
    PACK_TYPE_CELESTIAL,
    PACK_TYPE_SPECTRAL,
    PACK_TYPE_MAX
};

/**
 * @brief Booster Pack size tiers.
 */
enum PackSize
{
    PACK_SIZE_NORMAL,
    PACK_SIZE_JUMBO,
    PACK_SIZE_MEGA,
    PACK_SIZE_MAX
};

/**
 * @brief Identifiers for all Booster Pack variants in the registry.
 */
enum PackId
{
    PACK_ID_BUFFOON_NORMAL = 0,
    PACK_ID_BUFFOON_JUMBO,
    PACK_ID_BUFFOON_MEGA,
    PACK_ID_STANDARD_NORMAL,
    PACK_ID_STANDARD_JUMBO,
    PACK_ID_STANDARD_MEGA,
    PACK_ID_ARCANA_NORMAL,
    PACK_ID_ARCANA_JUMBO,
    PACK_ID_ARCANA_MEGA,
    PACK_ID_CELESTIAL_NORMAL,
    PACK_ID_CELESTIAL_JUMBO,
    PACK_ID_CELESTIAL_MEGA,
    PACK_ID_SPECTRAL_NORMAL,
    PACK_ID_SPECTRAL_JUMBO,
    PACK_ID_SPECTRAL_MEGA,
    PACK_ID_COUNT
};

/**
 * @brief Static ROM metadata for a Booster Pack.
 */
typedef struct
{
    u8 id;
    const char* name;
    enum PackType type;
    enum PackSize size;
    u8 cost;
    u8 cards_to_spawn;
    u8 picks_allowed;
    u16 weight; // Weight scaled by 100 for integer precision
} PackInfo;

/**
 * @brief Visual theme colors associated with each PackType.
 */
typedef struct
{
    COLOR bg_tint;
    COLOR panel_border;
    COLOR panel_shadow;
    COLOR badge_main;
    COLOR badge_shadow;
} PackThemeColors;

/**
 * @brief Logical Booster Pack instance stored in EWRAM pool.
 */
typedef struct
{
    u8 id;
    u8 art_variant;
    u8 slot_idx;
} Pack;

/**
 * @brief Physical Booster Pack item sitting in the Shop.
 *        Inherits from @ref Item using first-member anonymous struct inheritance.
 */
typedef struct PackObject
{
    Item;
    Pack* pack;
} PackObject;

/**
 * @brief Visible bounding box of a 32x32 Booster Pack sprite (24x32 centered).
 */
static const Rect PACK_SPRITE_LOCAL_RECT = {4, 0, 28, 32};

/**
 * @brief Initialize Booster Pack subsystem (once at startup).
 */
void pack_init(void);

/**
 * @brief Reset per-run Booster Pack state (e.g. first-shop guaranteed Buffoon Pack).
 */
void pack_reset_run(void);

/**
 * @brief Save the OBJ palette banks temporarily borrowed by Shop Booster Packs.
 *        Must be called when entering the Shop so Blind Token palettes are preserved.
 */
void pack_shop_palettes_save(void);

/**
 * @brief Restore the OBJ palette banks borrowed by Shop Booster Packs.
 *        Must be called when exiting the Shop.
 */
void pack_shop_palettes_restore(void);

/**
 * @brief Get whether the first-shop guaranteed Buffoon Pack has already been spawned this run.
 */
bool pack_is_first_shop_spawned(void);

/**
 * @brief Restore whether the first-shop guaranteed Buffoon Pack was spawned (for Save/Load).
 */
void pack_set_first_shop_spawned(bool spawned);

/**
 * @brief Look up static ROM metadata for a Booster Pack ID.
 *
 * @param pack_id Booster Pack ID in [0, PACK_ID_COUNT).
 * @return Pointer to static PackInfo, or NULL if out of range.
 */
const PackInfo* pack_get_info(u8 pack_id);

/**
 * @brief Look up theme colors for a Booster Pack category.
 */
const PackThemeColors* pack_get_theme_colors(enum PackType type);

/**
 * @brief Roll a Booster Pack ID using weighted seeded RNG.
 *        Guarantees a Normal Buffoon Pack on the very first shop slot of a run.
 */
u8 pack_roll_id(enum RngSequence key);

/**
 * @brief Allocate a logical Pack instance from the EWRAM pool.
 */
Pack* pack_new(u8 pack_id, u8 art_variant);

/**
 * @brief Destroy a logical Pack instance.
 */
void pack_destroy(Pack** pack);

/**
 * @brief Create a PackObject sprite/item from a logical Pack.
 */
PackObject* pack_object_new(Pack* pack);

/**
 * @brief Destroy a PackObject and its underlying Pack and sprite.
 */
void pack_object_destroy(PackObject** pack_object);

/**
 * @brief Roll and allocate a new PackObject for the Shop (ItemFuncs.roll_new).
 */
Item* pack_object_roll_new(enum RngSequence key);

/**
 * @brief Get buy price of a PackObject (ItemFuncs.get_buy_price).
 */
int pack_object_get_buy_price(Item* item);

/**
 * @brief Get display name of a PackObject (ItemFuncs.get_name).
 */
const char* pack_object_get_name(Item* item);

/**
 * @brief Get subtype badge info ("Booster") of a PackObject (ItemFuncs.get_subtype_info).
 */
ItemDescSubtypeInfo pack_object_get_subtype_info(Item* item);

/**
 * @brief Check if a PackObject can be opened/acquired (ItemFuncs.can_acquire).
 */
bool pack_object_can_acquire(Item* item);

/**
 * @brief Open the purchased PackObject (ItemFuncs.acquire).
 */
void pack_object_acquire(Item* item);

/**
 * @brief Dispose a PackObject (ItemFuncs.dispose).
 */
void pack_object_dispose(Item** item);

/**
 * @brief Print TTE description of a PackObject (ItemFuncs.print_description).
 */
int pack_object_print_description(Item* item, Rect dest_rect);

#endif // PACK_H
