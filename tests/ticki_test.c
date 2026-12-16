#include "core/elapsed.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay island(void)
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
    d.kitchen.coins = NET_PRICE + lot_prices[FIELDS_LOT] + 299;
    Town town;
    CHECK(day_town(&d,&town));
    CHECK(day_build(&d,&town,(Object){NET_STORE,10,9}));
    d.fishing_done = 1;
    CHECK(!day_unlocked(&d,TICKI_LOT) && !day_tiki_visit(&d));
    CHECK(day_build(&d,&town,(Object){FIELDS_SIGN,16,5}));
    CHECK(day_unlocked(&d,TICKI_LOT) && !day_destination_open(&d,TICKI));
    Object sign = {TICKI_SIGN,16,6};
    CHECK(!day_begin_build(&d,&town,sign,1));
    ++d.kitchen.coins;
    CHECK(day_begin_build(&d,&town,sign,1));
    CHECK(!d.kitchen.coins && day_destination_open(&d,TICKI) && day_lot_facing(&d,TICKI_LOT)==1);
    CHECK(day_move_facing(&d,&town,day_lot_index(&d,TICKI_LOT),(Cell){16,7},0));
    CHECK(day_valid(&d));
    return d;
}

static void grove(FirstDay d)
{
    d.kitchen.coins = 100;
    CHECK(ticki_reserved((Cell){0,7}) && !ticki_reserved((Cell){0,8}));
    CHECK(ticki_reserved((Cell){9,9}) && !ticki_reserved((Cell){10,9}));
    CHECK(!day_site_place(&d,MEADOW,SITE_BUBBLES,(Cell){0,0},-1));
    CHECK(!day_site_place(&d,TICKI,SITE_PALMS,(Cell){2,3},-1));
    CHECK(day_site_place(&d,TICKI,SITE_BUBBLES,(Cell){0,0},-1));
    for (int i = 0; i < 4; ++i) {
        CHECK(day_site_place_facing(&d,TICKI,SITE_BUBBLES,(Cell){0,0},0,i));
        CHECK(day_site_at(&d,TICKI,(Cell){i%2,1-i%2}) == 0 && day_valid(&d));
    }
    CHECK(!day_site_place(&d,TICKI,SITE_BUBBLES,(Cell){2,3},0));
    CHECK(!day_site_place_facing(&d,TICKI,SITE_SHELL,(Cell){0,2},-1,2));
    CHECK(day_site_place_facing(&d,TICKI,SITE_SHELL,(Cell){0,2},-1,1));
    CHECK(d.kitchen.coins == 10 && day_site_remove(&d,TICKI,1));
    d.sites[TICKI][0].x = 5;
    CHECK(!day_valid(&d));
}

static void banks(FirstDay d)
{
    CHECK(ticki_bank((Cell){-1,0}) == TICKI_BANK_NONE);
    CHECK(ticki_bank((Cell){6,6}) == TICKI_BANK_NONE);
    CHECK(ticki_bank((Cell){2,3}) == TICKI_BANK_NORTH);
    d.kitchen.coins = 100;
    for (int facing = 0; facing < 4; ++facing) {
        Cell a = facing & 1 ? (Cell){5,13} : (Cell){13,5};
        Cell b = facing & 1 ? (Cell){6,13} : (Cell){13,6};
        CHECK(ticki_bank(a) == (facing & 1 ? TICKI_BANK_LEFT : TICKI_BANK_RIGHT));
        CHECK(ticki_bank(b) == TICKI_BANK_SOUTH);
        CHECK(!day_site_place_facing(&d,TICKI,SITE_BUBBLES,a,-1,facing));
        if (facing < 2) CHECK(!day_site_place_facing(&d,TICKI,SITE_PALMS,a,-1,facing));
        CHECK(d.kitchen.coins == 100 && !d.sites[TICKI][0].kind);
        CHECK(day_site_place_facing(&d,TICKI,SITE_BUBBLES,(Cell){1,1},-1,facing));
        CHECK(!day_site_place_facing(&d,TICKI,SITE_BUBBLES,a,0,facing));
        CHECK(day_site_at(&d,TICKI,(Cell){1,1}) == 0);

        // Recreate a pre-bank layout directly, bypassing the new placement rule.
        d.sites[TICKI][0].x = a.x;
        d.sites[TICKI][0].y = a.y;
        const char *path = "ticki_test.legacy";
        FirstDay loaded;
        CHECK(day_save(&d,path));
        CHECK(day_load(&loaded,path));
        CHECK(remove(path) == 0);
        CHECK(site_flipped(&loaded,TICKI,0) == facing);
        CHECK(day_site_at(&loaded,TICKI,a) == 0 && day_site_at(&loaded,TICKI,b) == 0);
        CHECK(!day_site_place(&loaded,TICKI,SITE_SHELL,b,-1));
        CHECK(day_site_place_facing(&loaded,TICKI,SITE_BUBBLES,(Cell){1,1},0,facing));
        CHECK(day_site_at(&loaded,TICKI,a) == -1 && day_site_at(&loaded,TICKI,b) == -1);
        CHECK(day_site_remove(&d,TICKI,0));
    }
}

