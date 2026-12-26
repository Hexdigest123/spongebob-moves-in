#include "core/day.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// Exercise the structural checks independently of City's outer terrain.
static void expanded(FirstDay *d, Town *t)
{
    day_init(d);
    d->sectors = 0xffff;
    d->kitchen.coins = 100000;
    d->outer_parcels = 8;
    d->signed_layout = true;
    CHECK(day_town(d,t) && day_valid(d));
}

static void plot_words(void)
{
    uint64_t low = 0, high = 0;
    for (unsigned i = 0; i < PLOT_MASK_BITS; ++i) {
        plot_mask_set(&low,&high,i,true);
        CHECK(plot_mask_has(low,high,i) && !plot_mask_has(low,high,i ^ 64));
        CHECK(!plot_mask_fits(low,high,i) && plot_mask_fits(low,high,i+1));
        plot_mask_set(&low,&high,i,false);
        CHECK(!low && !high);
    }
    plot_mask_set(&low,&high,63,true);
    plot_mask_set(&low,&high,64,true);
    plot_mask_set(&low,&high,68,true);
    CHECK(low == (UINT64_C(1)<<63) && high == 17 && !plot_mask_fits(low,high,64));
    plot_mask_set(&low,&high,64,false);
    CHECK(low == (UINT64_C(1)<<63) && high == 16 && plot_mask_fits(low,high,69));
    plot_mask_set(&low,&high,80,true);
    CHECK(low == (UINT64_C(1)<<63) && high == ((UINT64_C(1)<<16) | 16));
    CHECK(!plot_mask_fits(low,high,80) && plot_mask_fits(low,high,EXTRA_PLOTS));
    plot_mask_set(&low,&high,80,false);
    plot_mask_set(&low,&high,92,true); // Plot 96 excludes the three opening plots in the save.
    CHECK(low == (UINT64_C(1)<<63) && high == ((UINT64_C(1)<<28) | 16));
    CHECK(!plot_mask_fits(low,high,92) && plot_mask_fits(low,high,EXTRA_PLOTS));
    plot_mask_set(&low,&high,92,false);
    plot_mask_set(&low,&high,95,true);
    CHECK(plot_mask_fits(low,high,96));
    plot_mask_set(&low,&high,96,true);
    CHECK(high == ((UINT64_C(3)<<31) | 16) && !plot_mask_fits(low,high,96));
    plot_mask_set(&low,&high,95,false);
    plot_mask_set(&low,&high,96,false);
    plot_mask_set(&low,&high,104,true);
    CHECK(!plot_mask_fits(low,high,104) && plot_mask_fits(low,high,EXTRA_PLOTS));
    plot_mask_set(&low,&high,104,false);
    plot_mask_set(&low,&high,116,true);
    CHECK(!plot_mask_fits(low,high,116) && plot_mask_fits(low,high,EXTRA_PLOTS));
    plot_mask_set(&low,&high,116,false);
    plot_mask_set(&low,&high,119,true); // Planting includes the three opening plots.
    CHECK(!plot_mask_fits(low,high,EXTRA_PLOTS) && plot_mask_fits(low,high,120));
    plot_mask_set(&low,&high,119,false);
    plot_mask_set(&low,&high,128,true);
    CHECK(!plot_mask_has(low,high,128) && high == 16 && !plot_mask_fits(low,high,UINT_MAX));
}

