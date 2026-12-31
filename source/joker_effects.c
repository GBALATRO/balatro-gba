#include "game.h"
#include "game/round.h"
#include "game_variables.h"
#include "hand.h"
#include "joker.h"
#include "joker_gfx.h"
#include "list.h"
#include "random.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MISPRINT_MAX_MULT 23

#define DECLARE_JOKER_DESC_FUNC(joker_desc_name) \
    static int joker_desc_name(Joker* joker, Rect dest_rect);

#define DECLARE_JOKER_EFFECT_FUNC(joker_effect_name) \
    static u32 joker_effect_name(                    \
        Joker* joker,                                \
        Card* scored_card,                           \
        enum JokerEvent joker_event,                 \
        JokerEffect** joker_effect                   \
    );

#define SCORE_ON_EVENT_ONLY_WITH_CARD(scored_card, restricted_event, checked_event) \
    if (checked_event != restricted_event || scored_card == NULL)                   \
    {                                                                               \
        return JOKER_EFFECT_FLAG_NONE;                                              \
    }
#define SCORE_ON_EVENT_ONLY(restricted_event, checked_event) \
    if (checked_event != restricted_event)                   \
    {                                                        \
        return JOKER_EFFECT_FLAG_NONE;                       \
    }

static JokerEffect s_shared_joker_effect = {0};

// Joker Descriptions

DECLARE_JOKER_DESC_FUNC(basic_joker_desc)
DECLARE_JOKER_DESC_FUNC(greedy_joker_desc)
DECLARE_JOKER_DESC_FUNC(lusty_joker_desc)
DECLARE_JOKER_DESC_FUNC(wrathful_joker_desc)
DECLARE_JOKER_DESC_FUNC(gluttonous_joker_desc)
DECLARE_JOKER_DESC_FUNC(jolly_joker_desc)
DECLARE_JOKER_DESC_FUNC(zany_joker_desc)
DECLARE_JOKER_DESC_FUNC(mad_joker_desc)
DECLARE_JOKER_DESC_FUNC(crazy_joker_desc)
DECLARE_JOKER_DESC_FUNC(droll_joker_desc)
DECLARE_JOKER_DESC_FUNC(sly_joker_desc)
DECLARE_JOKER_DESC_FUNC(wily_joker_desc)
DECLARE_JOKER_DESC_FUNC(clever_joker_desc)
DECLARE_JOKER_DESC_FUNC(devious_joker_desc)
DECLARE_JOKER_DESC_FUNC(crafty_joker_desc)
DECLARE_JOKER_DESC_FUNC(half_joker_desc)
DECLARE_JOKER_DESC_FUNC(stencil_joker_desc)
DECLARE_JOKER_DESC_FUNC(misprint_joker_desc)
DECLARE_JOKER_DESC_FUNC(walkie_talkie_joker_desc)
DECLARE_JOKER_DESC_FUNC(fibonnaci_joker_desc)
DECLARE_JOKER_DESC_FUNC(banner_joker_desc)
DECLARE_JOKER_DESC_FUNC(mystic_summit_joker_desc)
DECLARE_JOKER_DESC_FUNC(blackboard_joker_desc)
DECLARE_JOKER_DESC_FUNC(blue_joker_desc)
DECLARE_JOKER_DESC_FUNC(raised_fist_joker_desc)
DECLARE_JOKER_DESC_FUNC(reserved_parking_joker_desc)
DECLARE_JOKER_DESC_FUNC(business_card_joker_desc)
DECLARE_JOKER_DESC_FUNC(scholar_joker_desc)
DECLARE_JOKER_DESC_FUNC(scary_face_joker_desc)
DECLARE_JOKER_DESC_FUNC(abstract_joker_desc)
DECLARE_JOKER_DESC_FUNC(bull_joker_desc)
DECLARE_JOKER_DESC_FUNC(smiley_face_joker_desc)
DECLARE_JOKER_DESC_FUNC(even_steven_joker_desc)
DECLARE_JOKER_DESC_FUNC(odd_todd_joker_desc)
DECLARE_JOKER_DESC_FUNC(acrobat_joker_desc)
DECLARE_JOKER_DESC_FUNC(hanging_chad_joker_desc)
DECLARE_JOKER_DESC_FUNC(the_duo_joker_desc)
DECLARE_JOKER_DESC_FUNC(the_trio_joker_desc)
DECLARE_JOKER_DESC_FUNC(the_family_joker_desc)
DECLARE_JOKER_DESC_FUNC(the_order_joker_desc)
DECLARE_JOKER_DESC_FUNC(the_tribe_joker_desc)
DECLARE_JOKER_DESC_FUNC(bootstraps_joker_desc)
DECLARE_JOKER_DESC_FUNC(shoot_the_moon_joker_desc)
DECLARE_JOKER_DESC_FUNC(pareidolia_joker_desc)
DECLARE_JOKER_DESC_FUNC(photograph_joker_desc)
DECLARE_JOKER_DESC_FUNC(dusk_joker_desc)
DECLARE_JOKER_DESC_FUNC(shortcut_joker_desc)
DECLARE_JOKER_DESC_FUNC(blueprint_joker_desc)
DECLARE_JOKER_DESC_FUNC(brainstorm_joker_desc)
DECLARE_JOKER_DESC_FUNC(hack_joker_desc)
DECLARE_JOKER_DESC_FUNC(four_fingers_joker_desc)
DECLARE_JOKER_DESC_FUNC(seltzer_joker_desc)
DECLARE_JOKER_DESC_FUNC(sock_and_buskin_joker_desc)

// Joker Effect functions

static u32 sinful_joker_effect(
    Card* scored_card,
    u8 sinful_suit,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
);

static Joker* blueprint_brainstorm_get_copied_joker(const Joker* copy_joker, bool* is_owned);

