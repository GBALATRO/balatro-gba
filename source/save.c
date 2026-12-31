/**
 * @file save.c
 */
#include "save.h"

#include "audio_utils.h"
#include "card.h"
#include "game.h"
#include "game_variables.h"
#include "joker.h"
#include "list.h"
#include "mod.h"
#include "util.h"
#include "version.h"

#include <string.h>

// See https://gbadev.net/gbadoc/memory.html for more details on SRAM
// A few important pieces of info:
//   - Read/Writes are limited to 8-bits words so they are done byte per byte
//   - Memory is filled with 1s by default
//     (at least in mgba, not sure about real HW)

#define HEADER_ADDRESS     0x0
#define OPTIONS_ADDRESS    0x10
#define GAME_ADDRESS       0x30
#define MOD_CONFIG_ADDRESS 0x400

#define SAVE_SECTION_FLAG_NONE       0
#define SAVE_SECTION_FLAG_OPTIONS    (1 << 0)
#define SAVE_SECTION_FLAG_GAME       (1 << 1)
#define SAVE_SECTION_FLAG_MOD_CONFIG (1 << 2)

#define CHECK_MAGIC     0x4C414247 // Spells GBAL, used to determine if the save data is junk
#define CHECK_HASH_SIZE 7
#define GIT_HASH_START  17 // starts after "GBALATRO-VERSION:" in the gbalatro_version var

#define SAVE_LABEL_SIZE 16

// Standard 4-byte-aligned GBA save-type marker so flashcarts and emulators detect 32KB SRAM
__attribute__((section(".sram_id"), aligned(4), used)) static const char s_gba_sram_id[] =
    "SRAM_V113";

// clang-format off
/**
 * @brief SaveHeader for validation checks to be packed and written to SRAM for validation.
 *         Defined in this discussion as follows: https://github.com/GBALATRO/balatro-gba/discussions/450
 *
 * word | Byte 0 | Byte 1 | Byte 2 | Byte 3 | name         | purpose
 * -----|--------|--------|--------|--------|--------------|------------------------------------------------------------------
 * 0    | 0x47   | 0x42   | 0x41   | 0x4C   | MAGIC        | Identify if proceeding data is valid and not junk, spells "GBAL"
 * 1    | Dirty  | H[0]   | H[1]   | H[2]   | GITHASH_LOW  | Dirty flag, followed by the first 3 bytes of shortened git hash H
 * 2    | H[3]   | H[4]   | H[5]   | H[6]   | GITHASH_HIGH | Last 4 bytes of shortened git hash H, with a dirty flag
 * 3    | SEC[0] | SEC[1] | SEC[2] | SEC[3] | VALID_SCTNS  | Identifies whether each section of the save data is valid or not
 */
// clang-format on
typedef struct SaveHeader
{
    u32 magic;
    bool dirty;
    char githash[CHECK_HASH_SIZE];
    u32 valid_sections;
} SaveHeader;

/**
 * @brief Default value for the SaveHeader struct.
 */
static const SaveHeader SaveHeader_default = {
    .magic = CHECK_MAGIC,
    .dirty = false,
    .githash = "fffffff",
    .valid_sections = SAVE_SECTION_FLAG_NONE
};

// clang-format off
/**
 * @brief SaveOptions will only contain options data set in the Options Menu
 *
 * word | Byte 0 | Byte 1 | Byte 2 | Byte 3 | name         | purpose
 * -----|--------|--------|--------|--------|--------------|------------------------------------------------------------------
 * 0    | '-'    | ' '    | 'O'    | 'P'    | TAG          | Pretty tag to clearly visualize the Options section in a hex viewer
 * 1    | 'T'    | 'I'    | 'O'    | 'N'    | -            | Spells "- OPTIONS DATA -"
 * 2    | 'S'    | ' '    | 'D'    | 'A'    | -            | -
 * 3    | 'T'    | 'A'    | ' '    | '-'    | -            | -
 * 4    | SPEED  | CNTRST | READBL | MUSIC  | OPTN_VALUES  | All 5 option values, followed by reserved alignment bytes,
 * 5    | SOUND  | UNDEF  | UNDEF  | UNDEF  | -            | and modpack toggle persistence:
 * 6    | MOD[0] | MOD[1] | MOD[2] | MOD[3] | MOD_MASK     | 32-bit bitmask of enabled modpacks
 * 7    | HSH[0] | HSH[1] | HSH[2] | HSH[3] | MOD_HASH     | 32-bit FNV-1a hash of linked modpack ID list
 */
