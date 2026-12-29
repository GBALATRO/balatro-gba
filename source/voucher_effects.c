#include "game.h"
#include "game/shop.h"
#include "game_variables.h"
#include "graphic_utils.h"
#include "util.h"
#include "voucher.h"

#define DECLARE_VOUCHER_DESC_FUNC(name) static int name(const Voucher* voucher, Rect dest_rect);

#define DECLARE_VOUCHER_EFFECT_FUNC(name) static void name(void);

// Description printers
DECLARE_VOUCHER_DESC_FUNC(overstock_desc)
DECLARE_VOUCHER_DESC_FUNC(clearance_sale_desc)
DECLARE_VOUCHER_DESC_FUNC(liquidation_desc)
DECLARE_VOUCHER_DESC_FUNC(reroll_surplus_desc)
DECLARE_VOUCHER_DESC_FUNC(reroll_glut_desc)
DECLARE_VOUCHER_DESC_FUNC(grabber_desc)
DECLARE_VOUCHER_DESC_FUNC(wasteful_desc)
DECLARE_VOUCHER_DESC_FUNC(blank_desc)
DECLARE_VOUCHER_DESC_FUNC(antimatter_desc)

// Redeem effects
DECLARE_VOUCHER_EFFECT_FUNC(overstock_effect)
DECLARE_VOUCHER_EFFECT_FUNC(discount_effect)
DECLARE_VOUCHER_EFFECT_FUNC(reroll_discount_effect)
DECLARE_VOUCHER_EFFECT_FUNC(grabber_effect)
DECLARE_VOUCHER_EFFECT_FUNC(wasteful_effect)
DECLARE_VOUCHER_EFFECT_FUNC(blank_effect)
DECLARE_VOUCHER_EFFECT_FUNC(antimatter_effect)

// clang-format off
static const VoucherInfo s_voucher_registry[VOUCHER_COUNT] = {
    [VOUCHER_OVERSTOCK]      = { "Overstock",      VOUCHER_NO_PREREQ,      VOUCHER_BASE_COST, overstock_desc,      overstock_effect       },
    [VOUCHER_OVERSTOCK_PLUS] = { "Overstock Plus", VOUCHER_OVERSTOCK,      VOUCHER_BASE_COST, overstock_desc,      overstock_effect       },
    [VOUCHER_CLEARANCE_SALE] = { "Clearance Sale", VOUCHER_NO_PREREQ,      VOUCHER_BASE_COST, clearance_sale_desc, discount_effect        },
    [VOUCHER_LIQUIDATION]    = { "Liquidation",    VOUCHER_CLEARANCE_SALE, VOUCHER_BASE_COST, liquidation_desc,    discount_effect        },
    [VOUCHER_REROLL_SURPLUS] = { "Reroll Surplus", VOUCHER_NO_PREREQ,      VOUCHER_BASE_COST, reroll_surplus_desc, reroll_discount_effect },
    [VOUCHER_REROLL_GLUT]    = { "Reroll Glut",    VOUCHER_REROLL_SURPLUS, VOUCHER_BASE_COST, reroll_glut_desc,    reroll_discount_effect },
    [VOUCHER_GRABBER]        = { "Grabber",        VOUCHER_NO_PREREQ,      VOUCHER_BASE_COST, grabber_desc,        grabber_effect         },
    [VOUCHER_NACHO_TONG]     = { "Nacho Tong",     VOUCHER_GRABBER,        VOUCHER_BASE_COST, grabber_desc,        grabber_effect         },
    [VOUCHER_WASTEFUL]       = { "Wasteful",       VOUCHER_NO_PREREQ,      VOUCHER_BASE_COST, wasteful_desc,       wasteful_effect        },
    [VOUCHER_RECYCLOMANCY]   = { "Recyclomancy",   VOUCHER_WASTEFUL,       VOUCHER_BASE_COST, wasteful_desc,       wasteful_effect        },
    [VOUCHER_BLANK]          = { "Blank",          VOUCHER_NO_PREREQ,      VOUCHER_BASE_COST, blank_desc,          blank_effect           },
    [VOUCHER_ANTIMATTER]     = { "Antimatter",     VOUCHER_BLANK,          VOUCHER_BASE_COST, antimatter_desc,     antimatter_effect      },
};
// clang-format on

const VoucherInfo* get_voucher_registry_entry(u8 voucher_id)
{
    if (voucher_id >= NUM_ELEM_IN_ARR(s_voucher_registry))
        return NULL;

    return &s_voucher_registry[voucher_id];
}

size_t get_voucher_registry_size(void)
{
    return NUM_ELEM_IN_ARR(s_voucher_registry);
}

// Description Implementations

static int overstock_desc(const Voucher* voucher, Rect dest_rect)
{
    static const char desc[] = TTE_YELLOW_TAG "+1 " TTE_BLACK_TAG "card slot available in shop";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int clearance_sale_desc(const Voucher* voucher, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "All cards and packs in shop are " TTE_YELLOW_TAG "25% " TTE_BLACK_TAG "off";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int liquidation_desc(const Voucher* voucher, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "All cards and packs in shop are " TTE_YELLOW_TAG "50% " TTE_BLACK_TAG "off";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int reroll_surplus_desc(const Voucher* voucher, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Rerolls cost " TTE_YELLOW_TAG "$2 " TTE_BLACK_TAG "less";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int reroll_glut_desc(const Voucher* voucher, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Rerolls cost an additional " TTE_YELLOW_TAG "$2 " TTE_BLACK_TAG "less";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int grabber_desc(const Voucher* voucher, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Permanently gain " TTE_BLUE_TAG "+1 " TTE_BLACK_TAG "hand per round";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int wasteful_desc(const Voucher* voucher, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Permanently gain " TTE_RED_TAG "+1 " TTE_BLACK_TAG "discard per round";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int blank_desc(const Voucher* voucher, Rect dest_rect)
{
    static const char desc[] = TTE_BLACK_TAG "Does nothing?";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int antimatter_desc(const Voucher* voucher, Rect dest_rect)
{
    static const char desc[] = TTE_YELLOW_TAG "+1 " TTE_BLACK_TAG "Joker slot";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

// Effect Implementations

static void overstock_effect(void)
{
    if (g_game_vars.shop_item_slots < MAX_SHOP_ITEMS_LIMIT)
    {
        g_game_vars.shop_item_slots++;
        shop_add_top_row_item();
    }
}

static void discount_effect(void)
{
    shop_refresh_prices();
}

static void reroll_discount_effect(void)
{
    int new_cost = max(0, shop_get_reroll_cost() - 2);
    shop_set_reroll_cost(new_cost);
    shop_print_reroll_cost();
}

static void grabber_effect(void)
{
    g_game_vars.max_hands++;
    g_game_vars.hands++;
    display_hands();
}

static void wasteful_effect(void)
{
    g_game_vars.max_discards++;
    g_game_vars.discards++;
    display_discards();
}

static void blank_effect(void)
{
    // Intentionally does nothing; owning Blank unlocks Antimatter in the rollable pool.
}

static void antimatter_effect(void)
{
    if (g_game_vars.max_jokers < MAX_JOKERS_HELD_LIMIT)
    {
        g_game_vars.max_jokers++;
    }
}
