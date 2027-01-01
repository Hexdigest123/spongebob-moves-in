/* HEX-791: the purchase street on the original map and across signed parcels. */
#include "core/toy_sites.h"
#include "core/boardwalk.h"
#include "core/city_clear.h"
#include "core/city_internal.h"
#include "core/city_route.h"
#include "core/expansion.h"
#include "core/level.h"
#include "core/prizes.h"
#include "core/season.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s (goal %d, row %d)\n",__FILE__,__LINE__,#expr,q.goal,q.line); exit(1); \
} } while (0)
#define SAME(x,y) (memcmp(&(x),&(y),sizeof(x)) == 0)

// Only this executable substitutes catalog footprints for the eleven DIDs.
// In particular, turning a GYM is legal in the catalog but not for 9043.
const int toy_site_kinds[TOY_SITES] = {
    TOWER_HOME, GYM, JUICE_BAR, BENCH, KELP, SPROUT,
    MAILBOX, FIELDS_SIGN, WANTED_POSTER, LIGHTHOUSE, CORAL
};
static const int ids[] = {9042,9043,9044,20068,10010,10011,20069,20070,20071,9047,20072};
static const Cell street[] = {
    {-1,-1}, {-8,-8}, {-2,6}, {-6,2}, {-4,2}, {-4,4},
    {-6,4}, {-6,6}, {-6,8}, {35,12}, {-4,10}
};
enum { MINUTE = 60*SIM_HZ, HOUR = 60*MINUTE };
static FirstDay day;
static Town town;
static City *city;
static ToyQuests q;
static ToyWorld w;

static void check_street(void)
{
    CHECK(day_valid(&day) && toy_street_valid(&q,&w));
    CityRecord r;
    if (city) {
        CHECK(!city_get(city,1049,&r) && !city_get(city,1099,&r));
        CHECK(city_houses_valid(city,&town));
        for (size_t i = 1; i < city->used; ++i) CHECK(city->records[i-1].id < city->records[i].id);
    }
    int start = town.count-day_lights(&day)-prizes_placed(&day)-toy_sites_placed(&day);
    if (day.season.placed) CHECK(season_index(&day,&town) == start-1);
    for (int i = 0; i < TOY_SITES; ++i) {
        ToyLot lot = day.toy_lots[i];
        int index = toy_site_index(&day,&town,ids[i]);
        if (city) CHECK(city_get(city,1088+i,&r) == !!lot.placed);
        if (!lot.placed) {
            CHECK(index == -1 && !lot.at.x && !lot.at.y);
            continue;
        }
        CHECK(index == start++ && toy_site_did(&day,&town,index) == ids[i]);
        CHECK(prize_slot(&day,&town,index) == -1 && town.objects[index].kind == toy_site_kinds[i]);
        CHECK(town.flipped[index] == lot.facing && lot.did == ids[i]);
        Footprint size = town_footprint(&town,footprints,index);
        int side = i == 1 || i == 2 ? 3 : i == 0 || i == 9 ? 2 : 1;
        CHECK(size.w == side && size.h == side);
        if (city) CHECK(r.building.construction == lot.construction && r.building.facing == lot.facing);
        for (int j = 0; j < side*side; ++j) {
            Cell at = {lot.at.x+j%side,lot.at.y+j/side};
            CHECK(town_at(&town,footprints,at) == index);
            if (city) CHECK(city_at(city,at) == (CityId)(1088+i) && !city_step_cost(city,at));
        }
    }
}

static void setup(void)
{
    day_init(&day);
    day.sectors = 0xffff;
    day.kitchen.xp = passport_xp(PASSPORT_LAST);
    day.kitchen.coins = 5000000;
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,20,21}) && day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}) && day_clear(&day,(Cell){26,9},0));
    CHECK(day_build(&day,&town,(Object){ROCK_HOME,15,1}) && day_build(&day,&town,(Object){MOAI,10,1}));
    q = (ToyQuests){0};
    w = (ToyWorld){.day=&day,.town=&town,.today=20261201,.left=37LL*24*HOUR};
    CHECK(season_date(&day,w.today) == SEASON_STARTED);
    season_told(&day);
    check_street();
}

static void residents(void)
{
    const Object sites[] = {
        {JAIL,9,9}, {NET_STORE,12,5}, {GOO_SIGN,16,4}, {CINEMA,23,17},
        {JUDY_HOME,4,0}, {HARRY_HOME,2,0}, {TREEDOME,18,0}, {POLICE_STATION,25,0},
        {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9}, {PUFF_HOME,0,16}, {MUSEUM,0,20},
        {CHUM_BUCKET,0,29}, {MARKET,15,5}
    };
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) CHECK(day_build(&day,&town,sites[i]));
    day.larry_met = 1;
    CHECK(day_build(&day,&town,(Object){GYM,0,25}));
    CHECK(day_welcome_gene(&day) && day_welcome_neptune(&day) && passport_claim(&day,PASSPORT_LAST,NULL));
    CHECK(day_housing_status(&day) == HOUSING_READY && town.expanded_index_plus1);
}

static void venue(void)
{
    while (!season_can_place(&day)) {
        const SeasonGoal *goal = season_goal(&day);
        CHECK(goal);
        if (goal->type == GOAL_TREATS) {
            for (int i = 0; i < goal->amount; ++i) season_treat(&day,TOAST);
        } else {
            CHECK(goal->type == GOAL_TASKS);
            for (int i = 0; i < GOAL_JOBS && goal->tasks[i]; ++i) {
                int task = goal->tasks[i]-1;
                const SeasonTask *t = &season_def(&day)->tasks[task];
                CHECK(season_task_start(&day,task) && season_run(&day,t->seconds*SIM_HZ));
                CHECK(season_task_claim(&day,t->who,NULL));
            }
        }
        CHECK(season_untold(&day));
        season_told(&day);
    }
    CHECK(season_place(&day,&town,(Object){BOTTLE_SHOOTER,3,17}));
    season_told(&day);
    CHECK(day_valid(&day));
}

