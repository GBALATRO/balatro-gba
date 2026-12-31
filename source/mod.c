/**
 * @file mod.c
 *
 * @brief Linker-section modpack registry, version compatibility checks, per-mod config storage,
 *        and active-bank capacity enforcement.
 */
#include "mod.h"

#include "joker.h"
#include "mgba_logger.h"
#include "util.h"

#include <stdio.h>
#include <string.h>

#define MOD_FNV1A_OFFSET_BASIS 2166136261u
#define MOD_FNV1A_PRIME        16777619u

// Linker-generated bounds of the `.mods` ROM pointer table (see gba_cart.ld)
extern const ModInfo* const __mods_start[];
extern const ModInfo* const __mods_end[];

static u32 s_enabled_mods_mask = 0;
static EWRAM_DATA s8 s_mod_config_values[MAX_MOD_PACKS][MAX_MOD_CONFIG_OPTIONS];

static s8 s_clamp_config_value(const ModConfigOption* opt, s8 value)
{
    if (opt == NULL)
    {
        return 0;
    }

    if (opt->type == MOD_CONFIG_BOOL)
    {
        return (value != 0) ? 1 : 0;
    }

    if (value < opt->min_val)
    {
        return opt->min_val;
    }
    if (value > opt->max_val)
    {
        return opt->max_val;
    }
    return value;
}

static u32 s_sanitize_mask(u32 desired_mask)
{
    size_t pack_count = mod_get_count();
    size_t active_jokers = joker_get_base_registry_count();
    u32 accepted_mask = 0;

    for (size_t i = 0; i < pack_count; i++)
    {
        if ((desired_mask & (1u << i)) == 0)
        {
            continue;
        }

        size_t pack_jokers = mod_get_pack_joker_count((int)i);
        if (active_jokers + pack_jokers <= MAX_DEFINABLE_JOKERS)
        {
            accepted_mask |= (1u << i);
            active_jokers += pack_jokers;
        }
        else
        {
            GBAL_UNUSED const ModInfo* info = __mods_start[i];
            MGBA_FUNC_WARN(
                "Modpack '%s' (+%u jokers) skipped: active joker bank cap %d reached",
                (info != NULL && info->name != NULL) ? info->name : "?",
                (unsigned)pack_jokers,
                MAX_DEFINABLE_JOKERS
            );
        }
    }

    return accepted_mask;
}

size_t mod_get_count(void)
{
    size_t raw_count = (size_t)(__mods_end - __mods_start);
    return (raw_count > MAX_MOD_PACKS) ? MAX_MOD_PACKS : raw_count;
}

const ModInfo* mod_get_info(int mod_idx)
{
    if (mod_idx < 0 || (size_t)mod_idx >= mod_get_count())
    {
        return NULL;
    }
    return __mods_start[mod_idx];
}

int mod_find_index(const ModInfo* mod)
{
    if (mod == NULL)
    {
        return UNDEFINED;
    }

    size_t count = mod_get_count();
    for (size_t i = 0; i < count; i++)
    {
        if (__mods_start[i] == mod)
        {
            return (int)i;
        }
    }

    return UNDEFINED;
}

size_t mod_get_pack_joker_count(int mod_idx)
{
    const ModInfo* target = mod_get_info(mod_idx);
    if (target == NULL)
    {
        return 0;
    }

    size_t rom_count = get_joker_rom_registry_size();
    size_t pack_jokers = 0;
    for (size_t i = 0; i < rom_count; i++)
    {
        const JokerInfo* info = get_joker_rom_registry_entry((int)i);
        if (info != NULL && info->owner_mod == target)
        {
            pack_jokers++;
        }
    }

    return pack_jokers;
}

enum ModCompatStatus mod_get_compat_status(int mod_idx)
{
    const ModInfo* info = mod_get_info(mod_idx);
    if (info == NULL)
    {
        return MOD_COMPAT_OK;
    }

    if (info->mod_api_version > GBALATRO_MOD_API_VERSION)
    {
        return MOD_COMPAT_NEWER_GAME;
    }
    if (info->target_game_version != 0 && info->target_game_version > GBALATRO_GAME_VERSION)
    {
        return MOD_COMPAT_NEWER_GAME;
    }

    if (info->mod_api_version != 0 && info->mod_api_version < GBALATRO_MOD_API_VERSION)
    {
        return MOD_COMPAT_OUTDATED;
    }
    if (info->target_game_version != 0 && info->target_game_version < GBALATRO_GAME_VERSION)
    {
        return MOD_COMPAT_OUTDATED;
    }

    return MOD_COMPAT_OK;
}

