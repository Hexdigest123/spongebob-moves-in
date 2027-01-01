#ifndef TOWN_UI_GAMES_H
#define TOWN_UI_GAMES_H

#include "ui/season.h"

bool games_menu_ready(const FirstDay *d);
void games_cards(const Ui *ui, Rectangle left, Rectangle right);
void games_enter(Game *g);
void games_menu(Ui *ui);
void games_option(Game *g, int value);
int games_page(const Game *g, int direction);

#endif
