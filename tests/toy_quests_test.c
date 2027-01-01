/* HEX-791: no goal, inventory, mood or discovery writes on either route.
 * Only the map, visitor animation and future prize store need adapters. */
#include "core/toy_progress.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/prizes.h"
#include "core/season.h"
#include "core/selling.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s (goal %d line %d serial %u)\n", \
            __FILE__,__LINE__,#expr,q.goal,q.line,q.kitchen.serial); exit(1); \
} } while (0)
#define SAME(x,y) (memcmp(&(x),&(y),sizeof(x)) == 0)

static FirstDay day;
static Town town;
static ToyQuests q;
static ToyWorld w;
static const int elves[] = {3045,3046,3047,3048,3050};
static bool trace;
static struct {
    int seed, speed, ticks, pages, groups, quiet, costs, income, taps, sites, finishes;
} run;

static void log_action(int goal, const char *verb, int did, int unit, int learned)
{
    if (trace)
        printf("%d\t%d\t%d\t%d\t%u\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%u\t%d\t%d\t%d\t%d\n",
               run.seed,run.speed,run.ticks,goal,q.kitchen.serial,verb,did,unit,
               day.kitchen.coins,day.kitchen.xp,day.jelly,learned,q.kitchen.learned,
               q.kitchen.random,q.kitchen.misses,q.kitchen.irritable,q.earned,q.phase);
}

static void boundaries(void)
{
    int rows[772] = {0}, lines = 0;
    for (int i = 0; i < TOY_GOALS; ++i) {
        const ToyGoal *g = &toy_goals[i];
        CHECK(!i || toy_goals[i-1].finish_row < g->start_row);
        CHECK(g->finish_row == g->start_row+1);
        ++rows[g->start_row];
        ++rows[g->finish_row];
    }
    for (int i = 0; i < TOY_EPISODES; ++i) {
        ++rows[toy_episodes[i].start_row];
        ++rows[toy_episodes[i].finish_row];
    }
    for (int i = 0; i < TOY_GROUPS; ++i) {
        const ToyGroup *g = &toy_groups[i];
        CHECK(!i || toy_groups[i-1].last < g->first);
        for (int j = g->first; j <= g->last; ++j) {
            ++rows[j];
            ++lines;
            CHECK(toy_group(j) == g);
        }
    }
    for (int j = 590; j <= 771; ++j) CHECK(rows[j] == 1);
    CHECK(lines == 132 && !toy_group(690) && !toy_group(691));
    CHECK(toy_group(659)->text_id == 2082 && toy_group(661)->text_number == 2);
    CHECK(toy_group(745)->text_number == 12 && toy_group(759)->text_number == 26);
    CHECK(toy_group(771)->text_id == 2102 && toy_group(771)->text_number == 38);
}

static ToyPress press(void) { return toy_press(&q,&w); }

// Pair the ordinary Story image and trial payload in memory. Publish neither
// until both decode. The simulated calendar supplies today and left separately.
typedef struct {
    uint8_t story[DAY_SAVE_BYTES], progress[TOY_PROGRESS_BYTES];
    size_t size, bytes;
} Pair;

static void save_pair(Pair *pair)
{
    pair->size = day_encode(&day,pair->story);
    pair->bytes = toy_progress_write(&q,pair->progress,sizeof pair->progress);
    CHECK(pair->size && pair->bytes == (q.phase == TOY_NEW ? 0 : TOY_PROGRESS_BYTES));
}

static bool load_pair(const Pair *pair)
{
    ToyQuests next = {.revision=q.revision};
    FirstDay restored;
    Town map;
    if (pair->bytes) {
        if (!toy_progress_read(&next,pair->progress,pair->bytes)) return false;
    } else toy_interrupt(&next); // No part in this town.
    if (!day_decode(&restored,pair->story,pair->size) || !day_town(&restored,&map)) return false;
    day = restored;
    town = map;
    q = next;
    w = (ToyWorld){.day=&day,.town=&town,.today=w.today,.left=w.left};
    toy_sync(&q,&w);
    return true;
}

static void reopen(void)
{
    static Pair before, after;
    uint64_t revision = q.revision;
    save_pair(&before);
    CHECK(load_pair(&before) && day_valid(&day) && toy_quests_valid(&q));
    CHECK(q.revision > revision && !q.readiness && q.chase == TOY_HIDDEN && !q.target);
    save_pair(&after);
    CHECK(before.size == after.size && !memcmp(before.story,after.story,before.size));
    CHECK(before.bytes == after.bytes && !memcmp(before.progress,after.progress,before.bytes));
}

static void setup(int seed, int speed)
{
    memset(&run,0,sizeof run);
    run.seed = seed;
    run.speed = speed;
    q = (ToyQuests){0};
    day_init(&day);
    day.kitchen.coins = 25000;
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,20,21}) && day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}) && day_expand(&day,1));
    CHECK(day_start_clearing(&day,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&day,&town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&day,&town,(Object){MOAI,10,1}));
    day.kitchen.xp = 1875;
    day.kitchen.coins = 18000;
    day.random = 0x9e3779b9u ^ seed;
    w = (ToyWorld){.day=&day,.town=&town,.today=20270106,.left=86400*SIM_HZ};
    CHECK(day_valid(&day) && town_level(day.kitchen.xp).number == 8 && day.jelly == 21);
    CHECK(!day_built(&day,JUICE_LOT) && !day_recipe(&day,APPLE));
    CHECK(toy_quests_valid(&q) && toy_prerequisites(&w) && !toy_begin(&q,&w));
    ToyQuests bad = {.kitchen.stock={1}};
    CHECK(!toy_quests_valid(&bad));
    CHECK(season_date(&day,w.today) == SEASON_STARTED && season_untold(&day));
    CHECK(!toy_begin(&q,&w));
    season_told(&day);
    CHECK(day_valid(&day) && !season_untold(&day));
}

static void switch_towns(void)
{
    static Pair a, b, empty;
    setup(192,1);
    save_pair(&empty);
    CHECK(!empty.bytes && toy_begin(&q,&w) && toy_speak(&q,&w) == 590);
    save_pair(&b);
    CHECK(empty.size == b.size && !memcmp(empty.story,b.story,b.size));
    setup(165,1);
    CHECK(toy_begin(&q,&w) && toy_speak(&q,&w) == 590);
    save_pair(&a);
    CHECK(!memcmp(a.progress,b.progress,b.bytes) && memcmp(a.story,b.story,b.size));
    ToyPress first = press();
    ToyQuests here = q;
    FirstDay old = day;
    --b.bytes;
    CHECK(!load_pair(&b) && SAME(q,here) && SAME(day,old));
    ++b.bytes;
    --b.size;
    CHECK(!load_pair(&b) && SAME(q,here) && SAME(day,old));
    ++b.size;
    CHECK(load_pair(&b) && day.random != old.random && toy_speak(&q,&w) == 590);
    CHECK(!toy_ack(&q,&w,first,590));
    ToyPress second = press();
    CHECK(load_pair(&a) && day.random == old.random && toy_speak(&q,&w) == 590);
    CHECK(!toy_ack(&q,&w,first,590) && !toy_ack(&q,&w,second,590));
    CHECK(toy_ack(&q,&w,press(),590));
    CHECK(load_pair(&empty) && q.phase == TOY_NEW && toy_begin(&q,&w));
    CHECK(toy_speak(&q,&w) == 590 && !toy_ack(&q,&w,first,590) && !toy_ack(&q,&w,second,590));
    CHECK(toy_ack(&q,&w,press(),590));
}

