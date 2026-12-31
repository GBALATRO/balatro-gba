/**
 * @file mod.h
 *
 * @brief Linker-section modpack registry (`.mods.*`), game-version compatibility checks,
 *        per-mod configuration options, and runtime enable/disable control.
 */
#ifndef MOD_H
#define MOD_H

#include "version.h"

#include <stdbool.h>
#include <stddef.h>
#include <tonc_types.h>

#define GBALATRO_MOD_API_VERSION 1
#define MAX_MOD_PACKS            32
#define MAX_MOD_CONFIG_OPTIONS   8

/**
 * @brief Non-blocking version compatibility status between a linked modpack and this ROM.
 */
enum ModCompatStatus : u8
{
    MOD_COMPAT_OK = 0,
    MOD_COMPAT_OUTDATED,
    MOD_COMPAT_NEWER_GAME,
};

/**
 * @brief Supported per-mod configuration option types.
 */
enum ModConfigType : u8
{
    MOD_CONFIG_BOOL = 0,
    MOD_CONFIG_INT,
    MOD_CONFIG_CHOICE,
};

/**
 * @brief Static ROM definition of one configurable option belonging to a modpack.
 */
typedef struct ModConfigOption
{
    const char* key;
    const char* label;
    const char* description;
    enum ModConfigType type;
    s8 default_val;
    s8 min_val;
    s8 max_val;
    s8 step;
    const char* const* choice_labels;
} ModConfigOption;

#define MOD_CONFIG_OPTION_BOOL(key_, label_, desc_, default_bool_)                         \
    {                                                                                      \
        .key = (key_), .label = (label_), .description = (desc_), .type = MOD_CONFIG_BOOL, \
        .default_val = (default_bool_) ? 1 : 0, .min_val = 0, .max_val = 1, .step = 1,     \
        .choice_labels = NULL,                                                             \
    }

#define MOD_CONFIG_OPTION_INT(key_, label_, desc_, default_v_, min_v_, max_v_, step_v_)   \
    {                                                                                     \
        .key = (key_), .label = (label_), .description = (desc_), .type = MOD_CONFIG_INT, \
        .default_val = (default_v_), .min_val = (min_v_), .max_val = (max_v_),            \
        .step = ((step_v_) > 0) ? (step_v_) : 1, .choice_labels = NULL,                   \
    }

#define MOD_CONFIG_OPTION_CHOICE(key_, label_, desc_, default_idx_, labels_arr_)             \
    {                                                                                        \
        .key = (key_), .label = (label_), .description = (desc_), .type = MOD_CONFIG_CHOICE, \
        .default_val = (default_idx_), .min_val = 0,                                         \
        .max_val = (s8)((sizeof(labels_arr_) / sizeof((labels_arr_)[0])) - 1), .step = 1,    \
        .choice_labels = (labels_arr_),                                                      \
    }

struct ModInfo;

typedef void (*ModRunResetFunc)(const struct ModInfo* mod);

/**
 * @brief Static ROM metadata describing a linkable modpack.
 */
typedef struct ModInfo
{
    const char* id;
    const char* name;
    const char* author;
    const char* version;
    const char* description;
    bool default_enabled;
    u32 target_game_version;
    u16 mod_api_version;
    const ModConfigOption* config_options;
    u8 config_option_count;
    ModRunResetFunc on_run_reset;
} ModInfo;

/**
 * @brief Full modpack registration macro supporting explicit target game version,
 *        configuration options, and optional run-reset callback.
 */
