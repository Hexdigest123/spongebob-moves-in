#include "core/day.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay destinations(void)
{
    FirstDay d;
    day_init(&d);
    d.kitchen.coins = 1000;
    d.lots[FIELDS_LOT] = (Cell){10,10};
    d.lots[LAGOON_LOT] = (Cell){12,12};
    return d;
}

static void placement(void)
{
    FirstDay d;
    day_init(&d);
    Cell origin = {0,0};
    d.kitchen.coins = 100;
    CHECK(sites_valid(&d) && !day_site_place(&d,MEADOW,SITE_TRAP,origin,-1));
    d.lots[FIELDS_LOT] = (Cell){10,10};
    CHECK(day_destination_open(&d,MEADOW) && !day_destination_open(&d,LAGOON));
    CHECK(!day_site_place(&d,LAGOON,SITE_CASTLE,origin,-1));
    CHECK(!day_site_place(&d,MEADOW,SITE_CASTLE,origin,-1));
    CHECK(!day_site_place(&d,DESTINATION_COUNT,SITE_TRAP,origin,-1));
    CHECK(!day_site_place(&d,MEADOW,SITE_COUNT,origin,-1));
    CHECK(!day_site_place(&d,MEADOW,SITE_NONE,origin,-1));
    CHECK(!day_site_place(&d,MEADOW,SITE_ARCH,origin,-2));
    CHECK(!day_site_place(&d,MEADOW,SITE_ARCH,origin,0));
    CHECK(!day_site_place(&d,MEADOW,SITE_ARCH,origin,DEST_LIMIT));
    CHECK(day_site_check(&d,MEADOW,SITE_ARCH,(Cell){13,0},-1) == PLACE_OK);
    CHECK(day_site_check(&d,MEADOW,SITE_ARCH,(Cell){25,0},-1) == PLACE_OUTSIDE);
    CHECK(day_site_check(&d,MEADOW,SITE_ARCH,(Cell){0,INT_MAX},-1) == PLACE_OUTSIDE);
    CHECK(day_site_check(&d,MEADOW,SITE_ARCH,(Cell){INT_MIN,0},-1) == PLACE_OUTSIDE);
    CHECK(day_site_place(&d,MEADOW,SITE_ARCH,origin,-1));
    CHECK(day_site_at(&d,MEADOW,(Cell){1,0}) == 0);
    CHECK(day_site_check(&d,MEADOW,SITE_KELP,(Cell){1,0},-1) == PLACE_OCCUPIED);
    CHECK(!day_site_place(&d,MEADOW,SITE_FLOWERS,origin,0));
    CHECK(day_site_place(&d,MEADOW,SITE_ARCH,(Cell){1,0},0));
    CHECK(day_site_at(&d,MEADOW,origin) == -1);
    CHECK(day_site_remove(&d,MEADOW,0) && d.kitchen.coins == 100);
    d.lots[LAGOON_LOT] = (Cell){12,12};
    CHECK(day_site_place(&d,LAGOON,SITE_HAMMOCK,(Cell){13,12},-1));
    CHECK(day_site_at(&d,LAGOON,(Cell){13,13}) == 0);
    CHECK(!day_site_start(&d,LAGOON,0) && !day_site_claim(&d,LAGOON,0,NULL));
    d.kitchen.coins = INT_MAX;
    CHECK(!day_site_remove(&d,LAGOON,0) && sites_valid(&d));
}

static void bounds(void)
{
    FirstDay d = destinations();
    d.lots[TICKI_LOT] = (Cell){11,11};
    CHECK(destination_size(MEADOW) == 26 && destination_size(LAGOON) == 14 &&
          destination_size(TICKI) == 14);
    CHECK(day_site_place(&d,MEADOW,SITE_ARCH,(Cell){24,25},-1));
    CHECK(day_site_at(&d,MEADOW,(Cell){25,25}) == 0);
    CHECK(day_site_check(&d,MEADOW,SITE_HIVE,(Cell){25,25},-1) == PLACE_OCCUPIED);
    CHECK(day_site_check_facing(&d,MEADOW,SITE_ARCH,(Cell){24,25},0,1) == PLACE_OUTSIDE);
    CHECK(day_site_place_facing(&d,MEADOW,SITE_ARCH,(Cell){25,24},0,1));
    CHECK(day_site_check_facing(&d,MEADOW,SITE_ARCH,(Cell){25,24},0,0) == PLACE_OUTSIDE);
    CHECK(day_site_at(&d,MEADOW,(Cell){24,25}) == -1);
    CHECK(day_site_at(&d,MEADOW,(Cell){25,25}) == 0);
    CHECK(day_site_check(&d,MEADOW,SITE_HIVE,(Cell){0,26},-1) == PLACE_OUTSIDE);
    CHECK(day_site_check(&d,MEADOW,SITE_HIVE,(Cell){26,0},-1) == PLACE_OUTSIDE);
    CHECK(day_site_place(&d,LAGOON,SITE_TOWER,(Cell){13,13},-1));
    CHECK(day_site_place(&d,TICKI,SITE_TORCH,(Cell){13,13},-1));
    CHECK(day_site_check(&d,LAGOON,SITE_TOWER,(Cell){14,13},0) == PLACE_OUTSIDE);
    CHECK(day_site_check(&d,TICKI,SITE_TORCH,(Cell){13,14},0) == PLACE_OUTSIDE);
    CHECK(sites_valid(&d));
}