size_t mod_count_version_warnings(u32 mask)
{
    size_t pack_count = mod_get_count();
    size_t warnings = 0;
    for (size_t i = 0; i < pack_count; i++)
    {
        if ((mask & (1u << i)) != 0 && mod_get_compat_status((int)i) != MOD_COMPAT_OK)
        {
            warnings++;
        }
    }
    return warnings;
}

void mod_format_version(u32 packed_ver, char* out_buf, size_t buf_len)
{
    if (out_buf == NULL || buf_len == 0)
    {
        return;
    }

    unsigned major = (unsigned)((packed_ver >> 16) & 0xFFu);
    unsigned minor = (unsigned)((packed_ver >> 8) & 0xFFu);
    unsigned patch = (unsigned)(packed_ver & 0xFFu);
    snprintf(out_buf, buf_len, "%u.%u.%u", major, minor, patch);
}

bool mod_is_enabled(int mod_idx)
{
    if (mod_idx < 0 || (size_t)mod_idx >= mod_get_count())
    {
        return false;
    }
    return (s_enabled_mods_mask & (1u << mod_idx)) != 0;
}

bool mod_is_enabled_ptr(const ModInfo* mod)
{
    if (mod == NULL)
    {
        return true;
    }

    int idx = mod_find_index(mod);
    if (idx == UNDEFINED)
    {
        return false;
    }

    return mod_is_enabled(idx);
}

size_t mod_count_active_jokers_for_mask(u32 mask)
{
    size_t total = joker_get_base_registry_count();
    size_t pack_count = mod_get_count();

    for (size_t i = 0; i < pack_count; i++)
    {
        if ((mask & (1u << i)) != 0)
        {
            total += mod_get_pack_joker_count((int)i);
        }
    }

    return total;
}

bool mod_can_enable_with_mask(u32 mask, int mod_idx)
{
    if (mod_idx < 0 || (size_t)mod_idx >= mod_get_count())
    {
        return false;
    }

    if ((mask & (1u << mod_idx)) != 0)
    {
        return true;
    }

    size_t current_active = mod_count_active_jokers_for_mask(mask);
    size_t pack_jokers = mod_get_pack_joker_count(mod_idx);
    return (current_active + pack_jokers) <= MAX_DEFINABLE_JOKERS;
}

u32 mod_get_default_mask(void)
{
    size_t pack_count = mod_get_count();
    u32 desired = 0;

    for (size_t i = 0; i < pack_count; i++)
    {
        const ModInfo* info = __mods_start[i];
        if (info != NULL && info->default_enabled)
        {
            desired |= (1u << i);
        }
    }

    return s_sanitize_mask(desired);
}

u32 mod_get_enabled_mask(void)
{
    return s_enabled_mods_mask;
}

void mod_set_enabled_mask(u32 mask)
{
    s_enabled_mods_mask = s_sanitize_mask(mask);
    joker_rebuild_active_registry();
}

u32 mod_get_config_hash(void)
{
    size_t pack_count = mod_get_count();
    u32 hash = MOD_FNV1A_OFFSET_BASIS;

    for (size_t i = 0; i < pack_count; i++)
    {
        const ModInfo* info = __mods_start[i];
        const char* str = (info != NULL && info->id != NULL) ? info->id : "";
        while (*str != '\0')
        {
            hash ^= (u8)(*str++);
            hash *= MOD_FNV1A_PRIME;
        }
        hash ^= 0xFFu;
        hash *= MOD_FNV1A_PRIME;
    }

    return hash;
}

int mod_config_get_count(int mod_idx)
{
    const ModInfo* info = mod_get_info(mod_idx);
    if (info == NULL || info->config_options == NULL)
    {
        return 0;
    }

    int count = (int)info->config_option_count;
    return (count > MAX_MOD_CONFIG_OPTIONS) ? MAX_MOD_CONFIG_OPTIONS : count;
}

const ModConfigOption* mod_config_get_option(int mod_idx, int opt_idx)
{
    int count = mod_config_get_count(mod_idx);
    if (opt_idx < 0 || opt_idx >= count)
    {
        return NULL;
    }
    return &mod_get_info(mod_idx)->config_options[opt_idx];
}

s8 mod_config_get_value(int mod_idx, int opt_idx)
{
    const ModConfigOption* opt = mod_config_get_option(mod_idx, opt_idx);
    if (opt == NULL)
    {
        return 0;
    }
    return s_clamp_config_value(opt, s_mod_config_values[mod_idx][opt_idx]);
}

s8 mod_config_get_value_ptr(const ModInfo* mod, int opt_idx)
{
    int mod_idx = mod_find_index(mod);
    if (mod_idx == UNDEFINED)
    {
        return 0;
    }
    return mod_config_get_value(mod_idx, opt_idx);
}

