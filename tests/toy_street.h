#ifndef TEST_TOY_STREET_H
#define TEST_TOY_STREET_H

// HEX-791: disposable residential block for successive building reviews.
#include "holiday_street.h"
#include "render/boardwalk.h"
#include "render/elf_worker.h"
#include "render/fran.h"

#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); exit(1); } } while (0)

enum { BLOCK = -31, APARTMENTS = 1 };

static inline Vector2 block_position(float across, float down)
{
    // Projected pixels from the middle of the apartment lot at 100%.
    return (Vector2){BLOCK+.5f+down/32+across/64,BLOCK+.5f+down/32-across/64};
}

static inline void toy_block(Game *g)
{
    game_init(g);
    g->mode = STORY;
    g->bubbles = false;
    g->walk_seed = 1357;
    day_init(&g->day);
    g->day.sectors = 0xffff;
    g->day.kitchen.coins = 4000000;
    g->city = city_import(&g->day,11);
    CHECK(g->city && city_attach(g->city,&g->day));
    for (int x = -1; x >= -7; --x) {
        for (int y = 0; y >= -7; --y) {
            CityQuote q;
            CHECK(city_quote(g->city,(Cell){x,y},&q) && city_purchase(g->city,q));
        }
    }
    CHECK(g->day.signed_layout && day_town(&g->day,&g->town));
    for (int x = -30; x <= 30; ++x) {
        for (int y = -30; y <= 30; ++y) {
            Cell c = {BLOCK+x,BLOCK+y};
            int along = abs(x-y), depth = x+y;
            bool road = (depth >= 4 && depth <= 8 && along < 36) ||
                        (depth == 3 && (x == 1 || x == 2)) ||
                        (depth >= -22 && depth <= 4 && (x == -11 || y == -11)) ||
                        (depth >= 8 && depth <= 16 && (x == 8 || y == 8));
            if (!road && (along > 22 || depth < -10 || depth > 18)) continue;
            if (city_obstacle(g->city,c)) CHECK(city_clear(g->city,c,0));
            if (road) CHECK(city_pave(g->city,c,true));
        }
    }
    g->day.outer_cleared = true;
    story_neighbors(g);
    g->gary.visible = false;
    // Borrow the opening Cone House's address for City routing in memory only.
    CHECK(g->town.objects[APARTMENTS].kind == CONE_HOME);
    Object a = {ELF_APARTMENTS,BLOCK,BLOCK};
    CHECK(city_check_story(g->city,&g->town,a,-1,0) == PLACE_OK);
    g->town.objects[APARTMENTS] = a;
    CHECK(city_sync_story(g->city,&g->town));
    g->camera = (TownCamera){project(BLOCK+.5f,BLOCK+.5f),ZOOM_MAX};
    g->camera.center.y -= 16;
    g->sky_ticks = DAY;
}

static inline int street_piece(Game *g, int kind, int x, int y, int facing)
{
    Object o = {kind,BLOCK+x,BLOCK+y};
    PlaceResult result = city_check_story(g->city,&g->town,o,-1,facing);
    if (result != PLACE_OK) fprintf(stderr,"%s at (%d,%d): %d\n",catalog[kind].name,x,y,result);
    CHECK(result == PLACE_OK && g->town.count < MAX_OBJECTS);
    int i = g->town.count++;
    g->town.objects[i] = o;
    g->town.flipped[i] = facing;
    if (kind == STREET_LIGHT || kind == SUNSET_LIGHT) g->town.light_mode[i] = 1;
    return i;
}

enum { APARTMENT_STREET, FACTORY_STREET, CAFE_STREET, DOCK_STREET };

