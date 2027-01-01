#ifndef TOWN_UI_TOY_DIALOGUE_H
#define TOWN_UI_TOY_DIALOGUE_H

#include "game.h"
#include "toy_lines.h"

// HEX-791, trial only. Borrow textures from the host; NULL uses just Art.
// TOY_FRAN_DIALOGUE and TOY_ELF_ANGRY take the raw portrait render targets'
// textures. Other entries are ordinary portraits. Both Santas use TOY_SANTA.
typedef struct { Texture2D pose[TOY_ROLES]; } ToyPortraits;
typedef struct { Texture2D image; float aspect; const char *placeholder; } ToyPortrait;
ToyPortrait toy_portrait(const Game *game, const Art *art, const ToyPortraits *guest, ToyRole role);

// Keep only transient input here. The controller owns the unread row and clock.
typedef struct { int row; ActionType held; ToyPress ticket; } ToyReader;
typedef struct { bool press, release; int key; } ToyReadInput;

// Call on a free map or while reading. Supply viewport_pointer in game->pointer,
// left-button edges and a pressed key (no repeat). True consumes the whole frame,
// including dismissal. Never pass the resulting panel hits to the ordinary talk UI.
bool toy_reader_update(ToyReader *reader, ToyQuests *q, const ToyWorld *w,
                       Game *game, const Art *art, ToyReadInput input);
// Window close, load, focus loss or another layer taking over. No acknowledgement.
void toy_reader_close(ToyReader *reader, ToyQuests *q, Game *game);
Action toy_dialogue_panel(const ToyQuests *q, const Game *game, const Art *art,
                          const ToyPortraits *guest, bool draw);
// Separate non-interactive instructions for the objective view, including the bush.
void toy_objective(const ToyQuests *q, const Game *game, const Art *art);

#endif