static void bounds(void)
{
    FirstDay d;
    Town t;
    day_init(&d);
    CHECK(!d.signed_layout && !d.seam_lots && !d.seam_plots && !d.outer_campus);
    CHECK(day_town(&d,&t));
    Object edge = {KRUSTY_KRAB,-3,9};
    d.signed_layout = true;
    CHECK(!day_valid(&d) && day_check(&d,&t,edge,0) == PLACE_OUTSIDE);
    d.signed_layout = false;
    d.outer_parcels = 1;
    CHECK(day_check(&d,&t,edge,0) == PLACE_OUTSIDE);
    CHECK(!day_begin_build(&d,&t,(Object){PINEAPPLE,-1,-1},0));
    d.seam_lots = 1;
    CHECK(!day_placed(&d,PINEAPPLE_LOT) && !day_town(&d,&t));
    d.seam_lots = 0;
    d.signed_layout = true;
    CHECK(day_check(&d,&t,edge,0) == PLACE_OK);
    CHECK(town_check(&t,footprints,edge,0) == PLACE_OUTSIDE);
    CHECK(!day_owned(&d,(Cell){-3,9}) && !day_owned(&d,(Cell){36,9}));
    CHECK(day_check(&d,&t,(Object){GARDEN,-DAY_EDGE,9},3) == PLACE_OK);
    CHECK(day_check(&d,&t,(Object){GARDEN,-DAY_EDGE-1,9},3) == PLACE_OUTSIDE);
    edge.x = TOWN_SIZE + DAY_EDGE - 3;
    CHECK(day_check_facing(&d,&t,edge,0,2) == PLACE_OK);
    CHECK(day_check_facing(&d,&t,edge,0,3) == PLACE_OUTSIDE);
    d.outer_parcels = INT_MAX-12;
    CHECK(day_valid(&d));
    const int extremes[] = {INT_MIN,INT_MIN+1,INT_MAX-1,INT_MAX};
    for (int i = 0; i < 4; ++i) {
        CHECK(!day_move_facing(&d,&t,0,(Cell){10,extremes[i]},3));
        FirstDay bad = d;
        bad.opening[0].x = extremes[i];
        CHECK(!day_town(&bad,&t));
    }
}

// Distant cells share bits in the temporary coverage map. A partial match
// still needs to record the far edge of the second, rotated footprint.
static void distant_sites(void)
{
    FirstDay d;
    Town t;
    expanded(&d,&t);
    d.outer_parcels = 32;
    int step = COVERAGE_SIZE;
    d.opening[0] = (Cell){-step-1,-step-1};
    d.opening[1] = (Cell){-1,-1};
    d.opening[2] = (Cell){step-1,step-1};
    d.opening[3] = (Cell){-1,step-1};
    d.opening[4] = (Cell){step-1,-1};
    d.opening[5] = (Cell){-step-1,step-1};
    CHECK(day_town(&d,&t) && day_valid(&d));
    for (int i = 0; i < DAY_OPENING; ++i)
        CHECK(town_at(&t,footprints,d.opening[i]) == i);
    d.opening[1] = (Cell){1,3};
    d.opening_flips = 1u << 1;
    CHECK(day_town(&d,&t));
    Town before = t;
    Footprint f = town_footprint(&t,footprints,1);
    d.opening[5] = (Cell){1+f.w-1,3+f.h-1};
    CHECK(!day_town(&d,&t) && !memcmp(&before,&t,sizeof t));
    d.opening[5].x++;
    CHECK(day_town(&d,&t));
    d.opening[5] = (Cell){1-step,3-step};
    CHECK(!day_town(&d,&t));
}

