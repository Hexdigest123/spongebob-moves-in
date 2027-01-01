#ifndef TEST_TOY_CAST_STREET_H
#define TEST_TOY_CAST_STREET_H

#include "ui/toy_dialogue.h"

void cast_open(Art *art, const char *pictures, const char *clip);
void cast_close(void);
void cast_start(Viewport view, RenderTexture2D target, bool fast);
ToyPortraits cast_page(const Game *game, const ToyQuests *q);
void cast_draw(void);
void cast_compare(const Game *game, const ToyQuests *q);
void cast_orders(ToyQuests *q, ToyWorld *world);
void cast_finish(void);

#endif