static void advance(int ticks)
{
    CHECK(ticks >= 0);
    day_production_step(&day,ticks,run.speed == 20);
    toy_quest_step(&q,&w,ticks,true);
    run.ticks += ticks;
    CHECK(toy_quests_valid(&q));
}

static void exchange(int scene)
{
    if (q.quiet) {
        run.quiet += q.quiet;
        advance(q.quiet-1);
        CHECK(!toy_speak(&q,&w));
        advance(1);
    }
    int row = toy_speak(&q,&w);
    const ToyGroup *g = toy_group(row);
    CHECK(g && g->scene == scene);
    CHECK(!toy_ack(&q,&w,press(),row+1));
    ++run.groups;
    for (; row <= g->last; ++row) {
        CHECK(toy_speak(&q,&w) == row && toy_speak(&q,&w) == row);
        ToyPress p = press();
        reopen();
        CHECK(toy_speak(&q,&w) == row && !toy_ack(&q,&w,p,row));
        p = press();
        CHECK(toy_ack(&q,&w,p,row) && !toy_ack(&q,&w,p,row));
        CHECK(toy_quests_valid(&q));
        ++run.pages;
        log_action(scene,"line",row,0,0);
    }
    CHECK(!q.reading && q.quiet == TOY_QUIET && !toy_speak(&q,&w));
}

static bool site(ToyPlacement event, int did)
{
    return toy_site(&q,&w,press(),event,did);
}

static void place(int did, int cost, int minutes)
{
    int goal = q.goal, coins = day.kitchen.coins, xp = day.kitchen.xp;
    ToyPress p = press();
    CHECK(toy_site(&q,&w,p,TOY_PURCHASE,did));
    CHECK(!toy_site(&q,&w,p,TOY_PURCHASE,did) && !site(TOY_PURCHASE,did));
    CHECK(toy_quests_valid(&q) && q.build_ticks == minutes*60*SIM_HZ);
    CHECK(day.kitchen.coins == coins-cost+level_rewards(xp,day.kitchen.xp).coins);
    CHECK(day.kitchen.xp == xp+!minutes);
    run.costs += cost;
    ++run.sites;
    log_action(goal,did == 10010 || did == 10011 ? "start" : "place",did,0,0);
    reopen();
    if (!minutes) return;
    advance(q.build_ticks-1);
    CHECK(q.goal == goal && !site(TOY_FINISH,did));
    p = press();
    advance(1);
    CHECK(!toy_site(&q,&w,p,TOY_FINISH,did));
    p = press();
    reopen();
    CHECK(!toy_site(&q,&w,p,TOY_FINISH,did));
    CHECK(!site(TOY_FINISH,20075) && site(TOY_FINISH,did) && !site(TOY_FINISH,did));
    CHECK(toy_quests_valid(&q));
    ++run.finishes;
    log_action(goal,"finish",did,0,0);
}

static ToyResult act(ToyPress p, ToyVerb verb, int did, int unit)
{
    return toy_cook(&q,&w,p,(ToyAction){verb,did,unit,p.serial});
}

static void refuse(ToyVerb verb, int did, int unit)
{
    ToyPress p = press();
    ToyQuests before = q;
    FirstDay old = day;
    CHECK(act(p,verb,did,unit).status == TOY_REFUSED);
    CHECK(SAME(before,q) && SAME(old,day));
}

static ToyResult commit(ToyVerb verb, int did, int unit)
{
    static const char *names[] = {"start","cancel","collect","handoff","serve"};
    int goal = q.goal;
    ToyPress p = press();
    ToyResult r = act(p,verb,did,unit);
    CHECK(r.status == TOY_DONE && q.kitchen.serial == p.serial+1 && toy_quests_valid(&q));
    CHECK(act(p,verb,did,unit).status == TOY_REFUSED);
    reopen();
    if (verb == TOY_START) run.costs += toy_recipe(did)->price;
    run.income += r.paid.coins;
    log_action(goal,names[verb],did,unit,r.learned);
    return r;
}

static void start(int did)
{
    CHECK(toy_offer(&q,&w,did));
    commit(TOY_START,did,0);
    CHECK(!toy_offer(&q,&w,did));
    refuse(TOY_COLLECT,did,0);
}

static int collect(int did) { return commit(TOY_COLLECT,did,0).count; }

static void make(int did)
{
    start(did);
    advance(toy_ticks(did)-1);
    refuse(TOY_COLLECT,did,0);
    advance(1);
    CHECK(collect(did) == 1);
}

static ToyResult serve(int did, int unit)
{
    ToyAccess a = toy_orders(&q,&w,unit);
    CHECK(a.wish == did && a.unit == unit);
    ToyResult r = commit(TOY_SERVE,did,unit);
    CHECK(r.count == 1 && r.paid.coins == toy_recipe(did)->coins);
    return r;
}

static void cookies(int who)
{
    bool first = q.goal == 2070;
    start(9108);
    if (!first) start(9106);
    advance(900);
    collect(9108);
    if (first) {
        CHECK(q.goal == 2072);
        refuse(TOY_START,9106,0);
        exchange(2072);
        start(9106);
    }
    make(9107);
    collect(9106);
    start(9101);
    advance(900);
    CHECK(q.goal != 2074 && !q.line);
    collect(9101);
    if (first) exchange(2074);
    refuse(TOY_SERVE,9101,who == 3005 ? 3045 : 3005);
    refuse(TOY_SERVE,9101,3044);
    CHECK(!serve(9101,who).learned);
}

static void close_winter(void)
{
    w.today = (q.opened/10000+1)*10000+107;
    w.left = 0;
    CHECK(season_date(&day,w.today) == SEASON_ENDED);
    toy_sync(&q,&w);
    log_action(q.goal,"closed",q.line,0,0);
    CHECK(day_town(&day,&town));
    if (season_untold(&day)) {
        if (!q.reading) CHECK(!toy_speak(&q,&w));
        season_told(&day);
    }
    CHECK(!season_untold(&day) && toy_quests_valid(&q));
}

static void renew(void)
{
    CHECK(q.phase == TOY_TIMEOUT);
    int goal = q.goal, row = q.line, count = q.count;
    ToyKitchen kept = q.kitchen;
    exchange(2105);
    CHECK(q.phase == TOY_PAUSED && !toy_begin(&q,&w));
    reopen();
    toy_quest_step(&q,&w,INT64_MAX,false);
    CHECK(!toy_speak(&q,&w) && SAME(kept,q.kitchen));
    w.today = q.opened+10000;
    w.left = 37LL*86400*SIM_HZ;
    CHECK(season_date(&day,w.today) == SEASON_STARTED && !toy_begin(&q,&w));
    season_told(&day);
    CHECK(toy_begin(&q,&w) && q.goal == goal && q.line == row && q.count == count);
    CHECK(SAME(kept,q.kitchen) && !toy_begin(&q,&w));
    log_action(q.goal,"renewed",q.line,0,0);
}