static void parcel(int x, int y, bool clear)
{
    CityQuote price;
    CHECK(city_quote(city,(Cell){x,y},&price) && city_purchase(city,price));
    if (!clear) return;
    for (int i = 0; i < 81; ++i) {
        Cell c = {9*x+i%9,9*y+i/9};
        if (!city_obstacle(city,c)) continue;
        CHECK(city_clear(city,c,0));
        day.outer_cleared = true;
    }
}

static ToyPress press(void) { return toy_press(&q,&w); }

static void exchange(int scene)
{
    toy_quest_step(&q,&w,q.quiet,true);
    int row = toy_speak(&q,&w);
    const ToyGroup *g = toy_group(row);
    CHECK(g && g->scene == scene);
    for (; row <= g->last; ++row) CHECK(toy_ack(&q,&w,press(),row));
    CHECK(toy_street_valid(&q,&w));
}

static void calendar(int today, int64_t left, SeasonChange change)
{
    w.today = today;
    w.left = left;
    CHECK(season_date(&day,today) == change);
    CHECK(day_town(&day,&town) && (!city || city_sync_story(city,&town)));
    toy_sync(&q,&w);
    if (season_untold(&day)) {
        if (!q.reading) CHECK(!press().revision);
        season_told(&day);
        toy_sync(&q,&w);
    }
    check_street();
}

static ToySiteEdit edit(ToyPlacement event, int did, int x, int y, int facing)
{
    return (ToySiteEdit){event,did,{x,y},facing};
}

static ToySiteEdit action(ToyPlacement event, int did)
{
    return edit(event,did,0,0,0);
}

static void refuse(ToySiteEdit e, PlaceResult result)
{
    ToyPress p = press();
    ToyQuests before = q;
    FirstDay old = day;
    Town was = town;
    CHECK(toy_site_check(&q,&w,e) == result);
    CHECK(!toy_site_confirm(&q,&w,p,e));
    CHECK(SAME(before,q) && SAME(old,day) && SAME(was,town));
}

static void confirm(ToySiteEdit e)
{
    ToyPress p = press();
    CHECK(toy_site_check(&q,&w,e) == PLACE_OK && toy_site_confirm(&q,&w,p,e));
    CHECK(!toy_site_confirm(&q,&w,p,e));
    check_street();
}

static void buy(int did, Cell at, int facing, int price, int minutes, int xp)
{
    int i = toy_site_slot(did), coins = day.kitchen.coins, start = day.kitchen.xp;
    ToySiteEdit e = {TOY_PURCHASE,did,at,facing};
    refuse(action(TOY_EXISTING,did),PLACE_INVALID);
    refuse(action(TOY_IN_STORAGE,did),PLACE_INVALID);
    w.coins_held = coins-price+1;
    refuse(e,PLACE_OK);
    w.coins_held = 0;
    if (city) {
        // Force failure after the controller's debit (including plant RNG,
        // first yield and serial). No new record fits in this trial.
        size_t capacity = city->reserved;
        city->reserved = city->used;
        refuse(e,PLACE_OK);
        CHECK(!city_at(city,at) && toy_street_valid(&q,&w));
        city->reserved = capacity;
    }
    confirm(e);
    CHECK(day.kitchen.coins == coins-price && q.build_ticks == minutes*MINUTE);
    CHECK(day.kitchen.xp == start+(minutes ? 0 : xp));
    refuse(e,PLACE_INVALID);
    if (!minutes) return;
    ToySiteEdit open = action(TOY_FINISH,did);
    refuse(action(TOY_STORE,did),PLACE_INVALID);
    refuse(edit(TOY_MOVE,did,7,5,0),PLACE_INVALID);
    if (!city && did == 9043) {
        day_production_step(&day,minutes*MINUTE,true);
        CHECK(day.toy_lots[i].construction == minutes*MINUTE);
    }
    toy_quest_step(&q,&w,q.build_ticks-1,false);
    CHECK(day.toy_lots[i].construction == 1 && q.build_ticks == 1);
    check_street();
    refuse(open,PLACE_INVALID);
    ToyPress stale = press();
    toy_quest_step(&q,&w,1,true);
    CHECK(!q.build_ticks && !day.toy_lots[i].built && !toy_site_confirm(&q,&w,stale,open));
    day.kitchen.xp = INT_MAX;
    refuse(open,PLACE_OK);
    day.kitchen.xp = start;
    confirm(open);
    refuse(open,PLACE_INVALID);
    CHECK(day.kitchen.xp == start+xp+(did == 9044 ? 25 : 0));
    CHECK(day.kitchen.coins == coins-price+(did == 9044 ? 25 : 0));
}

