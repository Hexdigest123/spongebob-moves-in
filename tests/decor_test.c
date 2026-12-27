#include "editor.h"
#include "core/halloween.h"
#include "core/quests.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static void reload_shelf(void)
{
    const char *path = "decor-test.town";
    FirstDay before = game.day;
    CHECK(day_save(&before,path));
    FILE *f = fopen(path,"rb");
    char magic[4];
    CHECK(f && fread(magic,1,4,f) == 4 && !memcmp(magic,"BBE5",4) && !fclose(f));
    game_init(&game);
    game.mode = STORY;
    CHECK(day_load(&game.day,path) && !remove(path));
    CHECK(game.day.stored_decor == before.stored_decor);
    CHECK(game.day.lot_flips == before.lot_flips && game.day.lot_backs == before.lot_backs);
    CHECK(game.day.kitchen.coins == before.kitchen.coins && game.day.quests == before.quests);
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
}

static void storage(void)
{
    FirstDay *d = &game.day;
    Town *t = &game.town;
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(!day_store_decor(d,t,PINEAPPLE_LOT) && !day_store_decor(d,t,LIGHT_OFFER));
    CHECK(!day_store_decor(d,t,-1) && !day_store_decor(d,t,LOT_COUNT));
    CHECK(day_quest_claim(d,QUEST_STEPS,NULL)); // Hang a Wanted Poster.
    int well = day_lot_index(d,WISHING_LOT);
    Cell old = d->lots[WISHING_LOT];
    CHECK(day_move_facing(d,t,well,old,3));
    int count = t->count, coins = d->kitchen.coins, xp = d->kitchen.xp;
    story_click(&game,well);
    press(890,486,ACT_STORE_DECOR);
    CHECK(day_stored(d,WISHING_LOT) && !day_placed(d,WISHING_LOT) && !day_unlocked(d,WISHING_LOT));
    CHECK(t->count == count-1 && t->light_mode[t->count-1] == 10 && game.panel == NO_PANEL);
    CHECK(!day_build(d,t,(Object){WISHING_WELL,old.x,old.y}));
    CHECK(!day_store_decor(d,t,WISHING_LOT));
    editor_action(&game,(Action){ACT_BUILD,0});
    press(1000,147,ACT_BUILD_PAGE);
    press(535,357,ACT_STORE_DECOR);
    CHECK(day_stored(d,POSTER_LOT) && quest_progress(d,QUEST_STEPS) == 1);
    CHECK(!day_quest_claim(d,QUEST_STEPS,NULL) && d->kitchen.coins == coins && d->kitchen.xp == xp);
    CHECK(day_valid(d) && day_storage_count(d) == 2);
    press(1010,650,ACT_BUILD_PAGE);
    CHECK(game.build_page == STORAGE_PAGE);
    d->kitchen.coins = 0;
    press(805,314,ACT_RESTORE_DECOR);
    CHECK(game.restore_lot == WISHING_LOT && game.preview_flipped == 3);
    editor_action(&game,(Action){ACT_TURN_BACK,0});
    CHECK(game.preview_flipped == 2);
    game.preview = (Object){WISHING_WELL,d->opening[0].x,d->opening[0].y};
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.tool == PLACE && day_stored(d,WISHING_LOT));
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == BUILD_PANEL && !game.restore_lot && day_lot_facing(d,WISHING_LOT) == 3);
    press(805,314,ACT_RESTORE_DECOR);
    reload_shelf(); // Even quitting in the middle of a preview leaves it stored.
    CHECK(game.tool == BROWSE && day_storage_count(d) == 2);
    editor_action(&game,(Action){ACT_BUILD,0});
    editor_action(&game,(Action){ACT_BUILD_PAGE,4});
    press(299,290,ACT_RESTORE_DECOR);
    CHECK(game.preview_flipped == 3);
    place(WISHING_WELL,old.x,old.y);
    CHECK(!day_stored(d,WISHING_LOT) && t->flipped[day_lot_index(d,WISHING_LOT)] == 3);
    CHECK(!d->kitchen.coins && d->kitchen.xp == xp && t->light_mode[t->count-1] == 10);
    CHECK(!day_restore_decor(d,t,(Object){WISHING_WELL,21,21},0));
    FirstDay bad = *d;
    bad.stored_decor |= 1u << WISHING_LOT; // Placed and stored simultaneously.
    CHECK(!day_valid(&bad));
    bad = *d;
    bad.stored_decor |= 1u << CINEMA_LOT;
    CHECK(!day_valid(&bad));
    bad = *d;
    bad.lot_backs |= UINT64_C(1) << POSTER_LOT;
    CHECK(!day_valid(&bad));

    // Cover every spare cell with roads. The last shelf item must survive
    // failed placements, including a save after the last open tile is gone.
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (day_check(d,t,(Object){WANTED_POSTER,x,y},-1) == PLACE_OK)
                CHECK(day_road(d,t,(Cell){x,y},true));
    reload_shelf();
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            CHECK(!day_restore_decor(d,t,(Object){WANTED_POSTER,x,y},0));
    CHECK(day_stored(d,POSTER_LOT) && day_road(d,t,(Cell){20,18},false));
    CHECK(day_restore_decor(d,t,(Object){WANTED_POSTER,20,18},1));
    CHECK(!d->stored_decor && !d->kitchen.coins && day_valid(d));
}