static void cheer(bool interrupt)
{
    exchange(2084);
    refuse(TOY_HANDOFF,0,3044);
    refuse(TOY_HANDOFF,0,3049);
    refuse(TOY_HANDOFF,0,0);
    commit(TOY_HANDOFF,0,3050);
    reopen();
    CHECK(q.kitchen.irritable == 16);
    make(9100);
    refuse(TOY_SERVE,9100,3046);
    CHECK(!serve(9100,3050).paid.coins);
    exchange(2086);
    refuse(TOY_HANDOFF,0,3050);
    commit(TOY_HANDOFF,0,0);
    CHECK(q.kitchen.irritable == 31);
    for (int i = 4; i >= 0; --i) {
        make(9100);
        if (i == 2) {
            if (interrupt) {
                close_winter();
                renew();
            } else reopen();
            CHECK(q.kitchen.irritable == 7 && q.kitchen.wave == 2);
        }
        refuse(TOY_HANDOFF,0,0);
        if (i < 4) refuse(TOY_SERVE,9100,elves[i+1]);
        CHECK(toy_irritable(&q.kitchen,elves[i]));
        CHECK(!serve(9100,elves[i]).paid.coins && !toy_irritable(&q.kitchen,elves[i]));
    }
    CHECK(q.goal == 2088 && q.kitchen.wave == 2 && !q.kitchen.irritable);
}

static void lessons(bool interrupt)
{
    CHECK(toy_begin(&q,&w));
    CHECK(!site(TOY_PURCHASE,9042) && !toy_begin(&q,&w));
    exchange(2064);
    CHECK(!q.earned && !site(TOY_PURCHASE,9043));
    place(9042,1500,4);
    exchange(2066);
    place(9043,700,24);
    exchange(2068);
    CHECK(!q.earned);
    place(9044,1500,6);
    CHECK(q.earned == 1 && q.paid == 1 && toy_owed_prize(&q,0) == 20075);
    exchange(2070);
    refuse(TOY_START,9101,0);
    refuse(TOY_START,9115,0);
    cookies(3048);
    exchange(2076);
    CHECK(!site(TOY_PURCHASE,20069));
    place(20068,70,0);
    exchange(2078);
    cookies(3005);
    exchange(2080);
    refuse(TOY_START,10010,0);
    CHECK(!site(TOY_EXISTING,10010));
    place(10010,900,0);
    refuse(TOY_CANCEL,10010,0);
    advance(12345);
    reopen();
    CHECK(q.goal == 2080 && q.kitchen.batch[TOY_TREE].ticks == 54000-12345);
    advance(54000-12345);
    int chestnuts = collect(10010);
    CHECK(chestnuts >= 6 && chestnuts <= 9);
    exchange(2080999);
    make(9102);
    CHECK(q.goal == 2080999 && !q.line && toy_stock(&q.kitchen,10010) == chestnuts-3);
    refuse(TOY_SERVE,9102,3005);
    serve(9102,3045);
    CHECK(q.earned == 1 && q.line == 659 && q.goal == 2080999);
    if (interrupt) close_winter();
    exchange(2081999);
    CHECK(q.earned == 3 && q.paid == 3 && toy_owed_prize(&q,1) == 20081);
    if (interrupt) renew();
    exchange(2082);
    for (int i = 0; i < 5; ++i) {
        CHECK(q.goal == 2082 && q.count == i);
        cookies(elves[i]);
    }
    cheer(interrupt);
}

static ToyResult last_order(void)
{
    // Keep an unpaid guaranteed card, with the same unit, after winter closes.
    int coins = day.kitchen.coins;
    day.kitchen.coins = INT_MAX;
    ToyPress p = press();
    CHECK(act(p,TOY_SERVE,9103,3047).status == TOY_OWED);
    ToyKitchen debt = q.kitchen;
    reopen();
    CHECK(SAME(q.kitchen,debt));
    ToyPendingOrders pending;
    CHECK(!toy_orders_finished(&q,&pending) && !pending.batches);
    CHECK(pending.delivery == TOY_BRITTLE && pending.recipient == 3047);
    CHECK(debt.owed_recipe && debt.owed_bonus && debt.misses == 2 && toy_stock(&debt,9103) == 1);
    CHECK(q.goal == 2092 && p.serial == debt.serial && toy_quests_valid(&q));
    log_action(q.goal,"owed",debt.owed_dish,debt.owed_unit,debt.owed_recipe);
    CHECK(act(p,TOY_SERVE,9103,3047).status == TOY_REFUSED);
    CHECK(act(press(),TOY_SERVE,9103,3047).status == TOY_OWED && SAME(debt,q.kitchen));
    refuse(TOY_SERVE,9103,3048);
    close_winter();
    refuse(TOY_SERVE,9103,3047);
    renew();
    day.kitchen.coins = coins;
    CHECK(SAME(debt,q.kitchen));
    CHECK(!toy_orders_finished(&q,NULL));
    ToyResult r = serve(9103,3047);
    CHECK(toy_orders_finished(&q,NULL));
    CHECK(q.kitchen.random == debt.random && r.learned == debt.owed_recipe);
    CHECK(!q.kitchen.owed_unit && !toy_stock(&q.kitchen,9103));
    return r;
}

static void brittle(int i, int n)
{
    if (i > 1) collect(9115);
    start(9115);
    make(9008);
    make(9107);
    refuse(TOY_START,9103,0);
    advance(1800);
    collect(9115);
    if (i == 1) {
        CHECK(q.goal == 2088 && q.count == 1);
        make(9115);
        refuse(TOY_START,9103,0);
        exchange(2090);
        CHECK(town_level(day.kitchen.xp).number < 13);
    }
    CHECK(q.goal == (i == 1 ? 2090 : 2092) && !site(TOY_PURCHASE,10011));
    start(9103);
    if (i < n) start(9115); // Grow the next batch during the two-minute cook.
    advance(3600);
    collect(9103);
}

static void discoveries(int n, bool interrupt)
{
    exchange(2088);
    for (int i = 1; i <= n; ++i) {
        brittle(i,n);
        int mask = q.kitchen.learned, misses = q.kitchen.misses;
        if (misses == 2) reopen();
        refuse(TOY_SERVE,9103,3049);
        ToyResult r = interrupt && i == n ? last_order() : serve(9103,3047);
        CHECK((q.kitchen.learned == TOY_ALL) == (i == n));
        if (r.learned) CHECK(toy_learned(&q.kitchen,r.learned) && !q.kitchen.misses);
        else CHECK(q.kitchen.learned == mask && q.kitchen.misses == misses+1 && misses < 2);
        if (n == 33) CHECK((r.learned != 0) == (i%3 == 0));
        if (i == 1) exchange(2092);
    }
    CHECK(q.goal == 2092111 && !q.line && !toy_speak(&q,&w));
    CHECK(!day_built(&day,JUICE_LOT) && !day_recipe(&day,APPLE));
    CHECK(q.kitchen.serial == (n == 28 ? 396u : 451u));
    place(10011,900,0);
    advance(54000);
    CHECK(q.goal == 2092111 && collect(10011) == (n == 28 ? 4 : 3));
}