static void original_map(void)
{
    setup();
    CHECK(toy_begin(&q,&w));
    exchange(2064);
    refuse(edit(TOY_PURCHASE,9042,-1,-1,0),PLACE_OUTSIDE);
    refuse(edit(TOY_PURCHASE,9042,18,18,0),PLACE_PATH);
    refuse(edit(TOY_PURCHASE,9042,11,22,0),PLACE_OCCUPIED);
    refuse(edit(TOY_PURCHASE,9042,22,22,4),PLACE_INVALID);
    refuse(edit(TOY_PURCHASE,9043,0,0,0),PLACE_OK); // Later objective
    ToyPress old = press();
    CHECK(day_road(&day,&town,(Cell){22,22},true));
    unsigned char paved[ROAD_BYTES];
    memcpy(paved,day.paving,sizeof paved);
    CHECK(!toy_site_confirm(&q,&w,old,edit(TOY_PURCHASE,9042,22,22,0)));
    CHECK(day_road(&day,&town,(Cell){22,22},false));
    w.covered = true;
    CHECK(!toy_site_confirm(&q,&w,old,edit(TOY_PURCHASE,9042,22,22,0)));
    w.covered = false;
    CHECK(!toy_site_confirm(&q,&w,old,edit(TOY_PURCHASE,9042,22,22,0)));
    CHECK(day_begin_build(&day,&town,(Object){NET_STORE,12,5},0));
    CHECK(day_begin_build(&day,&town,(Object){POLICE_STATION,25,0},0));
    CHECK(!city_work_slots(NULL,&day) && day_send_builder(&day,NET_LOT));
    int net = day.construction[NET_LOT], police = day.construction[POLICE_LOT];
    buy(9042,(Cell){22,22},3,1500,4,5);
    CHECK(day.builder == -(NET_LOT+1) && day.construction[NET_LOT] == net &&
          day.construction[POLICE_LOT] == police && !city_work_slots(NULL,&day));
    CHECK(!day_roads_restore(&day,&town,paved) && !day_road(&day,&town,(Cell){22,22},true));
    CHECK(!day_start_clearing(&day,(Cell){23,23},0,CLAM,NULL));
    CHECK(day_build_step(&day,INT_MAX) && city_work_slots(NULL,&day) == 2);
    CHECK(!day_start_clearing(&day,(Cell){23,23},0,CLAM,NULL));
    exchange(2066);
    confirm(edit(TOY_MOVE,9042,0,0,1));
    CHECK(day_start_clearing(&day,(Cell){23,23},0,CLAM,NULL));
    refuse(edit(TOY_MOVE,9042,22,22,0),PLACE_OCCUPIED);
    buy(9043,(Cell){28,10},0,700,24,5);
    exchange(2068);
    buy(9044,(Cell){28,14},0,1500,6,5);
    exchange(2070);
    confirm(action(TOY_STORE,9044));
    day.toy_lots[2].at.x = -1;
    CHECK(!toy_street_valid(&q,&w));
    day.toy_lots[2].at.x = 0;

    // Reconcile an earlier, actually paid street with a newly admitted quest.
    // Its controller and awards are separate from the earlier trial.
    q = (ToyQuests){0};
    CHECK(toy_begin(&q,&w));
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    exchange(2064);
    refuse(edit(TOY_PURCHASE,9042,2,2,0),PLACE_INVALID);
    refuse(action(TOY_IN_STORAGE,9042),PLACE_INVALID);
    confirm(action(TOY_EXISTING,9042));
    exchange(2066);
    confirm(action(TOY_EXISTING,9043));
    exchange(2068);
    refuse(action(TOY_EXISTING,9044),PLACE_INVALID);
    confirm(action(TOY_IN_STORAGE,9044));
    CHECK(q.goal == 2068 && !q.earned && day.kitchen.coins == coins && day.kitchen.xp == xp);
    refuse(edit(TOY_PURCHASE,9044,0,8,0),PLACE_INVALID);
    refuse(edit(TOY_RESTORE,9044,28,10,0),PLACE_OCCUPIED);
    // The café can go back on the map in January. Its objective and award
    // wait for explicit re-entry, even when the next winter is already open.
    calendar(20270107,0,SEASON_ENDED);
    exchange(2105);
    int rent = day.toy_lots[2].rent;
    confirm(edit(TOY_RESTORE,9044,28,14,0));
    toy_quest_step(&q,&w,MINUTE,false);
    CHECK(day.toy_lots[2].rent == rent-MINUTE && q.goal == 2068 && !q.earned);
    CHECK(day.kitchen.coins == coins && day.kitchen.xp == xp);
    calendar(20271201,37LL*24*HOUR,SEASON_STARTED);
    CHECK(!q.earned && !toy_speak(&q,&w) && toy_begin(&q,&w));
    CHECK(q.goal == 2070 && q.earned == 1 && day.kitchen.coins == coins+25 && day.kitchen.xp == xp+25);
    calendar(20280106,17,SEASON_SAME);
    toy_quest_step(&q,&w,INT64_MAX,false);
    CHECK(q.phase == TOY_TIMEOUT && !day.toy_lots[2].rent && q.line == 626);
    refuse(action(TOY_STORE,9044),PLACE_OK);
    calendar(20280107,0,SEASON_ENDED);
    exchange(2105);
    confirm(action(TOY_STORE,9044));
    CHECK(!toy_take_rent(&q,&w,press(),9044));
    confirm(edit(TOY_RESTORE,9044,28,14,0));
    CHECK(toy_take_rent(&q,&w,press(),9044) && q.line == 626);
    calendar(20281201,37LL*24*HOUR,SEASON_STARTED);
    CHECK(toy_begin(&q,&w) && q.line == 626 && q.paid == 1);
    exchange(2070);
    check_street();
}

