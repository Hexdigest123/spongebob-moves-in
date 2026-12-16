#include "editor.h"
#include "ui/widgets.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay open_fields(void)
{
    FirstDay d;
    day_init(&d);
    d.lots[PINEAPPLE_LOT] = (Cell){13,21};
    d.harvests = 3;
    d.lots[DAVE_LOT] = (Cell){20,21};
    d.wishes[DAVE].served = 1;
    d.lots[BAKERY_LOT] = (Cell){20,9};
    d.sectors |= 1 << 1;
    CHECK(day_clear(&d,(Cell){10,2},0));
    d.lots[PATRICK_LOT] = (Cell){10,4};
    d.lots[SQUIDWARD_LOT] = (Cell){13,4};
    d.kitchen.coins = NET_PRICE + lot_prices[FIELDS_LOT];
    Town town;
    CHECK(day_town(&d,&town));
    CHECK(day_build(&d,&town,(Object){NET_STORE,10,9}));
    CHECK(!day_unlocked(&d,FIELDS_LOT) && !day_fields_start(&d,PATRICK,true));
    CHECK(day_fish_start(&d,SPONGEBOB,false));
    CHECK(day_step(&d,FISH_TICKS));
    CHECK(!d.fishing_done && !day_unlocked(&d,FIELDS_LOT));
    CHECK(day_fish_claim(&d,SPONGEBOB,NULL));
    CHECK(d.fishing_done == 1 && day_unlocked(&d,FIELDS_LOT));
    CHECK(!day_fields_start(&d,PATRICK,false));
    CHECK(day_build(&d,&town,(Object){FIELDS_SIGN,16,5}));
    CHECK(!d.kitchen.coins && day_valid(&d));
    return d;
}

static void separate_trips(FirstDay d)
{
    int xp = d.kitchen.xp;
    d.fishing_seed = 194; // consecutive rare catch and rare escape
    CHECK(day_fields_start(&d,SPONGEBOB,false));
    CHECK(d.trips[0].fields && d.trips[0].ticks == 180*SIM_HZ && d.trips[0].caught);
    CHECK(day_away(&d,SPONGEBOB) && !day_work_start(&d,SPONGEBOB));
    CHECK(!day_fish_start(&d,PATRICK,true) && day_fish_start(&d,PATRICK,false));
    CHECK(!d.trips[1].fields && !day_away(&d,PATRICK) && day_valid(&d));
    CHECK(day_step(&d,FISH_TICKS) && d.trips[0].ticks == 60*SIM_HZ);
    CHECK(day_fish_yield(&d.trips[1]) == 1 && day_fish_claim(&d,PATRICK,NULL));
    CHECK(d.kitchen.xp == xp+2);
    CHECK(!day_fish_claim(&d,SPONGEBOB,NULL) && d.fishing_done == 2);
    CHECK(day_fields_start(&d,PATRICK,false));
    CHECK(day_away(&d,SPONGEBOB) && day_away(&d,PATRICK));
    CHECK(day_step(&d,60*SIM_HZ) && !day_away(&d,SPONGEBOB) && day_away(&d,PATRICK));
    CHECK(day_fish_yield(&d.trips[0]) == 5 && day_fish_claim(&d,SPONGEBOB,NULL));
    CHECK(d.kitchen.xp == xp+4);
    CHECK(d.trips[1].ticks == FISH_TICKS && day_valid(&d));
}

static void together(FirstDay d, int seed, int expected)
{
    d.fishing_seed = seed;
    CHECK(day_fields_start(&d,PATRICK,true));
    CHECK(day_trip(&d,SPONGEBOB) == 1 && day_trip(&d,PATRICK) == 1);
    CHECK(!fishing_step(&d,FIELDS_TICKS-1) && day_away(&d,SPONGEBOB));
    CHECK(fishing_step(&d,1) && !day_away(&d,PATRICK));
    CHECK(d.trips[1].color != JELLY_PINK && day_fish_yield(&d.trips[1]) == expected);
    int xp = d.kitchen.xp;
    d.jelly = INT_MAX-expected+1;
    CHECK(!day_fish_claim(&d,SPONGEBOB,NULL) && d.fishing_done == 1);
    --d.jelly;
    d.fishing_done = INT_MAX;
    Payout paid;
    CHECK(day_fish_claim(&d,SPONGEBOB,&paid) && paid.jelly == expected);
    CHECK(d.jelly == INT_MAX && d.fishing_done == INT_MAX && day_valid(&d));
    CHECK(!day_fish_claim(&d,PATRICK,NULL) && paid.xp == 4 && d.kitchen.xp == xp+4);
}