static void owed_with_batches(void)
{
    // Seed 165's 25th serving earns Sugar Plum and three jelly. Keep the
    // same delivery alongside a ready pickup and a paused café batch.
    setup(165,1);
    lessons(false);
    exchange(2088);
    for (int i = 1; i <= 25; ++i) {
        brittle(i,28);
        if (i == 2) {
            // A drawn miss still owes the bonus. The delivery keeps its
            // serial until the portion and payout can both be committed.
            int coins = day.kitchen.coins;
            day.kitchen.coins = INT_MAX;
            ToyPress order = press();
            CHECK(act(order,TOY_SERVE,TOY_BRITTLE,3047).status == TOY_OWED);
            uint32_t drawn = q.kitchen.random;
            reopen();
            CHECK(!q.kitchen.owed_recipe && q.kitchen.owed_bonus == 3 && !q.kitchen.misses);
            CHECK(q.kitchen.serial == order.serial && q.kitchen.random == drawn);
            day.kitchen.coins = coins;
            CHECK(act(order,TOY_SERVE,TOY_BRITTLE,3047).status == TOY_REFUSED);
            ToyResult paid = serve(TOY_BRITTLE,3047);
            CHECK(!paid.learned && paid.paid.xp == 16 && q.kitchen.misses == 1);
            CHECK(q.kitchen.random == drawn);
            continue;
        }
        if (i < 25) serve(TOY_BRITTLE,3047);
        if (i == 1) exchange(2092);
    }
    start(TOY_SALT);
    CHECK(site(TOY_STORE,TOY_CAFE_SITE));
    day.jelly = INT_MAX;
    ToyPress old = press();
    CHECK(act(old,TOY_SERVE,TOY_BRITTLE,3047).status == TOY_OWED);
    ToyKitchen debt = q.kitchen;
    CHECK(debt.owed_recipe == 9127 && debt.owed_bonus == 4 && debt.serial == old.serial);
    ToyPress retry = press();
    reopen();
    CHECK(SAME(q.kitchen,debt) && act(retry,TOY_SERVE,TOY_BRITTLE,3047).status == TOY_REFUSED);
    close_winter();
    renew();
    ToyPendingOrders pending;
    unsigned seed = 1u << TOY_SEED, cafe = 1u << TOY_CAFE;
    CHECK(!toy_orders_finished(&q,&pending) && pending.batches == (seed|cafe));
    CHECK(pending.ready == seed && pending.stored == cafe);
    CHECK(pending.delivery == TOY_BRITTLE && pending.recipient == 3047);
    day.jelly -= 3;
    CHECK(act(old,TOY_SERVE,TOY_BRITTLE,3047).status == TOY_REFUSED);
    ToyResult r = serve(pending.delivery,pending.recipient);
    CHECK(r.learned == 9127 && r.paid.jelly == 3 && day.jelly == INT_MAX);
    CHECK(q.kitchen.random == debt.random && !toy_orders_finished(&q,&pending));
    CHECK(!pending.delivery && !pending.recipient && pending.batches == (seed|cafe));
    CHECK(site(TOY_RESTORE,TOY_CAFE_SITE));
    commit(TOY_CANCEL,TOY_SALT,0);
    collect(TOY_PEANUTS);
    CHECK(toy_orders_finished(&q,&pending) && !pending.batches && !pending.ready && !pending.stored);
}

static bool motion(ToyMotion event, int target)
{
    return toy_motion(&q,&w,press(),event,TOY_DOUBLE,target);
}

static void tap(int target, ToyMotion outcome)
{
    CHECK(!motion(TOY_SHOULDER,target) && !motion(outcome,target));
    CHECK(!motion(TOY_APPROACH,TOY_STAN) && motion(TOY_APPROACH,target));
    ToyPress p = press();
    CHECK(!toy_motion(&q,&w,p,TOY_SHOULDER,3001,target));
    CHECK(!toy_motion(&q,&w,p,TOY_SHOULDER,TOY_DOLL,target));
    CHECK(!motion(outcome,target));
    CHECK(motion(TOY_SHOULDER,target));
    CHECK(!toy_motion(&q,&w,p,TOY_SHOULDER,TOY_DOUBLE,target));
    CHECK(!motion(TOY_SHOULDER,target));
    ++run.taps;
    log_action(q.goal,"shoulder",TOY_DOUBLE,target,0);
}

static void chase(bool interrupt)
{
    exchange(2094);
    CHECK(!motion(TOY_APPROACH,3047));
    place(20070,150,0);
    place(20069,50,0);
    CHECK(q.goal == 2094 && !site(TOY_EXISTING,20069));
    place(20071,50,0);
    exchange(2096);
    tap(3047,TOY_PAPER);
    CHECK(!toy_clue(&q,TOY_PAPER) && !motion(TOY_FRUITCAKE,3047));
    CHECK(!motion(TOY_PAPER,3048) && !motion(TOY_CATCH,3047));
    CHECK(motion(TOY_PAPER,3047) && toy_clue(&q,TOY_PAPER));
    log_action(2096,"paper",TOY_DOUBLE,3047,0);
    CHECK(!toy_clue(&q,TOY_FRUITCAKE) && !motion(TOY_PAPER,3047));
    exchange(2098);
    CHECK(!motion(TOY_APPROACH,TOY_DOCK));
    place(TOY_DOCK,1200,24);
    exchange(2100);
    if (interrupt) {
        CHECK(site(TOY_STORE,TOY_DOCK) && !motion(TOY_APPROACH,TOY_DOCK));
        CHECK(site(TOY_RESTORE,TOY_DOCK));
    }
    tap(TOY_DOCK,TOY_FRUITCAKE);
    CHECK(!toy_clue(&q,TOY_FRUITCAKE) && !motion(TOY_PAPER,TOY_DOCK));
    CHECK(motion(TOY_FRUITCAKE,TOY_DOCK) && toy_clue(&q,TOY_FRUITCAKE));
    log_action(2100,"fruitcake",TOY_DOUBLE,TOY_DOCK,0);
    exchange(2102);
    CHECK(!motion(TOY_APPROACH,TOY_DOLL));
    place(TOY_DOLL,900,0);
    if (interrupt) {
        int coins = day.kitchen.coins;
        CHECK(motion(TOY_APPROACH,TOY_DOLL) && motion(TOY_BLOCKED,TOY_DOLL));
        CHECK(!motion(TOY_SHOULDER,TOY_DOLL) && site(TOY_MOVE,TOY_DOLL));
        CHECK(motion(TOY_APPROACH,TOY_DOLL));
        ToyPress p = press();
        w.covered = true;
        toy_sync(&q,&w);
        w.covered = false;
        CHECK(!toy_motion(&q,&w,p,TOY_SHOULDER,TOY_DOUBLE,TOY_DOLL));
        CHECK(day.kitchen.coins == coins && q.chase == TOY_HIDDEN);
    }
    tap(TOY_DOLL,TOY_CATCH);
    CHECK(!motion(TOY_FRUITCAKE,TOY_DOLL));
    if (interrupt) {
        ToyPress old = press();
        w.left = 1;
        advance(1);
        CHECK(!toy_motion(&q,&w,old,TOY_CATCH,TOY_DOUBLE,TOY_DOLL));
        close_winter();
        CHECK(q.phase == TOY_TIMEOUT && q.earned == 3 && !toy_owed_prize(&q,2));
        renew();
        CHECK(q.chase == TOY_HIDDEN && !motion(TOY_CATCH,TOY_DOLL));
        CHECK(!site(TOY_PURCHASE,TOY_DOLL));
        tap(TOY_DOLL,TOY_CATCH);
    }
    CHECK(motion(TOY_CATCH,TOY_DOLL) && !motion(TOY_CATCH,TOY_DOLL));
    CHECK(q.phase == TOY_CAPTURED && q.earned == 3 && q.line == 744);
    log_action(2102,"caught",TOY_DOUBLE,TOY_DOLL,0);
    if (interrupt) {
        advance(q.quiet);
        CHECK(toy_speak(&q,&w) == 744 && toy_ack(&q,&w,press(),744));
        ++run.pages;
        log_action(2103,"line",744,0,0);
        CHECK(toy_speak(&q,&w) == 745);
        close_winter();
        reopen();
        CHECK(q.phase == TOY_CAPTURED && toy_speak(&q,&w) == 745);
        day.kitchen.coins = INT_MAX;
    }
    exchange(2103);
    CHECK(q.phase == TOY_CAPTURED && q.earned == 7 && toy_owed_prize(&q,2) == 20085);
    if (interrupt) {
        CHECK(q.paid == 3 && !toy_settle(&q,&day));
        reopen();
        day.kitchen.coins -= 15;
        CHECK(toy_settle(&q,&day) && day.kitchen.coins == INT_MAX);
    }
    CHECK(q.paid == 7 && !toy_settle(&q,&day));
    exchange(2104);
    CHECK(q.phase == TOY_RETIRED && !q.line && !q.reading && !toy_begin(&q,&w));
    ToyQuests bad = q;
    bad.placed &= ~toy_site_bit(9043);
    CHECK(!toy_quests_valid(&bad));
    bad = q;
    bad.earned &= ~4;
    CHECK(!toy_quests_valid(&bad));
    CHECK(!toy_offer(&q,&w,9108) && !site(TOY_MOVE,TOY_DOLL));
}