// Compare the same interval handed over once or split at midnight, with
// either zero or one tick left on the factory. Only the apartments earn.
static void winter_boundary(bool fast, int remaining, bool split)
{
    setup();
    CHECK(toy_begin(&q,&w));
    exchange(2064);
    buy(9042,(Cell){22,22},0,1500,4,5);
    exchange(2066);
    confirm(edit(TOY_PURCHASE,9043,28,10,0));
    CHECK(day_start(&day,0,LETTUCE));
    int job = day.kitchen.jobs[0].ticks, rent = day.toy_lots[0].rent;
    day_production_step(&day,1,fast);
    toy_quest_step(&q,&w,1,false);
    CHECK(day.kitchen.jobs[0].ticks == job-(fast ? 20 : 1));
    CHECK(q.build_ticks == 24*MINUTE-1 && day.toy_lots[0].rent == rent-1);
    int left = q.build_ticks-remaining;
    rent = day.toy_lots[0].rent;
    calendar(20270106,left,SEASON_SAME);
    ToyPress old = press();
    int first = split ? left : 2*HOUR;
    day_production_step(&day,first,fast);
    toy_quest_step(&q,&w,first,false);
    CHECK(q.phase == TOY_TIMEOUT && !w.left);
    calendar(20270107,0,SEASON_ENDED);
    if (split) {
        day_production_step(&day,2*HOUR-first,fast);
        toy_quest_step(&q,&w,2*HOUR-first,false);
    }
    CHECK(day.toy_lots[0].rent == rent-2*HOUR && q.build_ticks == remaining);
    CHECK(!day.toy_lots[1].built && !day.toy_lots[1].rent);
    exchange(2105);
    CHECK(!toy_site_confirm(&q,&w,old,edit(TOY_MOVE,9042,0,0,1)));
    confirm(edit(TOY_MOVE,9042,0,0,1));
    CHECK(day.toy_lots[0].rent == rent-2*HOUR-TOY_QUIET);
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    if (split) {
        for (int i = 0; i < 365; ++i) toy_quest_step(&q,&w,24*HOUR,false);
    } else toy_quest_step(&q,&w,365LL*24*HOUR,false);
    CHECK(q.phase == TOY_PAUSED && q.goal == 2066 && !q.earned);
    CHECK(q.build_ticks == remaining && day.toy_lots[1].construction == remaining);
    refuse(action(TOY_FINISH,9043),remaining ? PLACE_INVALID : PLACE_OK);
    refuse(edit(TOY_MOVE,9043,28,14,0),PLACE_INVALID);
    CHECK(!toy_take_rent(&q,&w,press(),9043) && day.kitchen.coins == coins && day.kitchen.xp == xp);
    CHECK(toy_take_rent(&q,&w,press(),9042) && !toy_take_rent(&q,&w,press(),9042));
    CHECK(day.kitchen.coins == coins+60 && day.kitchen.xp == xp+5 && day.toy_lots[0].rent == 8*HOUR);
    calendar(20281201,37LL*24*HOUR,SEASON_STARTED);
    CHECK(toy_begin(&q,&w) && q.goal == 2066);
    toy_quest_step(&q,&w,remaining,true);
    confirm(action(TOY_FINISH,9043));
    CHECK(day.kitchen.xp == xp+10 && day.toy_lots[1].rent == 24*HOUR);
    exchange(2068);
    calendar(20290107,0,SEASON_ENDED);
    exchange(2105);
    // An open goal, enough coins and legal space still cannot admit a sale
    // or an earlier receipt until the story resumes.
    CHECK(press().revision && q.goal == 2068);
    refuse(edit(TOY_PURCHASE,9044,28,14,0),PLACE_OK);
    CHECK(!toy_site(&q,&w,press(),TOY_EXISTING,9044));
    CHECK(!toy_site(&q,&w,press(),TOY_IN_STORAGE,9044));
}

static ToyResult cook(ToyVerb verb, int did, int unit)
{
    ToyPress p = press();
    ToyResult result = toy_cook(&q,&w,p,(ToyAction){verb,did,unit,p.serial});
    CHECK(result.status == TOY_DONE && toy_street_valid(&q,&w));
    return result;
}

static void make(int did)
{
    cook(TOY_START,did,0);
    toy_quest_step(&q,&w,toy_ticks(did),true);
    cook(TOY_COLLECT,did,0);
}

static void cookies(int who)
{
    make(9108);
    if (q.line) exchange(2072);
    make(9107);
    make(9106);
    make(9101);
    if (q.line) exchange(2074);
    cook(TOY_SERVE,9101,who);
}

static void plant(int slot, int did)
{
    refuse(edit(TOY_PURCHASE,did,38,12,0),PLACE_PLANKS);
    buy(did,street[slot],0,900,0,1);
    ToyStation station = did == 10010 ? TOY_TREE : TOY_BUSH;
    CHECK(q.kitchen.batch[station].ticks == 54000);
    toy_quest_step(&q,&w,12345,true);
    ToyKitchen kept = q.kitchen;
    refuse(action(TOY_STORE,did),PLACE_INVALID);
    refuse(edit(TOY_MOVE,did,38,12,0),PLACE_PLANKS);
    confirm(edit(TOY_MOVE,did,-3,street[slot].y,0));
    CHECK(SAME(kept,q.kitchen));
    toy_quest_step(&q,&w,54000-12345,true);
    int n = cook(TOY_COLLECT,did,0).count;
    CHECK(n >= (did == 10010 ? 6 : 3) && q.kitchen.batch[station].ticks == 54000);
}

static void chase(int target, ToyMotion end)
{
    CHECK(toy_motion(&q,&w,press(),TOY_APPROACH,TOY_DOUBLE,target));
    CHECK(toy_motion(&q,&w,press(),TOY_SHOULDER,TOY_DOUBLE,target));
    CHECK(toy_motion(&q,&w,press(),end,TOY_DOUBLE,target));
}

