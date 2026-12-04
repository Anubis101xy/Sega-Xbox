/* Options for one game, kept in D:\configs\ (one small file per game).
 * Every field has an "automatic" value. */
#pragma once
#include "library.h"

typedef struct {
    int region;            /* 0 automatic, 1 USA, 2 Europe, 3 Japan */
    int pad;               /* 0 automatic, 1 3-button, 2 6-button */
    int no_sprite_limit;   /* 0 like the console, 1 less flicker */
} game_cfg_t;

void gamecfg_defaults(game_cfg_t *c);
/* Loads the game's options; automatic ones if it has none. */
void gamecfg_load(const game_t *g, game_cfg_t *c);
/* Saves them (or removes the file if everything is automatic). */
void gamecfg_save(const game_t *g, const game_cfg_t *c);
bool gamecfg_is_auto(const game_cfg_t *c);
