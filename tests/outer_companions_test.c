#include "game.h"
#include "core/level.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game g;

static void move(int index, int x, int y, int facing)
{
    CHECK(index >= 0 && index < g.town.count);
    Object o = {g.town.objects[index].kind,x,y};
    CHECK(city_check_story(g.city,&g.town,o,index,facing) == PLACE_OK);
    CHECK(day_move_facing(&g.day,&g.town,index,(Cell){x,y},facing));
    CHECK(city_sync_story(g.city,&g.town));
}

static void prepare(int x, int y)
{
    Cell c = {x,y};
    if (city_obstacle(g.city,c)) CHECK(city_clear(g.city,c,0));
}

static void setup(void)
{
    game_init(&g);
    g.mode = STORY;
    g.walk_seed = 723;
    day_init(&g.day);
    g.day.kitchen.xp = passport_xp(JAIL_LEVEL);
    g.day.kitchen.coins = 100000;
    g.day.sectors = 0xffff;
    g.day.harvests = 63;
    g.day.wishes[DAVE].served = 1;
    g.day.lots[PINEAPPLE_LOT] = (Cell){11,22};
    g.day.lots[DAVE_LOT] = (Cell){20,21};
    g.day.lots[BAKERY_LOT] = (Cell){20,9};
    g.day.lots[JAIL_LOT] = (Cell){9,9};
    g.day.lots[PATRICK_LOT] = (Cell){16,17};
    CHECK(day_clear(&g.day,(Cell){10,24},0));
    g.city = city_import(&g.day,42);
    CHECK(g.city && city_attach(g.city,&g.day));
    const Cell parcels[] = {{-1,1},{-1,0},{-1,-1},{0,-1},{4,1}};
    for (size_t i = 0; i < sizeof parcels/sizeof *parcels; ++i) {
        CityQuote q;
        CHECK(city_quote(g.city,parcels[i],&q) && city_purchase(g.city,q));
    }
    CHECK(g.day.signed_layout && day_town(&g.day,&g.town));
    // The Pineapple spans four parcels. The preferred rear stair is (-1,-2).
    for (int y = -2; y <= 0; ++y)
        for (int x = -1; x <= 0; ++x) prepare(x,y);
    move(day_lot_index(&g.day,PINEAPPLE_LOT),-1,-1,3);
    for (int i = 0; i < RESIDENT_COUNT; ++i) g.neighbors[i] = (Cell){10+i,27};
    walk_reset(&g);
    CHECK(g.gary.visible && g.gary.position.x == -1 && g.gary.position.y == -2);
}

static void check_step(Vector2 before)
{
    Vector2 p = g.gary.position;
    Cell c = {(int)roundf(p.x),(int)roundf(p.y)};
    CHECK(hypotf(before.x-p.x,before.y-p.y) < .04f);
    CHECK(city_owned(g.city,c) && !city_at(g.city,c) && !city_obstacle(g.city,c));
}

static void return_home(int x, int y)
{
    bool moved = false;
    for (int i = 0; i < 180*SIM_HZ && g.gary.visible; ++i) {
        Vector2 before = g.gary.position;
        gary_step(&g);
        check_step(before);
        moved |= g.gary.moving;
    }
    CHECK(moved && !g.gary.visible && !g.gary.leashed);
    CHECK(g.gary.position.x == x && g.gary.position.y == y);
}

static void roam(void)
{
    return_home(-1,-2);
    for (int i = 0; i < 30*SIM_HZ; ++i) {
        gary_step(&g);
        Vector2 p = g.gary.position;
        if (g.gary.moving && (p.x < -.5f || p.y < -.5f)) break;
    }
    CHECK(g.gary.visible && g.gary.moving && (g.gary.position.x < -.5f || g.gary.position.y < -.5f));
    gary_greet(&g);
    CHECK(g.cue == CUE_MEOW && g.gary.reaction == SIM_HZ);
    return_home(-1,-2);
    move(3,-1,-2,0);
    gary_layout_changed(&g);
    CHECK(g.gary.visible && g.gary.position.x == 0 && g.gary.position.y == -2);
    move(4,0,-2,0);
    gary_layout_changed(&g);
    for (int i = 0; i < 5*SIM_HZ; ++i) {
        gary_step(&g);
        CHECK(!g.gary.visible);
    }
    move(3,23,15,0);
    gary_layout_changed(&g);
    CHECK(g.gary.visible && g.gary.position.x == -1 && g.gary.position.y == -2);
}