static void play(void)
{
    CHECK(toy_begin(&q,&w));
    exchange(2064);
    refuse(edit(TOY_PURCHASE,9042,-10,2,0),PLACE_OUTSIDE);
    refuse(edit(TOY_PURCHASE,9042,INT_MAX,INT_MAX,0),PLACE_OUTSIDE);
    refuse(edit(TOY_PURCHASE,9042,INT_MIN,INT_MIN,0),PLACE_OUTSIDE);
    refuse(edit(TOY_PURCHASE,9042,44,12,0),PLACE_OUTSIDE); // Only the first column is owned
    refuse(edit(TOY_PURCHASE,9042,3,17,0),PLACE_OCCUPIED);
    CHECK(city_pave(city,(Cell){-5,12},true));
    refuse(edit(TOY_PURCHASE,9042,-6,11,0),PLACE_PATH);
    buy(9042,street[0],0,1500,4,5);
    exchange(2066);
    // Sharing a placeholder with an ordinary lot doesn't prove ownership.
    CHECK(day_built(&day,GYM_LOT) && !toy_site_did(&day,&town,day_lot_index(&day,GYM_LOT)));
    refuse(action(TOY_EXISTING,9043),PLACE_INVALID);
    for (int f = 0; f < 4; ++f) {
        confirm(edit(TOY_MOVE,9042,-1,-1,f));
        CityRoute route = city_route(city,(Cell){-4,-3},1088);
        CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count);
        Cell end = route.hops[route.count-1];
        CHECK(f == 2 ? end.x == -2 : f == 3 ? end.y == -2 : end.x == 1 || end.y == 1);
        city_route_free(&route);
    }
    CHECK(!day.seam_lots && !city_pave(city,(Cell){-1,-1},true));
    refuse(edit(TOY_PURCHASE,9043,-3,-3,0),PLACE_OCCUPIED);
    refuse(edit(TOY_PURCHASE,9043,-8,-8,1),PLACE_INVALID);
    buy(9043,street[1],0,700,24,5);
    exchange(2068);
    buy(9044,street[2],0,1500,6,5);
    CHECK(day.toy_lots[2].rent == 12*HOUR);
    exchange(2070);
    cook(TOY_START,9108,0);
    toy_quest_step(&q,&w,1,true);
    confirm(action(TOY_STORE,9044));
    int rent = day.toy_lots[2].rent;
    toy_quest_step(&q,&w,HOUR,true);
    CHECK(day.toy_lots[2].rent == rent && q.kitchen.batch[TOY_CAFE].ticks == 899);
    confirm(edit(TOY_RESTORE,9044,-2,6,0));
    cook(TOY_CANCEL,9108,0);
    cookies(3048);
    exchange(2076);
    buy(20068,street[3],1,70,0,1);
    exchange(2078);
    cookies(3005);
    exchange(2080);
    plant(4,10010);
    exchange(2080999);
    make(9102);
    cook(TOY_SERVE,9102,3045);
    exchange(2081999);
    exchange(2082);
    const int elves[] = {3045,3046,3047,3048,3050};
    for (int i = 0; i < 5; ++i) cookies(elves[i]);
    exchange(2084);
    cook(TOY_HANDOFF,0,3050);
    make(9100);
    cook(TOY_SERVE,9100,3050);
    exchange(2086);
    cook(TOY_HANDOFF,0,0);
    for (int i = 0; i < 5; ++i) {
        make(9100);
        cook(TOY_SERVE,9100,elves[i]);
    }
    exchange(2088);
    for (int i = 0; q.goal != 2092111; ++i) {
        CHECK(i < 33);
        make(9115);
        make(9115);
        if (i == 0) exchange(2090);
        make(9008);
        make(9107);
        make(9103);
        cook(TOY_SERVE,9103,3047);
        if (i == 0) exchange(2092);
    }
    plant(5,10011);
    exchange(2094);
    buy(20070,street[7],1,150,0,1);
    buy(20069,street[6],0,50,0,1);
    buy(20071,street[8],1,50,0,1);
    exchange(2096);
    chase(3045,TOY_PAPER);
    exchange(2098);
    buy(9047,street[9],0,1200,24,25);
    exchange(2100);
    chase(9047,TOY_FRUITCAKE);
    exchange(2102);
    CHECK(!prize_count(&day,-1));
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(&day,WINTER_PLANT_2));
    CHECK(!prize_win(&day,SNOW_GLOBE));
    buy(20072,street[10],1,900,0,1);
    CHECK(toy_sites_placed(&day) == 11 && prizes_stored(&day,-1) == 256);
}

static void neighbors(void)
{
    CHECK(city_house_buy(city,&town,(Cell){3,3},0) == CITY_DYNAMIC);
    city_houses_away(city,HOUSE_BUILD,false);
    city_houses_step(city,HOUSE_DOOR,false);
    refuse(edit(TOY_MOVE,20072,3,3,0),PLACE_OCCUPIED);
    confirm(edit(TOY_MOVE,20072,5,3,0));
    refuse(edit(TOY_MOVE,20069,5,4,0),PLACE_OCCUPIED);
    confirm(edit(TOY_MOVE,20072,5,4,0)); // Changing sides frees the other step.
    confirm(edit(TOY_MOVE,20072,-4,10,1));
    CHECK(city_at(city,(Cell){3,3}) == CITY_DYNAMIC);
    refuse(edit(TOY_MOVE,20072,5,14,0),PLACE_OCCUPIED); // Last cell of 6x6 campus
    int school = day_lot_index(&day,SCHOOL_LOT);
    CHECK(city_check_story(city,&town,(Object){BOATING_SCHOOL,-3,10},school,0) == PLACE_OK);
    CHECK(day_move(&day,&town,school,(Cell){-3,10}) && city_sync_story(city,&town));
    refuse(edit(TOY_MOVE,20072,-3,15,0),PLACE_OCCUPIED);
    refuse(edit(TOY_MOVE,20072,2,15,0),PLACE_OCCUPIED);
    CHECK(day_move(&day,&town,school,(Cell){0,9}) && city_sync_story(city,&town));

    parcel(-2,1,false);
    Cell rock = {-18,9};
    while (rock.x < -9 && !city_obstacle(city,rock)) ++rock.x;
    CHECK(rock.x < -9);
    refuse(edit(TOY_MOVE,20072,rock.x,rock.y,0),PLACE_OCCUPIED);
    CHECK(city_start_clearing(city,&day,rock,0,(Kind)city_root_kind(city,rock),NULL));
    CHECK(!city_start_clearing(city,&day,(Cell){-4,10},0,CLAM,NULL));
    CHECK(!city_clear(city,(Cell){-4,10},0) && !city_cake_parts(city,&day,&town,(Cell){-4,10}));
    CHECK(!city_start_clearing(city,&day,(Cell){0,0},0,CLAM,NULL));
    CHECK(!day_road(&day,&town,(Cell){0,0},true) && !day_build(&day,&town,(Object){SIGN,0,0}));
    check_street();
}