static void conflicts(FirstDay d)
{
    int seed = d.fishing_seed;
    CHECK(!day_fields_start(&d,KRABS,true));
    CHECK(day_work_start(&d,SPONGEBOB));
    CHECK(!day_fields_start(&d,PATRICK,true) && !day_fish_start(&d,SPONGEBOB,false));
    CHECK(day_work_enter(&d,SPONGEBOB));
    CHECK(!day_fields_start(&d,SPONGEBOB,false) && d.fishing_seed == seed);
    CHECK(day_fields_start(&d,PATRICK,false) && fishing_valid(&d));
    FirstDay bad = d;
    bad.trips[1].members |= 1<<SPONGEBOB;
    CHECK(!fishing_valid(&bad));
    bad = d;
    bad.trips[0].fields = 1;
    CHECK(!fishing_valid(&bad));
    bad = d;
    bad.trips[1].fields = 2;
    CHECK(!fishing_valid(&bad));
    bad = d;
    ++bad.trips[1].ticks;
    CHECK(!fishing_valid(&bad));
    bad = d;
    bad.lots[FIELDS_LOT] = (Cell){-1,-1};
    CHECK(!fishing_valid(&bad));
    d.fishing_done = -1;
    CHECK(!fishing_valid(&d));
}

static Game game;
static Art art;

static void setup(FirstDay d)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
    game.day = d;
    game.day.kitchen.coins = 500 + lot_prices[LAGOON_LOT];
    CHECK(day_town(&game.day,&game.town));
    CHECK(day_build(&game.day,&game.town,(Object){GOO_SIGN,16,6}));
    story_neighbors(&game);
    game.camera.center = project(16,5.5f);
    CHECK(day_valid(&game.day));
}

static void travel(int map)
{
    int lot = map == MEADOW ? FIELDS_LOT : LAGOON_LOT;
    CHECK(game.panel == NO_PANEL);
    // Click the lettering, not the footprint. A direct story_click on the
    // known index would also pass for a sign the pointer cannot pick.
    int index = day_lot_index(&game.day,lot);
    CHECK(index >= 0);
    Rectangle box = object_box(&game,&art,game.town.objects[index],false);
    game.pointer = (Vector2){box.x+box.width*(map == MEADOW ? .72f : .5f),box.y+.4f*box.height};
    int picked = pick_object(&game,&art,game.pointer);
    CHECK(picked == index);
    story_click(&game,picked);
    CHECK(game.panel == DESTINATION_PANEL && game.destination.map == map);
    CHECK(game.destination.mode == DEST_BROWSE);
}

// Use the same hit tests as desktop input, including disabled buttons.
static bool enabled(ActionType type, int value)
{
    for (int y = 10; y < VIEW_H; y += 20)
        for (int x = 10; x < VIEW_W; x += 20) {
            game.pointer = (Vector2){x,y};
            Action hit = menus(&game,&art,false);
            if (hit.type == type && hit.value == value) return true;
        }
    return false;
}

static void click(ActionType type, int value)
{
    if (!enabled(type,value)) {
        fprintf(stderr,"Missing action %d:%d on map %d in mode %d\n",
                type,value,game.destination.map,game.destination.mode);
        exit(EXIT_FAILURE);
    }
    editor_action(&game,menus(&game,&art,false));
}

static void place(int kind, int slot, Cell cell, bool move)
{
    DestinationEditor *e = &game.destination;
    int coins = game.day.kitchen.coins;
    const SiteDef *def = &site_defs[kind];
    if (move) {
        click(ACT_SITE_SELECT,slot);
        click(ACT_MOVE,slot);
    } else {
        click(ACT_BUILD,0);
        click(ACT_PICK,kind);
    }
    CHECK(e->mode == DEST_PLACE && !e->pinned);
    Footprint size = site_size(kind,e->flipped);
    game.pointer = cell_screen(e->views[e->map],cell.x+(size.w-1)*.5f,cell.y+(size.h-1)*.5f);
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_DEST_TILE);
    editor_action(&game,hit);
    CHECK(e->pinned && e->pin.x == cell.x && e->pin.y == cell.y);
    game.dirty = false;
    click(ACT_CONFIRM,0);
    CHECK(game.dirty && e->mode == DEST_BROWSE);
    CHECK(day_site_at(&game.day,e->map,cell) == slot);
    CHECK(game.day.sites[e->map][slot].kind == kind);
    CHECK(game.day.kitchen.coins == coins-(move ? 0 : def->price));
}