void mod_config_set_value(int mod_idx, int opt_idx, s8 value)
{
    const ModConfigOption* opt = mod_config_get_option(mod_idx, opt_idx);
    if (opt == NULL)
    {
        return;
    }
    s_mod_config_values[mod_idx][opt_idx] = s_clamp_config_value(opt, value);
}

s8 mod_config_step_raw_value(const ModConfigOption* opt, s8 current_val, int dir)
{
    if (opt == NULL || dir == 0)
    {
        return current_val;
    }

    s8 clamped = s_clamp_config_value(opt, current_val);
    if (opt->type == MOD_CONFIG_BOOL)
    {
        return (clamped == 0) ? 1 : 0;
    }

    int step = (opt->step > 0) ? (int)opt->step : 1;
    int next = (int)clamped + ((dir > 0) ? step : -step);

    if (opt->type == MOD_CONFIG_CHOICE)
    {
        if (next > (int)opt->max_val)
        {
            next = (int)opt->min_val;
        }
        else if (next < (int)opt->min_val)
        {
            next = (int)opt->max_val;
        }
    }
    else
    {
        if (next > (int)opt->max_val)
        {
            next = (int)opt->max_val;
        }
        else if (next < (int)opt->min_val)
        {
            next = (int)opt->min_val;
        }
    }

    return (s8)next;
}

void mod_config_format_value(const ModConfigOption* opt, s8 val, char* out_buf, size_t buf_len)
{
    if (out_buf == NULL || buf_len == 0)
    {
        return;
    }

    if (opt == NULL)
    {
        out_buf[0] = '\0';
        return;
    }

    s8 clamped = s_clamp_config_value(opt, val);
    switch (opt->type)
    {
        case MOD_CONFIG_BOOL:
            snprintf(out_buf, buf_len, "%s", (clamped != 0) ? "ON" : "OFF");
            break;

        case MOD_CONFIG_CHOICE:
            if (opt->choice_labels != NULL && clamped >= 0 && clamped <= opt->max_val &&
                opt->choice_labels[clamped] != NULL)
            {
                snprintf(out_buf, buf_len, "%s", opt->choice_labels[clamped]);
            }
            else
            {
                snprintf(out_buf, buf_len, "%d", (int)clamped);
            }
            break;

        case MOD_CONFIG_INT:
        default:
            snprintf(out_buf, buf_len, "%d", (int)clamped);
            break;
    }
}

void mod_config_reset_pack_array(int mod_idx, s8 out_pack_values[MAX_MOD_CONFIG_OPTIONS])
{
    if (out_pack_values == NULL)
    {
        return;
    }

    int count = mod_config_get_count(mod_idx);
    for (int j = 0; j < MAX_MOD_CONFIG_OPTIONS; j++)
    {
        if (j < count)
        {
            const ModConfigOption* opt = mod_config_get_option(mod_idx, j);
            out_pack_values[j] = s_clamp_config_value(opt, opt->default_val);
        }
        else
        {
            out_pack_values[j] = 0;
        }
    }
}

void mod_config_reset_all(void)
{
    memset(s_mod_config_values, 0, sizeof(s_mod_config_values));
    size_t pack_count = mod_get_count();
    for (size_t i = 0; i < pack_count; i++)
    {
        mod_config_reset_pack_array((int)i, s_mod_config_values[i]);
    }
}

void mod_config_copy_all(s8 out_values[MAX_MOD_PACKS][MAX_MOD_CONFIG_OPTIONS])
{
    if (out_values == NULL)
    {
        return;
    }
    memcpy(out_values, s_mod_config_values, sizeof(s_mod_config_values));
}

void mod_config_apply_all(const s8 values[MAX_MOD_PACKS][MAX_MOD_CONFIG_OPTIONS])
{
    if (values == NULL)
    {
        return;
    }

    size_t pack_count = mod_get_count();
    for (size_t i = 0; i < pack_count; i++)
    {
        int opt_count = mod_config_get_count((int)i);
        for (int j = 0; j < opt_count; j++)
        {
            mod_config_set_value((int)i, j, values[i][j]);
        }
    }
}

void mod_notify_run_reset(void)
{
    size_t pack_count = mod_get_count();
    for (size_t i = 0; i < pack_count; i++)
    {
        if (!mod_is_enabled((int)i))
        {
            continue;
        }

        const ModInfo* info = __mods_start[i];
        if (info != NULL && info->on_run_reset != NULL)
        {
            info->on_run_reset(info);
        }
    }
}

void mod_init(void)
{
    mod_config_reset_all();
    mod_set_enabled_mask(mod_get_default_mask());
}