// clang-format on
typedef struct SaveOptions
{
    char tag_options[SAVE_LABEL_SIZE];
    u8 game_speed;
    bool cards_high_contrast;
    bool cards_more_readable;
    u8 music_volume;
    u8 sound_volume;
    s8 reserved[3];
    u32 enabled_mods_mask;
    u32 mods_config_hash;
} SaveOptions;

/**
 * @brief Default value for the SaveOptions struct, with tags already set.
 */
// clang-format off
static const SaveOptions SaveOptions_default = {
    .tag_options = "- OPTIONS DATA -",
    .game_speed = GAME_SPEED_MIN,
    .cards_high_contrast = DEFAULT_HIGH_CONTRAST,
    .cards_more_readable = DEFAULT_MORE_READABLE,
    .music_volume = VOLUME_OPTION_MAX,
    .sound_volume = VOLUME_OPTION_MAX,
    .reserved = {UNDEFINED, UNDEFINED, UNDEFINED},
    .enabled_mods_mask = 0,
    .mods_config_hash = 0
};
// clang-format on

typedef struct SaveModConfig
{
    char tag_mod_cfg[SAVE_LABEL_SIZE];
    u32 mods_config_hash;
    s8 values[MAX_MOD_PACKS][MAX_MOD_CONFIG_OPTIONS];
} SaveModConfig;

static const SaveModConfig SaveModConfig_default = {
    .tag_mod_cfg = "- MOD CONFIGS -",
    .mods_config_hash = 0,
    .values = {{0}}
};

/**
 * @brief JokerObjectSaveData will hold the minimal amount of data necessary to reconstruct a Joker.
 *         The `id` is a u8 in the base Joker struct, but kept as a u32 here for 4-byte alignment
 *         in SRAM. `name_hash` stores a 32-bit FNV-1a hash of the Joker's name so saves remain
 *         safe if mods are added, removed, or reordered.
 */
typedef struct JokerObjectSaveData
{
    u32 id;
    u32 name_hash;
    u32 persistent_state;
} JokerObjectSaveData;