static bool globe(void *context, int did)
{
    return did == 20081 && prize_win(context,SNOW_GLOBE);
}

static void awards(void)
{
    CHECK(prize_count(&day,-1) == 0 && !q.given);
    CHECK(prize_win(&day,SNOW_GLOBE));
    reopen();
    CHECK(prize_count(&day,SNOW_GLOBE) == 1 && toy_owed_prize(&q,1) == 20081);
    FirstDay before = day;
    while (prize_count(&day,-1) < PRIZE_LIMIT) CHECK(prize_win(&day,CANDY_ARCH));
    for (int i = 0; i < TOY_EPISODES; ++i) {
        int did = toy_episodes[i].prize;
        CHECK(!toy_claim(&q,did,globe,&day) && toy_owed_prize(&q,i) == did);
    }
    day = before;
    CHECK(!toy_claim(&q,0,globe,&day) && !toy_claim(&q,20075,globe,&day));
    CHECK(toy_claim(&q,20081,globe,&day) && prize_count(&day,SNOW_GLOBE) == 2);
    reopen();
    CHECK(!toy_claim(&q,20081,globe,&day) && !toy_owed_prize(&q,1));
    CHECK(toy_owed_prize(&q,0) == 20075 && toy_owed_prize(&q,2) == 20085);
}

static void route(int seed, int speed, bool interrupt)
{
    setup(seed,speed);
    int n = seed == 165 ? 28 : 33;
    FirstDay original = day;
    lessons(interrupt);
    discoveries(n,interrupt);
    chase(interrupt);
    CHECK(day_valid(&day) && toy_quests_valid(&q));
    CHECK(SAME(original.wishes,day.wishes) && SAME(original.wish_age,day.wish_age));
    CHECK(SAME(original.learned,day.learned) && SAME(original.cooldown,day.cooldown));
    CHECK(SAME(original.kitchen.stock,day.kitchen.stock) && SAME(original.kitchen.jobs,day.kitchen.jobs));
    CHECK(SAME(original.prizes,day.prizes) && original.random == day.random);
    CHECK(run.costs == 7920+104+28*n && run.income == 264+83*n);
    CHECK(run.sites == 11 && run.finishes == 4);
    CHECK(day.kitchen.xp == (seed == 165 ? 3643 : 3903) && day.jelly == (seed == 165 ? 34 : 45));
    if (!interrupt) {
        CHECK(SAME(original.season,day.season) && SAME(original.season_kept,day.season_kept));
        CHECK(run.groups == 24 && run.pages == 131 && run.taps == 3);
        CHECK(run.ticks == (58*60+2790+240*n+1800)*SIM_HZ+run.quiet);
        CHECK(day.kitchen.coins == 18000-run.costs+run.income+55+level_rewards(1875,day.kitchen.xp).coins);
        close_winter();
    } else CHECK(run.groups == 28 && run.pages == 135 && run.taps == 4);
    fprintf(stderr,"seed=%d speed=%d interrupted=%d seconds=%d quiet=%d serial=%u "
            "pages=%d groups=%d sites=%d finishes=%d taps=%d spent=%d meals=%d "
            "coins=%d xp=%d jelly=%d\n",seed,speed,interrupt,run.ticks/SIM_HZ,run.quiet/SIM_HZ,
            q.kitchen.serial,run.pages,run.groups,run.sites,run.finishes,run.taps,
            run.costs,run.income,day.kitchen.coins,day.kitchen.xp,day.jelly);
    advance(TOY_QUIET);
    CHECK(!toy_speak(&q,&w) && q.phase == TOY_RETIRED);
    awards();
}

