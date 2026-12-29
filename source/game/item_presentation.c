#include "game/item_presentation.h"

#include "affine_background.h"
#include "audio_utils.h"
#include "game.h"
#include "graphic_utils.h"
#include "list.h"
#include "mgba_logger.h"
#include "soundbank.h"
#include "sprite.h"
#include "state_machine.h"
#include "timer.h"
#include "util.h"

#include <string.h>

#define PRESENTATION_TEXT_MAX_LEN           48
#define PRESENTATION_TYPEWRITER_STEP_FRAMES 2

#define PRESENTATION_SPRITE_CENTER_X 140
#define PRESENTATION_SPRITE_CENTER_Y 80

// clang-format off
static const Rect PRESENTATION_TITLE_RECT      = { 72,  64, 240,  72 };
static const Rect PRESENTATION_SUBTITLE_RECT   = { 72, 120, 240, 128 };
static const Rect PRESENTATION_CLEAR_TEXT_RECT = { 72,  56, 240, 160 };
// clang-format on

enum ItemPresentationState
{
    ITEM_PRES_INTRO,
    ITEM_PRES_SHOWCASE,
    ITEM_PRES_OUTRO,
    ITEM_PRES_STATE_MAX
};

static void presentation_intro_on_init(void);
static void presentation_intro_on_update(void);
static void presentation_showcase_on_init(void);
static void presentation_showcase_on_update(void);
static void presentation_outro_on_init(void);
static void presentation_outro_on_update(void);

// clang-format off
static const StateInfo s_presentation_states[ITEM_PRES_STATE_MAX] = {
    [ITEM_PRES_INTRO]    = STATE_INFO_INIT_UPDATE_FN(
                               presentation_intro_on_init,
                               presentation_intro_on_update),
    [ITEM_PRES_SHOWCASE] = STATE_INFO_INIT_UPDATE_FN(
                               presentation_showcase_on_init,
                               presentation_showcase_on_update),
    [ITEM_PRES_OUTRO]    = STATE_INFO_INIT_UPDATE_FN(
                               presentation_outro_on_init,
                               presentation_outro_on_update),
};
// clang-format on

static StateMachine s_presentation_sm =
    STATE_MACHINE_DEFINE(s_presentation_states, ITEM_PRES_STATE_MAX);

static bool s_active = false;
static ItemPresentationConfig s_config;
static int s_timer = 0;

static char s_title[PRESENTATION_TEXT_MAX_LEN];
static char s_subtitle[PRESENTATION_TEXT_MAX_LEN];
static int s_title_len = 0;
static int s_subtitle_len = 0;
static int s_title_x = 0;
static int s_subtitle_x = 0;
static int s_title_chars = 0;
static int s_subtitle_chars = 0;
static bool s_typing_done = false;

static int s_selected_idx = UNDEFINED;
static u16 s_saved_bg_pal[AFFINE_BG_PAL_LEN];
static bool s_bg_tint_applied = false;

static void presentation_copy_text(char dst[PRESENTATION_TEXT_MAX_LEN], const char* src)
{
    if (src == NULL)
    {
        dst[0] = '\0';
        return;
    }

    strncpy(dst, src, PRESENTATION_TEXT_MAX_LEN - 1);
    dst[PRESENTATION_TEXT_MAX_LEN - 1] = '\0';
}

static void presentation_draw_title(int num_chars)
{
    tte_erase_rect_wrapper(PRESENTATION_TITLE_RECT);
    if (num_chars > 0)
    {
        tte_printf(
            "#{P:%d,%d; cx:0x%X000}%.*s",
            s_title_x,
            PRESENTATION_TITLE_RECT.top,
            TTE_WHITE_PB,
            num_chars,
            s_title
        );
    }
}

static void presentation_draw_subtitle(int num_chars)
{
    tte_erase_rect_wrapper(PRESENTATION_SUBTITLE_RECT);
    if (num_chars > 0)
    {
        tte_printf(
            "#{P:%d,%d; cx:0x%X000}%.*s",
            s_subtitle_x,
            PRESENTATION_SUBTITLE_RECT.top,
            TTE_WHITE_PB,
            num_chars,
            s_subtitle
        );
    }
}

static void presentation_finish_typewriter(void)
{
    s_title_chars = s_title_len;
    s_subtitle_chars = s_subtitle_len;
    s_typing_done = true;

    presentation_draw_title(s_title_chars);
    presentation_draw_subtitle(s_subtitle_chars);
}

static void presentation_restore_bg_tint(void)
{
    if (s_bg_tint_applied)
    {
        affine_background_load_palette(s_saved_bg_pal);
        s_bg_tint_applied = false;
    }
}