DECLARE_JOKER_EFFECT_FUNC(joker_effect_noop)
DECLARE_JOKER_EFFECT_FUNC(basic_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(greedy_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(lusty_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(wrathful_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(gluttonous_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(jolly_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(zany_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(mad_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(crazy_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(droll_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(sly_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(wily_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(clever_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(devious_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(crafty_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(half_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(stencil_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(misprint_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(walkie_talkie_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(fibonnaci_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(banner_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(mystic_summit_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(blackboard_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(blue_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(raised_fist_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(reserved_parking_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(business_card_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(scholar_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(scary_face_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(abstract_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(bull_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(smiley_face_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(even_steven_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(odd_todd_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(acrobat_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(hanging_chad_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(the_duo_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(the_trio_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(the_family_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(the_order_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(the_tribe_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(bootstraps_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(shoot_the_moon_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(photograph_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(dusk_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(blueprint_brainstorm_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(hack_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(seltzer_joker_effect)
DECLARE_JOKER_EFFECT_FUNC(sock_and_buskin_joker_effect)

/* Vanilla Jokers are placed in `.jokers.00_vanilla.<000..052>` so SORT_BY_NAME in
 * `gba_cart.ld` preserves their exact IDs (`0..52`) regardless of compiler reordering
 * or linked mod libraries.
 *
 * TODO: move Name and Description printing out of this when the CardInstance is implemented.
 */
#define REGISTER_VANILLA_JOKER(       \
    order,                            \
    sym,                              \
    name_,                            \
    rarity_,                          \
    base_value_,                      \
    is_desc_dynamic_,                 \
    sheet_num,                        \
    sheet_idx_,                       \
    desc_func_,                       \
    effect_func_                      \
)                                     \
    REGISTER_JOKER_IN_SECTION(        \
        ".jokers.00_vanilla." #order, \
        sym,                          \
        name_,                        \
        rarity_,                      \
        base_value_,                  \
        is_desc_dynamic_,             \
        true,                         \
        joker_gfx##sheet_num##Tiles,  \
        joker_gfx##sheet_num##Pal,    \
        sheet_idx_,                   \
        NULL,                         \
        desc_func_,                   \
        effect_func_                  \
    )

// clang-format off
// Spritesheet 0
REGISTER_VANILLA_JOKER(000, basic,            "Joker",            COMMON_JOKER,   2,  false, 0,  0,  basic_joker_desc,            basic_joker_effect);
REGISTER_VANILLA_JOKER(001, abstract,         "Abstract Joker",   COMMON_JOKER,   4,  false, 0,  1,  abstract_joker_desc,         abstract_joker_effect);
REGISTER_VANILLA_JOKER(002, half,             "Half Joker",       COMMON_JOKER,   5,  false, 0,  2,  half_joker_desc,             half_joker_effect);
REGISTER_VANILLA_JOKER(003, misprint,         "Misprint",         COMMON_JOKER,   4,  true,  0,  3,  misprint_joker_desc,         misprint_joker_effect);
REGISTER_VANILLA_JOKER(004, scary_face,       "Scary Face",       COMMON_JOKER,   4,  false, 0,  4,  scary_face_joker_desc,       scary_face_joker_effect);
REGISTER_VANILLA_JOKER(005, sock_and_buskin,  "Sock and Buskin",  UNCOMMON_JOKER, 6,  false, 0,  5,  sock_and_buskin_joker_desc,  sock_and_buskin_joker_effect);
REGISTER_VANILLA_JOKER(006, acrobat,          "Acrobat",          UNCOMMON_JOKER, 6,  false, 0,  6,  acrobat_joker_desc,          acrobat_joker_effect);
REGISTER_VANILLA_JOKER(007, fibonacci,        "Fibonacci",        UNCOMMON_JOKER, 8,  false, 0,  7,  fibonnaci_joker_desc,        fibonnaci_joker_effect);
REGISTER_VANILLA_JOKER(008, scholar,          "Scholar",          COMMON_JOKER,   4,  false, 0,  8,  scholar_joker_desc,          scholar_joker_effect);
REGISTER_VANILLA_JOKER(009, crafty,           "Crafty Joker",     COMMON_JOKER,   4,  false, 0,  9,  crafty_joker_desc,           crafty_joker_effect);
REGISTER_VANILLA_JOKER(010, droll,            "Droll Joker",      COMMON_JOKER,   4,  false, 0,  10, droll_joker_desc,            droll_joker_effect);
REGISTER_VANILLA_JOKER(011, raised_fist,      "Raised Fist",      COMMON_JOKER,   5,  false, 0,  11, raised_fist_joker_desc,      raised_fist_joker_effect);
REGISTER_VANILLA_JOKER(012, reserved_parking, "Reserved Parking", COMMON_JOKER,   6,  false, 0,  12, reserved_parking_joker_desc, reserved_parking_joker_effect);
REGISTER_VANILLA_JOKER(013, business_card,    "Business Card",    COMMON_JOKER,   4,  false, 0,  13, business_card_joker_desc,    business_card_joker_effect);
REGISTER_VANILLA_JOKER(014, hanging_chad,     "Hanging Chad",     COMMON_JOKER,   4,  false, 0,  14, hanging_chad_joker_desc,     hanging_chad_joker_effect);
REGISTER_VANILLA_JOKER(015, stencil,          "Joker Stencil",    UNCOMMON_JOKER, 8,  false, 0,  15, stencil_joker_desc,          stencil_joker_effect);
REGISTER_VANILLA_JOKER(016, banner,           "Banner",           COMMON_JOKER,   5,  false, 0,  16, banner_joker_desc,           banner_joker_effect);
REGISTER_VANILLA_JOKER(017, shoot_the_moon,   "Shoot the Moon",   COMMON_JOKER,   5,  false, 0,  17, shoot_the_moon_joker_desc,   shoot_the_moon_joker_effect);
// Spritesheet 1
REGISTER_VANILLA_JOKER(018, greedy,           "Greedy Joker",     COMMON_JOKER,   5,  false, 1,  0,  greedy_joker_desc,           greedy_joker_effect);
REGISTER_VANILLA_JOKER(019, lusty,            "Lusty Joker",      COMMON_JOKER,   5,  false, 1,  1,  lusty_joker_desc,            lusty_joker_effect);
// Spritesheet 2
REGISTER_VANILLA_JOKER(020, wrathful,         "Wrathful Joker",   COMMON_JOKER,   5,  false, 2,  0,  wrathful_joker_desc,         wrathful_joker_effect);
REGISTER_VANILLA_JOKER(021, gluttonous,       "Gluttonous Joker", COMMON_JOKER,   5,  false, 2,  1,  gluttonous_joker_desc,       gluttonous_joker_effect);
// Spritesheet 3
REGISTER_VANILLA_JOKER(022, crazy,            "Crazy Joker",      COMMON_JOKER,   4,  false, 3,  0,  crazy_joker_desc,            crazy_joker_effect);
REGISTER_VANILLA_JOKER(023, mad,              "Mad Joker",        COMMON_JOKER,   4,  false, 3,  1,  mad_joker_desc,              mad_joker_effect);
REGISTER_VANILLA_JOKER(024, clever,           "Clever Joker",     COMMON_JOKER,   4,  false, 3,  2,  clever_joker_desc,           clever_joker_effect);
REGISTER_VANILLA_JOKER(025, devious,          "Devious Joker",    COMMON_JOKER,   4,  false, 3,  3,  devious_joker_desc,          devious_joker_effect);
REGISTER_VANILLA_JOKER(026, even_steven,      "Even Steven",      COMMON_JOKER,   4,  false, 3,  4,  even_steven_joker_desc,      even_steven_joker_effect);
// Spritesheet 4
REGISTER_VANILLA_JOKER(027, blackboard,       "Blackboard",       UNCOMMON_JOKER, 6,  false, 4,  0,  blackboard_joker_desc,       blackboard_joker_effect);
REGISTER_VANILLA_JOKER(028, mystic_summit,    "Mystic Summit",    COMMON_JOKER,   5,  false, 4,  1,  mystic_summit_joker_desc,    mystic_summit_joker_effect);
REGISTER_VANILLA_JOKER(029, walkie_talkie,    "Walkie Talkie",    COMMON_JOKER,   4,  false, 4,  2,  walkie_talkie_joker_desc,    walkie_talkie_joker_effect);
REGISTER_VANILLA_JOKER(030, zany,             "Zany Joker",       COMMON_JOKER,   4,  false, 4,  3,  zany_joker_desc,             zany_joker_effect);
REGISTER_VANILLA_JOKER(031, wily,             "Wily Joker",       COMMON_JOKER,   4,  false, 4,  4,  wily_joker_desc,             wily_joker_effect);
// Spritesheet 5
REGISTER_VANILLA_JOKER(032, sly,              "Sly Joker",        COMMON_JOKER,   3,  false, 5,  0,  sly_joker_desc,              sly_joker_effect);
REGISTER_VANILLA_JOKER(033, jolly,            "Jolly Joker",      COMMON_JOKER,   3,  false, 5,  1,  jolly_joker_desc,            jolly_joker_effect);
REGISTER_VANILLA_JOKER(034, blue,             "Blue Joker",       COMMON_JOKER,   5,  false, 5,  2,  blue_joker_desc,             blue_joker_effect);
REGISTER_VANILLA_JOKER(035, odd_todd,         "Odd Todd",         COMMON_JOKER,   4,  false, 5,  3,  odd_todd_joker_desc,         odd_todd_joker_effect);
// Spritesheet 6
REGISTER_VANILLA_JOKER(036, the_duo,          "The Duo",          RARE_JOKER,     8,  false, 6,  0,  the_duo_joker_desc,          the_duo_joker_effect);
REGISTER_VANILLA_JOKER(037, the_trio,         "The Trio",         RARE_JOKER,     8,  false, 6,  1,  the_trio_joker_desc,         the_trio_joker_effect);
REGISTER_VANILLA_JOKER(038, the_order,        "The Order",        RARE_JOKER,     8,  false, 6,  2,  the_order_joker_desc,        the_order_joker_effect);
REGISTER_VANILLA_JOKER(039, the_tribe,        "The Tribe",        RARE_JOKER,     8,  false, 6,  3,  the_tribe_joker_desc,        the_tribe_joker_effect);
// Spritesheet 7
REGISTER_VANILLA_JOKER(040, the_family,       "The Family",       RARE_JOKER,     8,  false, 7,  0,  the_family_joker_desc,       the_family_joker_effect);
REGISTER_VANILLA_JOKER(041, brainstorm,       "Brainstorm",       RARE_JOKER,     10, false, 7,  1,  brainstorm_joker_desc,       blueprint_brainstorm_joker_effect);
// Spritesheet 8
REGISTER_VANILLA_JOKER(042, smiley_face,      "Smiley Face",      COMMON_JOKER,   4,  false, 8,  0,  smiley_face_joker_desc,      smiley_face_joker_effect);
REGISTER_VANILLA_JOKER(043, bull,             "Bull",             UNCOMMON_JOKER, 6,  false, 8,  1,  bull_joker_desc,             bull_joker_effect);
// Individual Jokers
REGISTER_VANILLA_JOKER(044, photograph,       "Photograph",       COMMON_JOKER,   5,  false, 9,  0,  photograph_joker_desc,       photograph_joker_effect);
REGISTER_VANILLA_JOKER(045, hack,             "Hack",             UNCOMMON_JOKER, 6,  false, 10, 0,  hack_joker_desc,             hack_joker_effect);
REGISTER_VANILLA_JOKER(046, pareidolia,       "Pareidolia",       UNCOMMON_JOKER, 5,  false, 11, 0,  pareidolia_joker_desc,       joker_effect_noop);
REGISTER_VANILLA_JOKER(047, bootstraps,       "Bootstraps",       UNCOMMON_JOKER, 7,  false, 12, 0,  bootstraps_joker_desc,       bootstraps_joker_effect);
REGISTER_VANILLA_JOKER(048, shortcut,         "Shortcut",         UNCOMMON_JOKER, 7,  false, 13, 0,  shortcut_joker_desc,         joker_effect_noop);
REGISTER_VANILLA_JOKER(049, dusk,             "Dusk",             UNCOMMON_JOKER, 5,  false, 14, 0,  dusk_joker_desc,             dusk_joker_effect);
REGISTER_VANILLA_JOKER(050, four_fingers,     "Four Fingers",     UNCOMMON_JOKER, 7,  false, 15, 0,  four_fingers_joker_desc,     joker_effect_noop);
REGISTER_VANILLA_JOKER(051, seltzer,          "Seltzer",          UNCOMMON_JOKER, 6,  false, 16, 0,  seltzer_joker_desc,          seltzer_joker_effect);
REGISTER_VANILLA_JOKER(052, blueprint,        "Blueprint",        RARE_JOKER,     10, false, 17, 0,  blueprint_joker_desc,        blueprint_brainstorm_joker_effect);
// clang-format on

#pragma region JOKER DESCRIPTIONS

static int basic_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_RED_TAG "+4 " TTE_BLACK_TAG "Mult";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int greedy_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Played cards with " TTE_DIAMOND_TAG TTE_BLACK_TAG "suit give " TTE_RED_TAG
                      "+3 " TTE_BLACK_TAG "Mult when scored";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int lusty_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Played cards with " TTE_HEART_TAG TTE_BLACK_TAG "suit give " TTE_RED_TAG
                      "+3 " TTE_BLACK_TAG "Mult when scored";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int wrathful_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Played cards with " TTE_SPADE_TAG TTE_BLACK_TAG "suit give " TTE_RED_TAG
                      "+3 " TTE_BLACK_TAG "Mult when scored";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int gluttonous_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Played cards with " TTE_CLUB_TAG TTE_BLACK_TAG "suit give " TTE_RED_TAG
                      "+3 " TTE_BLACK_TAG "Mult when scored";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int jolly_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_RED_TAG "+8 " TTE_BLACK_TAG "Mult if played hand contains a " TTE_YELLOW_TAG "Pair";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int zany_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_RED_TAG
        "+12 " TTE_BLACK_TAG "Mult if played hand contains a " TTE_YELLOW_TAG "Three of a Kind";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int mad_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_RED_TAG
        "+10 " TTE_BLACK_TAG "Mult if played hand contains a " TTE_YELLOW_TAG "Two Pair";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int crazy_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_RED_TAG
        "+12 " TTE_BLACK_TAG "Mult if played hand contains a " TTE_YELLOW_TAG "Straight";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int droll_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_RED_TAG "+10 " TTE_BLACK_TAG "Mult if played hand contains a " TTE_YELLOW_TAG "Flush";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int sly_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLUE_TAG "+50 " TTE_BLACK_TAG "Chips if played hand contains a " TTE_YELLOW_TAG "Pair";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int wily_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_BLUE_TAG
        "+100 " TTE_BLACK_TAG "Chips if played hand contains a " TTE_YELLOW_TAG "Three of a Kind";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int clever_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_BLUE_TAG
        "+80 " TTE_BLACK_TAG "Chips if played hand contains a " TTE_YELLOW_TAG "Two Pair";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int devious_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_BLUE_TAG
        "+100 " TTE_BLACK_TAG "Chips if played hand contains a " TTE_YELLOW_TAG "Straight";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int crafty_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLUE_TAG "+80 " TTE_BLACK_TAG "Chips if played hand contains a " TTE_YELLOW_TAG "Flush";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int half_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_RED_TAG "+20 " TTE_BLACK_TAG "Mult if played hand contains " TTE_YELLOW_TAG
                    "3 " TTE_BLACK_TAG "or fewer cards";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int stencil_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc_format[] =
        TTE_RED_TAG "X1 " TTE_BLACK_TAG
                    "Mult for each empty Joker slot Joker Stencil included\n\n(Now " TTE_RED_TAG
                    "X%ld " TTE_BLACK_TAG "Mult)";
    const u32 desc_max_size = 130;

    List* jokers = get_jokers_list();
    u32 stencil_bonus = MAX_JOKERS_HELD_SIZE - list_get_len(jokers);

    ListItr itr = list_itr_create(jokers);
    JokerObject* joker_object;
    while ((joker_object = list_itr_next(&itr)))
    {
        if (joker_object->joker->id == STENCIL_JOKER_ID)
            stencil_bonus++;
    }

    char desc[desc_max_size];
    snprintf(desc, desc_max_size, desc_format, stencil_bonus);

    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int misprint_joker_desc(Joker* joker, Rect dest_rect)
{
    // TODO: print glitchy desc with occasional next card reveal
    char desc[] = TTE_YELLOW_TAG "Random" TTE_BLACK_TAG " Mult between " TTE_RED_TAG
                                 "+0" TTE_BLACK_TAG " and " TTE_RED_TAG "+23";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int walkie_talkie_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Each played " TTE_YELLOW_TAG "10 " TTE_BLACK_TAG "or " TTE_YELLOW_TAG
                      "4 " TTE_BLACK_TAG "gives " TTE_BLUE_TAG "+10 " TTE_BLACK_TAG
                      "Chips and " TTE_RED_TAG "+4 " TTE_BLACK_TAG "Mult when scored";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int fibonnaci_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Each played\n" TTE_YELLOW_TAG "Ace" TTE_BLACK_TAG ", " TTE_YELLOW_TAG
                      "2" TTE_BLACK_TAG ", " TTE_YELLOW_TAG "3" TTE_BLACK_TAG ", " TTE_YELLOW_TAG
                      "5" TTE_BLACK_TAG ", " TTE_YELLOW_TAG "8\n" TTE_BLACK_TAG "gives " TTE_RED_TAG
                      "+8 " TTE_BLACK_TAG "Mult when scored";

    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int banner_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLUE_TAG "+30 " TTE_BLACK_TAG "Chips for each remaining " TTE_YELLOW_TAG "discard";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int mystic_summit_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_RED_TAG "+15 " TTE_BLACK_TAG "Mult when " TTE_YELLOW_TAG
                                           "0 " TTE_BLACK_TAG "discards remaining ";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int blackboard_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_RED_TAG
        "X3 " TTE_BLACK_TAG "Mult if all cards held in hand are " TTE_SPADE_TAG TTE_BLACK_TAG
        "or " TTE_CLUB_TAG;
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int blue_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc_format[] =
        TTE_BLUE_TAG "+2 " TTE_BLACK_TAG "Chips for each remaining card in " TTE_YELLOW_TAG
                     "deck" TTE_BLACK_TAG "\n\n(Now " TTE_BLUE_TAG "+%ld" TTE_BLACK_TAG " Chips)";
    const u32 desc_max_size = 139;

    u32 blue_bonus = (get_deck_top() + 1) * 2;

    char desc[desc_max_size];
    snprintf(desc, desc_max_size, desc_format, blue_bonus);

    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int raised_fist_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Adds " TTE_YELLOW_TAG "double" TTE_BLACK_TAG " the rank of " TTE_YELLOW_TAG
                      "lowest" TTE_BLACK_TAG " ranked card held in hand to Mult";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int reserved_parking_joker_desc(Joker* joker, Rect dest_rect)
{
    (void)joker;
    char desc[192];
    snprintf(
        desc,
        sizeof(desc),
        TTE_BLACK_TAG "Each " TTE_YELLOW_TAG "face" TTE_BLACK_TAG
                      " card held in hand has a " TTE_GREEN_TAG "%lu in 2" TTE_BLACK_TAG
                      " chance to give " TTE_YELLOW_TAG "$1",
        (unsigned long)game_get_probability_numerator(1)
    );
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int business_card_joker_desc(Joker* joker, Rect dest_rect)
{
    (void)joker;
    char desc[192];
    snprintf(
        desc,
        sizeof(desc),
        TTE_BLACK_TAG "Played " TTE_YELLOW_TAG "face" TTE_BLACK_TAG " cards have a " TTE_GREEN_TAG
                      "%lu in 2" TTE_BLACK_TAG " chance to give " TTE_YELLOW_TAG "$2" TTE_BLACK_TAG
                      " when scored",
        (unsigned long)game_get_probability_numerator(1)
    );
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int scholar_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_BLACK_TAG
        "Played " TTE_YELLOW_TAG "Aces" TTE_BLACK_TAG " give " TTE_BLUE_TAG "+20" TTE_BLACK_TAG
        " Chips and " TTE_RED_TAG "+4" TTE_BLACK_TAG " Mult when scored";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int scary_face_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Played " TTE_YELLOW_TAG "face" TTE_BLACK_TAG " cards give " TTE_BLUE_TAG
                      "+30" TTE_BLACK_TAG " Chips when scored";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int abstract_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc_format[] =
        TTE_RED_TAG "+3" TTE_BLACK_TAG " Mult for each " TTE_YELLOW_TAG "Joker" TTE_BLACK_TAG
                    " card\n\n(Now " TTE_RED_TAG "+%ld" TTE_BLACK_TAG " Mult)";
    const u32 desc_max_size = 125;

    u32 abstract_bonus = list_get_len(get_jokers_list()) * 3;

    char desc[desc_max_size];
    snprintf(desc, desc_max_size, desc_format, abstract_bonus);

    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int bull_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc_format[] =
        TTE_BLUE_TAG "+2" TTE_BLACK_TAG " Chips for each " TTE_YELLOW_TAG "$1" TTE_BLACK_TAG
                     " you have\n\n(Now " TTE_BLUE_TAG "+%ld" TTE_BLACK_TAG " Chips)";
    const u32 desc_max_size = 127;

    u32 bull_bonus = (g_game_vars.money > 0) ? g_game_vars.money * 2 : 0;

    char desc[desc_max_size];
    snprintf(desc, desc_max_size, desc_format, bull_bonus);

    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int smiley_face_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Played " TTE_YELLOW_TAG "face" TTE_BLACK_TAG " cards give " TTE_RED_TAG
                      "+5" TTE_BLACK_TAG " Mult when scored";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int even_steven_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Played cards with " TTE_YELLOW_TAG "even rank give " TTE_RED_TAG
                      "+4" TTE_BLACK_TAG " Mult when scored\n(10, 8, 6, 4, 2)";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int odd_todd_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Played cards with " TTE_YELLOW_TAG "odd rank give " TTE_BLUE_TAG
                      "+31" TTE_BLACK_TAG " Chips when scored\n(A, 9, 7, 5, 3)";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int acrobat_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_RED_TAG "X3" TTE_BLACK_TAG " Mult on " TTE_YELLOW_TAG
                                           "final hand" TTE_BLACK_TAG " of round";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int hanging_chad_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_BLACK_TAG "Retrigger " TTE_YELLOW_TAG "first" TTE_BLACK_TAG
                                             " played card used in scoring " TTE_YELLOW_TAG
                                             "2" TTE_BLACK_TAG " additional times ";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int the_duo_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_RED_TAG "X2" TTE_BLACK_TAG " Mult if played hand contains a " TTE_YELLOW_TAG "Pair";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int the_trio_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_RED_TAG
        "X3" TTE_BLACK_TAG " Mult if played hand contains a " TTE_YELLOW_TAG "Three of a Kind";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int the_family_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_RED_TAG
        "X4" TTE_BLACK_TAG " Mult if played hand contains a " TTE_YELLOW_TAG "Four of a Kind";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int the_order_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_RED_TAG "X3" TTE_BLACK_TAG " Mult if played hand contains a " TTE_YELLOW_TAG "Straight";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int the_tribe_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_RED_TAG "X2" TTE_BLACK_TAG " Mult if played hand contains a " TTE_YELLOW_TAG "Flush";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int bootstraps_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc_format[] =
        TTE_RED_TAG "+2" TTE_BLACK_TAG " Mult for every " TTE_YELLOW_TAG "$5" TTE_BLACK_TAG
                    " you have\n\n(Now " TTE_RED_TAG "+%ld" TTE_BLACK_TAG " Mult)";
    const u32 desc_max_size = 125;

    u32 bootstrap_bonus = (g_game_vars.money > 0) ? (g_game_vars.money / 5) * 2 : 0;

    char desc[desc_max_size];
    snprintf(desc, desc_max_size, desc_format, bootstrap_bonus);

    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int shoot_the_moon_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Each " TTE_YELLOW_TAG "Queen" TTE_BLACK_TAG
                      " held in hand gives " TTE_RED_TAG "+13" TTE_BLACK_TAG " Mult";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int photograph_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "First played " TTE_YELLOW_TAG "face" TTE_BLACK_TAG " card gives " TTE_RED_TAG
                      "X2" TTE_BLACK_TAG " Mult when scored";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int dusk_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_BLACK_TAG "Retrigger all played cards in " TTE_YELLOW_TAG
                                             "final hand" TTE_BLACK_TAG " of the round";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

#define COMPATIBLE_TEXT      TTE_GREEN_TAG "\n\n(Compatible)"
#define INCOMPATIBLE_TEXT    TTE_RED_TAG "\n\n(Incompatible)"
#define BRAINSTORM_BASE_DESC TTE_BLACK_TAG "Copies ability of the leftmost " TTE_YELLOW_TAG "Joker"
#define BLUEPRINT_BASE_DESC \
    TTE_BLACK_TAG "Copies ability of " TTE_YELLOW_TAG "Joker" TTE_BLACK_TAG " to the right"

static int brainstorm_joker_desc(Joker* joker, Rect dest_rect)
{
    bool owned = false;
    Joker* copied_joker = blueprint_brainstorm_get_copied_joker(joker, &owned);
    const char* desc = !owned       ? BRAINSTORM_BASE_DESC
                     : copied_joker ? BRAINSTORM_BASE_DESC COMPATIBLE_TEXT
                                    : BRAINSTORM_BASE_DESC INCOMPATIBLE_TEXT;
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

// This function is basically the same as the brainstorm one, but it's been duplicated to avoid
// doing any complicated shenanigans with the description strings.
// I think it's way simpler and efficient that way.
static int blueprint_joker_desc(Joker* joker, Rect dest_rect)
{
    bool owned = false;
    Joker* copied_joker = blueprint_brainstorm_get_copied_joker(joker, &owned);
    const char* desc = !owned       ? BLUEPRINT_BASE_DESC
                     : copied_joker ? BLUEPRINT_BASE_DESC COMPATIBLE_TEXT
                                    : BLUEPRINT_BASE_DESC INCOMPATIBLE_TEXT;
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int hack_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] = TTE_BLACK_TAG
        "Retrigger each played " TTE_YELLOW_TAG "2" TTE_BLACK_TAG ", " TTE_YELLOW_TAG
        "3" TTE_BLACK_TAG ", " TTE_YELLOW_TAG "4" TTE_BLACK_TAG ", or " TTE_YELLOW_TAG "5";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int seltzer_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc_format[] = TTE_BLACK_TAG
        "Retrigger all cards played for the next " TTE_YELLOW_TAG "%ld" TTE_BLACK_TAG " hands";
    const u32 desc_max_size = 94;

    char desc[desc_max_size];
    snprintf(desc, desc_max_size, desc_format, joker->persistent_state);

    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int sock_and_buskin_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Retrigger all played " TTE_YELLOW_TAG "face" TTE_BLACK_TAG " cards";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int pareidolia_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "All cards are considered " TTE_YELLOW_TAG "face" TTE_BLACK_TAG " cards";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int shortcut_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "Allows " TTE_YELLOW_TAG "Straights" TTE_BLACK_TAG
                      " to be made with gaps of " TTE_YELLOW_TAG "1 rank" TTE_BLACK_TAG
                      "\n\n(ex: " TTE_YELLOW_TAG "10 8 6 5 3" TTE_BLACK_TAG ")";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

static int four_fingers_joker_desc(Joker* joker, Rect dest_rect)
{
    static const char desc[] =
        TTE_BLACK_TAG "All " TTE_YELLOW_TAG "Flushes" TTE_BLACK_TAG " and " TTE_YELLOW_TAG
                      "Straights" TTE_BLACK_TAG " can be made with 4 cards";
    return tte_printf_justified_in_rect(desc, dest_rect, JUSTIFY_CENTER, SCREEN_LEFT, true);
}

#pragma endregion

#pragma region JOKER EFFECTS

static u32 joker_effect_noop(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    return JOKER_EFFECT_FLAG_NONE;
}

static u32 basic_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)
    *joker_effect = &s_shared_joker_effect;

    (*joker_effect)->mult = 4;

    return JOKER_EFFECT_FLAG_MULT;
}

static u32 sinful_joker_effect(
    Card* scored_card,
    u8 sinful_suit,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY_WITH_CARD(scored_card, JOKER_EVENT_ON_CARD_SCORED, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (card_suits_match(scored_card->suit, sinful_suit))
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->mult = 3;
        effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
    }
    return effect_flags_ret;
}

static u32 greedy_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    return sinful_joker_effect(scored_card, DIAMONDS, joker_event, joker_effect);
}

static u32 lusty_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    return sinful_joker_effect(scored_card, HEARTS, joker_event, joker_effect);
}

static u32 wrathful_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    return sinful_joker_effect(scored_card, SPADES, joker_event, joker_effect);
}

static u32 gluttonous_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    return sinful_joker_effect(scored_card, CLUBS, joker_event, joker_effect);
}

static u32 jolly_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->PAIR)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->mult = 8;
        effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 zany_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->THREE_OF_A_KIND)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->mult = 12;
        effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 mad_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->TWO_PAIR)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->mult = 10;
        effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 crazy_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->STRAIGHT)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->mult = 12;
        effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 droll_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->FLUSH)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->mult = 10;
        effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 sly_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->PAIR)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->chips = 50;
        effect_flags_ret = JOKER_EFFECT_FLAG_CHIPS;
    }

    return effect_flags_ret;
}

static u32 wily_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->THREE_OF_A_KIND)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->chips = 100;
        effect_flags_ret = JOKER_EFFECT_FLAG_CHIPS;
    }

    return effect_flags_ret;
}

static u32 clever_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->TWO_PAIR)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->chips = 80;
        effect_flags_ret = JOKER_EFFECT_FLAG_CHIPS;
    }

    return effect_flags_ret;
}

static u32 devious_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->STRAIGHT)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->chips = 100;
        effect_flags_ret = JOKER_EFFECT_FLAG_CHIPS;
    }

    return effect_flags_ret;
}

static u32 crafty_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->FLUSH)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->chips = 80;
        effect_flags_ret = JOKER_EFFECT_FLAG_CHIPS;
    }

    return effect_flags_ret;
}

static u32 half_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    int played_size = get_played_size();
    if (played_size <= 3)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->mult = 20;
        effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 stencil_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    *joker_effect = &s_shared_joker_effect;

    List* jokers = get_jokers_list();

    // +1 xmult per empty joker slot...
    int num_jokers = list_get_len(jokers);

    (*joker_effect)->xmult = (MAX_JOKERS_HELD_SIZE)-num_jokers;

    // ...and also each stencil_joker adds +1 xmult
    ListItr itr = list_itr_create(jokers);
    JokerObject* joker_object;

    while ((joker_object = list_itr_next(&itr)))
    {
        if (joker_object->joker->id == STENCIL_JOKER_ID)
            (*joker_effect)->xmult++;
    }

    return JOKER_EFFECT_FLAG_XMULT;
}

#define MISPRINT_MAX_MULT 23
static u32 misprint_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    *joker_effect = &s_shared_joker_effect;

    (*joker_effect)->mult = rng_get_u32(RNG_SEQ_JOKER_MISPRINT) % (MISPRINT_MAX_MULT + 1);

    return JOKER_EFFECT_FLAG_MULT;
}

static u32 walkie_talkie_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY_WITH_CARD(scored_card, JOKER_EVENT_ON_CARD_SCORED, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (scored_card->rank == TEN || scored_card->rank == FOUR)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->chips = 10;
        (*joker_effect)->mult = 4;
        effect_flags_ret = JOKER_EFFECT_FLAG_CHIPS | JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 fibonnaci_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY_WITH_CARD(scored_card, JOKER_EVENT_ON_CARD_SCORED, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    switch (scored_card->rank)
    {
        case ACE:
        case TWO:
        case THREE:
        case FIVE:
        case EIGHT:
            *joker_effect = &s_shared_joker_effect;
            (*joker_effect)->mult = 8;
            effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
            break;
        default:
            break;
    }

    return effect_flags_ret;
}

static u32 banner_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_num_discards_remaining() > 0)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->chips = 30 * get_num_discards_remaining();
        effect_flags_ret = JOKER_EFFECT_FLAG_CHIPS;
    }

    return effect_flags_ret;
}

static u32 mystic_summit_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_num_discards_remaining() == 0)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->mult = 15;
        effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 blackboard_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    bool all_cards_are_spades_or_clubs = true;
    CardObject** hand = get_hand_array();
    for (int i = 0; i < get_num_cards_in_hand(); i++)
    {
        u8 suit = hand[i]->card->suit;
        if (suit == HEARTS || suit == DIAMONDS)
        {
            all_cards_are_spades_or_clubs = false;
            break;
        }
    }

    if (all_cards_are_spades_or_clubs)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->xmult = 3;
        effect_flags_ret = JOKER_EFFECT_FLAG_XMULT;
    }

    return effect_flags_ret;
}

static u32 blue_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    *joker_effect = &s_shared_joker_effect;

    (*joker_effect)->chips = (get_deck_top() + 1) * 2;

    return JOKER_EFFECT_FLAG_CHIPS;
}

static u32 raised_fist_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    s32* p_lowest_value_index = &(joker->scoring_state);

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    switch (joker_event)
    {
        // Use this event to compute the index of the lowest value card only once.
        // Aces are always considered high value, even in an ace-low straight
        case JOKER_EVENT_ON_HAND_PLAYED:
            *p_lowest_value_index = 0;
            u8 lowest_value = IMPOSSIBLY_HIGH_CARD_VALUE;
            CardObject** hand = get_hand_array();
            for (int i = 0; i < get_num_cards_in_hand(); i++)
            {
                u8 value = card_get_value(hand[i]->card);
                if (lowest_value > value)
                {
                    *p_lowest_value_index = i;
                    lowest_value = value;
                }
            }
            break;

        case JOKER_EVENT_ON_CARD_HELD:
            if (get_scored_card_index() == *p_lowest_value_index)
            {
                *joker_effect = &s_shared_joker_effect;

                (*joker_effect)->mult = 2 * card_get_value(scored_card);
                effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
            }
            break;

        default:
            break;
    }

    return effect_flags_ret;
}

static u32 reserved_parking_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_ON_CARD_HELD, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (card_is_face(scored_card) && game_roll_probability(1, 2, RNG_SEQ_JOKER_RESERVED_PARKING))
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->money = 1;
        effect_flags_ret = JOKER_EFFECT_FLAG_MONEY;
    }

    return effect_flags_ret;
};

static u32 business_card_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY_WITH_CARD(scored_card, JOKER_EVENT_ON_CARD_SCORED, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (card_is_face(scored_card) && game_roll_probability(1, 2, RNG_SEQ_JOKER_BUSINESS_CARD))
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->money = 2;
        effect_flags_ret = JOKER_EFFECT_FLAG_MONEY;
    }

    return effect_flags_ret;
}

static u32 scholar_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY_WITH_CARD(scored_card, JOKER_EVENT_ON_CARD_SCORED, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (scored_card->rank == ACE)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->chips = 20;
        (*joker_effect)->mult = 4;
        effect_flags_ret = JOKER_EFFECT_FLAG_CHIPS | JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 scary_face_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY_WITH_CARD(scored_card, JOKER_EVENT_ON_CARD_SCORED, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (card_is_face(scored_card))
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->chips = 30;
        effect_flags_ret = JOKER_EFFECT_FLAG_CHIPS;
    }

    return effect_flags_ret;
}

static u32 abstract_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    *joker_effect = &s_shared_joker_effect;

    // +1 xmult per occupied joker slot
    int num_jokers = list_get_len(get_jokers_list());

    (*joker_effect)->mult = num_jokers * 3;

    return JOKER_EFFECT_FLAG_MULT;
}

static u32 bull_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    // The wiki says it does nothing if money is 0 or below
    // This allows us to avoid scoring negative Chips
    if (g_game_vars.money > 0)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->chips = g_game_vars.money * 2;
        effect_flags_ret = JOKER_EFFECT_FLAG_CHIPS;
    }

    return effect_flags_ret;
}

static u32 smiley_face_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY_WITH_CARD(scored_card, JOKER_EVENT_ON_CARD_SCORED, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (card_is_face(scored_card))
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->mult = 5;
        effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 even_steven_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY_WITH_CARD(scored_card, JOKER_EVENT_ON_CARD_SCORED, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    switch (scored_card->rank)
    {
        case KING:
        case QUEEN:
        case JACK:
            break;
        default:
            if (card_get_value(scored_card) % 2 == 0)
            {
                *joker_effect = &s_shared_joker_effect;

                (*joker_effect)->mult = 4;
                effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
            }
            break;
    }

    return effect_flags_ret;
}

static u32 odd_todd_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY_WITH_CARD(scored_card, JOKER_EVENT_ON_CARD_SCORED, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (card_get_value(scored_card) % 2 == 1) // todo test ace
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->chips = 31;
        effect_flags_ret = JOKER_EFFECT_FLAG_CHIPS;
    }

    return effect_flags_ret;
}

static u32 acrobat_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    // 0 remaining hands mean we're scoring the last hand
    if (get_num_hands_remaining() == 0)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->xmult = 3;
        effect_flags_ret = JOKER_EFFECT_FLAG_XMULT;
    }

    return effect_flags_ret;
}

static u32 hanging_chad_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;
    s32* p_remaining_retriggers = &(joker->scoring_state);

    switch (joker_event)
    {
        case JOKER_EVENT_ON_HAND_PLAYED:
            *p_remaining_retriggers = 2;
            break;

        // No need to check if this is the first card scored or not
        // p_remaining_retriggers will always reach 0 on the first card, then retrigger
        // will be false and scoring will go onto the next card
        case JOKER_EVENT_ON_CARD_SCORED_END:
            *joker_effect = &s_shared_joker_effect;

            (*joker_effect)->retrigger = (*p_remaining_retriggers > 0);
            if ((*joker_effect)->retrigger)
            {
                *p_remaining_retriggers -= 1;
                (*joker_effect)->message = "Again!";
                effect_flags_ret = JOKER_EFFECT_FLAG_RETRIGGER | JOKER_EFFECT_FLAG_MESSAGE;
            }
            break;

        default:
            break;
    }

    return effect_flags_ret;
}

static u32 the_duo_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->PAIR)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->xmult = 2;
        effect_flags_ret = JOKER_EFFECT_FLAG_XMULT;
    }

    return effect_flags_ret;
}

static u32 the_trio_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->THREE_OF_A_KIND)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->xmult = 3;
        effect_flags_ret = JOKER_EFFECT_FLAG_XMULT;
    }

    return effect_flags_ret;
}