// clang-format off
/**
 * @brief SaveGame will contain the data about the current run to be saved to SRAM.
 *         GameVariables was used for this purpose at first, but some data needed to be shared but
 *         not saved, so it couldn't be dumped "as is" anymore and this struct had to be created.
 *
 * word | Byte 0 | Byte 1 | Byte 2 | Byte 3 | name         | purpose
 * -----|--------|--------|--------|--------|--------------|------------------------------------------------------------------
 * 0    | '-'    | 'I'    | 'N'    | 'T'    | TAG          | Spells "-INTERNAL DATA -"
 * 1    | 'E'    | 'R'    | 'N'    | 'A'    | -            | -
 * 2    | 'L'    | ' '    | 'D'    | 'A'    | -            | -
 * 3    | 'T'    | 'A'    | ' '    | '-'    | -            | -
 * 4    | T[0]   | T[1]   | T[2]   | T[3]   | GLOB TIMER   | The global timer used for animations thoughout the game
 * 5    | RNG[0] | RNG[1] | RNG[2] | RNG[3] | RNG INFO     | RNG Info struct, containing the seed used for RNG, either randomly shuffled or chosen by the player
 * 6    | RNG[4] | RNG[5] | RNG[6] | RNG[7] | -            | at game start, and the current position in the RNG sequence for the given seed, since the start of the run
 * 7    | RND[0] | RND[1] | RND[2] | RND[3] | ROUND        | What Round we are about to start
 * 8    | ANT[0] | ANT[1] | ANT[2] | ANT[3] | ANTE         | What Ante we are on
 * 9    | MNY[0] | MNY[1] | MNY[2] | MNY[3] | MONEY        | How much money we currently have left
 * 10   | UNDEF  | UNDEF  | UNDEF  | UNDEF  | PADDING      | Some padding
 * 11   | UNDEF  | UNDEF  | UNDEF  | UNDEF  | -            | -
 * 12   | '-'    | ' '    | 'O'    | 'W'    | TAG          | Spells "- OWNED JOKERS -"
 * 13   | 'N'    | 'E'    | 'D'    | ' '    | -            | -
 * 14   | 'J'    | 'O'    | 'K'    | 'E'    | -            | -
 * 15   | 'R'    | 'S'    | ' '    | '-'    | -            | -
 * 16   | ID[0]  | ID[1]  | ID[2]  | ID[3]  | JOKER DATA 0 | Minimal necessary data to reconstruct a JokerObject
 * 17   | HSH[0] | HSH[1] | HSH[2] | HSH[3] | -            | 32-bit FNV-1a hash of Joker name for mod safety
 * 18   | STT[0] | STT[1] | STT[2] | STT[3] | -            | Contains the Joker's `persistent_state`
 * ...  | ...    | ...    | ...    | ...    | ...          | ...
 * ...  | ...    | ...    | ...    | ...    | ...          | ...
 * ??   | '_'    | 'E'    | 'N'    | 'D'    | END_TAG      | Spells "_END", marks the end of the savefile
 */
// clang-format on
typedef struct SaveGame
{
    char tag_internal[SAVE_LABEL_SIZE];
    s32 timer;
    RngInfo rng_info;
    int round;
    int ante;
    int money;
    s32 padding[2];

    char tag_jokers[SAVE_LABEL_SIZE];
    JokerObjectSaveData jokers_data[MAX_JOKERS_HELD_SIZE];

    char tag_end[4];
} SaveGame;

/**
 * @brief Default value for the SaveGame struct, with tags already set.
 */
static const SaveGame SaveGame_default = {
    .tag_internal = "-INTERNAL DATA -",
    .timer = 0,
    .rng_info = {0, {0}},
    .round = 0,
    .ante = 0,
    .money = 0,
    .padding = {UNDEFINED, UNDEFINED},

    .tag_jokers = "- OWNED JOKERS -",
    .jokers_data = {},

    .tag_end = "_END"
};

/**
 * @brief Write raw binary data to SRAM
 *
 * @param sram_base address written to in the SRAM
 * @param bytes pointer to the written data
 * @param size number of bytes written
 */
static inline void write_sram(u32 sram_base, const u8* bytes, u32 size)
{
    if (sram_base + size > SRAM_SIZE)
        return;

    for (u32 i = 0; i < size; i++)
    {
        sram_mem[sram_base + i] = bytes[i];
    }
}

/**
 * @brief Read raw binary data from SRAM
 *
 * @sa write_sram
 */
static inline void read_sram(u32 sram_base, u8* bytes, u32 size)
{
    if (sram_base + size > SRAM_SIZE)
        return;

    for (u32 i = 0; i < size; i++)
    {
        bytes[i] = sram_mem[sram_base + i];
    }
}

/**
 * @brief Checks the 7 chars of gbalatro_version after the "GBALATRO_VERSION" prefix
 *         representing the git hash of the code the build is based on.
 *
 * @returns true if the git hash of the ROM is equal to the hash saved in SRAM.
 *          false if they are different.
 */
static inline bool check_hash(const char* prefix)
{
    for (u32 i = 0; i < CHECK_HASH_SIZE; i++)
    {
        if (gbalatro_version[GIT_HASH_START + i] != prefix[i])
        {
            return false;
        }
    }

    return true;
}