static void admission(void)
{
    setup(165,1);
    day.kitchen.xp = 1874;
    CHECK(!toy_prerequisites(&w) && !toy_begin(&q,&w));
    day.kitchen.xp = 1875;
    const int lots[] = {BAKERY_LOT,PINEAPPLE_LOT,PATRICK_LOT};
    for (int i = 0; i < 3; ++i) {
        day.construction[lots[i]] = 1;
        CHECK(!toy_prerequisites(&w) && !toy_begin(&q,&w));
        day.construction[lots[i]] = 0;
    }
    for (int i = 0; i <= 2; i += 2) {
        Object o = town.objects[i];
        town.objects[i].kind = GARDEN;
        CHECK(!toy_prerequisites(&w) && !toy_begin(&q,&w));
        town.objects[i] = o;
    }
    w.priority = true;
    CHECK(!toy_begin(&q,&w));
    w.priority = false;
    w.today = 20261201;
    CHECK(toy_begin(&q,&w));
    w.priority = true;
    CHECK(!toy_speak(&q,&w));
    w.priority = false;
    CHECK(toy_speak(&q,&w) == 590);
    ToyPress p = press();
    w.today++;
    CHECK(!toy_ack(&q,&w,p,590) && toy_ack(&q,&w,press(),590));
    reopen();
    CHECK(toy_speak(&q,&w) == 591);
    close_winter();
    exchange(2064);
    CHECK(!site(TOY_PURCHASE,9042));
    renew();
    p = press();
    day.construction[BAKERY_LOT] = 1;
    toy_sync(&q,&w);
    day.construction[BAKERY_LOT] = 0;
    CHECK(!toy_site(&q,&w,p,TOY_PURCHASE,9042));
    w.coins_held = day.kitchen.coins-1499;
    CHECK(!site(TOY_PURCHASE,9042) && !q.owned);
    w.coins_held = 0;
    CHECK(site(TOY_PURCHASE,9042) && q.build_ticks == 7200);
    w.left = 7199;
    toy_quest_step(&q,&w,INT64_MAX,false);
    CHECK(!w.left && q.phase == TOY_TIMEOUT && q.build_ticks == 1);
    close_winter();
    renew();
    CHECK(!site(TOY_FINISH,9042));
    advance(1);
    CHECK(site(TOY_FINISH,9042));
    int coins = day.kitchen.coins, xp = day.kitchen.xp;
    exchange(2066);
    CHECK(site(TOY_EXISTING,9043));
    exchange(2068);
    CHECK(site(TOY_IN_STORAGE,9044) && q.goal == 2068 && !site(TOY_PURCHASE,9044));
    CHECK(day.kitchen.coins == coins && day.kitchen.xp == xp);
    day.kitchen.coins = INT_MAX;
    CHECK(site(TOY_RESTORE,9044) && q.earned == 1 && !q.paid && day.kitchen.xp == xp);
    reopen();
    day.kitchen.coins = coins;
    CHECK(toy_settle(&q,&day) && !toy_settle(&q,&day));
    CHECK(day.kitchen.coins == coins+25 && day.kitchen.xp == xp+25);
    w.covered = true;
    advance(150);
    CHECK(q.quiet == 150);
    w.covered = false;
    exchange(2070);
    start(9108);
    CHECK(site(TOY_STORE,9044));
    advance(900);
    CHECK(q.kitchen.batch[TOY_CAFE].ticks == 900 && !toy_offer(&q,&w,9107));
    CHECK(site(TOY_RESTORE,9044));
    advance(1);
    CHECK(commit(TOY_CANCEL,9108,0).status == TOY_DONE && q.goal == 2070);
    start(9108);
    w.left = 899;
    advance(1800);
    CHECK(q.kitchen.batch[TOY_CAFE].ticks == 1);
    close_winter();
    renew();
    advance(1);
    collect(9108);
    CHECK(season_task_start(&day,0));
    Season before = day.season;
    advance(150);
    CHECK(!toy_speak(&q,&w) && SAME(before,day.season));
    CHECK(season_run(&day,120*SIM_HZ) && season_task_claim(&day,SPONGEBOB,NULL));
    CHECK(season_untold(&day) && !toy_speak(&q,&w));
    season_told(&day);
    exchange(2072);
}

static void early_lesson(void)
{
    // The full episode rewards put seeds 165/192 over level 8 by the lesson.
    setup(74,1);
    lessons(false);
    exchange(2088);
    brittle(1,1);
    CHECK(day.kitchen.xp == 2286 && town_level(day.kitchen.xp).number == 8);
    ToyPress p = press();
    ToyAccess a = toy_orders(&q,&w,3047);
    CHECK(a.unit == 3047 && a.wish == TOY_BRITTLE);
    w.covered = true;
    toy_sync(&q,&w);
    a = toy_orders(&q,&w,3047);
    CHECK(!a.unit && !a.wish);
    w.covered = false;
    CHECK(act(p,TOY_SERVE,9103,3047).status == TOY_REFUSED);
    serve(9103,3047);
    CHECK(q.goal == 2092 && town_level(day.kitchen.xp).number == 8);
}

static void toast(void)
{
    int slot = job_slot(OVEN,0);
    CHECK(day_start(&day,slot,TOAST));
    advance((day.kitchen.jobs[slot].ticks+run.speed-1)/run.speed);
    CHECK(day_collect(&day,slot));
}

static void unfinished(unsigned batches, unsigned ready, unsigned stored)
{
    ToyPendingOrders pending;
    ToyQuests before = q;
    CHECK(!toy_orders_finished(&q,&pending));
    CHECK(pending.batches == batches && pending.ready == ready && pending.stored == stored);
    CHECK(!pending.delivery && !pending.recipient && SAME(q,before));
    CHECK(!motion(TOY_APPROACH,TOY_DOLL) && !motion(TOY_CATCH,TOY_DOLL));
    CHECK(q.chase == TOY_HIDDEN && !q.target && q.goal == 2102);
}

static void clear_orders(void)
{
    unsigned cafe = 1u << TOY_CAFE, seed = 1u << TOY_SEED;
    CHECK(toy_orders_finished(&q,NULL));
    start(TOY_PEANUTS);
    unfinished(seed,0,0);
    advance(3600);
    unfinished(seed,seed,0);
    start(TOY_SALT);
    unfinished(cafe|seed,seed,0);
    CHECK(site(TOY_STORE,9044));
    advance(3600);
    CHECK(q.kitchen.batch[TOY_CAFE].ticks == 900);
    unfinished(cafe|seed,seed,cafe);
    refuse(TOY_CANCEL,TOY_SALT,0);
    CHECK(site(TOY_RESTORE,9044));

    // Both the ten-coin refund and the level reward on pickup need room.
    int coins = day.kitchen.coins;
    int next = town_level(day.kitchen.xp).next_xp;
    CHECK(day_credit(&day,(Payout){.xp=next-1-day.kitchen.xp}));
    day.kitchen.coins = INT_MAX;
    refuse(TOY_COLLECT,TOY_PEANUTS,0);
    refuse(TOY_CANCEL,TOY_SALT,0);
    ToyPress old = press();
    w.left = 899;
    advance(1800);
    CHECK(q.kitchen.batch[TOY_CAFE].ticks == 1 && q.phase == TOY_TIMEOUT);
    close_winter();
    unfinished(cafe|seed,seed,0);
    renew();
    day.kitchen.coins = coins;
    CHECK(act(old,TOY_CANCEL,TOY_SALT,0).status == TOY_REFUSED);
    commit(TOY_CANCEL,TOY_SALT,0);
    CHECK(day.kitchen.coins == coins+10);
    unfinished(seed,seed,0);
    collect(TOY_PEANUTS);
    CHECK(day.kitchen.xp == next && toy_orders_finished(&q,NULL));
    start(TOY_SALT);
    advance(900);
    CHECK(site(TOY_STORE,9044));
    unfinished(cafe,cafe,cafe);
    reopen();
    refuse(TOY_COLLECT,TOY_SALT,0);
    CHECK(site(TOY_RESTORE,9044));
    refuse(TOY_CANCEL,TOY_SALT,0);
    collect(TOY_SALT);
    CHECK(toy_orders_finished(&q,NULL));
}

