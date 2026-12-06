/**
 * @file sprite.h
 *
 * @brief Sprite system for Gbalatro
 */
#ifndef SPRITE_H
#define SPRITE_H

#include "list.h"

#include <maxmod.h>
#include <tonc.h>

/**
 * @name Sprite system constants
 * @{
 */
#define CARD_SPRITE_SIZE_PX               32
#define MAX_AFFINES                       32
#define MAX_SPRITES                       128
#define MAX_SPRITE_OBJECTS                16
#define SPRITE_FOCUS_RAISE_PX             10
#define CARD_FOCUS_SFX_PITCH_OFFSET_RANGE 512

#define MAX_SHOP_JOKERS  2
#define MAX_OWNED_JOKERS 5

// + 1 to account for Jokers being discarded having an animation.
#define MAX_ACTIVE_JOKERS (MAX_SHOP_JOKERS + MAX_OWNED_JOKERS + 1)

#define MAX_HAND_SIZE      16
#define MAX_SELECTION_SIZE 5
#define MAX_BLIND_TOKEN    5
#define MAX_SKIP_TAGS      16

/** @} */

/**
 * @name Sprite sizes in number of tiles
 * @{
 */
#define CARD_SPRITE_TILES     16
#define JOKER_SPRITE_TILES    16
#define BLIND_SPRITE_TILES    16
#define SKIP_TAG_SPRITE_TILES 4
/** @} */

/**
 * @brief The different types of sprites in the game.
 *
 * Defining sprite types allows to easily rearrange, expand, and get the info about sprites
 */
enum SpriteType
{
#define DEF_SPRITE_TYPE(spriteTypeEnum, spriteSize, spriteCount) spriteTypeEnum,
#include "def_sprite_type_table.h"
#undef DEF_SPRITE_TYPE
    MAX_SPRITE_TYPE
};

/**
 * @brief Sprite struct for GBA hardware specifics
 */
typedef struct
{
    /**
     * @brief GBA sprite attribute registers info (A0-A2)
     */
    OBJ_ATTR* obj;

    /**
     * @brief GBA sprite affine matrices registers info
     */
    OBJ_AFFINE* aff;

    /**
     * @brief Sprite position on screen in pixels
     */
    POINT pos;

    /**
     * @brief Sprite index in memory managed by GBAlatro
     */
    s16 idx;

    /**
     * @brief The mode of the sprite (regular, affine, etc.), set when the sprite is created
     * corresponds to A0 & ATTR0_MODE_MASK
     */
    u16 mode;

    /**
     * @brief Index of the Sprite's tile data in memory, relative to the Sprite type's starting tid
     */
    int tid_slot;

    /**
     * @brief type of the Sprite, used to free the tid when destroyed
     */
    enum SpriteType type;
} Sprite;

/**
 * @brief A sprite object is a sprite that is focusable and movable in animation
 */
typedef struct
{
    /**
     * @brief Sprite configuration info
     */
    Sprite* sprite;

    /**
     * @brief Target position
     */
    FIXED tx, ty;

    /**
     * @brief Current position
     */
    FIXED x, y;

    /**
     * @brief Velocity
     */
    FIXED vx, vy;

    /**
     * @brief Target Scale
     */
    FIXED tscale;

    /**
     * @brief Current Scale, in units for tonc's `obj_aff_rotscale`
     */
    FIXED scale;

    /**
     * @brief Scale velocity AKA the rate of change of scaling ops
     */
    FIXED vscale;

    /**
     * @brief Target rotation
     */
    FIXED trotation;

    /**
     * @brief Actual rotation, in units for tonc's `obj_aff_rotscale`
     */
    FIXED rotation;

    /**
     * @brief Rotation velocity
     */
    FIXED vrotation;

    /**
     * @brief Focused status (card specific, raise and lower card)
     */
    bool focused;
} SpriteObject;

/**
 * @brief Allocate and retrieve a pointer to a valid Sprite
 *
 * @param sprite_type type of the sprite
 * @param a0 attribute 0 of OBJ_ATTR
 * @param a1 attribute 1 of OBJ_ATTR
 * @param tid base tile index of sprite, part of attribute 2
 * @param pb Palette-bank
 * @param layer index in memory, relative the Sprite type's starting layer
 *
 * @return Valid Sprite if allocations are successful.
 *         Otherwise, return **NULL**.
 */
Sprite* sprite_new(enum SpriteType sprite_type, u16 a0, u16 a1, int tid, u32 pb, int layer);

// TODO IN THIS PR: Document?
int tid_slot_to_tid(enum SpriteType sprite_type, int tid_slot);