/**
 * @brief Determines if the current build is considered "dirty" aka has uncommitted changes.
 *         This works because the gbalatro_version string has "-dirty" added at the end if it's
 *         dirty.
 *
 * @returns true if version is dirty, false otherwise.
 */
static inline bool is_version_dirty(void)
{
    return strlen(gbalatro_version) > GIT_HASH_START + CHECK_HASH_SIZE;
}

/**
 * @brief Reads whether the save data exists and is valid.
 *
 * @param header pointer to the SaveHeader struct to fill
 * @returns true if the save data is valid, false if not
 */
static inline bool get_save_header(SaveHeader* header)
{
    read_sram(HEADER_ADDRESS, (u8*)header, sizeof(*header));
    return (header->magic == CHECK_MAGIC) && header->dirty == is_version_dirty() &&
           check_hash(header->githash);
}

/**
 * @brief Writes a magic number and ROM version info to SRAM to signal that the
 *         save data exists and allow the game to determine if it is compatible.
 *
 * This will read the SaveHeader first and check if the data is valid. If yes, the
 * `valid_sections` will be updated, if not, it will be overwritten and start from
 * `SAVE_SECTION_FLAG_NONE`.
 *
 * @param section_flag The section flag to be set to 1, corresponds to the
 *                      section we're writing to SRAM.
 */
static inline void set_save_header(u32 section_flag)
{
    SaveHeader header;

    // Check for valid data. If it's junk, set all sections as invalid, else keep the flags.
    // Then add the requested flag.
    if (!get_save_header(&header))
    {
        memcpy(&header, &SaveHeader_default, sizeof(SaveHeader_default));
    }

    header.valid_sections |= section_flag;

    header.dirty = is_version_dirty();
    memcpy(&(header.githash), gbalatro_version + GIT_HASH_START, CHECK_HASH_SIZE);

    write_sram(HEADER_ADDRESS, (const u8*)&header, sizeof(header));
}

void save_options(void)
{
    SaveOptions options = SaveOptions_default;

    options.game_speed = g_game_vars.game_speed;
    options.cards_high_contrast = get_cards_high_contrast();
    options.cards_more_readable = get_cards_more_readable();
    options.music_volume = g_game_vars.music_volume;
    options.sound_volume = g_game_vars.sound_volume;
    options.enabled_mods_mask = mod_get_enabled_mask();
    options.mods_config_hash = mod_get_config_hash();

    write_sram(OPTIONS_ADDRESS, (const u8*)&options, sizeof(options));
    set_save_header(SAVE_SECTION_FLAG_OPTIONS);

    if (mod_get_count() > 0)
    {
        SaveModConfig mod_cfg = SaveModConfig_default;
        mod_cfg.mods_config_hash = mod_get_config_hash();
        mod_config_copy_all(mod_cfg.values);
        write_sram(MOD_CONFIG_ADDRESS, (const u8*)&mod_cfg, sizeof(mod_cfg));
        set_save_header(SAVE_SECTION_FLAG_MOD_CONFIG);
    }
}