static void pudding_at_doll(void)
{
    while (day.kitchen.xp < 4775) {
        toast();
        CHECK(day_sell(&day,TOAST,1));
    }
    for (int i = 0; i < 3; ++i) toast();
    make(9117);
    make(9107);
    int nuts = toy_stock(&q.kitchen,10010);
    w.toast_held = 1;
    toy_interrupt(&q);
    refuse(TOY_START,9104,0);
    ToyPress reserved = press();
    reopen();
    CHECK(!w.toast_held && act(reserved,TOY_START,9104,0).status == TOY_REFUSED);
    start(9104);
    CHECK(!day.kitchen.stock[TOAST] && toy_stock(&q.kitchen,10010) == nuts-1);
    unfinished(1u << TOY_BAKERY,0,0);
    // Replace the Toast via real ordinary production. A partial return
    // would lose ingredients; the entire order must stay in the oven.
    int limit = day_stock_limit(&day,TOAST);
    for (int i = 0; i < limit-2; ++i) toast();
    CHECK(q.kitchen.batch[TOY_BAKERY].ticks > 0 && day_valid(&day));
    refuse(TOY_CANCEL,9104,0);
    unfinished(1u << TOY_BAKERY,0,0);
    CHECK(day_sell(&day,TOAST,1));
    commit(TOY_CANCEL,9104,0);
    CHECK(day.kitchen.stock[TOAST] == limit && day_valid(&day));
    CHECK(toy_stock(&q.kitchen,10010) == nuts && toy_stock(&q.kitchen,9117) == 1);
    CHECK(toy_stock(&q.kitchen,9107) == 1 && toy_orders_finished(&q,NULL));
    // The other exit is a normal pickup. No Toast is returned on that path.
    start(9104);
    advance(toy_ticks(9104));
    unfinished(1u << TOY_BAKERY,1u << TOY_BAKERY,0);
    refuse(TOY_CANCEL,9104,0);
    collect(9104);
    CHECK(day.kitchen.stock[TOAST] == limit-3 && day_valid(&day) && toy_orders_finished(&q,NULL));
}

static void all_stations_at_doll(void)
{
    CHECK(day_build(&day,&town,(Object){NET_STORE,12,5}));
    CHECK(day_build(&day,&town,(Object){MARKET,15,5}));
    CHECK(day_build(&day,&town,(Object){JUICE_BAR,9,5}));
    while (town_level(day.kitchen.xp).number < toy_recipe(9120)->level) {
        toast();
        CHECK(day_sell(&day,TOAST,1));
    }
    int market = job_slot(FRUIT,0);
    CHECK(day_start(&day,market,APPLE));
    advance(day.kitchen.jobs[market].ticks);
    CHECK(day_collect(&day,market) && day.kitchen.stock[APPLE] == 2);
    make(9114);
    make(9111);
    make(TOY_CINNAMON);
    make(9110);
    collect(TOY_CHESTNUTS);
    CHECK(toy_orders_finished(&q,NULL));
    ToyPress approach = press();
    const int jobs[TOY_TREE] = {TOY_CHEER,TOY_SALT,TOY_PEANUTS,9106,TOY_ROASTED,9120};
    unsigned all = 0;
    for (int i = 0; i < TOY_TREE; ++i) {
        CHECK(jobs[i] && (int)toy_recipe(jobs[i])->station == i);
        if (i == TOY_JUICE) {
            w.apple_held = 2;
            toy_interrupt(&q);
            refuse(TOY_START,9120,0);
            reopen();
            CHECK(!w.apple_held && day.kitchen.stock[APPLE] == 2);
        }
        start(jobs[i]);
        all |= 1u << i;
        unfinished(all,0,0);
    }
    CHECK(!toy_motion(&q,&w,approach,TOY_APPROACH,TOY_DOUBLE,TOY_DOLL));
    CHECK(day.kitchen.stock[APPLE] == 1);
    unsigned juice = 1u << TOY_JUICE;
    advance(toy_ticks(TOY_PEANUTS));
    CHECK(site(TOY_STORE,TOY_CAFE_SITE));
    unfinished(all,all & ~juice,1u << TOY_CAFE);
    reopen();
    CHECK(site(TOY_RESTORE,TOY_CAFE_SITE));
    for (int i = 0; i < TOY_TREE; ++i)
        if (i != TOY_JUICE) collect(jobs[i]);
    unfinished(juice,0,0);
    commit(TOY_CANCEL,9120,0);
    CHECK(day.kitchen.stock[APPLE] == 2 && toy_orders_finished(&q,NULL));
    start(9120);
    advance(toy_ticks(9120));
    unfinished(juice,juice,0);
    collect(9120);
    CHECK(day.kitchen.stock[APPLE] == 1 && day_valid(&day) && toy_orders_finished(&q,NULL));
}

static void interrupted_shot(int target, ToyMotion outcome)
{
    // Even when the next shot has the same actor, target and pose, a real
    // interruption must invalidate the last queued outcome.
    CHECK(motion(TOY_APPROACH,target));
    ToyPress hit = press();
    reopen();
    CHECK(motion(TOY_APPROACH,target) && !toy_motion(&q,&w,hit,TOY_SHOULDER,TOY_DOUBLE,target));
    CHECK(motion(TOY_SHOULDER,target));
    ToyPress stale = press();
    reopen();
    CHECK(!motion(outcome,target));
    for (int i = 0; i < 5; ++i) {
        tap(target,outcome);
        CHECK(!toy_motion(&q,&w,stale,outcome,TOY_DOUBLE,target));
        stale = press();
        if (i == 0) CHECK(motion(TOY_BLOCKED,target));
        if (i == 1) {
            w.covered = true;
            toy_sync(&q,&w);
            int64_t left = w.left;
            ToyKitchen kept = q.kitchen;
            advance(0);
            CHECK(!press().revision && left == w.left && SAME(kept,q.kitchen));
            w.covered = false;
        }
        if (i == 2) --w.today;
        if (i == 3) toy_interrupt(&q);
        if (i == 4) {
            if (target == TOY_DOLL || target == TOY_DOCK) CHECK(site(TOY_MOVE,target));
            else reopen();
        }
        toy_sync(&q,&w);
        CHECK(q.chase == TOY_HIDDEN && !toy_motion(&q,&w,stale,outcome,TOY_DOUBLE,target));
        if (i == 2) ++w.today;
    }
}