static u32 the_family_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->FOUR_OF_A_KIND)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->xmult = 4;
        effect_flags_ret = JOKER_EFFECT_FLAG_XMULT;
    }

    return effect_flags_ret;
}

static u32 the_order_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->STRAIGHT)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->xmult = 3;
        effect_flags_ret = JOKER_EFFECT_FLAG_XMULT;
    }

    return effect_flags_ret;
}

static u32 the_tribe_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (get_contained_hands()->FLUSH)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->xmult = 2;
        effect_flags_ret = JOKER_EFFECT_FLAG_XMULT;
    }

    return effect_flags_ret;
}

static u32 bootstraps_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_INDEPENDENT, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    // Same protection as the Bull Joker
    if (g_game_vars.money > 0)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->mult = (g_game_vars.money / 5) * 2;
        effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 shoot_the_moon_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    SCORE_ON_EVENT_ONLY(JOKER_EVENT_ON_CARD_HELD, joker_event)

    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    if (scored_card->rank == QUEEN)
    {
        *joker_effect = &s_shared_joker_effect;

        (*joker_effect)->mult = 13;
        effect_flags_ret = JOKER_EFFECT_FLAG_MULT;
    }

    return effect_flags_ret;
}

static u32 photograph_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    s32* p_first_face_index = &(joker->scoring_state);

    switch (joker_event)
    {
        case JOKER_EVENT_ON_HAND_PLAYED:
            *p_first_face_index = UNDEFINED;
            break;

        case JOKER_EVENT_ON_CARD_SCORED:
            // has a face card been encountered already, and if not, is the current scoring card a
            // face card?
            if (*p_first_face_index == UNDEFINED && card_is_face(scored_card))
            {
                *p_first_face_index = get_scored_card_index();
            }
            // if we have a face card index saved, check against it and give mult accordingly
            // Doing this now will trigger the effect the first time we encounter the face card,
            // and we will catch potential retriggers
            if (*p_first_face_index == get_scored_card_index())
            {
                *joker_effect = &s_shared_joker_effect;

                (*joker_effect)->xmult = 2;
                effect_flags_ret = JOKER_EFFECT_FLAG_XMULT;
            }
            break;
        default:
            break;
    }

    return effect_flags_ret;
}