static void leash(void)
{
    for (int x = -8; x < 0; ++x) CHECK(city_pave(g.city,(Cell){x,13},true));
    for (int x = 0; x <= 2; ++x) CHECK(day_road(&g.day,&g.town,(Cell){x,13},true));
    city_sync_roads(g.city,&g.town);
    Walker *w = &g.walkers[SPONGEBOB];
    *w = (Walker){.cell={-7,13},.position={-7,13},.random=21};
    for (int x = 2; x > -7; --x) w->route[w->remaining++] = (Cell){x,13};
    g.day.leash = (LeashJob){.kind=LEASH_GARY,.ticks=LEASH_TICKS};
    gary_join_walk(&g);
    CHECK(g.gary.transfer && gary_wait(&g));
    CHECK(hypotf(g.gary.position.x-w->position.x,g.gary.position.y-w->position.y) == 1);
    for (int i = 0; i < 25*SIM_HZ && w->remaining; ++i) {
        Vector2 before = g.gary.position;
        walk_step(&g,1);
        CHECK(g.gary.visible && g.gary.leashed);
        check_step(before);
        CHECK(hypotf(g.gary.position.x-w->position.x,g.gary.position.y-w->position.y) < 1.15f);
    }
    CHECK(w->cell.x == 2 && w->cell.y == 13 && !w->remaining);
    // A long return through the original grid to a moved, turned home.
    for (int y = 11; y <= 12; ++y)
        for (int x = 39; x <= 40; ++x) prepare(x,y);
    move(day_lot_index(&g.day,PINEAPPLE_LOT),39,11,1);
    gary_layout_changed(&g);
    g.day.leash.ticks = 0;
    return_home(40,13);
}

static void event(EncounterKind kind)
{
    g.encounters = (Encounters){.random=31};
    for (int k = STREET_NAP; k < ENCOUNTER_COUNT; ++k)
        if ((EncounterKind)k != kind) g.encounters.delay[k] = 90*SIM_HZ;
    encounter_step(&g,1);
}

static void street(void)
{
    walk_reset(&g);
    g.day.leash = (LeashJob){0};
    g.walkers[PATRICK] = (Walker){.cell={38,13},.position={38,13}};
    event(STREET_NAP);
    CHECK(!g.encounters.left);
    CHECK(city_pave(g.city,(Cell){38,13},true));
    event(STREET_NAP);
    CHECK(encounter_napping(&g,PATRICK));

    // One of the two frozen strides crosses x=0; check both road endpoints.
    g.walkers[MAN_RAY] = (Walker){.cell={-1,13},.position={-.5f,13},.route={{0,13}},
                                  .remaining=1,.elapsed=10,.duration=20};
    g.walkers[DAVE] = (Walker){.cell={-4,13},.position={-3.5f,13},.route={{-3,13}},
                               .remaining=1,.elapsed=10,.duration=20};
    event(GOOD_DEED);
    CHECK(street_reaction(&g,MAN_RAY) && street_reaction(&g,DAVE));
    CHECK(city_pave(g.city,(Cell){-3,13},false));
    encounter_step(&g,1);
    CHECK(!g.encounters.left);

    // Open sand still permits a landing; a new plot on the same hop cancels it.
    g.walkers[SPONGEBOB] = (Walker){.cell={-7,13},.position={-7,13}};
    event(GIANT_BUBBLE);
    CHECK(bubble_rider(&g,DAVE));
    move(3,-3,13,0);
    encounter_step(&g,1);
    CHECK(!g.encounters.rider && encounter_holds(&g,SPONGEBOB));

    // The start is on owned sand, but the next step leaves the last parcel.
    g.walkers[DAVE] = (Walker){.cell={-9,13},.position={-9.5f,13},.route={{-10,13}},
                               .remaining=1,.elapsed=10,.duration=20};
    event(GIANT_BUBBLE);
    CHECK(!bubble_rider(&g,DAVE));
}

int main(void)
{
    setup();
    roam();
    leash();
    street();
    city_free(g.city);
    return 0;
}