static void conflicts(FirstDay d)
{
    FirstDay busy = d;
    CHECK(day_work_start(&busy,SPONGEBOB) && !day_tiki_visit(&busy));
    busy = d;
    CHECK(day_fields_start(&busy,PATRICK,true) && !day_tiki_visit(&busy));
    busy.tiki.phase = TIKI_EXPLORE;
    busy.tiki.visitor = SPONGEBOB;
    CHECK(!day_valid(&busy));
    d.visits[SPONGEBOB] = -1;
    CHECK(!day_tiki_visit(&d));
    d.visits[SPONGEBOB] = 0;
    d.wish_age[SPONGEBOB] = 20;
    d.rent = 1;
    CHECK(day_tiki_visit(&d) && !day_tiki_visit(&d));
    CHECK(day_working(&d,SPONGEBOB) && day_away(&d,SPONGEBOB));
    CHECK(!day_work_start(&d,SPONGEBOB) && !school_guest(&d,SPONGEBOB));
    CHECK(!day_fish_start(&d,PATRICK,true) && !day_fields_start(&d,SPONGEBOB,false));
    CHECK(day_fish_start(&d,PATRICK,false));
    CHECK(!day_hungry(&d,SPONGEBOB) && !day_deliver(&d,SPONGEBOB,0,NULL));
    day_wish_step(&d,100);
    CHECK(d.wish_age[SPONGEBOB] == 20);
    CHECK(day_step(&d,TIKI_TRAVEL) && d.visits[SPONGEBOB] == -1 && day_valid(&d));
    d.visits[SPONGEBOB] = 1;
    CHECK(!day_valid(&d));
    d.visits[SPONGEBOB] = -1;
    CHECK(day_tiki_return(&d) && !day_tiki_return(&d));
    CHECK(day_step(&d,TIKI_TRAVEL) && !day_away(&d,SPONGEBOB) && day_hungry(&d,SPONGEBOB));
    CHECK(!d.tiki.done && !d.tiki.cooldown && day_valid(&d));
}