static void sandbox_decor(void)
{
    game_init(&game);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(720,158,ACT_TAB);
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

// Every card of the winter page. The menu opens again on the sheet it was left on.
static void sandbox_seasons(void)
{
    const SeasonPage winter = season_pages[0];
    CHECK(winter.count == 14 && season_sheets(0) == 2);
    game_init(&game);
    game.town = (Town){0};
    editor_action(&game,(Action){ACT_BUILD,0});
    press(1040,158,ACT_TAB);
    press(1040,158,ACT_BLOCK);
    press(225,660,ACT_BLOCK); // No sheet before the first.
    for (int i = 0; i < winter.count; ++i) {
        if (i == 8) press(1055,660,ACT_SEASON_SHEET);
        int slot = i%8, x = 277+242*(slot%4);
        if (i >= 12) x += 242; // Two cards in the middle of the last row.
        press(x,slot < 4 ? 300 : 520,ACT_PICK);
        if (i & 1) editor_action(&game,(Action){ACT_FLIP,0});
        place(winter.kinds[i],2*i,0);
        CHECK(game.town.count == i+1 && game.town.flipped[i] == (i & 1));
        editor_action(&game,(Action){ACT_BUILD,0});
    }
    press(277,520,ACT_BLOCK);
    const SeasonPage october = season_pages[1];
    CHECK(october.count == 24 && season_sheets(1) == 3);
    for (int i = 0; i < october.count; ++i) {
        if (!(i%8)) press(1055,660,ACT_SEASON_SHEET);
        int x = 277+242*(i%4);
        press(x,i%8 < 4 ? 300 : 520,ACT_PICK);
        if (i & 1) editor_action(&game,(Action){ACT_FLIP,0});
        place(october.kinds[i],4*(i%8),5+4*(i/8));
        CHECK(game.town.count == winter.count+i+1 && game.town.flipped[winter.count+i] == (i & 1));
        editor_action(&game,(Action){ACT_BUILD,0});
    }
    press(1055,660,ACT_BLOCK);
    for (int i = 0; i < season_sheets(1); ++i) press(225,660,ACT_SEASON_SHEET);
    press(225,660,ACT_SEASON_SHEET);
    CHECK(!game.season_sheet);
    editor_action(&game,(Action){ACT_SEASON_SHEET,season_first(season_count)});
    editor_action(&game,(Action){ACT_SEASON_SHEET,-1});
    CHECK(!game.season_sheet);
    editor_action(&game,(Action){ACT_PICK,BOTTLE_SHOOTER}); // It belongs to the event.
    CHECK(game.tool == BROWSE && game.panel == BUILD_PANEL);
}

static void rib_eye_turns(void)
{
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    d->sectors = 0xffff;
    CHECK(day_town(d,t) && day_build(d,t,(Object){PINEAPPLE,13,23}));
    CHECK(season_date(d,20261001) == SEASON_STARTED);
    season_told(d);
    CHECK(season_task_start(d,H_SUMMON) && season_run(d,120*SIM_HZ));
    CHECK(season_task_claim(d,SPONGEBOB,NULL));
    season_told(d);
    CHECK(season_place(d,t,(Object){RIB_EYE,0,0}));
    story_neighbors(&game);
    int index = season_index(d,t);
    CHECK(index >= 0);
    game.hovered = index;
    game.panel = NO_PANEL;
    editor_action(&game,(Action){ACT_FLIP,0});
    editor_action(&game,(Action){ACT_TURN_BACK,0});
    CHECK(game.tool == BROWSE && !game.dirty && !t->flipped[index]);
    editor_action(&game,(Action){ACT_MOVE,index});
    CHECK(game.tool == PLACE && game.moving == index);
    game.pinned = true;
    game.preview = (Object){RIB_EYE,3,0};
    editor_action(&game,(Action){ACT_FLIP,0});
    CHECK(!game.preview_flipped);
    for (int f = 1; f < 4; ++f) {
        game.preview_flipped = f; // A stale confirmation must fail too.
        CHECK(preview_result(&game) == PLACE_INVALID);
        editor_action(&game,(Action){ACT_CONFIRM,0});
        CHECK(!game.dirty && game.tool == PLACE && !d->season.x && !t->flipped[index]);
    }
    game.preview_flipped = 0;
    place(RIB_EYE,3,0);
    CHECK(d->season.x == 3 && !t->flipped[index]);

    game_init(&game);
    game.town = (Town){0};
    for (int f = 0; f < 4; ++f) {
        editor_action(&game,(Action){ACT_BUILD,0});
        editor_action(&game,(Action){ACT_PICK,RIB_EYE});
        for (int i = 0; i < f; ++i) editor_action(&game,(Action){ACT_FLIP,0});
        place(RIB_EYE,4*f,0);
        CHECK(t->flipped[f] == f);
    }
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
    storage();
    game_init(&game);
    editor_action(&game,(Action){ACT_BUILD,0});
    press(880,158,ACT_TAB);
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
    sandbox_seasons();
    rib_eye_turns();
    return 0;
}