static inline void toy_neighborhood(Game *g, int stage)
{
    // The last field says when to retire scenery: 1 for the factory
    // forecourt, 2 for the café, 3 for the dock. Keep the earlier shots intact.
    static const int pieces[][5] = {
        {PINEAPPLE,-5,3}, {MAILBOX,-4,5}, {HOLIDAY_TREE,-3,1}, {GIFT_STACK_2,-4,-1},
        {STREET_LIGHT,-1,2}, {WINTER_PLANT_2,-2,0}, {WINTER_PLANT_5,-2,1},
        {MOAI,3,-4,1}, {MAILBOX,5,-3,1}, {ROCK_HOME,0,-5,1},
        {SUNSET_LIGHT,2,-1,1}, {HOLIDAY_TREE,2,-2}, {LAWN_REINDEER,10,-7,1,2},
        {WINTER_PLANT_5,3,-1}, {GARLAND_POLE,6,-3},
        {GIFT_STACK_3,6,-6,0,2}, {HOLIDAY_TREE,5,-5},
        {SNOW_GLOBE,-3,-6}, {REEF,-6,0}, {SEA_BULB,-5,2},
        {CANDY_ARCH,10,0,0,2}, {HOLIDAY_TREE,9,2,0,2},
        {WINTER_PLANT_5,6,3,0,DOCK_STREET}, {SUNSET_LIGHT,9,1,0,2}, {WINTER_PLANT_2,5,4,0,DOCK_STREET},
        {WINTER_PLANT_5,4,7}, {GIFT_STACK_3,1,9}, {HOLIDAY_TREE,3,7,0,1}, {SHELL,3,6},
        {STREET_LIGHT,0,9,1,1}, {SEA_GRASS,0,10},
        {GIFT_STACK_2,5,5}, {CORAL,4,9}, {SEAWEED,7,7}, {SNOW_SNORKELER,9,4},
        {CIVILIAN_PIER,-7,5,0,1}, {CIVILIAN_HOME,-7,8,0,1},
        {HOLIDAY_TREE,-7,10,0,1}, {GARLAND_POLE,-5,8,1,1}, {STREET_LIGHT,-8,10,1,1},
        {CIVILIAN_BEND,4,-7,1}, {CIVILIAN_TERRACE,9,-9,1,2},
        {HOLIDAY_TREE,9,-6,0,2}, {STREET_LIGHT,11,-8,0,2}, {CUP_FLOWER,8,-5,0,2},
        {CIVILIAN_PIER,12,0,3,2}, {CIVILIAN_BEND,0,12,2,1},
        {CIVILIAN_TERRACE,-2,14,2,1}, {GARLAND_POLE,-3,13,0,1}, {LANTERN,12,-2,0,2},
        {NUTCRACKER_1,13,-4,0,2}, {SUNSET_LIGHT,14,-4,0,2}, {GIFT_STACK_3,14,-2},
        {SEA_GRASS,13,-2}, {OLIVE_CORAL,-1,10,0,1}, {PINK_CORAL,-3,12,0,1},
        {CIVILIAN_HOME,-9,-1}, {CIVILIAN_BEND,-9,3,0,1}, {SHELL,-7,0},
        {CIVILIAN_TERRACE,-1,-9,1}, {FAN_CORAL,-7,-3},
        {SUNSET_LIGHT,-6,-2}, {HOLIDAY_TREE,-5,-2},
        {GARLAND_POLE,-4,2}, {BENCH,10,5}, {SUNSET_LIGHT,12,4}
    };
    for (size_t i = 0; i < sizeof pieces/sizeof *pieces; ++i) {
        if (pieces[i][4] && stage >= pieces[i][4]) continue;
        street_piece(g,pieces[i][0],pieces[i][1],pieces[i][2],pieces[i][3]);
    }
    // Let winter choose the attendant's post from the actual occupied cells.
    int index = street_piece(g,BOTTLE_SHOOTER,-1,3,0);
    Object shooter = g->town.objects[index];
    g->local_date = 20261224;
    g->day.season = (Season){.id=SEASON_WINTER,.opened=20261201,.placed=1,.x=shooter.x,.y=shooter.y};
    season_opened(g);
    for (int j = 0; j < SIM_HZ; ++j) winter_step(&g->winter);
    CHECK(g->winter.visitor && stan_ready(&g->winter) && !g->winter.faint && g->winter.snow);
    CHECK(g->winter.position.x == shooter.x-1.1f && g->winter.position.y == shooter.y+.6f);
    CHECK(city_validate_layout(g->city,&g->town));
}

static inline void toy_street(Game *g)
{
    toy_neighborhood(g,APARTMENT_STREET);
}

static inline void passer(const Art *art, ElfWorkers *crew, ElfSlot slot, Vector2 feet, bool left, ElfClip clip, float frame)
{
    ElfWorker *w = &crew->actor[slot];
    w->position = feet;
    w->visible = true;
    w->left = left;
    w->mood = ELF_NORMAL;
    elf_worker_pose(crew,art,slot,clip,frame);
}

static inline void toy_visitors(const Art *art, Fran *a, ElfWorkers *crew, float t)
{
    // Fran comes down the steps. Two workers meet near Stan as a third crosses the road.
    passer(art,crew,ELF_3046,block_position(-279+fminf(t,37),76),false,t < 37 ? ELF_WALK : ELF_IDLE,t+9);
    passer(art,crew,ELF_3047,block_position(-121-fminf(t,61),104),true,t < 61 ? ELF_WALK : ELF_CHEER,t-61);
    passer(art,crew,ELF_3048,block_position(57-t*.9f,107-39*ease(t,86,149)),true,ELF_WALK,t+11);
    passer(art,crew,ELF_3050,block_position(232-fminf(t,75),107),true,t < 75 ? ELF_WALK : ELF_IDLE,t+8);
    float stop = fminf(t,54);
    a->position = block_position(38+stop,34+stop*.75f);
    a->left = false;
    fran_pose(a,art,FRAN_NORMAL,t < 54 ? FRAN_WALK : FRAN_CHEER,t-54,1);
}

static inline Image street_capture(Game *g, Art *art, Viewport view)
{
    pose_actors(g,art);
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    draw_landscape(g,art);
    draw_boardwalk(g,boardwalk_state(g),art);
    draw_scenery(g,art);
    draw_town(g,art);
    EndMode2D();
    Image img = LoadImageFromScreen();
    EndDrawing();
    CHECK(img.data && img.width == view.width && img.height == view.height);
    CHECK(img.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return img;
}

static inline Image street_picture(Game *g, Art *art)
{
    return street_capture(g,art,(Viewport){0,0,1,VIEW_W,VIEW_H});
}

#endif