static void facing(void)
{
    FirstDay d = destinations();
    Cell edge = {13,12};
    CHECK(day_site_place_facing(&d,MEADOW,SITE_ARCH,edge,-1,true));
    CHECK(day_site_at(&d,MEADOW,(Cell){13,13}) == 0);
    CHECK(day_site_check_facing(&d,MEADOW,SITE_ARCH,edge,0,false) == PLACE_OK);
    CHECK(day_site_check(&d,MEADOW,SITE_ARCH,(Cell){12,13},0) == PLACE_OK);
    CHECK(day_site_place(&d,MEADOW,SITE_ARCH,(Cell){1,1},0));
    CHECK(site_flipped(&d,MEADOW,0) && day_site_at(&d,MEADOW,(Cell){1,2}) == 0);
    CHECK(day_site_place(&d,MEADOW,SITE_KELP,(Cell){2,1},-1));
    CHECK(!day_site_place_facing(&d,MEADOW,SITE_ARCH,(Cell){1,1},0,false));
    CHECK(site_flipped(&d,MEADOW,0) && !site_flipped(&d,LAGOON,0));
    CHECK(day_site_place_facing(&d,LAGOON,SITE_HAMMOCK,(Cell){12,13},-1,true));
    CHECK(day_site_at(&d,LAGOON,(Cell){13,13}) == 0);
    CHECK(day_site_check(&d,LAGOON,SITE_MUSSEL,(Cell){13,13},-1) == PLACE_OCCUPIED);
    CHECK(day_site_place(&d,LAGOON,SITE_MUSSEL,edge,-1));
    int coins = d.kitchen.coins;
    CHECK(day_site_place_facing(&d,LAGOON,SITE_MUSSEL,edge,1,true));
    CHECK(day_site_place(&d,LAGOON,SITE_MUSSEL,(Cell){3,4},1));
    CHECK(site_flipped(&d,LAGOON,1) && d.kitchen.coins == coins && sites_valid(&d));
    CHECK(day_site_remove(&d,LAGOON,0) && d.site_flips[LAGOON] == 2);
    CHECK(day_site_place(&d,LAGOON,SITE_TOWER,edge,-1) && !site_flipped(&d,LAGOON,0));
    CHECK(day_site_remove(&d,LAGOON,1) && !d.site_flips[LAGOON] && sites_valid(&d));
    d.site_flips[MEADOW] = 0;
    CHECK(!sites_valid(&d)); // horizontal arch now overlaps kelp
}

static void turns(void)
{
    const int structures[] = {SITE_TRAP,SITE_CASTLE,SITE_STADIUM,SITE_TOWER};
    Cell p = {1,1};
    for (size_t i = 0; i < sizeof structures / sizeof *structures; ++i) {
        FirstDay d = destinations();
        int kind = structures[i], map = site_defs[kind].map;
        CHECK(site_rotatable(kind));
        CHECK(day_site_check_facing(&d,map,kind,p,-1,-1) == PLACE_INVALID);
        CHECK(!day_site_place_facing(&d,map,kind,p,-1,4));
        CHECK(day_site_place_facing(&d,map,kind,p,-1,3));
        CHECK(day_site_place(&d,map,kind,(Cell){2,2},0));
        CHECK(site_flipped(&d,map,0) == 3 && sites_valid(&d));
        for (int facing = 0; facing < 4; ++facing) {
            CHECK(day_site_place_facing(&d,map,kind,p,0,facing));
            CHECK(site_flipped(&d,map,0) == facing && sites_valid(&d));
            CHECK(d.kitchen.coins == 1000-site_defs[kind].price);
        }
        CHECK(!day_site_place_facing(&d,map,kind,(Cell){destination_size(map),0},0,0));
        CHECK(site_flipped(&d,map,0) == 3 && day_site_at(&d,map,p) == 0);
    }

    FirstDay d = destinations();
    CHECK(!day_site_place_facing(&d,MEADOW,SITE_FLOWERS,p,-1,2));
    CHECK(day_site_place(&d,MEADOW,SITE_FLOWERS,p,-1));
    d.site_backs[MEADOW] = 1;
    CHECK(!sites_valid(&d)); // Binary decoration.
    d.site_backs[MEADOW] = UINT32_C(1) << 31;
    CHECK(!sites_valid(&d)); // Empty slot.
    d.sites[MEADOW][31] = (Site){SITE_TRAP,2,2,1,0};
    CHECK(site_flipped(&d,MEADOW,31) == 2 && sites_valid(&d));
    CHECK(day_site_place_facing(&d,MEADOW,SITE_TRAP,(Cell){2,2},31,3));
    CHECK(day_site_place_facing(&d,LAGOON,SITE_TOWER,p,-1,2));
    CHECK(day_site_remove(&d,MEADOW,31) && sites_valid(&d));
    CHECK(!d.site_backs[MEADOW] && !d.site_flips[MEADOW] && site_flipped(&d,LAGOON,0) == 2);
}

