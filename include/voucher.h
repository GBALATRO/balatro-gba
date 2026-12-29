/**
 * @file voucher.h
 *
 * @brief Data structures and functions relative to the handling of Vouchers.
 */
#ifndef VOUCHER_H
#define VOUCHER_H

#include "graphic_utils.h"
#include "item.h"
#include "random.h"

#include <stdbool.h>
#include <stddef.h>
#include <tonc.h>

#define MAX_DEFINABLE_VOUCHERS 32
#define VOUCHER_NO_PREREQ      0xFF
#define VOUCHER_BASE_COST      10

/**
 * @brief Unique identifiers for all implemented Vouchers.
 *
 * Ordered in Base / Upgrade pairs matching `voucher_gfx0..5` (2 frames per sheet).
 */
enum VoucherId : u8
{
    VOUCHER_OVERSTOCK = 0,
    VOUCHER_OVERSTOCK_PLUS = 1,
    VOUCHER_CLEARANCE_SALE = 2,
    VOUCHER_LIQUIDATION = 3,
    VOUCHER_REROLL_SURPLUS = 4,
    VOUCHER_REROLL_GLUT = 5,
    VOUCHER_GRABBER = 6,
    VOUCHER_NACHO_TONG = 7,
    VOUCHER_WASTEFUL = 8,
    VOUCHER_RECYCLOMANCY = 9,
    VOUCHER_BLANK = 10,
    VOUCHER_ANTIMATTER = 11,
    VOUCHER_COUNT
};

typedef struct Voucher
{
    enum VoucherId id;
    u8 base_cost;
} Voucher;

typedef struct VoucherObject
{
    Item; // First member struct inheritance
    Voucher* voucher;
} VoucherObject;

typedef int (*VoucherDescFunc)(const Voucher* voucher, Rect dest_rect);
typedef void (*VoucherEffectFunc)(void);

typedef struct VoucherInfo
{
    const char* name;
    u8 prereq_id;
    u8 base_cost;
    VoucherDescFunc print_desc;
    VoucherEffectFunc on_redeem;
} VoucherInfo;

const VoucherInfo* get_voucher_registry_entry(u8 voucher_id);
size_t get_voucher_registry_size(void);

/**
 * @brief Initialize the Voucher subsystem once on startup.
 */
void voucher_init(void);

/**
 * @brief Reset owned/rollable Voucher state and shop Voucher tracking for a new run.
 */
void voucher_reset(void);

/**
 * @brief Check whether a Voucher is currently owned in this run.
 *
 * @param voucher_id The Voucher ID to query.
 * @return true if owned, false otherwise.
 */
bool voucher_is_owned(u8 voucher_id);

/**
 * @brief Return the bitmask of owned Vouchers for SRAM serialization.
 */
u32 voucher_get_owned_mask(void);

/**
 * @brief Return the Voucher ID currently stocked for the current Ante, or UNDEFINED if none.
 */
int voucher_get_shop_id(void);

/**
 * @brief Return the Ante number for which the current shop Voucher was rolled.
 */
s32 voucher_get_shop_ante(void);

/**
 * @brief Check whether a fresh Voucher must be rolled for @p current_ante.
 */
bool voucher_needs_restock(s32 current_ante);

/**
 * @brief Record the Voucher ID stocked for @p current_ante (or UNDEFINED if empty).
 */
void voucher_set_shop_state(int voucher_id, s32 current_ante);

/**
 * @brief Mark the current Ante's shop Voucher as redeemed (empty until next Ante).
 */
void voucher_clear_current_shop_voucher(void);

/**
 * @brief Restore owned Vouchers, rollable pool, derived run modifiers, and shop state from SRAM.
 */
void voucher_restore_state(u32 owned_mask, int shop_voucher_id, s32 shop_voucher_ante);

/**
 * @brief Return the current shop discount percentage from owned Vouchers (0, 25, or 50).
 */
int voucher_get_shop_discount_percent(void);

/**
 * @brief Apply owned Voucher shop discounts (Clearance Sale / Liquidation) to a base price.
 *
 * Rounded down, minimum $1 for positive base prices.
 *
 * @param base_price Unmodified price.
 * @return Discounted price.
 */
int voucher_apply_shop_discount(int base_price);

/**
 * @brief Return total reroll cost reduction from owned Vouchers (0, 2, or 4).
 */
int voucher_get_reroll_discount(void);

/**
 * @brief Check whether at least one Voucher remains eligible to roll in this run.
 */
bool voucher_has_rollable(void);

/**
 * @brief Roll an eligible Voucher ID from the current run's rollable pool.
 *
 * @param key RNG sequence key.
 * @return Eligible Voucher ID, or UNDEFINED if all Vouchers are owned.
 */
int voucher_roll_id(enum RngSequence key);

Voucher* voucher_new(u8 id);
void voucher_destroy(Voucher** voucher);
int voucher_get_buy_price(const Voucher* voucher);

VoucherObject* voucher_object_new(Voucher* voucher);
void voucher_object_destroy(VoucherObject** voucher_object);

// ItemFuncs implementations
Item* voucher_object_roll_new(enum RngSequence key);
int voucher_object_get_buy_price(Item* voucher_object);
const char* voucher_object_get_name(Item* voucher_object);
ItemDescSubtypeInfo voucher_object_get_subtype_info(Item* voucher_object);
bool voucher_object_can_acquire(Item* voucher_object);
void voucher_object_redeem(Item* voucher_object);
void voucher_object_dispose(Item** voucher_object);
int voucher_object_print_description(Item* voucher_object, Rect dest_rect);

#endif // VOUCHER_H