static void flip_sites(FirstDay d)
{
    setup(d);
    DestinationEditor *e = &game.destination;
    travel(MEADOW);
    place(SITE_ARCH,0,(Cell){5,5},false);
    place(SITE_CORAL,1,(Cell){5,6},false);
    int coins = game.day.kitchen.coins;
    click(ACT_SITE_SELECT,0);
    game.dirty = false;
    click(ACT_FLIP,0);
    CHECK(e->mode == DEST_PLACE && e->flipped && !e->pinned && !enabled(ACT_CONFIRM,0));
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(!game.dirty && !site_flipped(&game.day,MEADOW,0));
    click(ACT_FLIP,0);
    CHECK(e->pinned && e->pin.x == 5 && e->pin.y == 5 && !e->flipped);
    click(ACT_FLIP,0);
    CHECK(!e->pinned);
    game.pointer = cell_screen(e->views[MEADOW],7,5.5f);
    editor_action(&game,menus(&game,&art,false));
    CHECK(e->pinned && e->pin.x == 7 && e->pin.y == 5);
    click(ACT_CONFIRM,0);
    CHECK(site_flipped(&game.day,MEADOW,0) && game.day.kitchen.coins == coins);
    game.pointer = cell_screen(e->views[MEADOW],7,6);
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_SITE_SELECT && hit.value == 0);
    game.pointer = cell_screen(e->views[MEADOW],8,5);
    // The rotated arch no longer covers this tile. A wild jellyfish can
    // float across it, so also check the bare ground with the grid on.
    CHECK(menus(&game,&art,false).type != ACT_SITE_SELECT);
    click(ACT_GRID,0);
    game.pointer = cell_screen(e->views[MEADOW],8,5);
    CHECK(menus(&game,&art,false).type == ACT_DEST_TILE);
    click(ACT_GRID,0);
    place(SITE_ARCH,0,(Cell){6,7},true);
    CHECK(site_flipped(&game.day,MEADOW,0) && day_site_at(&game.day,MEADOW,(Cell){6,8}) == 0);
    click(ACT_DEST_RETURN,0);

    travel(LAGOON);
    click(ACT_BUILD,0);
    click(ACT_PICK,SITE_HAMMOCK);
    click(ACT_FLIP,0);
    CHECK(e->flipped && !e->pinned);
    game.pointer = cell_screen(e->views[LAGOON],8.5f,7);
    editor_action(&game,menus(&game,&art,false));
    CHECK(e->pinned && e->pin.x == 8 && e->pin.y == 7);
    click(ACT_CONFIRM,0);
    CHECK(site_flipped(&game.day,LAGOON,0) && day_site_at(&game.day,LAGOON,(Cell){9,7}) == 0);

    Image mask = LoadImage("assets/moves-in/shared/frames/debrisdeco/MusselBeachSign.png");
    CHECK(mask.data);
    art.masks[MUSSEL_SIGN] = mask;
    art.objects[MUSSEL_SIGN] = (Texture2D){.id=1,.width=mask.width,.height=mask.height};
    place(SITE_MUSSEL,1,(Cell){6,6},false);
    coins = game.day.kitchen.coins;
    game.dirty = false;
    // The upper board projects well beyond the tile; its opposite corner is transparent.
    TownCamera view = e->views[LAGOON];
    Vector2 center = cell_screen(view,6,6);
    float z = zoom_scale(view.zoom);
    for (int facing = 0; facing < 2; ++facing) {
        float offset = (facing ? 19 : -19)*z;
        game.pointer = (Vector2){center.x-offset,center.y-67*z};
        CHECK(menus(&game,&art,false).type == ACT_DEST_TILE);
        game.pointer.x = center.x+offset;
        hit = menus(&game,&art,false);
        CHECK(hit.type == ACT_SITE_SELECT && hit.value == 1);
        if (facing) break;
        editor_action(&game,hit);
        click(ACT_FLIP,0);
        CHECK(e->mode == DEST_PLACE && e->pinned && e->flipped && e->pin.x == 6 && e->pin.y == 6);
        click(ACT_CLOSE,0);
        CHECK(e->mode == DEST_INSPECT && !game.dirty && !site_flipped(&game.day,LAGOON,1));
        click(ACT_FLIP,0);
        click(ACT_CONFIRM,0);
        CHECK(game.dirty && site_flipped(&game.day,LAGOON,1) && game.day.kitchen.coins == coins);
    }
    CHECK(day_valid(&game.day));
    UnloadImage(mask);
    art.masks[MUSSEL_SIGN] = (Image){0};
    art.objects[MUSSEL_SIGN] = (Texture2D){0};
}