static u32 dusk_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    s32* p_last_retriggered_index = &(joker->scoring_state);

    switch (joker_event)
    {
        case JOKER_EVENT_ON_HAND_PLAYED:
            // start at -1 so that a first index of 0 can satisfy the retrigger condition below
            *p_last_retriggered_index = UNDEFINED;
            break;

        case JOKER_EVENT_ON_CARD_SCORED_END:
            // Only retrigger current card if it's strictly after the last one we retriggered
            if (get_num_hands_remaining() == 0)
            {
                *joker_effect = &s_shared_joker_effect;

                (*joker_effect)->retrigger = (*p_last_retriggered_index < get_scored_card_index());
                if ((*joker_effect)->retrigger)
                {
                    *p_last_retriggered_index = get_scored_card_index();
                    (*joker_effect)->message = "Again!";
                    effect_flags_ret = JOKER_EFFECT_FLAG_RETRIGGER | JOKER_EFFECT_FLAG_MESSAGE;
                }
            }

            break;

        default:
            break;
    }

    return effect_flags_ret;
}

static u32 blueprint_brainstorm_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    // No need for this kind of init since these Jokers
    // will have their data copied when needed
    if (joker_event == JOKER_EVENT_ON_JOKER_CREATED ||
        joker_event == JOKER_EVENT_ON_JOKER_ACQUIRED ||
        joker_event == JOKER_EVENT_ON_JOKER_REMOVED || joker_event == JOKER_EVENT_ON_JOKER_SOLD ||
        joker_event == JOKER_EVENT_ON_SHOP_REROLL ||
        joker_event == JOKER_EVENT_ON_HAND_SCORED_END || joker_event == JOKER_EVENT_ON_ROUND_END ||
        joker_event == JOKER_EVENT_ON_DEATH_PREVENT)
    {
        return effect_flags_ret;
    }

    // Get copied Joker
    Joker* copied_joker = blueprint_brainstorm_get_copied_joker(joker, NULL);

    // Not an error to get NULL here, so don't use GBAL_RETURN_IF_NULL
    if (copied_joker == NULL)
        return effect_flags_ret;

    u8 copied_joker_id = copied_joker->id;
    const JokerInfo* copied_joker_info = get_joker_registry_entry(copied_joker_id);

    // Copy the persistent data
    joker->persistent_state = copied_joker->persistent_state;

    // Apply the copied JokerEffect function to the local data
    effect_flags_ret =
        copied_joker_info->joker_effect_func(joker, scored_card, joker_event, joker_effect);

    // make also sure we don't expire
    effect_flags_ret &= ~JOKER_EFFECT_FLAG_EXPIRE;

    return effect_flags_ret;
}