void load_options(void)
{
    SaveHeader header;
    SaveOptions options = SaveOptions_default;
    bool loaded_from_sram = false;
    bool header_valid = get_save_header(&header);

    // If options data doesn't exist or is invalid, just don't read from
    // SRAM and apply the default values
    if (header_valid && (header.valid_sections & SAVE_SECTION_FLAG_OPTIONS))
    {
        read_sram(OPTIONS_ADDRESS, (u8*)&options, sizeof(options));
        loaded_from_sram = true;
    }

    g_game_vars.game_speed = options.game_speed;
    g_game_vars.music_volume = options.music_volume;
    g_game_vars.sound_volume = options.sound_volume;

    set_volume(volume_module_step_to_val(g_game_vars.music_volume));
    set_cards_high_contrast(options.cards_high_contrast);
    set_cards_more_readable(options.cards_more_readable);

    // Restore per-mod config options BEFORE rebuilding the active registry so run-reset
    // hooks (such as Cavendish unlock config) observe saved values immediately.
    mod_config_reset_all();
    if (header_valid && (header.valid_sections & SAVE_SECTION_FLAG_MOD_CONFIG))
    {
        SaveModConfig mod_cfg = SaveModConfig_default;
        read_sram(MOD_CONFIG_ADDRESS, (u8*)&mod_cfg, sizeof(mod_cfg));
        if (mod_cfg.mods_config_hash == mod_get_config_hash())
        {
            mod_config_apply_all(mod_cfg.values);
        }
    }

    if (loaded_from_sram && options.mods_config_hash == mod_get_config_hash())
    {
        mod_set_enabled_mask(options.enabled_mods_mask);
    }
    else
    {
        mod_set_enabled_mask(mod_get_default_mask());
    }
}

bool is_game_data_valid(void)
{
    SaveHeader header;
    return get_save_header(&header) && (header.valid_sections & SAVE_SECTION_FLAG_GAME);
}

void save_game(void)
{
    SaveGame game = SaveGame_default;

    // Fixed data

    game.timer = g_game_vars.timer;
    game.rng_info = g_game_vars.rng_info;
    game.round = g_game_vars.round;
    game.ante = g_game_vars.ante;
    game.money = g_game_vars.money;

    // Lists

    List* jokers_list = get_jokers_list();
    int nb_jokers = list_get_len(jokers_list);

    int i = 0;
    for (; i < nb_jokers && i < MAX_JOKERS_HELD_SIZE; i++)
    {
        JokerObject* joker_object = list_get_at_idx(jokers_list, (u32)i);
        u8 joker_id = joker_object->joker->id;
        JokerObjectSaveData data = {
            .id = (u32)joker_id,
            .name_hash = joker_get_name_hash(joker_id),
            .persistent_state = (u32)joker_object->joker->persistent_state
        };
        game.jokers_data[i] = data;
    }
    for (; i < MAX_JOKERS_HELD_SIZE; i++)
    {
        JokerObjectSaveData data = {
            .id = (u32)UNDEFINED,
            .name_hash = 0,
            .persistent_state = (u32)UNDEFINED
        };
        game.jokers_data[i] = data;
    }

    write_sram(GAME_ADDRESS, (const u8*)&game, sizeof(game));
    set_save_header(SAVE_SECTION_FLAG_GAME);
}

void load_game(void)
{
    SaveHeader header;

    if (!get_save_header(&header) || !(header.valid_sections & SAVE_SECTION_FLAG_GAME))
        return;

    SaveGame game = SaveGame_default;
    read_sram(GAME_ADDRESS, (u8*)&game, sizeof(game));

    g_game_vars.timer = game.timer;
    rng_restore(game.rng_info);
    g_game_vars.round = game.round;
    g_game_vars.ante = game.ante;
    g_game_vars.money = game.money;

    // Restore owned Jokers safely, validating IDs and name hashes against the linked registry
    for (int i = 0; i < MAX_JOKERS_HELD_SIZE; i++)
    {
        const JokerObjectSaveData* saved = &game.jokers_data[i];
        if (saved->id == (u32)UNDEFINED)
        {
            continue;
        }

        int resolved_id = joker_resolve_saved_id(saved->id, saved->name_hash);
        if (resolved_id == UNDEFINED)
        {
            continue;
        }

        Joker* joker = joker_new((u8)resolved_id);
        if (joker == NULL)
        {
            continue;
        }

        joker->persistent_state = (s32)saved->persistent_state;

        JokerObject* joker_object = joker_object_new(joker);
        if (joker_object == NULL)
        {
            joker_destroy(&joker);
            continue;
        }

        joker_set_rollable(resolved_id, false);
        joker_object->is_owned = true;
        joker_object_add_to_owned((Item*)joker_object);
    }
}