static void turn_sites(FirstDay d)
{
    setup(d);
    travel(LAGOON);
    DestinationEditor *e = &game.destination;
    click(ACT_BUILD,0);
    click(ACT_PICK,SITE_TOWER);
    click(ACT_TURN_BACK,0);
    CHECK(e->flipped == 3 && !e->pinned);
    Vector2 center = cell_screen(e->views[LAGOON],6,6);
    game.pointer = center;
    editor_action(&game,menus(&game,&art,false));
    CHECK(e->pinned && e->pin.x == 6 && e->pin.y == 6);
    click(ACT_TURN_BACK,0);
    click(ACT_CONFIRM,0);
    CHECK(site_flipped(&game.day,LAGOON,0) == 2);
    int coins = game.day.kitchen.coins;

    // Asymmetric rear silhouette, taller than the default texture. Both
    // probes lie above the clickable tile and only one touches the tower.
    Image rear = GenImageColor(2,4,BLANK);
    ImageDrawPixel(&rear,0,1,WHITE);
    art.rear_masks[LIFEGUARD_TOWER] = rear;
    art.rear[LIFEGUARD_TOWER] = (Texture2D){.id=1,.width=2,.height=4};
    float z = zoom_scale(e->views[LAGOON].zoom);
    for (int facing = 2; facing <= 3; ++facing) {
        float dx = (facing == 2 ? -17 : 17)*z;
        game.pointer = (Vector2){center.x-dx,center.y-70*z};
        CHECK(menus(&game,&art,false).type == ACT_DEST_TILE);
        game.pointer.x = center.x+dx;
        Action hit = menus(&game,&art,false);
        CHECK(hit.type == ACT_SITE_SELECT && hit.value == 0);
        editor_action(&game,hit);
        game.dirty = false;
        if (facing == 3) break;
        click(ACT_FLIP,0);
        for (int n = 0; n < 4; ++n) {
            CHECK(e->flipped == (3+n)%4 && e->pinned && e->pin.x == 6 && e->pin.y == 6);
            Action repeat = menus(&game,&art,false);
            CHECK(repeat.type == ACT_FLIP);
            editor_action(&game,repeat);
        }
        CHECK(!game.dirty && site_flipped(&game.day,LAGOON,0) == 2);
        click(ACT_CONFIRM,0);
        CHECK(game.dirty && site_flipped(&game.day,LAGOON,0) == 3);
    }
    click(ACT_TURN_BACK,0);
    CHECK(e->flipped == 2 && e->pinned);
    click(ACT_CLOSE,0);
    CHECK(!game.dirty && site_flipped(&game.day,LAGOON,0) == 3);
    CHECK(game.day.kitchen.coins == coins && day_valid(&game.day));
    UnloadImage(rear);
    art.rear_masks[LIFEGUARD_TOWER] = (Image){0};
    art.rear[LIFEGUARD_TOWER] = (Texture2D){0};
}

static bool same_view(TownCamera a, TownCamera b)
{
    return a.zoom == b.zoom && a.center.x == b.center.x && a.center.y == b.center.y;
}

static void advance(int ticks)
{
    walk_step(&game,ticks);
    day_step(&game.day,ticks*(game.fast ? 20 : 1));
}

