/**
 * @file debug.h
 *
 * @brief Optional compile-time debug menu and cheats for development and testing.
 *
 * All debug functionality is compiled out unless `DEBUG_MENU` is defined
 * (build with `DEBUG_MENU=1 make`). Release builds contain no debug code or data.
 *
 * In-game keybinds (active during a run while holding SELECT):
 *   - SELECT + B    : Toggle the Joker picker overlay
 *   - SELECT + A    : Add $100 to current money
 *   - SELECT + DOWN : Set round score to current Blind requirement
 *   - SELECT + L    : Add +1 hand and +1 discard during a round
 */

#ifndef DEBUG_H
#define DEBUG_H

#include "util.h"

#include <stdbool.h>

#ifdef DEBUG_MENU

/**
 * @brief Optional starting money override for dev builds (`UNDEFINED` = game default).
 */
#ifndef DEBUG_START_MONEY
#define DEBUG_START_MONEY UNDEFINED
#endif

/**
 * @brief Optional Joker ID to force-add at round start (`UNDEFINED` = disabled).
 */
#ifndef DEBUG_FORCE_JOKER_ID
#define DEBUG_FORCE_JOKER_ID UNDEFINED
#endif

/**
 * @brief Called once when a new run starts in game_start().
 *        Applies compile-time overrides such as DEBUG_START_MONEY.
 */
void debug_on_game_start(void);

/**
 * @brief Called every frame from game_update() before state_machine_update().
 *
 * @return true if the debug menu consumed input for this frame and normal game
 *         state updates should be skipped, false otherwise.
 */
bool debug_on_game_update(void);

/**
 * @brief Called at the end of round_on_init().
 *        Applies per-round overrides such as DEBUG_FORCE_JOKER_ID.
 */
void debug_on_round_init(void);

/**
 * @brief Returns true if the debug Joker picker overlay is currently open.
 */
bool debug_is_overlay_active(void);

#else

static inline void debug_on_game_start(void)
{
}

static inline bool debug_on_game_update(void)
{
    return false;
}

static inline void debug_on_round_init(void)
{
}

static inline bool debug_is_overlay_active(void)
{
    return false;
}

#endif // DEBUG_MENU

#endif // DEBUG_H
