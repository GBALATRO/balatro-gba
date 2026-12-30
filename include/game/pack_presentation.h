/**
 * @file pack_presentation.h
 *
 * @brief Non-blocking StateMachine presentation screen for opening Booster Packs.
 */
#ifndef GAME_PACK_PRESENTATION_H
#define GAME_PACK_PRESENTATION_H

#include "item.h"
#include "pack.h"

#include <stdbool.h>

/**
 * @brief Callbacks invoked by pack_presentation to coordinate with the hosting state (Shop).
 */
typedef struct
{
    void (*on_outro_start)(void);
    void (*on_complete)(void);
} PackPresentationCallbacks;

/**
 * @brief Start opening a purchased Booster Pack.
 *        Takes ownership of @p pack_object and destroys it after the burst animation.
 *
 * @param pack_object Purchased PackObject removed from the Shop shelf.
 * @param callbacks   Shop synchronization callbacks (may be NULL).
 * @return true if presentation started, false on invalid arguments.
 */
bool pack_presentation_start(PackObject* pack_object, const PackPresentationCallbacks* callbacks);

/**
 * @brief Returns true if the pack presentation is active (not idle).
 */
bool pack_presentation_is_active(void);

/**
 * @brief Returns true if the pack presentation is currently in its interactive selection phase.
 */
bool pack_presentation_is_interactive(void);

/**
 * @brief Returns the currently focused Item (Pack card or Owned Joker) during interactive mode,
 *        or NULL if a button is focused or not in interactive mode.
 */
Item* pack_presentation_get_focused_item(void);

/**
 * @brief Temporarily hide pack UI and non-inspected pack cards while showing an item description.
 *
 * @param desc_item The item currently being inspected (left visible for description animation).
 */
void pack_presentation_suspend_for_desc(Item* desc_item);

/**
 * @brief Restore pack UI, text, and pack card positions after closing an item description.
 */
void pack_presentation_resume_from_desc(void);

/**
 * @brief Abort and dispose any active pack presentation resources (used on run reset / exit).
 */
void pack_presentation_reset(void);

#endif // GAME_PACK_PRESENTATION_H