static void maps(FirstDay d)
{
    setup(d);
    FirstDay *day = &game.day;
    TownCamera town = game.camera;
    TownCamera *views = game.destination.views;
    travel(MEADOW);
    TownCamera initial = views[MEADOW];
    click(ACT_ZOOM,1);
    destination_camera(&game,(Vector2){40,-20},0,(Vector2){640,360});
    TownCamera meadow = views[MEADOW];
    CHECK(meadow.zoom > initial.zoom && meadow.center.x != initial.center.x);
    place(SITE_TRAP,0,(Cell){5,5},false);
    click(ACT_BUILD,0);
    CHECK(!enabled(ACT_PICK,SITE_CASTLE));
    click(ACT_PICK,SITE_FLOWERS);
    game.pointer = cell_screen(meadow,5,5);
    editor_action(&game,menus(&game,&art,false));
    CHECK(!game.destination.pinned && !enabled(ACT_CONFIRM,0));
    click(ACT_CLOSE,0);
    CHECK(game.destination.mode == DEST_BUILD);
    click(ACT_CLOSE,0);
    click(ACT_SITE_SELECT,0);
    click(ACT_MOVE,0);
    click(ACT_CLOSE,0);
    CHECK(game.destination.mode == DEST_INSPECT && game.destination.selected == 0);
    click(ACT_CLOSE,0);
    CHECK(day->kitchen.coins == 450);
    click(ACT_SPEED,0);
    CHECK(game.fast);
    advance(SIM_HZ);
    place(SITE_TRAP,0,(Cell){6,5},true);
    Site *trap = &day->sites[MEADOW][0];
    CHECK(trap->ticks == 160*SIM_HZ && day_site_at(day,MEADOW,(Cell){5,5}) == -1);
    click(ACT_DEST_RETURN,0);
    CHECK(same_view(town,game.camera));

    travel(LAGOON);
    TownCamera shore = views[LAGOON];
    CHECK(shore.zoom == initial.zoom && shore.center.y < initial.center.y);
    destination_camera(&game,(Vector2){45,24},1,(Vector2){640,360});
    click(ACT_HOME,0);
    CHECK(same_view(shore,views[LAGOON]) && same_view(meadow,views[MEADOW]));
    click(ACT_ZOOM,-1);
    destination_camera(&game,(Vector2){-30,10},0,(Vector2){640,360});
    TownCamera beach = views[LAGOON];
    CHECK(beach.zoom < initial.zoom && same_view(meadow,views[MEADOW]));
    place(SITE_CASTLE,0,(Cell){5,5},false);
    place(SITE_STADIUM,1,(Cell){8,4},false);
    place(SITE_TOWER,2,(Cell){4,7},false);
    click(ACT_SITE_SELECT,2);
    click(ACT_REMOVE,2);
    CHECK(day_site_at(day,LAGOON,(Cell){4,7}) == -1 && day->kitchen.coins == 150);
    Site *castle = &day->sites[LAGOON][0], *stadium = &day->sites[LAGOON][1];
    for (int i = 0; i < 2; ++i) {
        click(ACT_SITE_SELECT,i);
        click(ACT_SITE_START,i);
    }
    advance(6*SIM_HZ);
    CHECK(castle->ticks == -1 && stadium->ticks == 60*SIM_HZ && trap->ticks == 40*SIM_HZ);
    CHECK(day->dave_rent == d.dave_rent-140*SIM_HZ);
    click(ACT_SITE_CLAIM,0);
    CHECK(day->kitchen.xp == d.kitchen.xp+5 && castle->cooldown == ACTIVITY_COOLDOWN_TICKS);
    CHECK(game.pickups.count == 1 && game.pickups.bursts[0].scene == LAGOON+1);
    click(ACT_SITE_SELECT,0);
    CHECK(!enabled(ACT_SITE_START,0) && !enabled(ACT_REMOVE,0));
    click(ACT_CLOSE,0);
    click(ACT_DEST_RETURN,0);
    advance(2*SIM_HZ);
    travel(MEADOW);
    CHECK(same_view(meadow,views[MEADOW]) && trap->ticks == -1);
    click(ACT_SITE_CLAIM,0);
    CHECK(day->jelly == d.jelly+1 && trap->ticks == 180*SIM_HZ);
    CHECK(game.pickups.count == 2 && game.pickups.bursts[1].scene == MEADOW+1);
    advance(SIM_HZ);
    click(ACT_DEST_RETURN,0);
    travel(LAGOON);
    CHECK(same_view(beach,views[LAGOON]) && stadium->ticks == -1);
    click(ACT_SITE_CLAIM,1);
    CHECK(day->kitchen.coins == 165 && day->kitchen.xp == d.kitchen.xp+10);
    CHECK(castle->cooldown == 60*SIM_HZ && stadium->cooldown == ACTIVITY_COOLDOWN_TICKS);
    CHECK(trap->ticks == 160*SIM_HZ && day_valid(day));
    click(ACT_DEST_RETURN,0);
    CHECK(game.panel == NO_PANEL && same_view(town,game.camera));
}

static void fields_cooldown(FirstDay d, bool pair)
{
    setup(d);
    FirstDay *day = &game.day;
    travel(MEADOW);
    click(ACT_SPEED,0);
    click(ACT_DEST_FISH,0);
    CHECK(day_fish_cooldown(day,SPONGEBOB,false,false) == ACTIVITY_COOLDOWN_TICKS);
    CHECK(enabled(ACT_FISH_SOLO,SPONGEBOB));
    click(ACT_FISH_PANEL,PATRICK);
    ActionType start = pair ? ACT_FISH_PAIR : ACT_FISH_SOLO;
    click(start,PATRICK);
    CHECK(day_away(day,PATRICK) && day_away(day,SPONGEBOB) == pair);
    advance(9*SIM_HZ);
    CHECK(!day_away(day,PATRICK));
    // Let the rent visit finish before testing availability of the team.
    walk_step(&game,45*SIM_HZ);
    int jars = day_fish_yield(&day->trips[1]);
    click(ACT_FISH_CLAIM,PATRICK);
    CHECK(day->jelly == d.jelly+jars && day_trip(day,PATRICK) < 0);
    CHECK(game.destination.mode == DEST_BROWSE);
    game.pointer = (Vector2){980,635};
    Action repeated = menus(&game,&art,false);
    CHECK(repeated.type != ACT_FISH_SOLO && repeated.type != ACT_FISH_PAIR);
    click(ACT_DEST_FISH,0);
    click(ACT_FISH_PANEL,PATRICK);
    CHECK(day_fish_cooldown(day,PATRICK,pair,true) == ACTIVITY_COOLDOWN_TICKS);
    CHECK(!day_fish_cooldown(day,PATRICK,pair,false));
    CHECK(!enabled(start,PATRICK));
    CHECK(enabled(pair ? ACT_FISH_SOLO : ACT_FISH_PAIR,PATRICK));
    click(ACT_FISH_PANEL,SPONGEBOB);
    CHECK(enabled(ACT_FISH_PAIR,SPONGEBOB) == !pair);
    if (!pair) click(ACT_FISH_PANEL,PATRICK);
    int who = game.fisher;
    advance(6*SIM_HZ-1);
    CHECK(day_fish_cooldown(day,who,pair,true) == 20 && !enabled(start,who));
    advance(1);
    click(start,who);
    CHECK(day_away(day,who) && day_valid(day));
    click(ACT_CLOSE,0);
    CHECK(game.panel == DESTINATION_PANEL && game.destination.mode == DEST_BROWSE);
    click(ACT_DEST_RETURN,0);
    CHECK(game.panel == NO_PANEL && day_away(day,who));
}