static void presentation_focus_choice(int new_idx)
{
    if (s_config.choice_container == NULL)
        return;

    List* list = &s_config.choice_container->contents_list;
    int count = list_get_len(list);

    if (s_selected_idx >= 0 && s_selected_idx < count)
    {
        SpriteObject* prev_obj = (SpriteObject*)list_get_at_idx(list, (unsigned int)s_selected_idx);
        sprite_object_set_focus(prev_obj, false);
    }

    if (new_idx >= 0 && new_idx < count)
    {
        s_selected_idx = new_idx;
        SpriteObject* new_obj = (SpriteObject*)list_get_at_idx(list, (unsigned int)s_selected_idx);
        sprite_object_set_focus(new_obj, true);
    }
    else
    {
        s_selected_idx = UNDEFINED;
    }
}

bool item_presentation_start(const ItemPresentationConfig* config)
{
    GBAL_RETURN_IF_NULL(config, false);

    if (s_active)
    {
        MGBA_FUNC_WARN("Presentation is already active");
        return false;
    }

    s_config = *config;
    s_active = true;
    s_timer = TM_ZERO;
    s_selected_idx = UNDEFINED;
    s_bg_tint_applied = false;

    state_machine_register(&s_presentation_sm);
    state_machine_change_state(&s_presentation_sm, ITEM_PRES_INTRO);

    return true;
}

bool item_presentation_is_active(void)
{
    return s_active;
}

void item_presentation_begin_outro(void)
{
    if (!s_active || s_presentation_sm.state == ITEM_PRES_OUTRO)
        return;

    state_machine_change_state(&s_presentation_sm, ITEM_PRES_OUTRO);
}

void item_presentation_set_subtitle(const char* new_subtitle)
{
    if (!s_active)
        return;

    presentation_copy_text(s_subtitle, new_subtitle);
    s_subtitle_len = (int)strlen(s_subtitle);

    Rect subtitle_rect = PRESENTATION_SUBTITLE_RECT;
    update_text_rect_to_center_str(&subtitle_rect, s_subtitle, SCREEN_LEFT);
    s_subtitle_x = subtitle_rect.left;

    if (s_typing_done)
    {
        s_subtitle_chars = s_subtitle_len;
        presentation_draw_subtitle(s_subtitle_chars);
    }
}

int item_presentation_get_selected_idx(void)
{
    return s_active ? s_selected_idx : UNDEFINED;
}

void item_presentation_abort(void)
{
    if (!s_active)
        return;

    tte_erase_rect_wrapper(PRESENTATION_CLEAR_TEXT_RECT);
    presentation_restore_bg_tint();
    state_machine_remove(&s_presentation_sm);
    s_active = false;
    s_selected_idx = UNDEFINED;
}

static void presentation_intro_on_init(void)
{
    s_timer = TM_ZERO;

    if (s_config.use_bg_tint)
    {
        memcpy16(s_saved_bg_pal, &pal_bg_mem[AFFINE_BG_PB], AFFINE_BG_PAL_LEN);
        affine_background_set_color(s_config.bg_tint_color);
        s_bg_tint_applied = true;
    }

    if (s_config.on_intro_start != NULL)
    {
        s_config.on_intro_start();
    }

    if (s_config.mode == ITEM_PRES_MODE_SHOWCASE && s_config.featured_item != NULL)
    {
        s_config.featured_item->tx = int2fx(PRESENTATION_SPRITE_CENTER_X);
        s_config.featured_item->ty = int2fx(PRESENTATION_SPRITE_CENTER_Y);
    }
}

static void presentation_intro_on_update(void)
{
    s_timer++;

    if (s_config.on_intro_step != NULL)
    {
        s_config.on_intro_step();
    }

    if (s_timer >= PRESENTATION_INTRO_FRAMES)
    {
        state_machine_change_state(&s_presentation_sm, ITEM_PRES_SHOWCASE);
    }
}

static void presentation_showcase_on_init(void)
{
    s_timer = TM_ZERO;

    presentation_copy_text(s_title, s_config.title);
    presentation_copy_text(s_subtitle, s_config.subtitle);
    s_title_len = (int)strlen(s_title);
    s_subtitle_len = (int)strlen(s_subtitle);

    Rect title_rect = PRESENTATION_TITLE_RECT;
    update_text_rect_to_center_str(&title_rect, s_title, SCREEN_LEFT);
    s_title_x = title_rect.left;

    Rect subtitle_rect = PRESENTATION_SUBTITLE_RECT;
    update_text_rect_to_center_str(&subtitle_rect, s_subtitle, SCREEN_LEFT);
    s_subtitle_x = subtitle_rect.left;

    s_title_chars = 0;
    s_subtitle_chars = 0;
    s_typing_done = (s_title_len == 0 && s_subtitle_len == 0);

    if (s_config.reveal_sfx != UNDEFINED)
    {
        play_sfx(s_config.reveal_sfx, MM_BASE_PITCH_RATE, SFX_DEFAULT_VOLUME);
    }

    if (s_config.mode == ITEM_PRES_MODE_SHOWCASE && s_config.featured_item != NULL)
    {
        sprite_object_shake((SpriteObject*)s_config.featured_item, UNDEFINED);
    }
    else if (s_config.mode == ITEM_PRES_MODE_SELECT && s_config.choice_container != NULL &&
             list_get_len(&s_config.choice_container->contents_list) > 0)
    {
        presentation_focus_choice(0);
    }
}