static void mismatches(void)
{
    ToySiteEdit move = edit(TOY_MOVE,20072,-4,12,1);
    ToyWorld other = w;
    other.city = NULL;
    CHECK(!toy_street_valid(&q,&other) && toy_site_check(&q,&other,move) == PLACE_INVALID);
    FirstDay copy = day;
    other = w;
    other.day = &copy;
    CHECK(!toy_street_valid(&q,&other)); // Same bytes, wrong City owner
    ToyQuests bad = q;
    bad.placed ^= toy_site_bit(9044);
    CHECK(toy_quests_valid(&bad) && !toy_street_valid(&bad,&w));
    bad = q;
    bad.kitchen.batch[TOY_TREE] = (ToyBatch){0};
    CHECK(!toy_street_valid(&bad,&w));
    CHECK(!toy_site_did(&day,&town,-1) && !toy_site_did(&day,&town,INT_MAX));
    CHECK(toy_site_index(&day,&town,20075) == -1 && toy_site_slot(INT_MIN) == -1);
    refuse(action(TOY_STORE,20075),PLACE_INVALID);
    refuse(action(TOY_STORE,20081),PLACE_INVALID);
    refuse(action(TOY_STORE,20085),PLACE_INVALID);
    refuse(edit(TOY_STORE,9044,1,0,0),PLACE_INVALID);
    refuse(action((ToyPlacement)99,9042),PLACE_INVALID);

    // Wrong slot, illegal facing, false rent, stale layout, then missing
    // City publication. No failed confirmation may repair or charge for any.
    day.toy_lots[2].did = 9043;
    refuse(move,PLACE_INVALID);
    day = copy;
    day.toy_lots[9].facing = 1;
    refuse(move,PLACE_INVALID);
    day = copy;
    day.toy_lots[4].rent = 1;
    refuse(move,PLACE_INVALID);
    day = copy;
    int doll = toy_site_index(&day,&town,20072);
    ++town.objects[doll].x;
    refuse(move,PLACE_INVALID);
    --town.objects[doll].x;
    day.toy_lots[4].at = (Cell){38,12};
    CHECK(day_town(&day,&town) && !city_sync_story(city,&town));
    day = copy;
    day.toy_lots[10].at = (Cell){-3,10};
    CHECK(day_town(&day,&town));
    refuse(move,PLACE_INVALID);
    day = copy;
    CHECK(day_town(&day,&town));
    check_street();
}

// Open the second tree range through normal household progress. Keep the
// houses, trees and prizes in separate rows so every address is easy to check.
static void capacity(void)
{
    CityProgress goal = chain_goal(GRILL,1+CITY_GROWER_STEPS);
    for (int x = -2; city_home_count(city) < goal.homes; --x) {
        parcel(x,0,true);
        for (int i = 0; i < 9 && city_home_count(city) < goal.homes; ++i) {
            if (!city_work_slots(city,&day)) city_houses_away(city,HOUSE_BUILD,false);
            CHECK(city_house_buy(city,&town,(Cell){9*x+3*(i%3),3*(i/3)},0));
        }
    }
    city_houses_away(city,HOUSE_BUILD,false);
    city_houses_step(city,HOUSE_DOOR,false);
    city_wishes_init(city);
    for (uint64_t i = 0; i < goal.meals; ++i) {
        const CityHome *home = city_home(city,i%goal.homes);
        if (home->wish.wait) city_wishes_step(city,home->wish.wait,false);
        if (!civilian_hungry(home)) city_houses_step(city,2*HOUSE_DOOR+HOUSE_VISIT,false);
        day.kitchen.stock[home->wish.food] = 1;
        CHECK(city_deliver(city,home->fish,home->wish.offer,home->wish.food,NULL));
    }
    CHECK(city_orchard_capacity(city,&day) == TREE_LIMIT);
    for (int x = 0; x < 4; ++x) {
        parcel(x,4,true);
        parcel(x,5,true);
    }
    for (int i = 0; i < TREE_LIMIT; ++i)
        CHECK(city_begin_build(city,&day,&town,(Object){APPLE_TREE+i%4,i%36,36+i/36},0));
    for (int i = 0; i < LIGHT_LIMIT; ++i) CHECK(day_build(&day,&town,(Object){LANTERN,i,44}));
    for (int i = 0; i < PRIZE_LIMIT; ++i)
        CHECK(prize_place(&day,&town,i,(Object){WINTER_PLANT_2,i%32,45+i/32},i%2));
    CHECK(day_start(&day,0,LETTUCE) && city_sync_story(city,&town));
    check_street();
    CHECK(prizes_placed(&day) == 256 && day_trees(&day,-1) == 288 && day_lights(&day) == 24);
    CHECK(city_at(city,(Cell){35,43}) == 1087 && city_at(city,(Cell){3,17}) == 1048);
    CHECK(city_at(city,(Cell){23,44}) == 1047 && city_at(city,(Cell){-1,-1}) == 1088);
    CHECK(city_at(city,(Cell){-4,10}) == 1098 && city_at(city,(Cell){3,3}) == 4096);
    CityRecord order;
    CHECK(city_get(city,1280,&order) && order.type == CITY_ORDER && order.order.job.food == LETTUCE);
    for (int i = 0; i < 256; ++i) {
        CHECK(prize_index(&day,&town,i) == town.count-24-256+i);
        CHECK(city_at(city,(Cell){i%32,45+i/32}) == (CityId)(3840+i));
    }
    refuse(edit(TOY_MOVE,20072,35,43,0),PLACE_OCCUPIED);
    refuse(edit(TOY_MOVE,20072,31,52,0),PLACE_OCCUPIED);
    CHECK(prize_store(&day,&town,0) && city_sync_story(city,&town));
    CHECK(!city_at(city,(Cell){0,45}) && city_at(city,(Cell){31,52}) == 4095);
    CHECK(prize_place(&day,&town,0,(Object){WINTER_PLANT_2,0,45},0) && city_sync_story(city,&town));
    check_street();
}

