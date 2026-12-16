#include "editor.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#c); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void press(int x, int y, ActionType type)
{
    game.pointer = (Vector2){x,y};
    Action action = menus(&game,&art,false);
    CHECK(action.type == type);
    editor_action(&game,action);
}

static void place(int kind, int x, int y)
{
    CHECK(game.tool == PLACE && game.preview.kind == kind);
    game.preview = (Object){kind,x,y};
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.tool == BROWSE && game.dirty);
    game.dirty = false;
}

static void place_on_sand(int kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (day_check(&game.day,&game.town,(Object){kind,x,y},-1) == PLACE_OK) {
                place(kind,x,y);
                return;
            }
    CHECK(false);
}

static void story_decor(void)
{
    FirstDay *d = &game.day;
    d->kitchen.coins = 2000;
    for (int lot = WISHING_LOT; lot <= JUKEBOX_LOT; ++lot) {
        bool beach = lot >= TOWER_LOT;
        int slot = lot-(beach ? TOWER_LOT : WISHING_LOT);
        int x = slot < 3 || beach ? 299+341*(slot%3) : 259+254*(slot-3);
        int y = slot < 3 ? 290 : 510;
        int kind = WISHING_WELL+(lot-WISHING_LOT);
        int before = d->kitchen.coins;
        editor_action(&game,(Action){ACT_BUILD,0});
        press(1000,147,ACT_BUILD_PAGE);
        press(beach ? 890 : 640,650,ACT_BUILD_PAGE);
        press(x,y,ACT_LOT);
        place_on_sand(kind);
        int index = day_lot_index(d,lot);
        CHECK(index >= 0 && game.town.objects[index].kind == kind);
        CHECK(d->kitchen.coins == before-lot_prices[lot]);
        story_click(&game,index);
        CHECK(game.panel == DECOR_PANEL && game.decor_index == index);
        press(800,510,ACT_MOVE);
        place_on_sand(kind);
        CHECK(d->kitchen.coins == before-lot_prices[lot] && day_valid(d));
    }
    editor_action(&game,(Action){ACT_BUILD,0});
    press(1000,147,ACT_BUILD_PAGE);
    press(890,650,ACT_BUILD_PAGE);
    press(980,510,ACT_MOVE);
    CHECK(game.preview.kind == JUKEBOX);
}

static void sandbox_decor(void)
{
    game_init(&game);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(830,158,ACT_TAB);
    for (int kind = WISHING_WELL; kind <= JUKEBOX; ++kind) {
        bool beach = kind >= LIFEGUARD_TOWER;
        int slot = kind-(beach ? LIFEGUARD_TOWER : WISHING_WELL);
        if (!slot) press(beach ? 890 : 640,660,ACT_TAB);
        int x = 277+242*(slot%4);
        if (slot >= 4) x += beach ? 242 : 121;
        press(x,slot < 4 ? 300 : 520,ACT_PICK);
        place(kind,2*(kind-WISHING_WELL),0);
        editor_action(&game,(Action){ACT_BUILD,0});
    }
    press(390,660,ACT_TAB);
    press(277,300,ACT_PICK);
    CHECK(game.preview.kind == GARDEN);
}

int main(void)
{
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t));
    for (int lot = WISHING_LOT; lot <= JUKEBOX_LOT; ++lot)
        CHECK(!day_unlocked(d,lot));
    CHECK(!day_build(d,t,(Object){LANTERN,16,14}));
    CHECK(day_build(d,t,(Object){PINEAPPLE,13,23}));
    story_neighbors(&game);
    int start = d->kitchen.coins;
    for (int i = 0; i < 2; ++i) {
        editor_action(&game,(Action){ACT_BUILD,0});
        press(1110,150,ACT_BUILD_PAGE);
        press(300,290,ACT_LOT);
        if (i) editor_action(&game,(Action){ACT_FLIP,0});
        place(LANTERN,16,14+i);
        story_click(&game,t->count-1);
        press(i ? 935 : 770,292,ACT_LIGHT_MODE);
        if (i) press(775,452,ACT_LIGHT_MODE);
        press(874,565,ACT_CLOSE);
    }
    CHECK(day_lights(d) == 2 && d->kitchen.coins == start-2*light_prices[light_type(LANTERN)]);
    CHECK(d->light_modes[0] == 2 && d->light_modes[1] == 10);
    // Inserting an earlier lot changes both town indices. The mode still
    // belongs to the individual fixture, even across a move and refund.
    editor_action(&game,(Action){ACT_BUILD,0});
    press(1000,147,ACT_BUILD_PAGE);
    press(435,300,ACT_LOT);
    place(WANTED_POSTER,20,18);
    story_click(&game,day_lot_index(d,POSTER_LOT));
    press(799,412,ACT_POSTER_FLIP);
    CHECK(game.poster_flipped);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(t->light_mode[t->count-2] == 2 && t->light_mode[t->count-1] == 10);
    CHECK(!t->flipped[t->count-2] && t->flipped[t->count-1]);
    story_click(&game,t->count-1);
    press(685,569,ACT_MOVE);
    place(LANTERN,17,14);
    CHECK(t->light_mode[t->count-1] == 10);
    int old = t->count;
    story_click(&game,old-2);
    press(443,566,ACT_REMOVE_LIGHT);
    CHECK(t->count == old-1 && t->objects[t->count-1].x == 17);
    CHECK(t->light_mode[t->count-1] == 10 && d->light_modes[0] == 10);
    CHECK(t->flipped[t->count-1] && d->light_flips == 1);
    CHECK(d->kitchen.coins == start-light_prices[light_type(LANTERN)]-lot_prices[POSTER_LOT]);
    CHECK(day_valid(d));
    story_decor();
    game_init(&game);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(1018,158,ACT_TAB);
    press(765,520,ACT_PICK);
    editor_action(&game,(Action){ACT_FLIP,0});
    place(TWIN_LIGHT,0,0);
    press(624,551,ACT_LIGHT_PANEL);
    press(852,290,ACT_LIGHT_MODE);
    press(628,565,ACT_CLOSE);
    CHECK(t->light_mode[t->count-1] == 3);
    editor_action(&game,(Action){ACT_UNDO,0});
    CHECK(t->objects[t->count-1].kind == TWIN_LIGHT && !t->light_mode[t->count-1]);
    CHECK(t->flipped[t->count-1]);
    int count = t->count;
    editor_action(&game,(Action){ACT_UNDO,0});
    CHECK(t->count == count-1);
    sandbox_decor();
    return 0;
}