// Two ready transitions one tick apart: first with the shoulder press in
// flight, then with the outcome queued. The very same tickets must fail
// as early pickups. Only the doll needs an empty kitchen.
static void timed_shot(int target, ToyMotion outcome)
{
    interrupted_shot(target,outcome);
    bool final = target == TOY_DOLL;
    int first = final ? TOY_CHESTNUTS : TOY_CRANBERRIES;
    int second = final ? TOY_CRANBERRIES : TOY_SALT;
    if (final) {
        advance(q.kitchen.batch[TOY_TREE].ticks);
        advance(q.kitchen.batch[TOY_BUSH].ticks);
        // A deliberate harvest, unlike passive ripening, changes the shot.
        tap(target,outcome);
        ToyPress old = press();
        collect(first);
        CHECK(q.chase == TOY_HIDDEN && !toy_motion(&q,&w,old,outcome,TOY_DOUBLE,target));
        advance(1);
        collect(second);
        advance(54000-2);
        // Ordinary production paid with jelly stays available after capture.
        CHECK(day_start(&day,job_slot(HOME_KITCHEN,0),JELLIED_TOAST));
        w.left = 3;
    } else {
        if (!q.kitchen.batch[TOY_BUSH].ticks) collect(first);
        advance(q.kitchen.batch[TOY_BUSH].ticks-899);
        start(second);
        advance(898);
    }
    CHECK(q.kitchen.batch[toy_recipe(first)->station].ticks == 1);
    CHECK(q.kitchen.batch[toy_recipe(second)->station].ticks == 2);
    CHECK(toy_orders_finished(&q,NULL) == final);
    ToyPress before = press();
    CHECK(motion(TOY_APPROACH,target));
    ToyPress hit = press();
    if (final) {
        ToyAccess a = toy_orders(&q,&w,0);
        for (int i = 0; i < TOY_TREE; ++i) CHECK(!a.open[i]);
        CHECK(a.open[TOY_TREE] && a.open[TOY_BUSH]);
        CHECK(!toy_offer(&q,&w,TOY_PEANUTS));
        CHECK(act(before,TOY_START,TOY_PEANUTS,0).status == TOY_REFUSED);
        refuse(TOY_START,TOY_PEANUTS,0);
    }
    advance(1);
    CHECK(q.chase == TOY_VISIBLE && q.target == target);
    CHECK(act(hit,TOY_COLLECT,first,0).status == TOY_REFUSED);
    CHECK(toy_motion(&q,&w,hit,TOY_SHOULDER,TOY_DOUBLE,target));
    ToyPress queued = press();
    if (final) {
        CHECK(!toy_offer(&q,&w,TOY_SALT));
        refuse(TOY_START,TOY_SALT,0);
        // Even a matching callback must recheck the actual orders at capture.
        ToyQuests bad = q;
        bad.kitchen.batch[TOY_SEED] = (ToyBatch){TOY_PEANUTS,0};
        CHECK(!toy_motion(&bad,&w,queued,outcome,TOY_DOUBLE,target));
        CHECK(bad.phase == TOY_ACTIVE && bad.kitchen.batch[TOY_SEED].did == TOY_PEANUTS);
    }
    advance(1);
    CHECK(q.chase == TOY_TAPPED && q.target == target);
    CHECK(act(queued,TOY_COLLECT,second,0).status == TOY_REFUSED);
    CHECK(!toy_motion(&q,&w,hit,outcome,TOY_DOUBLE,target));
    CHECK(!toy_motion(&q,&w,queued,outcome,TOY_DOUBLE,TOY_STAN));
    CHECK(toy_motion(&q,&w,queued,outcome,TOY_DOUBLE,target));
    CHECK(!toy_motion(&q,&w,queued,outcome,TOY_DOUBLE,target));
}

static void finish_orders(int speed)
{
    setup(165,speed);
    lessons(false);
    discoveries(28,false);
    exchange(2094);
    place(20069,50,0);
    place(20070,150,0);
    place(20071,50,0);
    exchange(2096);
    timed_shot(3047,TOY_PAPER);
    exchange(2098);
    collect(TOY_SALT);
    place(TOY_DOCK,1200,24);
    exchange(2100);
    timed_shot(TOY_DOCK,TOY_FRUITCAKE);
    exchange(2102);
    place(TOY_DOLL,900,0);
    unfinished(1u << TOY_CAFE,1u << TOY_CAFE,0);
    collect(TOY_SALT);
    clear_orders();
    pudding_at_doll();
    all_stations_at_doll();
    CHECK(motion(TOY_APPROACH,TOY_DOLL) && motion(TOY_BLOCKED,TOY_DOLL));
    CHECK(toy_offer(&q,&w,TOY_PEANUTS));
    int stock = day.kitchen.stock[TOAST], jelly = day.jelly;
    timed_shot(TOY_DOLL,TOY_CATCH);
    CHECK(w.left == 1 && q.phase == TOY_CAPTURED);
    ToyQuests bad = q;
    bad.kitchen.batch[TOY_CAFE] = (ToyBatch){TOY_SALT,1};
    CHECK(toy_valid(&bad.kitchen) && !toy_quests_valid(&bad));
    advance(1);
    close_winter();
    reopen();
    exchange(2103);
    exchange(2104);
    CHECK(q.phase == TOY_RETIRED && q.paid == 7 && toy_orders_finished(&q,NULL));
    bad = q;
    bad.kitchen.batch[TOY_SEED] = (ToyBatch){TOY_PEANUTS,0};
    CHECK(toy_valid(&bad.kitchen) && !toy_quests_valid(&bad));
    int home = job_slot(HOME_KITCHEN,0);
    advance(day.kitchen.jobs[home].ticks);
    CHECK(day_collect(&day,home) && day.kitchen.stock[JELLIED_TOAST] == 1);
    CHECK(day.jelly == jelly-1 && day.kitchen.stock[TOAST] == stock-1 && day_valid(&day));
}

// Reach the frozen kitchen's Bread Pudding refund boundary through the
// controller. Both exits must leave the next holiday order playable.
static void refund(bool cancel)
{
    setup(165,cancel ? 1 : 20);
    lessons(false);
    exchange(2088);
    brittle(1,28);
    CHECK(serve(9103,3047).learned == 9104);
    exchange(2092);
    collect(9115);
    while (day.kitchen.xp < 4775) {
        toast();
        CHECK(day_sell(&day,TOAST,1));
    }
    for (int i = 0; i < 3; ++i) toast();
    for (int i = 0; i < 255; ++i) make(9117);
    make(9107);
    start(9104);
    start(9117);
    advance(1);
    CHECK(toy_stock(&q.kitchen,9117) == 254 && !day.kitchen.stock[TOAST]);
    refuse(TOY_CANCEL,9104,0);
    reopen();
    refuse(TOY_CANCEL,9104,0);
    if (cancel) {
        commit(TOY_CANCEL,9117,0);
        commit(TOY_CANCEL,9104,0);
        CHECK(day.kitchen.stock[TOAST] == 3);
    } else {
        advance(899);
        refuse(TOY_CANCEL,9104,0);
        collect(9117);
        make(9107);
        advance(q.kitchen.batch[TOY_BAKERY].ticks);
        collect(9104);
        CHECK(!day.kitchen.stock[TOAST]);
    }
    CHECK(q.goal == 2092 && toy_stock(&q.kitchen,9117) == 255);
    make(9115);
    make(9008);
    make(9103);
    CHECK(serve(9103,3047).count == 1 && q.goal == 2092 && day_valid(&day));
}

int main(int argc, char **argv)
{
    boundaries();
    switch_towns();
    admission();
    early_lesson();
    owed_with_batches();
    refund(false);
    refund(true);
    finish_orders(1);
    finish_orders(20);
    bool interruptions = argc == 2 && !strcmp(argv[1],"--interruptions");
    trace = argc == 2 && !strcmp(argv[1],"--trace");
    if (trace || interruptions)
        puts("seed\tspeed\ttick\tgoal\tserial\tverb\tdid\tunit\tcoins\txp\tjelly\tnew\tmask\trng\tmisses\tmoods\tearned\tphase");
    for (int speed = 1; speed <= 20; speed *= 20) {
        route(165,speed,false);
        route(192,speed,false);
    }
    trace = interruptions;
    route(165,1,true);
    route(192,20,true);
    return 0;
}