/**
 * @brief Destroy Sprite
 *
 * @param sprite pointer to a pointer of Sprite to destroy. No action if *sprite == NULL.
 */
void sprite_destroy(Sprite** sprite);

/**
 * @brief Recover the actual tile index attributed to a Sprite
 *
 * @param sprite pointer to Sprite, cannot be **NULL**
 * @return tile index of the requested Sprite
 */
int sprite_get_tid(Sprite* sprite);


/**
 * @brief Allocate an available TID slot for a certain SpriteType and mark it as used
 *
 * @param sprite_type
 * @return TID slot, or UNDEFINED on failure
 */
int sprite_type_alloc_tid_slot(enum SpriteType sprite_type);

/** 
 * @brief Free a previously allocated TID slot for a specified sprite type.
 * 
 * @param sprite_type   The type the TID was previously allocated for.
 *                      If the tid was allocated for a different sprite type, errors will occur.
 * @param tid_slot   A TID slot returned by sprite_type_alloc_tid_slot for this type.
 *                   Freeing a valid slot that is not allocated is a no-op.
 */
void sprite_type_free_tid_slot(enum SpriteType sprite_type, int tid_slot);

/**
 * @brief Get the starting layer of a certain type of sprite
 *
 * @param sprite_type
 * @return s16
 */
s16 sprite_type_get_starting_layer(enum SpriteType sprite_type);

/**
 * @brief Get index of Sprite in the GBA object buffer
 *
 * @param sprite pointer to Sprite, cannot be **NULL**
 *
 * @return Index of sprite in object buffer if `sprite` is valid, otherwise **UNDEFINED**.
 */
s16 sprite_get_layer(Sprite* sprite);

/**
 * @brief Swap the layers of the two Sprites located at the given indices
 *
 * Since this version is exposed mainly for the cards in Hand, it's made so that the Sprites
 * themselves are not needed in any way, the only data that will be moved is the OBJ_ATTR
 * structures in OAM memory.
 *
 * Thus, the Sprites at sprite_index1 and sprite_index2 can be NULL, the underlying data
 * will be moved all the same with no issue.
 *
 * @param sprite_index1 layer of the first Sprite, between 0 and 127
 * @param sprite_index2 layer of the second Sprite, between 0 and 127
 */
void sprite_swap_layers(int sprite_index1, int sprite_index2);

/**
 * @brief Get a Sprite's width and height
 *
 * @param sprite pointer to Sprite, cannot be **NULL**
 * @param width pointer to variable to be set, cannot be **NULL**
 * @param height pointer to variable to be set, cannot be **NULL**
 *
 * @return **true** if successful, **false** if otherwise. Upon success,
 *         `width` and `height` contain valid data, otherwise, the
 *         variables are unchanged.
 */
bool sprite_get_dimensions(Sprite* sprite, int* width, int* height);

/**
 * @brief Get a Sprites's height
 *
 * @param sprite pointer to Sprite, cannot be **NULL**
 * @param height pointer to variable to be set, cannot be **NULL**
 *
 * @return **true** is successful, **false** if otherwise. Upon success,
 *         `height` contains valid data, otherwise, the variable is unchanged.
 */
bool sprite_get_height(Sprite* sprite, int* height);

/**
 * @brief Get a Sprite's width
 *
 * @param sprite pointer to Sprite, cannot be **NULL**
 * @param width pointer to variable to be set, cannot be **NULL**
 *
 * @return **true** is successful, **false** if otherwise. Upon success,
 *         `width` contains valid data, otherwise, the variable is unchanged.
 */
bool sprite_get_width(Sprite* sprite, int* width);

/**
 * @brief Get the palette bank of a Sprite
 *
 * @param sprite pointer to extract associated palette bank. Cannot be **NULL**.
 *
 * @return The palette bank of the Sprite if successful, otherwise return **UNDEFINED**.
 */
int sprite_get_pb(const Sprite* sprite);

/**
 * @brief Hides the sprite by manipulating ATTR0_HIDE in OAM.
 * @param sprite The sprite to hide
 */
void sprite_hide(Sprite* sprite);

/**
 * @brief Unhides the sprite by manipulating ATTR0_HIDE in OAM.
 * The sprite's ATTR0_MODE is maintained from the sprite's creation with @ref sprite_new()
 * @param sprite The sprite to unhide
 */
void sprite_unhide(Sprite* sprite);

/**
 * @brief Initialize GBAlatro sprite system
 */
void sprite_init(void);

/**
 * @brief Draw Sprites to screen, to be called once per frame
 */
void sprite_draw(void);

/**
 * @brief Initialize a SpriteObject to a default state.
 * Must be called only once per SpriteObject when it is created.
 *
 * @param sprite_object - The SpriteObject to initialize
 */