static int wild_swimmers(void)
{
    TownCamera *view = &game.destination.views[MEADOW];
    TownCamera saved = *view;
    int count = 0;
    for (int i = 0; i < FIELD_SWIMMERS; ++i) {
        Vector2 spot = field_jelly_spot(&game,i);
        view->center = project(spot.x,spot.y);
        if (enabled(ACT_FIELD_JELLY,i)) ++count;
    }
    *view = saved;
    return count;
}

static void occupied_traps(FirstDay d)
{
    setup(d);
    travel(MEADOW);
    game.clock.ticks = 8*SIM_HZ;
    for (int i = 0; i < 3; ++i)
        CHECK(day_site_place(&game.day,MEADOW,SITE_TRAP,(Cell){2+i,2},-1));
    CHECK(wild_swimmers() == 7);
    CHECK(enabled(ACT_FIELD_JELLY,4));
    click(ACT_FIELD_JELLY,3);
    click(ACT_FISH_SOLO,SPONGEBOB);
    CHECK(wild_swimmers() == 6);

    // The second clearing shifts toward swimmer 2 to avoid the first
    // chase. It must still be the tapped swimmer (4) that disappears.
    click(ACT_FIELD_JELLY,4);
    Vector2 aim = game.field_aim;
    click(ACT_FISH_SOLO,PATRICK);
    CHECK(game.field_spot[1].x != aim.x || game.field_spot[1].y != aim.y);
    click(ACT_HOME,0);
    CHECK(!enabled(ACT_FIELD_JELLY,3) && !enabled(ACT_FIELD_JELLY,4));
    CHECK(enabled(ACT_FIELD_JELLY,2) && wild_swimmers() == 5);
    FirstDay before = game.day;
    CHECK(day_step(&game.day,FIELDS_TICKS));
    fields_end(&game,&before);
    CHECK(game.day.sites[MEADOW][0].ticks == -1 && wild_swimmers() == 9-before.trips[0].caught);
    CHECK(!enabled(ACT_FIELD_JELLY,4));
    game.clock.ticks += 7*SIM_HZ;
    CHECK(wild_swimmers() == 10);
    CHECK(day_valid(&game.day));
}