static void across_edge(void)
{
    FirstDay d;
    Town t;
    expanded(&d,&t);
    CHECK(day_build(&d,&t,(Object){PINEAPPLE,11,22}));
    Object shop = {KRUSTY_KRAB,-3,0};
    Cell corner = {1,2};
    CHECK(day_move_facing(&d,&t,0,(Cell){shop.x,shop.y},2));
    CHECK(town_at(&t,footprints,(Cell){-1,4}) == 0 && town_at(&t,footprints,corner) == -1);
    CHECK(day_road(&d,&t,corner,true));
    CHECK(day_check_facing(&d,&t,shop,0,3) == PLACE_PATH);
    CHECK(!day_move_facing(&d,&t,0,(Cell){shop.x,shop.y},3));
    CHECK(day_road(&d,&t,corner,false));
    d.sectors &= ~1;
    CHECK(day_check_facing(&d,&t,shop,0,3) == PLACE_OUTSIDE);
    d.sectors |= 1;
    d.finds.item[FIND_WOOD].tile = 1+corner.y*TOWN_SIZE+corner.x;
    CHECK(day_check_facing(&d,&t,shop,0,3) == PLACE_OCCUPIED);
    d.finds.item[FIND_WOOD].tile = 0;
    CHECK(day_move_facing(&d,&t,0,(Cell){shop.x,shop.y},3));
    CHECK(town_at(&t,footprints,corner) == 0 && !day_road(&d,&t,corner,true));
    CHECK(!day_start_clearing(&d,corner,0,SPROUT,NULL));
    CHECK(!day_begin_build(&d,&t,(Object){LANTERN,-3,2},1));
    d.outer_cleared = true;
    d.clearing[0] = (ClearingJob){{-1,4},0,SPROUT,0};
    CHECK(day_valid(&d) && day_check_facing(&d,&t,shop,0,2) == PLACE_OCCUPIED);
    d.clearing[0].cell.y = 2;
    CHECK(!day_town(&d,&t));
    d.clearing[0].cell.x = INT_MIN;
    CHECK(!day_town(&d,&t));
}

static void sentinel_and_storage(void)
{
    FirstDay d;
    Town t;
    expanded(&d,&t);
    CHECK(day_begin_build(&d,&t,(Object){PINEAPPLE,-1,-1},3));
    CHECK(d.seam_lots == 1 && day_placed(&d,PINEAPPLE_LOT) && !day_built(&d,PINEAPPLE_LOT));
    CHECK(day_valid(&d) && town_at(&t,footprints,(Cell){0,0}) == DAY_OPENING);
    CHECK(day_move_facing(&d,&t,DAY_OPENING,(Cell){-1,-5},2));
    CHECK(!d.seam_lots && day_lot_index(&d,PINEAPPLE_LOT) == DAY_OPENING);
    CHECK(d.construction[PINEAPPLE_LOT] == build_ticks(PINEAPPLE_LOT));
    CHECK(day_build_step(&d,INT_MAX) == 1 && day_present(&d,SPONGEBOB));
    FirstDay bad = d;
    bad.seam_lots = 1;
    CHECK(!day_town(&bad,&t));
    bad.seam_lots = UINT64_C(1) << 63;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.lot_flips |= UINT64_C(1) << FIRST_EXTRA_POT;
    CHECK(!day_valid(&bad));
    bad = d;
    bad.lot_backs |= UINT64_C(1) << FIRST_EXTRA_POT;
    CHECK(!day_valid(&bad));
    bad = d;
    // Late pots have distinct signed origins and flips, but cannot skip earlier purchases.
    bad.extra_pot_seams = bad.extra_pot_flips = UINT64_C(1) << 29;
    CHECK(day_placed(&bad,87) && day_lot_facing(&bad,87) == 1);
    CHECK(!day_placed(&bad,81) && !day_lot_facing(&bad,81) && !day_town(&bad,&t));
    for (int i = 30; i <= 35; ++i) {
        bad.extra_pot_seams = bad.extra_pot_flips = UINT64_C(1) << i;
        CHECK(day_placed(&bad,58+i) && day_lot_facing(&bad,58+i) == 1);
        CHECK(!day_placed(&bad,58+i-1) && !day_lot_facing(&bad,58+i-1));
        CHECK(!day_town(&bad,&t));
    }
    for (int i = LOT_COUNT-FIRST_EXTRA_POT; i < 64; ++i) {
        bad = d;
        bad.extra_pot_seams = UINT64_C(1) << i;
        CHECK(!day_town(&bad,&t));
        bad.extra_pot_seams = 0;
        bad.extra_pot_flips = UINT64_C(1) << i;
        CHECK(!day_town(&bad,&t));
    }
    CHECK(day_move(&d,&t,3,(Cell){-1,-1}) && !d.seam_plots);
    CHECK(!day_build(&d,&t,(Object){WANTED_POSTER,-1,-1}));
    CHECK(day_move(&d,&t,3,(Cell){38,6}));
    CHECK(day_build_facing(&d,&t,(Object){WANTED_POSTER,-1,-1},1));
    CHECK(d.seam_lots == (UINT64_C(1)<<POSTER_LOT));
    CHECK(day_store_decor(&d,&t,POSTER_LOT) && !d.seam_lots && day_stored(&d,POSTER_LOT));
    bad = d;
    bad.seam_lots = UINT64_C(1)<<POSTER_LOT;
    CHECK(!day_town(&bad,&t));
    CHECK(day_begin_build(&d,&t,(Object){LANTERN,-1,-1},1));
    int light = t.count-1;
    CHECK(day_set_light(&d,&t,light,7));
    CHECK(!day_restore_decor(&d,&t,(Object){WANTED_POSTER,-1,-1},1));
    CHECK(day_move_facing(&d,&t,light,(Cell){12,-4},0));
    CHECK(day_restore_decor(&d,&t,(Object){WANTED_POSTER,-1,-1},1));
    CHECK(d.seam_lots == (UINT64_C(1)<<POSTER_LOT) && day_lot_facing(&d,POSTER_LOT) == 1);
    CHECK(t.light_mode[light+1] == 7 && !t.flipped[light+1] && day_remove_light(&d,&t,light+1));
    CHECK(day_move(&d,&t,day_lot_index(&d,POSTER_LOT),(Cell){-6,5}));
    CHECK(!d.seam_lots && day_valid(&d));
}