static void capacity(void)
{
    FirstDay d = destinations();
    for (int i = 0; i < DEST_LIMIT; ++i)
        CHECK(day_site_place(&d,MEADOW,SITE_FLOWERS,(Cell){i%MEADOW_SIZE,i/MEADOW_SIZE},-1));
    Cell end = {13,13};
    CHECK(day_site_check(&d,MEADOW,SITE_HIVE,end,-1) == PLACE_FULL);
    CHECK(day_site_place(&d,MEADOW,SITE_FLOWERS,end,DEST_LIMIT-1));
    CHECK(day_site_place(&d,LAGOON,SITE_TOWER,end,-1));
    CHECK(day_site_remove(&d,MEADOW,1) && sites_valid(&d));
    CHECK(day_site_at(&d,MEADOW,end) == DEST_LIMIT-1);
    CHECK(day_site_place(&d,MEADOW,SITE_HIVE,(Cell){1,0},-1));
    CHECK(day_site_at(&d,MEADOW,(Cell){1,0}) == 1 && sites_valid(&d));
}

static void traps(void)
{
    FirstDay d = destinations();
    d.kitchen.coins = 49;
    CHECK(!day_site_place(&d,MEADOW,SITE_TRAP,(Cell){0,0},-1));
    CHECK(d.kitchen.coins == 49);
    d.kitchen.coins = 150;
    for (int i = 0; i < 3; ++i)
        CHECK(day_site_place(&d,MEADOW,SITE_TRAP,(Cell){i,0},-1));
    CHECK(!d.kitchen.coins && site_count(&d,MEADOW,SITE_TRAP) == 3);
    CHECK(!day_site_start(&d,MEADOW,0) && !day_site_claim(&d,MEADOW,0,NULL));
    CHECK(!sites_step(&d,-1) && !sites_step(&d,0));
    CHECK(!sites_step(&d,180*SIM_HZ-1));
    CHECK(day_site_place_facing(&d,MEADOW,SITE_TRAP,(Cell){25,25},0,3));
    CHECK(site_flipped(&d,MEADOW,0) == 3);
    CHECK(d.sites[MEADOW][0].ticks == 1 && !d.kitchen.coins);
    d.kitchen.coins = 50;
    CHECK(day_site_check(&d,MEADOW,SITE_TRAP,(Cell){0,0},-1) == PLACE_FULL);
    CHECK(sites_step(&d,1) && !sites_step(&d,INT_MAX) && sites_valid(&d));
    CHECK(!day_site_remove(&d,MEADOW,0));
    d.jelly = INT_MAX;
    CHECK(!day_site_claim(&d,MEADOW,0,NULL));
    d.jelly = 10;
    Payout p;
    CHECK(day_site_claim(&d,MEADOW,0,&p) && p.jelly == 1 && !p.xp && !p.coins);
    CHECK(d.jelly == 11 && !day_site_claim(&d,MEADOW,0,NULL));
    CHECK(d.sites[MEADOW][0].ticks == 180*SIM_HZ && d.sites[MEADOW][1].ticks == -1);
    CHECK(day_site_remove(&d,MEADOW,0) && d.kitchen.coins == 100 && sites_valid(&d));
}

