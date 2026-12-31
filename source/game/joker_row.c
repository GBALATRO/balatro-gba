#include "game/joker_row.h"

#include "audio_utils.h"
#include "game.h"
#include "joker.h"
#include "list.h"
#include "mgba_logger.h"
#include "soundbank.h"
#include "sprite.h"

int jokers_sel_row_get_size(void)
{
    return list_get_len(get_jokers_list());
}

bool jokers_sel_row_on_selection_changed(
    SelectionGrid* selection_grid,
    int row_idx,
    const Selection* prev_selection,
    const Selection* new_selection
)
{
    // swap Jokers if the A button is held down and all Jokers are on the same row
    bool swapping =
        key_is_down(KEY_CARD_SELECT) && new_selection->y == row_idx && prev_selection->y == row_idx;

    if (prev_selection->y == row_idx)
    {
        JokerObject* joker_object =
            (JokerObject*)list_get_at_idx(get_jokers_list(), prev_selection->x);
        // Don't change focus from current Joker if swapping
        if (joker_object != NULL && !swapping)
        {
            sprite_object_erase_text_under((SpriteObject*)joker_object);
            sprite_object_set_focus((SpriteObject*)joker_object, false);
        }
    }

    if (new_selection->y == row_idx)
    {
        JokerObject* joker_object =
            (JokerObject*)list_get_at_idx(get_jokers_list(), new_selection->x);
        if (joker_object != NULL)
        {
            if (!swapping)
            {
                sprite_object_set_focus((SpriteObject*)joker_object, true);
            }
            // If we land on this row while the A button is being held, we are in swapping mode
            // This means that we need to hide the price, whether we were already
            // on this row or if we come from another
            if (!key_is_down(KEY_CARD_SELECT))
            {
                sprite_object_print_price_under(
                    (SpriteObject*)joker_object,
                    joker_object_get_sell_price((Item*)joker_object)
                );
            }
        }
    }

    if (swapping)
    {
        container_swap(
            get_jokers_sprite_container(),
            (unsigned int)prev_selection->x,
            (unsigned int)new_selection->x
        );
        sprite_object_swap_layers(
            list_get_at_idx(get_jokers_list(), prev_selection->x),
            list_get_at_idx(get_jokers_list(), new_selection->x)
        );
    }

    return true;
}

static inline void sell_joker(int joker_idx)
{
    List* owned_jokers_list = get_jokers_list();

    if (joker_idx < 0 || joker_idx >= list_get_len(owned_jokers_list))
    {
        MGBA_FUNC_ERROR("Invalid joker_idx == %d", joker_idx);
        return;
    }

    Item* joker_object = (Item*)list_get_at_idx(owned_jokers_list, joker_idx);
    Joker* sold_joker = ((JokerObject*)joker_object)->joker;
    item_sell(joker_object);

    sprite_object_list_sort_layers(owned_jokers_list, false);

    remove_owned_joker(joker_idx);

    // Fire ON_JOKER_SOLD after freeing the slot so effects like Invisible Joker can duplicate
    // another owned Joker into the newly vacated slot. `joker_object` remains alive in the
    // discard animation list until it slides off screen.
    if (sold_joker != NULL)
    {
        JokerEffect* effect = NULL;
        joker_get_score_effect(sold_joker, NULL, JOKER_EVENT_ON_JOKER_SOLD, &effect);
    }
}

void jokers_sel_row_on_key_transit(SelectionGrid* selection_grid, Selection* selection)
{
    JokerObject* joker_object = (JokerObject*)list_get_at_idx(get_jokers_list(), selection->x);
    if (joker_object != NULL)
    {
        if (key_hit(KEY_CARD_SELECT))
        {
            sprite_object_erase_text_under((SpriteObject*)joker_object);
        }
        else if (key_released(KEY_CARD_SELECT))
        {
            sprite_object_print_price_under(
                (SpriteObject*)joker_object,
                joker_object_get_sell_price((Item*)joker_object)
            );
        }
    }

    if (key_hit(KEY_SELL))
    {
        int sold_joker_idx = selection->x;

        // Move the selection away from the jokers so it doesn't point to an invalid place
        // Do this before selling the joker so valid row sizes are used
        selection_grid_move_selection_vert(selection_grid, SCREEN_DOWN);

        sell_joker(sold_joker_idx);
    }
}