static void neighborhood(FirstDay *d, Town *t)
{
    expanded(d,t);
    CHECK(day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,t,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}));
    d->kitchen.xp = 8000;
    CHECK(day_valid(d));
}

static void production(void)
{
    FirstDay d;
    Town t;
    neighborhood(&d,&t);
    CHECK(day_start_clearing(&d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&d,&t,(Object){MOAI,10,1}));
    CHECK(day_build(&d,&t,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&d,&t,(Object){NET_STORE,12,5}));
    CHECK(day_build(&d,&t,(Object){MARKET,15,5}));
    int plot = t.count, slot = job_slot(FARM,START_PLOTS);
    CHECK(day_begin_build(&d,&t,(Object){GARDEN,-1,-1},0));
    CHECK(d.seam_plots == 1 && day_start(&d,slot,LETTUCE));
    CHECK(day_build(&d,&t,(Object){GARDEN,-1,8}) && day_slots(&d,FARM) == START_PLOTS+2);
    FirstDay bad = d;
    bad.seam_plots = 0;
    CHECK(!day_town(&bad,&t));
    bad.seam_plots = 3;
    CHECK(!day_town(&bad,&t));
    bad = d;
    plot_mask_set(&bad.seam_plots,&bad.seam_plots_hi,EXTRA_PLOTS,true);
    CHECK(!day_town(&bad,&t));
    bad = d;
    plot_mask_set(&bad.seam_plots,&bad.seam_plots_hi,68,true);
    CHECK(!day_town(&bad,&t));
    bad = d;
    plot_mask_set(&bad.seam_plots,&bad.seam_plots_hi,80,true);
    CHECK(!day_town(&bad,&t));
    bad = d;
    plot_mask_set(&bad.seam_plots,&bad.seam_plots_hi,92,true);
    CHECK(!day_town(&bad,&t));
    bad = d;
    plot_mask_set(&bad.seam_plots,&bad.seam_plots_hi,104,true);
    CHECK(!day_town(&bad,&t));
    bad = d;
    plot_mask_set(&bad.seam_plots,&bad.seam_plots_hi,116,true);
    CHECK(!day_town(&bad,&t));
    bad = d;
    bad.seam_plots = UINT64_MAX;
    CHECK(!day_town(&bad,&t));
    int ticks = d.kitchen.jobs[slot].ticks;
    CHECK(day_move(&d,&t,plot,(Cell){-4,-1}) && !d.seam_plots);
    CHECK(day_move(&d,&t,plot+1,(Cell){-1,-1}) && d.seam_plots == 2);
    CHECK(d.kitchen.jobs[slot].ticks == ticks && day_valid(&d));
    CHECK(day_move(&d,&t,plot+1,(Cell){40,0}));
    CHECK(day_begin_build(&d,&t,(Object){APPLE_TREE,-1,-1},0));
    CHECK(day_tree_at(&d,(Cell){-1,-1}) == 0 && orchard_valid(&d));
    FruitTree tree = d.trees[0];
    CHECK(day_move(&d,&t,t.count-1,(Cell){-5,0}));
    CHECK(d.trees[0].ticks == tree.ticks && d.trees[0].yield == tree.yield);
    CHECK(day_step(&d,tree.ticks) && day_collect(&d,slot) && day_harvest_tree(&d,0));
    CHECK(d.kitchen.stock[APPLE] == tree.yield && day_valid(&d));
    d.outer_parcels = 32;
    CHECK(day_begin_build(&d,&t,(Object){ORANGE_TREE,COVERAGE_SIZE-5,0},0));
    CHECK(orchard_valid(&d) && day_town(&d,&t));
    d.trees[1].x = d.trees[0].x;
    CHECK(!orchard_valid(&d) && !day_town(&d,&t));
    d.trees[1].x += COVERAGE_SIZE;
    d.trees[0].x = INT_MIN;
    CHECK(!orchard_valid(&d) && !day_town(&d,&t));
}