static void storage(void)
{
    FirstDay before = day;
    ToyKitchen kitchen = q.kitchen;
    Town was = town;
    int kept = 0;
    for (int i = 0; i < TOY_SITES; ++i) {
        int did = ids[i], index = toy_site_index(&day,&town,did);
        ToyLot lot = day.toy_lots[i];
        int turns = i == 0 ? 4 : i == 3 || (i >= 6 && i <= 8) || i == 10 ? 2 : 1;
        CHECK(!day_move_facing(&day,&town,index,(Cell){-5,5},0));
        refuse(edit(TOY_MOVE,did,lot.at.x,lot.at.y,turns),PLACE_INVALID);
        refuse(edit(TOY_MOVE,did,lot.at.x,lot.at.y,-1),PLACE_INVALID);
        confirm(edit(TOY_MOVE,did,-5,5,turns-1));
        confirm(edit(TOY_MOVE,did,lot.at.x,lot.at.y,lot.facing));
        if (i == 0 || i == 1 || i == 4 || i == 5) {
            refuse(action(TOY_STORE,did),PLACE_INVALID);
            continue;
        }
        confirm(action(TOY_STORE,did));
        ++kept;
        CHECK(!city_at(city,lot.at) && city_step_cost(city,lot.at));
        CHECK(day.toy_lots[i].facing == lot.facing && town.count == was.count-kept);
        refuse(action(TOY_STORE,did),PLACE_INVALID);
        refuse(edit(TOY_PURCHASE,did,lot.at.x,lot.at.y,0),PLACE_INVALID);
        refuse(edit(TOY_RESTORE,did,0,45,0),PLACE_OCCUPIED);
        CHECK(city_at(city,(Cell){0,45}) == 3840 && city_at(city,(Cell){31,52}) == 4095);
    }
    CHECK(kept == 7 && toy_sites_placed(&day) == 4);
    for (int i = TOY_SITES-1; i >= 0; --i) {
        ToyLot lot = before.toy_lots[i];
        if (!day.toy_lots[i].placed) confirm(edit(TOY_RESTORE,ids[i],lot.at.x,lot.at.y,lot.facing));
    }
    CHECK(SAME(before,day) && SAME(was,town) && SAME(kitchen,q.kitchen));
}

static void rent(void)
{
    const int slots[] = {0,1,2,9}, coins[] = {60,120,105,180}, xp[] = {5,10,6,10}, hours[] = {8,24,12,24};
    ToyPress early = press();
    toy_quest_step(&q,&w,24*HOUR,true);
    CHECK(!toy_take_rent(&q,&w,early,9042) && !toy_take_rent(&q,&w,press(),20072));
    ToyKitchen kept = q.kitchen;
    int saved = day.kitchen.coins, start = day.kitchen.xp;
    day.kitchen.coins = INT_MAX;
    CHECK(!toy_take_rent(&q,&w,press(),9042) && !day.toy_lots[0].rent && day.kitchen.xp == start);
    day.kitchen.coins = saved;
    day.kitchen.xp = INT_MAX;
    CHECK(!toy_take_rent(&q,&w,press(),9042) && !day.toy_lots[0].rent && day.kitchen.coins == saved);
    day.kitchen.xp = start;
    for (int i = 0; i < 4; ++i) {
        int slot = slots[i], did = ids[slot], c = day.kitchen.coins, x = day.kitchen.xp;
        ToyPress p = press();
        CHECK(toy_take_rent(&q,&w,p,did) && !toy_take_rent(&q,&w,p,did));
        CHECK(!toy_take_rent(&q,&w,press(),did) && day.toy_lots[slot].rent == hours[i]*HOUR);
        CHECK(day.kitchen.coins == c+coins[i] && day.kitchen.xp == x+xp[i]);
    }
    CHECK(SAME(kept,q.kitchen));
}

static void closed_adventure(void)
{
    ToyPress p = press();
    CHECK(toy_property_current(&q,&w,p) && !toy_current(&q,&w,p));
    ToyQuests before = q;
    FirstDay old = day;
    ToyAccess a = toy_orders(&q,&w,TOY_FRAN);
    CHECK(!a.unit && !a.wish && !a.left && !toy_offer(&q,&w,TOY_PEANUTS));
    for (int i = 0; i < TOY_STATIONS; ++i) CHECK(!a.open[i]);
    ToyAction attempts[] = {
        {TOY_START,TOY_PEANUTS,0,p.serial}, {TOY_CANCEL,TOY_CINNAMON,0,p.serial},
        {TOY_COLLECT,TOY_CRANBERRIES,0,p.serial}, {TOY_HANDOFF,0,TOY_FRAN,p.serial}
    };
    for (size_t i = 0; i < sizeof attempts/sizeof *attempts; ++i)
        CHECK(toy_cook(&q,&w,p,attempts[i]).status == TOY_REFUSED);
    CHECK(!toy_motion(&q,&w,p,TOY_APPROACH,TOY_DOUBLE,TOY_DOLL));
    if (q.phase == TOY_RETIRED || !w.left) CHECK(!toy_begin(&q,&w));
    CHECK(!toy_speak(&q,&w) && SAME(q,before) && SAME(day,old));
}

static void paused_street(void)
{
    calendar(20270106,2,SEASON_SAME);
    cook(TOY_COLLECT,TOY_CHESTNUTS,0);
    cook(TOY_START,TOY_CINNAMON,0);
    toy_quest_step(&q,&w,HOUR,false);
    CHECK(q.phase == TOY_TIMEOUT && q.kitchen.batch[TOY_CAFE].ticks == 898);
    CHECK(q.kitchen.batch[TOY_TREE].ticks == 53998 && !q.kitchen.batch[TOY_BUSH].ticks);
    calendar(20270107,0,SEASON_ENDED);
    CHECK(!city_at(city,(Cell){3,17}) && city_at(city,street[10]) == 1098);
    exchange(2105);
    closed_adventure();
    storage();
    // Store the café with rent ready and the dock halfway through its cycle.
    ToyKitchen kept = q.kitchen;
    toy_quest_step(&q,&w,11*HOUR,false);
    confirm(action(TOY_STORE,9044));
    confirm(action(TOY_STORE,9047));
    CHECK(!city_at(city,street[2]) && !city_at(city,street[9]));
    toy_quest_step(&q,&w,365LL*24*HOUR,false);
    CHECK(!day.toy_lots[2].rent && day.toy_lots[9].rent == 12*HOUR);
    CHECK(!toy_take_rent(&q,&w,press(),9044));
    confirm(edit(TOY_RESTORE,9047,35,12,0));
    confirm(edit(TOY_RESTORE,9044,-2,6,0));
    CHECK(toy_take_rent(&q,&w,press(),9044) && !toy_take_rent(&q,&w,press(),9044));
    toy_quest_step(&q,&w,12*HOUR-1,false);
    CHECK(day.toy_lots[2].rent == 1 && day.toy_lots[9].rent == 1);
    ToyPress early = press();
    toy_quest_step(&q,&w,1,false);
    CHECK(!toy_take_rent(&q,&w,early,9047) && !day.toy_lots[2].rent && !day.toy_lots[9].rent);
    CHECK(toy_take_rent(&q,&w,press(),9047) && toy_take_rent(&q,&w,press(),9044));
    CHECK(q.phase == TOY_PAUSED && q.earned == 3 && SAME(kept,q.kitchen));
    calendar(20281201,37LL*24*HOUR,SEASON_STARTED);
    closed_adventure();
    CHECK(toy_begin(&q,&w) && q.goal == 2102 && !q.line && SAME(kept,q.kitchen));
    cook(TOY_CANCEL,TOY_CINNAMON,0);
    rent();
}