static void visitors(FirstDay d)
{
    CHECK(!day_tiki_visit_for(NULL,SQUIDWARD) && !tiki_busy(NULL,SPONGEBOB));
    int invalid[] = {INT_MIN, KRABS, PATRICK, RESIDENT_COUNT, INT_MAX};
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        int who = invalid[i];
        CHECK(!day_tiki_visit_for(&d,who));
        FirstDay bad = d;
        bad.tiki = (TikiTrip){.phase=TIKI_READY,.visitor=who};
        CHECK(!tiki_busy(&bad,who) && !day_valid(&bad) && !day_tiki_claim(&bad,NULL));
    }
    d.tiki.visitor = SQUIDWARD;
    CHECK(!day_valid(&d));
    d.tiki.visitor = 0;
    d.kitchen.xp = 800;
    d.sectors |= 1<<2;
    d.lots[SCHOOL_LOT] = (Cell){18,1};
    d.lots[PUFF_LOT] = (Cell){24,1};
    FirstDay busy = d;
    CHECK(day_work_start(&busy,SQUIDWARD) && !day_tiki_visit_for(&busy,SQUIDWARD));
    CHECK(day_tiki_visit(&busy) && day_valid(&busy));
    busy.tiki.visitor = SQUIDWARD;
    CHECK(!day_valid(&busy));
    busy = d;
    CHECK(day_school_start(&busy,COMPLAINT,0) && !day_tiki_visit_for(&busy,SQUIDWARD));
    CHECK(day_tiki_visit(&busy) && day_valid(&busy));
    busy.tiki.visitor = SQUIDWARD;
    CHECK(!day_valid(&busy));

    d.wishes[SQUIDWARD].food = TOAST; // Refreshed before his first delivery.
    d.wish_age[SQUIDWARD] = WISH_TICKS-1;
    d.squidward_rent = 1;
    CHECK(day_leash_start(&d,LEASH_GARY) && !day_tiki_visit(&d));
    CHECK(day_tiki_visit_for(&d,SQUIDWARD) && !day_tiki_visit(&d));
    CHECK(tiki_busy(&d,SQUIDWARD) && !tiki_busy(&d,SPONGEBOB));
    CHECK(day_away(&d,SQUIDWARD) && !day_away(&d,SPONGEBOB));
    CHECK(!day_work_start(&d,SQUIDWARD) && !day_school_start(&d,COMPLAINT,0));
    CHECK(!day_hungry(&d,SQUIDWARD) && day_hungry(&d,SPONGEBOB));
    CHECK(!(day_wish_step(&d,1) & (1u<<SQUIDWARD)) && d.wish_age[SQUIDWARD] == WISH_TICKS-1);
    CHECK(day_step(&d,TIKI_TRAVEL) && d.visits[SQUIDWARD] == -1 && day_valid(&d));
    CHECK(day_tiki_meet(&d,5) && day_tiki_return(&d));
    CHECK(day_step(&d,TIKI_TRAVEL) && !d.tiki.visitor && day_hungry(&d,SQUIDWARD));
    CHECK(day_wish_step(&d,1) & (1u<<SQUIDWARD));
    CHECK(!day_tiki_visit_for(&d,SQUIDWARD)); // Rent visit still queued.
    d.visits[SQUIDWARD] = 0;
    d.rent = 0;
    day_step(&d,d.leash.ticks);
    CHECK(day_tiki_visit_for(&d,SQUIDWARD) && !day_tiki_visit(&d));
    CHECK(day_fish_start(&d,SPONGEBOB,false) && day_valid(&d));
    CHECK(day_step(&d,TIKI_TRAVEL) && !day_tiki_meet(&d,5) && day_tiki_start(&d));
    d.saved_at = 1;
    d.saved_fast = true;
    day_elapsed(&d,1+180*SIM_HZ);
    CHECK(d.tiki.phase == TIKI_SING && d.tiki.ticks == 120*SIM_HZ);
    day_elapsed(&d,1+300*SIM_HZ);
    CHECK(day_fish_claim(&d,SPONGEBOB,NULL) && day_work_start(&d,SPONGEBOB));
    CHECK(day_tiki_claim(&d,NULL) && !day_tiki_claim(&d,NULL) && day_valid(&d));
    CHECK(tiki_busy(&d,SQUIDWARD) && day_step(&d,TIKI_TRAVEL) && !d.tiki.visitor);
    CHECK(!day_tiki_visit_for(&d,SQUIDWARD) && day_work_start(&d,SQUIDWARD));
}