void sprite_object_init(SpriteObject* sprite_object);

/**
 * @brief Destroy SpriteObject
 *
 * Destroy a SpriteObject by releasing its associated resources (e.g. the sprite).
 * This invalidates the SpriteObject and it should not be used after destroyed,
 * a new one should be created instead.
 *
 * @param sprite_object pointer to a SpriteObject to destroy.
 *        Cannot be **NULL**.
 */
void sprite_object_destroy(SpriteObject* sprite_object);

/**
 * @brief Register a Sprite to an associated SpriteObject
 *
 * @param sprite_object pointer to SpriteObject to associate Sprite with.
 *                      Cannot be **NULL**.
 *
 * @param sprite pointer to Sprite to associate SpriteObject with.
 *                      Cannot be **NULL**.
 */
void sprite_object_set_sprite(SpriteObject* sprite_object, Sprite* sprite);

/**
 * @brief Hides the SpriteObject by manipulating ATTR0_HIDE in OAM.
 * @param sprite_object The SpriteObject to hide
 */
void sprite_object_hide(SpriteObject* sprite_object);

/**
 * @brief Unhides the SpriteObject by manipulating ATTR0_HIDE in OAM.
 * The sprite's ATTR0_MODE is maintained from the sprite's creation with @ref sprite_new()
 * @param sprite_object The SpriteObject to unhide
 */
void sprite_object_unhide(SpriteObject* sprite_object);

/**
 * @brief Reset SpriteObject's transform back to default values.
 *
 * @param sprite_object pointer to SpriteObject to reset transform.
 *                      Cannot be **NULL**.
 */
void sprite_object_reset_transform(SpriteObject* sprite_object);

/**
 * @brief Update a SpriteObject, to be called once per frame per active SpriteObject
 *
 * @param sprite_object pointer to SpriteObject to update. Cannot be **NULL**.
 */
IWRAM_CODE void sprite_object_update(SpriteObject* sprite_object);

/**
 * @brief Update all SpriteObjects, to be called once per frame in the main update loop.
 *
 * TODO: try and put this function in IWRAM for performance purposes. Crashed the last time I tried.
 */
void sprite_object_update_all(void);

/**
 * @brief Shake SpriteObject on screen and play a sound
 *
 * @param SpriteObject pointer to SpriteObject to shake. Cannot be **NULL**.
 * @param sound_id ID of sound from maxmod to play on executing shake. If **UNDEFINED**
 *        no sound will play.
 */
void sprite_object_shake(SpriteObject* sprite_object, mm_word sound_id);

/**
 * @brief Make SpriteObject bounce by slightly increasing its size in an elastic way
 *
 * @param strength how much does the sprite bounce, bigger values yield a bigger bounce.
 * @param SpriteObject pointer to SpriteObject to make bounce. Cannot be **NULL**.
 */
void sprite_object_bounce(SpriteObject* sprite_object, FIXED strength);

/**
 * @brief Make SpriteObject sway by slightly rotating on screen
 *
 * @param SpriteObject pointer to SpriteObject to sway. Cannot be **NULL**.
 */
void sprite_object_sway(SpriteObject* sprite_object);

/**
 * @brief Set a SpriteObject's target position so that is slides across the screen between from the
 *         current position to the new
 *
 * @param SpriteObject pointer to SpriteObject to move. Cannot be **NULL**.
 * @param to screen coordinates of the target position. Cannot be **UNDEFINED**.
 */
void sprite_object_set_target(SpriteObject* sprite_object, BG_POINT to);

/**
 * @brief Get a SpriteObject's registered Sprite
 *
 * @param sprite_object pointer to SpriteObject's registered Sprite. Cannot be **NULL**.
 *
 * @return Sprite pointer registered to `sprite_object` if successful,
 *         otherwise return **NULL**. May be successful and **NULL** if there is no
 *         Sprite registered to the SpriteObject.
 */
Sprite* sprite_object_get_sprite(SpriteObject* sprite_object);

/**
 * @brief Swap the layers of two existing, non-NULL SpriteObjects.
 *
 * @param sprite_object1 pointer to the first SpriteObject, cannot be **NULL**
 * @param sprite_object2 pointer to the second SpriteObject, cannot be **NULL**
 *
 * @sa sprite_swap_layers
 */
void sprite_object_swap_layers(SpriteObject* sprite_object1, SpriteObject* sprite_object2);

/**
 * @brief Sort the Sprite layers of a List of SpriteObjects.
 *
 * The order of the ListNodes themselves will not be changed, only the sprite indices.
 *
 * @param sprite_object_list pointer to a List to sort
 * @param ascending sorting by ascending order if true, descending if false
 *
 * @sa sprite_object_swap_layers
 */