static void live_chase(FirstDay d, int id, int who, bool pair, bool fast, int seed)
{
    setup(d);
    travel(MEADOW);
    game.fast = fast;
    game.day.fishing_seed = seed;
    game.clock.ticks = 17*SIM_HZ;
    TownCamera *view = &game.destination.views[MEADOW];
    Vector2 spot = field_jelly_spot(&game,id);
    view->center = project(spot.x,spot.y);
    game.pointer = field_swimmer(&game,*view,id).bell;
    Action target = menus(&game,&art,false);
    CHECK(target.type == ACT_FIELD_JELLY && target.value == id);
    editor_action(&game,target);
    game.clock.ticks += 8; // Confirm during the tap kick.
    CHECK(game.day.fishing_seed == seed);
    TownCamera before = *view;
    FieldJelly chosen = field_swimmer(&game,before,id);
    click(ACT_FISH_PANEL,who);
    click(pair ? ACT_FISH_PAIR : ACT_FISH_SOLO,who);
    int slot = day_trip(&game.day,who);
    CHECK(slot >= 0 && game.day.field_target[slot] == id+1);
    FieldHunt h = field_hunt(&game,&art,before,slot);
    CHECK(h.pair == pair && h.leader.net.who == who);
    CHECK(h.target.bell.x == chosen.bell.x && h.target.bell.y == chosen.bell.y);
    CHECK(h.target.color == chosen.color && h.target.width == chosen.width);
    Vector2 clearing = fields_clearing(&game,slot);
    CHECK(day_site_place(&game.day,MEADOW,SITE_FLOWERS,(Cell){(int)clearing.x,(int)clearing.y},-1));
    Vector2 after = fields_clearing(&game,slot);
    CHECK(clearing.x == after.x && clearing.y == after.y);

    int run = FIELDS_TICKS/(fast ? 20 : 1)-65;
    game.clock.ticks += run;
    day_advance(&game.day,run,fast);
    game.clock.remainder = .5;
    h = field_hunt(&game,&art,*view,slot);
    CHECK(h.contact == 0 && net_hit(h.leader.net,h.target.bell));
    CHECK(hypotf(h.target.bell.x-h.leader.net.rim.x,h.target.bell.y-h.leader.net.rim.y) < .01f);
    game.pointer = h.target.bell;
    CHECK(menus(&game,&art,false).type == ACT_FIELDS);
    game.clock.ticks += 12;
    day_advance(&game.day,12,fast);
    h = field_hunt(&game,&art,*view,slot);
    Vector2 pocket = net_pocket(h.leader.net);
    CHECK(h.inside == 1 && h.target.bell.x == pocket.x && h.target.bell.y == pocket.y);
    if (fast) {
        editor_action(&game,(Action){ACT_SPEED,0});
        CHECK(!game.fast && game.day.field_finish[slot] > 0);
    }
    game.clock.ticks += 52;
    day_advance(&game.day,52,false);
    h = field_hunt(&game,&art,*view,slot);
    CHECK((h.release > .99f) == (chosen.color != JELLY_PINK && !game.day.trips[slot].caught));
    if (h.release > .99f) {
        FieldJelly wild = field_swimmer(&game,*view,id);
        CHECK(hypotf(wild.bell.x-h.target.bell.x,wild.bell.y-h.target.bell.y) < 1);
    }
    CHECK(day_valid(&game.day) && day_advance(&game.day,game.day.trips[slot].ticks,false));
    CHECK(!game.day.field_target[slot] && !game.day.field_finish[slot]);
    CHECK(day_fish_claim(&game.day,who,NULL) && !day_fish_claim(&game.day,who,NULL));
}

static void two_chases(FirstDay d)
{
    setup(d);
    travel(MEADOW);
    CHECK(day_fields_target(&game.day,SPONGEBOB,false,4));
    day_advance(&game.day,90,true);
    CHECK(day_fields_target(&game.day,PATRICK,false,8));
    story_neighbors(&game); // New session with both active.
    day_advance(&game.day,179,true);
    Vector2 before = fields_clearing(&game,1);
    CHECK(day_advance(&game.day,1,true));
    Vector2 after = fields_clearing(&game,1);
    CHECK(!game.day.field_target[0] && game.day.field_target[1] == 9);
    CHECK(before.x == after.x && before.y == after.y);
}