static void presentation_update_typewriter(void)
{
    if (s_typing_done)
        return;

    int step_interval = FRAMES(PRESENTATION_TYPEWRITER_STEP_FRAMES);
    if (step_interval < 1)
        step_interval = 1;

    if (s_timer % step_interval != 0)
        return;

    if (s_title_chars < s_title_len)
    {
        s_title_chars++;
        presentation_draw_title(s_title_chars);
    }
    else if (s_subtitle_chars < s_subtitle_len)
    {
        s_subtitle_chars++;
        presentation_draw_subtitle(s_subtitle_chars);
    }

    if (s_title_chars >= s_title_len && s_subtitle_chars >= s_subtitle_len)
    {
        s_typing_done = true;
    }
}

static void presentation_handle_select_input(void)
{
    if (!s_typing_done && key_hit(KEY_CONFIRM | KEY_CANCEL | KEY_DIR))
    {
        presentation_finish_typewriter();
        return;
    }

    if (s_config.choice_container != NULL)
    {
        List* list = &s_config.choice_container->contents_list;
        int count = list_get_len(list);

        if (count > 0)
        {
            if (s_selected_idx < 0 || s_selected_idx >= count)
            {
                presentation_focus_choice(min(max(0, s_selected_idx), count - 1));
            }

            int dir = (s_config.choice_container->orientation == LAYOUT_ORI_VERTICAL)
                        ? bit_tribool(key_hit(KEY_ANY), KI_DOWN, KI_UP)
                        : bit_tribool(key_hit(KEY_ANY), KI_RIGHT, KI_LEFT);

            if (dir != 0)
            {
                int next_idx = s_selected_idx + dir;
                if (next_idx >= 0 && next_idx < count)
                {
                    presentation_focus_choice(next_idx);
                }
            }
        }
        else
        {
            s_selected_idx = UNDEFINED;
        }
    }

    if (key_hit(KEY_CONFIRM) && s_config.on_select_confirm != NULL)
    {
        Item* selected_item = NULL;
        if (s_config.choice_container != NULL && s_selected_idx >= 0)
        {
            selected_item = (Item*)list_get_at_idx(
                &s_config.choice_container->contents_list,
                (unsigned int)s_selected_idx
            );
        }
        s_config.on_select_confirm(s_selected_idx, selected_item);
    }
    else if (key_hit(KEY_CANCEL))
    {
        if (s_config.on_select_cancel != NULL)
        {
            s_config.on_select_cancel();
        }
        else
        {
            item_presentation_begin_outro();
        }
    }
}

static void presentation_showcase_on_update(void)
{
    s_timer++;

    presentation_update_typewriter();

    if (s_config.mode == ITEM_PRES_MODE_SHOWCASE)
    {
        if (key_hit(KEY_CONFIRM | KEY_CANCEL))
        {
            if (!s_typing_done)
            {
                presentation_finish_typewriter();
            }
            else
            {
                item_presentation_begin_outro();
            }
        }
    }
    else
    {
        presentation_handle_select_input();
    }
}

static void presentation_outro_on_init(void)
{
    s_timer = TM_ZERO;

    tte_erase_rect_wrapper(PRESENTATION_CLEAR_TEXT_RECT);

    if (s_config.hide_featured_on_outro && s_config.featured_item != NULL)
    {
        sprite_object_hide((SpriteObject*)s_config.featured_item);
    }

    if (s_config.mode == ITEM_PRES_MODE_SELECT && s_config.choice_container != NULL &&
        s_selected_idx >= 0)
    {
        presentation_focus_choice(UNDEFINED);
    }

    presentation_restore_bg_tint();

    if (s_config.on_outro_start != NULL)
    {
        s_config.on_outro_start();
    }
}

static void presentation_outro_on_update(void)
{
    s_timer++;

    if (s_config.on_outro_step != NULL)
    {
        s_config.on_outro_step();
    }

    if (s_timer >= PRESENTATION_OUTRO_FRAMES)
    {
        ItemPresentationCallback complete_cb = s_config.on_complete;
        s_active = false;
        s_selected_idx = UNDEFINED;
        state_machine_remove(&s_presentation_sm);

        if (complete_cb != NULL)
        {
            complete_cb();
        }
    }
}