/**
 * @brief Assuming @p base_joker is a copying joker (Blueprint/Brainstorm), finds the final copied
 *         joker in the copy chain.
 *
 * @param[in]  base_joker pointer to the starting copy Joker
 * @param[out] is_owned   pointer to a boolean, true if @p base_joker is owned, false otherwise.
 *                        Will not be used if **NULL**.
 *
 * @return the copied Joker, will be **NULL** if the @p base_joker isn't copying any Joker or if
 *          it's incompatible
 */
static Joker* blueprint_brainstorm_get_copied_joker(const Joker* base_joker, bool* is_owned)
{
    // find ourselves in the Jokers list
    List* jokers = get_jokers_list();
    ListItr itr = list_itr_create(jokers);
    JokerObject* copied_joker_object;
    while ((copied_joker_object = list_itr_next(&itr)))
    {
        if (copied_joker_object->joker == base_joker)
        {
            if (is_owned != NULL)
                *is_owned = true;
            break;
        }
    }

    // This will happen if we are not a scoring Joker, a.k.a. still a Shop Item
    if (copied_joker_object == NULL)
    {
        if (is_owned != NULL)
            *is_owned = false;
        return NULL;
    }

    // find the copied Joker, may need to bounce around Blueprints and a Brainstorm
    // If we encounter NULL, we have a Blueprint at the end of the list that can't copy anything.
    // If we go through a Brainstorms twice, we will be in a loop and need to exit
    Joker* copied_joker = NULL;
    u8 brainstorm_counter = 0;
    do
    {
        switch (copied_joker_object->joker->id)
        {
            // Get the next Joker for Blueprint
            case BLUEPRINT_JOKER_ID:
                copied_joker_object = list_itr_next(&itr);
                break;

            // Get the first (leftmost) Joker for Brainstorm
            case BRAINSTORM_JOKER_ID:
                brainstorm_counter++;
                itr = list_itr_create(jokers);
                copied_joker_object = list_itr_next(&itr);
                break;

            // We encountered an incompatible Jokers, set `copied_joker` to NULL to signal so
            case SHORTCUT_JOKER_ID:
            case PAREIDOLIA_JOKER_ID:
            case FOUR_FINGERS_JOKER_ID:
                copied_joker_object = NULL;
                break;

            // We encountered a Joker that isn't a Copying Joker and copy it now
            default:
                copied_joker = copied_joker_object->joker;
                copied_joker_object = NULL;
                break;
        }
    } while (copied_joker_object != NULL && brainstorm_counter < 2);

    return copied_joker;
}

