/**
 * @file mods_menu.h
 *
 * @brief In-game Mods window for toggling linked modpacks and managing the 256-Joker active bank.
 */
#ifndef GAME_MODS_MENU_H
#define GAME_MODS_MENU_H

/**
 * @brief Load and render the Mods window background.
 */
void mods_menu_change_background(void);

/**
 * @brief Mods menu state initialization.
 */
void mods_menu_on_init(void);

/**
 * @brief Mods menu state per-frame update.
 */
void mods_menu_on_update(void);

/**
 * @brief Mods menu state cleanup.
 */
void mods_menu_on_exit(void);

#endif // GAME_MODS_MENU_H