static void sessions(FirstDay d)
{
    d.rent = 0;
    d.saved_at = 1;
    CHECK(!day_tiki_meet(&d,0) && !day_tiki_start(&d) && !day_tiki_return(&d));
    CHECK(day_tiki_visit(&d) && !day_tiki_meet(&d,0));
    day_elapsed(&d,d.saved_at+100);
    day_advance(&d,TIKI_TRAVEL-1,true);
    CHECK(d.tiki.phase == TIKI_ARRIVING && d.tiki.ticks == 1);
    CHECK(day_step(&d,1) && d.tiki.phase == TIKI_EXPLORE);
    CHECK(!day_tiki_meet(&d,-1) && !day_tiki_meet(&d,TIKI_COUNT));
    CHECK(day_tiki_meet(&d,13) && !day_tiki_meet(&d,13));
    CHECK(day_tiki_start(&d) && !day_tiki_return(&d));
    CHECK(day_tiki_meet(&d,0) && d.tiki.met == 8193);
    day_advance(&d,1,true);
    CHECK(d.tiki.ticks == TIKI_TICKS-20 && day_valid(&d));
    day_elapsed(&d,d.saved_at+TIKI_TICKS-21);
    CHECK(d.tiki.ticks == 1 && !day_tiki_claim(&d,NULL));
    day_elapsed(&d,d.saved_at+1);
    CHECK(d.tiki.phase == TIKI_READY && day_away(&d,SPONGEBOB) && day_valid(&d));
    d.kitchen.coins = INT_MAX;
    CHECK(!day_tiki_claim(&d,NULL) && d.tiki.phase == TIKI_READY);
    d.kitchen.coins = 0;
    int jelly = d.jelly, xp = d.kitchen.xp;
    Payout paid;
    CHECK(day_tiki_claim(&d,&paid) && !day_tiki_claim(&d,NULL));
    CHECK(paid.coins == 40 && paid.xp == 10 && paid.jelly == 1);
    CHECK(d.kitchen.coins == 40 && d.kitchen.xp == xp+10 && d.jelly == jelly+1);
    CHECK(d.tiki.cooldown == 120*SIM_HZ && d.tiki.phase == TIKI_RETURN && day_valid(&d));
    day_elapsed(&d,d.saved_at+100);
    CHECK(d.tiki.ticks == TIKI_TRAVEL && d.tiki.cooldown == 120*SIM_HZ-100);
    CHECK(day_advance(&d,TIKI_TRAVEL,true) && d.tiki.phase == TIKI_HOME);
    CHECK(!day_tiki_visit(&d) && !day_tiki_visit_for(&d,SQUIDWARD) && d.tiki.met == 8193);
    day_elapsed(&d,d.saved_at+d.tiki.cooldown);
    CHECK(day_tiki_visit_for(&d,SQUIDWARD) && day_step(&d,TIKI_TRAVEL) && day_tiki_start(&d));
    CHECK(!day_tiki_meet(&d,13) && day_tiki_meet(&d,1) && d.tiki.met == 8195);
    CHECK(d.tiki.ticks == 300*SIM_HZ);
    day_advance(&d,96*SIM_HZ,true);
    day_advance(&d,96*SIM_HZ,false);
    day_advance(&d,108*SIM_HZ-1,true);
    CHECK(d.tiki.phase == TIKI_SING && d.tiki.ticks == 1 && !day_tiki_claim(&d,NULL));
    CHECK(day_advance(&d,1,true) && day_tiki_claim(&d,NULL));
    CHECK(d.tiki.done == 2 && day_valid(&d));
}

int main(void)
{
    FirstDay d = island();
    grove(d);
    banks(d);
    conflicts(d);
    visitors(d);
    sessions(d);
    d.tiki = (TikiTrip){.phase=TIKI_SING,.ticks=TIKI_TICKS+1,.visitor=SPONGEBOB};
    CHECK(!day_valid(&d));
    d.tiki = (TikiTrip){.phase=TIKI_READY,.cooldown=1,.done=1,.visitor=SPONGEBOB};
    CHECK(!day_valid(&d) && !day_tiki_claim(&d,NULL));
    d.tiki = (TikiTrip){.met=1<<TIKI_COUNT};
    CHECK(!day_valid(&d));
    d.tiki = (TikiTrip){.phase=TIKI_RETURN,.visitor=SQUIDWARD};
    CHECK(!day_valid(&d));
    return 0;
}
