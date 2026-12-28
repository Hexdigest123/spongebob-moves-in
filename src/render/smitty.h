#ifndef TOWN_SMITTY_H
#define TOWN_SMITTY_H

#include "game.h"

bool smitty_init(Art *art, Image skin);
void smitty_free(Cast *cast);
bool smitty_open(Game *g, int index);
void smitty_edit(Game *g, const Town *next);
void pose_smitty(const Game *g, const Art *art);
SmittyPose *smitty_pose(const Game *g, const Art *art, Object o);
const Image *smitty_mask(const Game *g, const Art *art, Object o);

#endif