static void outings(FirstDay d)
{
    setup(d);
    game.fast = true;
    travel(LAGOON);
    TownCamera shore = game.destination.views[LAGOON];
    CHECK(!lagoon_box(&game,shore,NULL).width);
    game.dirty = false;
    for (int i = 0; i < 180*SIM_HZ && !game.day.lagoon.phase; ++i) {
        day_advance(&game.day,1,game.fast);
        walk_step(&game,1);
        if (i+1 < 45*SIM_HZ) CHECK(!game.day.lagoon.phase);
    }
    CHECK(game.day.lagoon.phase == LAGOON_ARRIVING && game.dirty);
    CHECK(game.panel == DESTINATION_PANEL && game.destination.mode == DEST_BROWSE);
    CHECK(same_view(shore,game.destination.views[LAGOON]) && !lagoon_box(&game,shore,NULL).width);
    int guest = game.day.lagoon.visitor;
    CHECK(lagoon_gate(&game,guest) == SIGN_STEP && !resident_available(&game,guest));
    Cell sign = game.day.lots[LAGOON_LOT], step = game.walkers[guest].cell;
    CHECK(abs(step.x-sign.x)+abs(step.y-sign.y) == 1);
    CHECK(!meal_target(&game,guest));
    day_advance(&game.day,SIGN_STEP,true);
    CHECK(!lagoon_box(&game,shore,NULL).width);
    Rectangle previous = {0};
    for (int i = 1; i < SHORE_STEPS; ++i) {
        day_advance(&game.day,1,true);
        bool left;
        Rectangle box = lagoon_box(&game,shore,&left);
        CHECK(!left && box.width > 0 && !meal_target(&game,guest));
        if (previous.width) {
            CHECK(box.x > previous.x && box.x-previous.x < 4);
            CHECK(box.y > previous.y && box.y-previous.y < 2);
        }
        previous = box;
    }
    CHECK(day_advance(&game.day,1,true));
    CHECK(game.day.lagoon.phase == LAGOON_STROLL);
    click(ACT_DEST_RETURN,0);
    click(ACT_LAGOON_PANEL,guest);
    CHECK(game.destination.map == LAGOON && game.destination.mode == DEST_BROWSE);
    Rectangle start = lagoon_box(&game,game.destination.views[LAGOON],NULL);
    CHECK(start.width > 0 && start.x > previous.x && start.x-previous.x < 4);
    day_advance(&game.day,7*SIM_HZ,true);
    float x = lagoon_position(&game,NULL,NULL);
    CHECK(lagoon_box(&game,game.destination.views[LAGOON],NULL).x > start.x);
    click(ACT_DEST_RETURN,0);
    travel(LAGOON);
    CHECK(lagoon_position(&game,NULL,NULL) == x);
    CHECK(day_advance(&game.day,LAGOON_TICKS-7*SIM_HZ,true));
    CHECK(game.day.lagoon.phase == LAGOON_RETURN && !resident_available(&game,guest));
    Rectangle end = lagoon_box(&game,game.destination.views[LAGOON],NULL);
    CHECK(start.x == end.x && start.y == end.y);
    day_advance(&game.day,SIM_HZ,true);
    bool left;
    Rectangle retreat = lagoon_box(&game,shore,&left);
    CHECK(left && retreat.width && retreat.x < end.x && retreat.y < end.y);
    day_advance(&game.day,SHORE_STEPS-SIM_HZ,true);
    CHECK(!lagoon_box(&game,shore,NULL).width && !resident_available(&game,guest));
    CHECK(day_advance(&game.day,SIGN_STEP,true) && resident_available(&game,guest));
    click(ACT_DEST_RETURN,0);

    setup(d);
    game.fast = true;
    travel(MEADOW);
    game.clock.ticks = 13*SIM_HZ;
    int seed = game.day.fishing_seed;
    int jelly = game.day.jelly;
    CHECK(wild_swimmers() == 10);
    CHECK(enabled(ACT_FIELD_JELLY,4));
    click(ACT_FIELD_JELLY,3);
    CHECK(game.field_jelly == 4 && game.destination.mode == DEST_FISH);
    CHECK(game.day.fishing_seed == seed && game.day.jelly == jelly);
    click(ACT_CLOSE,0);
    CHECK(!game.field_jelly && game.day.fishing_seed == seed);
    click(ACT_GRID,0);
    CHECK(!enabled(ACT_FIELD_JELLY,3));
    click(ACT_GRID,0);
    click(ACT_FIELD_JELLY,3);
    click(ACT_FISH_PANEL,PATRICK);
    click(ACT_FISH_SOLO,PATRICK);
    CHECK(game.destination.mode == DEST_BROWSE && game.day.trips[1].fields);
    CHECK(game.field_spot[1].x > 0 && game.field_spot[1].y > 0);
    CHECK(wild_swimmers() == 9);
    click(ACT_FIELDS,PATRICK);
    CHECK(game.fisher == PATRICK && game.destination.mode == DEST_FISH);
    click(ACT_CLOSE,0);
    CHECK(day_fields_start(&game.day,SPONGEBOB,false));
    CHECK(game.day.trips[0].fields && wild_swimmers() == 8);
    CHECK(day_valid(&game.day));
}

int main(void)
{
    art.masks[GOO_SIGN] = LoadImage("assets/moves-in/shared/frames/debrisdeco/GooLagoonSign.png");
    art.masks[FIELDS_SIGN] = LoadImage("assets/desktop/fields-sign.png");
    for (int i = 0; i < 2; ++i) {
        int kind = i ? GOO_SIGN : FIELDS_SIGN;
        Image mask = art.masks[kind];
        CHECK(mask.data);
        art.objects[kind] = (Texture2D){.id=1,.width=mask.width,.height=mask.height};
    }
    FirstDay d = open_fields();
    separate_trips(d);
    together(d,49,9);
    together(d,44,7);
    conflicts(d);
    maps(d);
    flip_sites(d);
    turn_sites(d);
    fields_cooldown(d,false);
    fields_cooldown(d,true);
    occupied_traps(d);
    live_chase(d,4,SPONGEBOB,false,false,1);
    live_chase(d,3,PATRICK,true,true,2);
    live_chase(d,2,SPONGEBOB,false,true,1);
    two_chases(d);
    outings(d);
    UnloadImage(art.masks[GOO_SIGN]);
    UnloadImage(art.masks[FIELDS_SIGN]);
    return EXIT_SUCCESS;
}