#define MOD_DEFINE_PACK_EX(                          \
    sym,                                             \
    id_,                                             \
    name_,                                           \
    author_,                                         \
    version_,                                        \
    desc_,                                           \
    default_enabled_,                                \
    target_game_ver_,                                \
    config_options_,                                 \
    config_count_,                                   \
    on_run_reset_                                    \
)                                                    \
    const ModInfo sym##_mod_info = {                 \
        .id = (id_),                                 \
        .name = (name_),                             \
        .author = (author_),                         \
        .version = (version_),                       \
        .description = (desc_),                      \
        .default_enabled = (default_enabled_),       \
        .target_game_version = (target_game_ver_),   \
        .mod_api_version = GBALATRO_MOD_API_VERSION, \
        .config_options = (config_options_),         \
        .config_option_count = (config_count_),      \
        .on_run_reset = (on_run_reset_),             \
    };                                               \
    static const ModInfo* const sym##_mod_reg_ptr    \
        __attribute__((section(".mods.50_mod." #sym), used)) = &sym##_mod_info

/**
 * @brief Define and register a modpack targeting the current game version with no config options.
 */
#define MOD_DEFINE_PACK(sym, id_, name_, author_, version_, desc_, default_enabled_) \
    MOD_DEFINE_PACK_EX(                                                              \
        sym,                                                                         \
        id_,                                                                         \
        name_,                                                                       \
        author_,                                                                     \
        version_,                                                                    \
        desc_,                                                                       \
        default_enabled_,                                                            \
        GBALATRO_GAME_VERSION,                                                       \
        NULL,                                                                        \
        0,                                                                           \
        NULL                                                                         \
    )

/**
 * @brief Forward-declare a modpack defined in another `.c` file of the same mod.
 */
#define MOD_EXTERN_PACK(sym) extern const ModInfo sym##_mod_info

/**
 * @brief Pointer to a @ref ModInfo defined with @ref MOD_DEFINE_PACK or @ref MOD_DEFINE_PACK_EX.
 */
#define MOD_PACK_REF(sym) (&sym##_mod_info)

/**
 * @brief Initialize default enabled modpacks (respecting @ref MAX_DEFINABLE_JOKERS),
 *        reset mod configs to defaults, and build the initial active Joker bank.
 */
void mod_init(void);

/**
 * @brief Number of linked modpacks discovered in the `.mods` linker section (clamped to
 *        @ref MAX_MOD_PACKS).
 */
size_t mod_get_count(void);

/**
 * @brief Retrieve metadata for modpack @p mod_idx, or NULL if out of bounds.
 */
const ModInfo* mod_get_info(int mod_idx);

/**
 * @brief Find the index (`0..mod_get_count()-1`) of @p mod, or `UNDEFINED` if not registered.
 */
int mod_find_index(const ModInfo* mod);

/**
 * @brief Count how many Jokers in ROM belong to modpack @p mod_idx.
 */
size_t mod_get_pack_joker_count(int mod_idx);

/**
 * @brief Check non-blocking compatibility status of modpack @p mod_idx against this ROM's
 *        @ref GBALATRO_GAME_VERSION and @ref GBALATRO_MOD_API_VERSION.
 */
enum ModCompatStatus mod_get_compat_status(int mod_idx);

/**
 * @brief Count how many enabled modpacks in @p mask have a version compatibility warning.
 */
size_t mod_count_version_warnings(u32 mask);

/**
 * @brief Format a packed version (`GBALATRO_MAKE_VERSION`) as `"M.m.p"`.
 */
void mod_format_version(u32 packed_ver, char* out_buf, size_t buf_len);

/**
 * @brief Return true if modpack @p mod_idx is currently enabled.
 */
bool mod_is_enabled(int mod_idx);

/**
 * @brief Return true if @p mod is NULL (vanilla/standalone) or currently enabled.
 */
bool mod_is_enabled_ptr(const ModInfo* mod);

/**
 * @brief Compute the total active Joker bank size if @p mask were applied.
 */
size_t mod_count_active_jokers_for_mask(u32 mask);

/**
 * @brief Return true if enabling @p mod_idx on top of @p mask stays within
 *        @ref MAX_DEFINABLE_JOKERS.
 */
bool mod_can_enable_with_mask(u32 mask, int mod_idx);

/**
 * @brief Compute the default enabled bitmask from linked modpacks' `default_enabled` flags,
 *        automatically skipping packs that would exceed @ref MAX_DEFINABLE_JOKERS.
 */
u32 mod_get_default_mask(void);

/**
 * @brief Get the currently active enabled-modpacks bitmask.
 */
u32 mod_get_enabled_mask(void);

/**
 * @brief Apply a new enabled-modpacks bitmask (clamping/skipping any pack that would exceed
 *        @ref MAX_DEFINABLE_JOKERS) and rebuild the active Joker bank.
 */
void mod_set_enabled_mask(u32 mask);

/**
 * @brief Compute a deterministic 32-bit FNV-1a hash of the linked modpack ID list.
 *        Used by SRAM save/load to avoid applying a stale bitmask/config when ROM modpacks change.
 */
u32 mod_get_config_hash(void);

/**
 * @brief Number of config options exposed by modpack @p mod_idx (clamped to
 *        @ref MAX_MOD_CONFIG_OPTIONS).
 */
int mod_config_get_count(int mod_idx);

/**
 * @brief Retrieve static metadata for config option @p opt_idx of modpack @p mod_idx.
 */
const ModConfigOption* mod_config_get_option(int mod_idx, int opt_idx);

/**
 * @brief Get current clamped runtime value of option @p opt_idx for modpack @p mod_idx.
 */
s8 mod_config_get_value(int mod_idx, int opt_idx);

/**
 * @brief Get current clamped runtime value of option @p opt_idx for modpack @p mod.
 */
s8 mod_config_get_value_ptr(const ModInfo* mod, int opt_idx);

/**
 * @brief Set (with bounds clamping) runtime value of option @p opt_idx for modpack @p mod_idx.
 */
void mod_config_set_value(int mod_idx, int opt_idx, s8 value);

/**
 * @brief Compute the next valid value for @p opt when stepping in direction @p dir (-1 or +1).
 */
s8 mod_config_step_raw_value(const ModConfigOption* opt, s8 current_val, int dir);

/**
 * @brief Format option @p opt value @p val for display (e.g. `"ON"`, `"OFF"`, `"1 in 6"`, `"4"`).
 */
void mod_config_format_value(const ModConfigOption* opt, s8 val, char* out_buf, size_t buf_len);

/**
 * @brief Fill @p out_pack_values with default values for modpack @p mod_idx.
 */
void mod_config_reset_pack_array(int mod_idx, s8 out_pack_values[MAX_MOD_CONFIG_OPTIONS]);

/**
 * @brief Reset all linked modpacks' runtime config values to their declared defaults.
 */
void mod_config_reset_all(void);

/**
 * @brief Snapshot all runtime modpack config values into @p out_values.
 */
void mod_config_copy_all(s8 out_values[MAX_MOD_PACKS][MAX_MOD_CONFIG_OPTIONS]);

/**
 * @brief Apply (and clamp) a full modpack config table into runtime state.
 */
void mod_config_apply_all(const s8 values[MAX_MOD_PACKS][MAX_MOD_CONFIG_OPTIONS]);

/**
 * @brief Invoke optional `on_run_reset` callbacks on all enabled modpacks (called when resetting
 *        rollable shop pools for a new run or after applying Mod Config changes).
 */
void mod_notify_run_reset(void);

#endif // MOD_H