static void campus(void)
{
    FirstDay d;
    Town t;
    neighborhood(&d,&t);
    FirstDay old = d;
    old.lots[SCHOOL_LOT] = (Cell){32,0};
    CHECK(day_town(&old,&t) && !t.expanded_index_plus1 && !day_reserve_campus(&old,&t));
    int school = day_lot_index(&old,SCHOOL_LOT);
    CHECK(day_move_facing(&old,&t,school,(Cell){32,0},3) && !t.expanded_index_plus1);
    CHECK(day_move(&old,&t,school,(Cell){31,0}) && old.outer_campus);
    CHECK(town_at(&t,footprints,(Cell){36,5}) == school);

    CHECK(day_town(&d,&t));
    CHECK(day_begin_build(&d,&t,(Object){BOATING_SCHOOL,32,0},2));
    CHECK(d.outer_campus && day_town(&d,&t) && town_at(&t,footprints,(Cell){37,5}) == school);
    CHECK(!day_build(&d,&t,(Object){LANTERN,37,5}));
    CHECK(day_move(&d,&t,school,(Cell){-1,-1}) && !d.outer_campus);
    CHECK(d.seam_lots == (UINT64_C(1)<<SCHOOL_LOT) && day_valid(&d));
    CHECK(town_at(&t,footprints,(Cell){4,4}) == school);
    CHECK(day_move(&d,&t,3,(Cell){-2,5}));
    FirstDay before = d;
    CHECK(!day_move(&d,&t,school,(Cell){-7,0}) && !memcmp(&before,&d,sizeof d));
    CHECK(day_move(&d,&t,school,(Cell){-8,0}) && !d.seam_lots);
    CHECK(day_town(&d,&t) && town_at(&t,footprints,(Cell){-3,5}) == school);
    d.opening[3] = (Cell){-3,5};
    CHECK(!day_town(&d,&t));
}

int main(void)
{
    plot_words();
    bounds();
    distant_sites();
    across_edge();
    sentinel_and_storage();
    production();
    campus();
    return 0;
}