static void retirement(void)
{
    // Rent becoming ready invalidates ordinary presses, but the shoulder
    // and capture callbacks still refer to the same staged shot.
    toy_quest_step(&q,&w,8*HOUR-1,true);
    calendar(20290106,4*HOUR+2,SEASON_SAME);
    CHECK(toy_motion(&q,&w,press(),TOY_APPROACH,TOY_DOUBLE,TOY_DOLL));
    ToyPress hit = press();
    toy_quest_step(&q,&w,1,true);
    CHECK(!day.toy_lots[0].rent && !toy_take_rent(&q,&w,hit,9042));
    CHECK(toy_motion(&q,&w,hit,TOY_SHOULDER,TOY_DOUBLE,TOY_DOLL));
    ToyPress caught = press();
    toy_quest_step(&q,&w,4*HOUR,true);
    CHECK(!day.toy_lots[2].rent && !toy_site_confirm(&q,&w,caught,action(TOY_STORE,9044)));
    CHECK(toy_motion(&q,&w,caught,TOY_CATCH,TOY_DOUBLE,TOY_DOLL));
    CHECK(w.left == 1 && q.phase == TOY_CAPTURED && q.line == 744);
    ToyQuests bad = q;
    bad.placed &= ~toy_site_bit(TOY_DOLL);
    CHECK(!toy_quests_valid(&bad));
    refuse(action(TOY_STORE,TOY_DOLL),PLACE_OK);
    CHECK(toy_speak(&q,&w) == 744 && toy_ack(&q,&w,press(),744));
    ToyPress page = press();
    toy_quest_step(&q,&w,1,false);
    calendar(20290107,0,SEASON_ENDED);
    CHECK(!toy_ack(&q,&w,page,745) && toy_speak(&q,&w) == 745);
    CHECK(!toy_take_rent(&q,&w,press(),9042));
    refuse(action(TOY_STORE,TOY_DOLL),PLACE_OK);
    exchange(2103);
    CHECK(q.phase == TOY_CAPTURED && q.line == 759);
    refuse(action(TOY_STORE,TOY_DOLL),PLACE_OK);
    exchange(2104);
    CHECK(q.phase == TOY_RETIRED && q.earned == 7 && q.paid == 7 && !q.given);
    closed_adventure();
    storage();
    rent();
}

static void retired_street(void)
{
    toy_quest_step(&q,&w,8*HOUR,false);
    ToyPress old = press();
    w.covered = true;
    CHECK(!press().revision && !toy_take_rent(&q,&w,old,9042));
    w.covered = false;
    CHECK(!toy_take_rent(&q,&w,old,9042));
    old = press();
    w.priority = true;
    CHECK(!toy_site_confirm(&q,&w,old,action(TOY_STORE,TOY_DOLL)));
    w.priority = false;
    CHECK(!toy_site_confirm(&q,&w,old,action(TOY_STORE,TOY_DOLL)));
    confirm(edit(TOY_MOVE,9042,-1,-1,2));
    CHECK(!day.toy_lots[0].rent && toy_take_rent(&q,&w,press(),9042));

    ToyLot doll = day.toy_lots[10];
    ToyKitchen kept = q.kitchen;
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    confirm(action(TOY_STORE,TOY_DOLL));
    CHECK(!city_at(city,doll.at) && day.toy_lots[10].did == TOY_DOLL && day.toy_lots[10].built);
    CHECK((q.owned & q.built & toy_site_bit(TOY_DOLL)) && !(q.placed & toy_site_bit(TOY_DOLL)));
    toy_quest_step(&q,&w,328LL*24*HOUR,false);
    calendar(20291201,37LL*24*HOUR,SEASON_STARTED);
    closed_adventure();
    confirm(edit(TOY_RESTORE,TOY_DOLL,doll.at.x,doll.at.y,doll.facing));
    CHECK(SAME(doll,day.toy_lots[10]) && city_at(city,doll.at) == 1098);
    CHECK(q.phase == TOY_RETIRED && q.earned == 7 && q.paid == 7 && !q.given);
    CHECK(!toy_settle(&q,&day) && !toy_speak(&q,&w) && SAME(kept,q.kitchen));
    CHECK(day.kitchen.coins == coins && day.kitchen.xp == xp);
    CHECK(toy_take_rent(&q,&w,press(),9042) && !toy_take_rent(&q,&w,press(),9042));
    CHECK(day.kitchen.coins == coins+60 && day.kitchen.xp == xp+5);
    check_street();
}

int main(void)
{
    original_map();
    for (int fast = 0; fast <= 1; ++fast)
        for (int remaining = 0; remaining <= 1; ++remaining)
            for (int split = 0; split <= 1; ++split) winter_boundary(fast,remaining,split);
    setup();
    residents();
    venue();
    city = w.city = city_import(&day,11);
    CHECK(city && city_attach(city,&day));
    parcel(-1,1,true);
    parcel(-1,0,true);
    parcel(-1,-1,true);
    parcel(0,-1,true);
    parcel(4,1,true);
    play();
    neighbors();
    mismatches();
    capacity();
    storage();
    rent();
    paused_street();
    retirement();
    retired_street();
    city_free(city);
    return 0;
}