static u32 hack_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    s32* p_last_retriggered_index = &(joker->scoring_state);

    switch (joker_event)
    {
        case JOKER_EVENT_ON_HAND_PLAYED:
            *p_last_retriggered_index = UNDEFINED;
            break;

        case JOKER_EVENT_ON_CARD_SCORED_END:
            // Works the same way as Dusk, but check what rank the card is
            switch (scored_card->rank)
            {
                case TWO:
                case THREE:
                case FOUR:
                case FIVE:
                    *joker_effect = &s_shared_joker_effect;

                    (*joker_effect)->retrigger =
                        (*p_last_retriggered_index < get_scored_card_index());
                    if ((*joker_effect)->retrigger)
                    {
                        *p_last_retriggered_index = get_scored_card_index();
                        (*joker_effect)->message = "Again!";
                        effect_flags_ret = JOKER_EFFECT_FLAG_RETRIGGER | JOKER_EFFECT_FLAG_MESSAGE;
                    }
                    break;
            }
            break;

        default:
            break;
    }

    return effect_flags_ret;
}

static u32 seltzer_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    s32* p_last_retriggered_idx = &(joker->scoring_state);
    s32* p_hands_left_until_exp = &(joker->persistent_state);

    switch (joker_event)
    {
        case JOKER_EVENT_ON_JOKER_CREATED:
            *p_hands_left_until_exp = 10; // remaining retriggered hands
            break;

        case JOKER_EVENT_ON_HAND_PLAYED:
            *p_last_retriggered_idx = UNDEFINED;
            break;

        case JOKER_EVENT_ON_CARD_SCORED_END:
            // Works the same way as Dusk
            // No need to check for p_hands_left_until_exp because the Joker
            // will be destroyed the moment we hit 0
            *joker_effect = &s_shared_joker_effect;

            (*joker_effect)->retrigger = ((*p_last_retriggered_idx) < get_scored_card_index());
            if ((*joker_effect)->retrigger)
            {
                *p_last_retriggered_idx = get_scored_card_index();
                (*joker_effect)->message = "Again!";
                effect_flags_ret = JOKER_EFFECT_FLAG_RETRIGGER | JOKER_EFFECT_FLAG_MESSAGE;
            }
            break;

        case JOKER_EVENT_ON_HAND_SCORED_END:
            *joker_effect = &s_shared_joker_effect;
            effect_flags_ret = JOKER_EFFECT_FLAG_MESSAGE;

            (*p_hands_left_until_exp)--;
            if (*p_hands_left_until_exp > 0)
            {
                // Need to do this for now because the message's memory can't really be allocated
                // So we can't use snprintf to craft a message depending on the number of hands left
                static const char* SELTZER_MESSAGES[] =
                    {"1", "2", "3", "4", "5", "6", "7", "8", "9"};
                (*joker_effect)->message = (char*)SELTZER_MESSAGES[(*p_hands_left_until_exp) - 1];
            }
            else
            {
                (*joker_effect)->message = "Drank!";
                (*joker_effect)->expire = true;
                effect_flags_ret |= JOKER_EFFECT_FLAG_EXPIRE;
            }
            break;

        default:
            break;
    }

    return effect_flags_ret;
}

static u32 sock_and_buskin_joker_effect(
    Joker* joker,
    Card* scored_card,
    enum JokerEvent joker_event,
    JokerEffect** joker_effect
)
{
    u32 effect_flags_ret = JOKER_EFFECT_FLAG_NONE;

    s32* p_last_retriggered_face_index = &(joker->scoring_state);

    switch (joker_event)
    {
        case JOKER_EVENT_ON_HAND_PLAYED:
            *p_last_retriggered_face_index = UNDEFINED;
            break;

        case JOKER_EVENT_ON_CARD_SCORED_END:
            *joker_effect = &s_shared_joker_effect;

            // Works the same way as Dusk, but for face cards
            (*joker_effect)->retrigger =
                ((*p_last_retriggered_face_index < get_scored_card_index()) &&
                 card_is_face(scored_card));
            if ((*joker_effect)->retrigger)
            {
                *p_last_retriggered_face_index = get_scored_card_index();
                (*joker_effect)->message = "Again!";
                effect_flags_ret = JOKER_EFFECT_FLAG_RETRIGGER | JOKER_EFFECT_FLAG_MESSAGE;
            }
            break;

        default:
            break;
    }

    return effect_flags_ret;
}

#pragma endregion
