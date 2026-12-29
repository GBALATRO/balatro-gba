/**
 * @file item_presentation.h
 *
 * @brief Reusable non-blocking center-screen item presentation state machine.
 *
 * Implements a 3-phase presentation sequence (Intro slide-out, Showcase/Selection
 * with shake and typewriter reveal, Outro slide-back) driven by a registered
 * @ref StateMachine so the main loop is never blocked.
 *
 * Supports both single-item reveals (Vouchers, Planet/Tarot activation) and
 * multi-item selection flows (Booster Packs, Tarot/Planet choices).
 */
#ifndef GAME_ITEM_PRESENTATION_H
#define GAME_ITEM_PRESENTATION_H

#include "graphic_utils.h"
#include "item.h"
#include "sprite_container.h"

#include <maxmod.h>
#include <stdbool.h>
#include <tonc.h>

#define PRESENTATION_INTRO_FRAMES 13
#define PRESENTATION_OUTRO_FRAMES 12

enum ItemPresentationMode
{
    ITEM_PRES_MODE_SHOWCASE, /**< Single item reveal (Vouchers, Tarot/Planet activation) */
    ITEM_PRES_MODE_SELECT    /**< Multi-item choice screen (Booster Packs, Tarot/Planet select) */
};

typedef void (*ItemPresentationCallback)(void);
typedef void (*ItemPresentationSelectCallback)(int selected_idx, Item* selected_item);

/**
 * @brief Configuration for launching an item presentation sequence.
 */
typedef struct ItemPresentationConfig
{
    enum ItemPresentationMode mode;

    /** Primary presented item (used in SHOWCASE mode; moved to screen center). */
    Item* featured_item;

    /** Optional container of selectable items (used in SELECT mode). */
    SpriteContainer* choice_container;

    /** Title text typed above the presented item(s). */
    const char* title;

    /** Subtitle text typed below the presented item(s) (e.g. "Redeemed!", "Choose 1"). */
    const char* subtitle;

    /** Sound effect played when the reveal starts (UNDEFINED for none). */
    mm_word reveal_sfx;

    /** Optional affine background tint color applied during the presentation. */
    bool use_bg_tint;
    COLOR bg_tint_color;

    /** Whether the featured item should be hidden when starting Outro. */
    bool hide_featured_on_outro;

    /** Caller hooks to animate surrounding UI out on Intro and back on Outro. */
    ItemPresentationCallback on_intro_start;
    ItemPresentationCallback on_intro_step;
    ItemPresentationCallback on_outro_start;
    ItemPresentationCallback on_outro_step;
    ItemPresentationCallback on_complete;

    /** Callbacks for ITEM_PRES_MODE_SELECT when confirming (A) or cancelling (B). */
    ItemPresentationSelectCallback on_select_confirm;
    ItemPresentationCallback on_select_cancel;
} ItemPresentationConfig;

/**
 * @brief Start a non-blocking item presentation sequence.
 *
 * @param config Configuration describing mode, item(s), text, and callbacks.
 * @return true if started successfully, false if invalid or already active.
 */
bool item_presentation_start(const ItemPresentationConfig* config);

/**
 * @brief Check whether a presentation sequence is currently running.
 */
bool item_presentation_is_active(void);

/**
 * @brief Transition from the active Showcase/Selection stage into the Outro phase.
 */
void item_presentation_begin_outro(void);

/**
 * @brief Update the subtitle text shown below the item(s) during an active presentation.
 *
 * @param new_subtitle New subtitle string to display centered below the stage.
 */
void item_presentation_set_subtitle(const char* new_subtitle);

/**
 * @brief Get the currently focused item index in SELECT mode, or UNDEFINED if inactive.
 */
int item_presentation_get_selected_idx(void);

/**
 * @brief Abort and clean up an active presentation immediately (e.g. on state exit/reset).
 */
void item_presentation_abort(void);

#endif // GAME_ITEM_PRESENTATION_H