void sprite_object_list_sort_layers(List* sprite_object_list, bool ascending);

/**
 * @brief Set the focus for SpriteObject
 * Raises the object by SPRITE_FOCUS_RAISE_PX.
 *
 * Note: This is currently unused by CardObject as their focus is handled in
 * cards_in_hand_update_loop() but we may want to extract it from there and refactor them use this
 * instead.
 *
 * @param sprite_object pointer to SpriteObject to set the focus of. Cannot be **NULL**.
 * @param focus **true** to focus, **false** to unfocus
 */
void sprite_object_set_focus(SpriteObject* sprite_object, bool focus);

/**
 * @brief Get the width and height of SpriteObject's registered Sprite
 *
 * @param sprite_object pointer to SpriteObject to get the dimensions of. Cannot be **NULL**.
 * @param width pointer to variable to be set, cannot be **NULL**
 * @param height pointer to variable to be set, cannot be **NULL**
 *
 * @return **true** is successful, **false** if otherwise. Upon success,
 *         `width` and `height` contain valid data, otherwise, the
 *         variables are unchanged.
 */
bool sprite_object_get_dimensions(SpriteObject* sprite_object, int* width, int* height);

/**
 * @brief Get a SpriteObject's height
 *
 * @param sprite_object pointer to SpriteObject to get the height of. Cannot be **NULL**.
 * @param height pointer to variable to be set, cannot be **NULL**
 *
 * @return **true** is successful, **false** if otherwise. Upon success,
 *         `height` contains valid data, otherwise, the
 *         variable is unchanged.
 */
bool sprite_object_get_height(SpriteObject* sprite_object, int* height);

/**
 * @brief Get a SpriteObject's width
 *
 * @param sprite_object pointer to SpriteObject to get the width of. Cannot be **NULL**.
 * @param width pointer to variable to be set, cannot be **NULL**
 *
 * @return **true** is successful, **false** if otherwise. Upon success,
 *         `width` contains valid data, otherwise, the
 *         variable is unchanged.
 */
bool sprite_object_get_width(SpriteObject* sprite_object, int* width);

/**
 * @brief Get the `focused` variable from a SpriteObject
 *
 * @param sprite_object valid pointer to SpriteObject to check
 *
 * @return `true` if the SpriteObject is focused, `false` otherwise
 */
bool sprite_object_is_focused(SpriteObject* sprite_object);

/**
 * @brief Print the given string directly beneath a SpriteObject.
 *         This is used only for Cards for now.
 *
 * @param sprite_object valid pointer to SpriteObject to check
 * @param text the string to be printed below the sprite
 */
void sprite_object_print_text_under(SpriteObject* sprite_object, const char text[]);

/**
 * @brief Print the price string directly beneath a SpriteObject.
 *         More specialized version of sprite_object_print_text_under,
 *         automatically formats the price to `$%d`.
 *
 * @param sprite_object valid pointer to SpriteObject to check
 * @param price the price of the card to be printed
 *
 * @sa sprite_object_print_text_under
 */
void sprite_object_print_price_under(SpriteObject* sprite_object, int price);

/**
 * @brief Erase the text within the Rect directly beneath a SpriteObject.
 *         This is used only for Cards for now.
 *
 * @param sprite_object valid pointer to SpriteObject to check
 *
 * @sa sprite_object_print_text_under
 */
void sprite_object_erase_text_under(SpriteObject* sprite_object);

/**
 * @brief Set sprite position. Inlined for efficiency
 *
 * @param sprite poitner to Sprite to adjust the position of. A **NULL** check is
 *        not performed, though the value cannot be **NULL**.
 *
 * @param x horizontal position in pixels
 * @param y vertical position in pixels
 */
INLINE void sprite_position(Sprite* sprite, int x, int y)
{
    sprite->pos.x = x;
    sprite->pos.y = y;

    obj_set_pos(sprite->obj, x, y);
}

/**
 * @brief Set sprite_object position. Inlined for efficiency
 *
 * @param sprite_object poitner to a SpriteObject to adjust the position of. A **NULL** check is not
 *        performed, though the value cannot be **NULL**.
 *
 * @param x horizontal position in pixels
 * @param y vertical position in pixels
 */
INLINE void sprite_object_position(SpriteObject* sprite_object, int x, int y)
{
    sprite_object->x = int2fx(x);
    sprite_object->y = int2fx(y);
    sprite_object->tx = int2fx(x);
    sprite_object->ty = int2fx(y);
}

#endif // SPRITE_H