static void venues(void)
{
    FirstDay d = destinations();
    int xp = d.kitchen.xp;
    CHECK(day_site_place(&d,LAGOON,SITE_CASTLE,(Cell){0,0},-1));
    CHECK(day_site_check(&d,LAGOON,SITE_CASTLE,(Cell){5,5},-1) == PLACE_FULL);
    CHECK(day_site_check(&d,LAGOON,SITE_STADIUM,(Cell){2,2},-1) == PLACE_OCCUPIED);
    CHECK(day_site_place(&d,LAGOON,SITE_STADIUM,(Cell){10,10},-1));
    CHECK(day_site_at(&d,LAGOON,(Cell){13,13}) == 1);
    CHECK(d.kitchen.coins == 700 && !sites_step(&d,INT_MAX));
    CHECK(day_site_start(&d,LAGOON,0) && day_site_start(&d,LAGOON,1));
    CHECK(!day_site_start(&d,LAGOON,1) && !day_site_remove(&d,LAGOON,0));
    CHECK(!sites_step(&d,120*SIM_HZ-1) && sites_step(&d,1));
    CHECK(!day_site_remove(&d,LAGOON,0) && !day_site_claim(&d,LAGOON,1,NULL));
    CHECK(day_site_place_facing(&d,LAGOON,SITE_CASTLE,(Cell){1,1},0,2));
    Payout p;
    CHECK(day_site_claim(&d,LAGOON,0,&p) && p.xp == 5 && !p.coins && !p.jelly);
    CHECK(!day_site_start(&d,LAGOON,0) && !day_site_remove(&d,LAGOON,0));
    CHECK(day_site_place_facing(&d,LAGOON,SITE_CASTLE,(Cell){3,3},0,3));
    CHECK(d.sites[LAGOON][0].cooldown == ACTIVITY_COOLDOWN_TICKS && sites_valid(&d));
    CHECK(!sites_step(&d,60*SIM_HZ-1) && sites_step(&d,1));
    d.kitchen.xp = INT_MAX;
    CHECK(!day_site_claim(&d,LAGOON,1,NULL) && d.kitchen.coins == 700);
    d.kitchen.xp = xp+5;
    d.kitchen.coins = INT_MAX-14;
    CHECK(!day_site_claim(&d,LAGOON,1,NULL) && d.kitchen.xp == xp+5);
    d.kitchen.coins = 700;
    CHECK(day_site_claim(&d,LAGOON,1,&p) && p.coins == 15 && p.xp == 5 && !p.jelly);
    CHECK(d.kitchen.coins == 715 && d.kitchen.xp == xp+10);
    CHECK(!sites_step(&d,ACTIVITY_COOLDOWN_TICKS-60*SIM_HZ-1) && sites_step(&d,1));
    CHECK(day_site_start(&d,LAGOON,0) && !day_site_start(&d,LAGOON,1));
    CHECK(sites_step(&d,INT_MAX) && day_site_remove(&d,LAGOON,1));
    CHECK(d.kitchen.coins == 915 && sites_valid(&d));
}

static void invalid_slots(void)
{
    FirstDay d = destinations();
    Site *last = &d.sites[MEADOW][DEST_LIMIT-1];
    *last = (Site){SITE_TRAP,13,13,-1,0};
    CHECK(sites_valid(&d));
    d.lots[FIELDS_LOT] = (Cell){-1,-1};
    CHECK(!sites_valid(&d));
    d.lots[FIELDS_LOT] = (Cell){10,10};
    const Site bad[] = {
        {0,1,0,0,0}, {0,0,0,0,1}, {SITE_COUNT,0,0,0,0}, {-1,0,0,0,0},
        {SITE_CASTLE,0,0,0,0}, {SITE_ARCH,25,0,0,0}, {SITE_ARCH,INT_MAX,0,0,0},
        {SITE_TRAP,0,0,0,0}, {SITE_TRAP,0,0,-2,0}, {SITE_TRAP,0,0,180*SIM_HZ+1,0},
        {SITE_TRAP,0,0,-1,1}, {SITE_HIVE,0,0,-1,0}, {SITE_HIVE,0,0,0,1}
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        *last = bad[i];
        CHECK(!sites_valid(&d));
    }
    *last = (Site){SITE_TRAP,3,0,1,0};
    for (int i = 0; i < 3; ++i) d.sites[MEADOW][i] = (Site){SITE_TRAP,i,0,1,0};
    CHECK(!sites_valid(&d));
    *last = (Site){0};
    Site *castle = &d.sites[LAGOON][1];
    *castle = (Site){SITE_CASTLE,0,0,0,ACTIVITY_COOLDOWN_TICKS};
    CHECK(sites_valid(&d));
    ++castle->cooldown;
    CHECK(!sites_valid(&d));
    castle->cooldown = 1;
    castle->ticks = 1;
    CHECK(!sites_valid(&d));
    castle->cooldown = 0;
    d.sites[LAGOON][0] = (Site){SITE_UMBRELLA,2,2,0,0};
    CHECK(!sites_valid(&d));
}

int main(void)
{
    placement();
    bounds();
    facing();
    turns();
    capacity();
    traps();
    venues();
    invalid_slots();
    return 0;
}
