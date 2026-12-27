#include "core/halloween.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"

#include <limits.h>

_Static_assert(H_GOALS <= 32 && H_TASKS <= 32 && H_REWARDS <= 31, "Extend seasonal payment keys first");
_Static_assert(HAUNT_KINDS == 6, "One host and five guests at the Rib Eye");

// Tasks.csv 3, 609, 610. Story hours are minutes. The two four-hour
// costume jobs follow winter's repeatable time and seven-unit payout.
const SeasonTask halloween_tasks[H_TASKS] = {
    [H_SUMMON] = {.name="Perform a Seance", .who=SPONGEBOB, .seconds=120, .reward={50,11,0}},
    [H_CREEP] = {.name="Do the Cemetary Creep", .who=SPONGEBOB, .seconds=3600, .reward={65,14,0},
                 .count=7, .opens=H_PATCH, .until=H_GOALS},
    [H_EGYPTIAN] = {.name="Walk Like an Egyptian", .who=PATRICK, .seconds=3600, .reward={65,14,0},
                    .count=7, .opens=H_TREE1, .until=H_GOALS}
};

// Dialogs.csv DIDs, with the conditions from EN_Sheet1.
#define MARKET_ACTION(text, n) {.name=text, .type=GOAL_EVENT, .amount=n, .building=MARKET_LOT+1}
#define DISPLAY(text, item) {.name=text, .type=GOAL_PRIZE, .prize=item+1}
const SeasonGoal halloween_goals[H_GOALS] = {
    [H_SHOP] = MARKET_ACTION("Gather the necessary items for the Séance",1), // 2000, 2002, 2004
    [H_MUSTARD] = MARKET_ACTION("Make Mustard at the Krusty Krab",1),         // 2006
    [H_SEANCE] = {.name="Perform a Seance", .type=GOAL_TASKS, .tasks={H_SUMMON+1}},
    [H_SITE] = {.name="Place Rusty's Rib Eye", .type=GOAL_PLACE, .outfit=OUTFIT_SKELETON+1}, // 2008
    [H_SUPPLIES] = MARKET_ACTION("Collect 3 Driftwood, buy Shellac and Spackle",2), // 2010
    [H_COOK] = MARKET_ACTION("Make a Rusty on Rye at Rusty's Rib Eye",1),      // 2012
    [H_FIRST] = MARKET_ACTION("Give Old Man Jenkins a Rusty on Rye",1),        // 2062
    [H_CASPER] = MARKET_ACTION("Feed this ghost a Rusty on Rye",1),            // 2014
    [H_SAUCE] = MARKET_ACTION("Make a Spicy Spackle Sauce",1),                 // 2016
    [H_PATCH] = {.name="Place a Pumpkin Patch", .type=GOAL_PRIZE, .prize=HP_PATCH+1,
                 .outfit=OUTFIT_MUMMY+1},                                     // 2020
    [H_TREE1] = DISPLAY("Place Scary Tree #1",HP_TREE1),                        // 2022
    [H_TREE2] = DISPLAY("Place the Old Dead Tree",HP_TREE2),
    [H_HOUSE] = DISPLAY("Place the Haunted House",HP_HOUSE),                   // 2024
    [H_BURGERS] = {.name="Make 5 Krabby Patties", .type=GOAL_TREATS, .amount=5,
                   .building=BAKERY_LOT+1},                                    // 2026, 2044
    [H_SLASHER] = {.name="Serve 5 Krabby Patties to Slasher McGee", .type=GOAL_EVENT,
                   .amount=5, .building=BAKERY_LOT+1},
    [H_CLOCK] = DISPLAY("Place the Clock Tower",HP_CLOCK),                      // 2046
    [H_ROUND] = MARKET_ACTION("Serve a Rusty on Rye to each of the five ghosts",5), // 2028
    [H_TENT] = {.name="Place the Fortune Teller's Tent", .type=GOAL_PRIZE,
                .prize=HP_TENT+1, .building=MARKET_LOT+1},                       // 2030
    [H_PESKY] = MARKET_ACTION("Collect the Pesky Poltergeists reward",1),       // 2031
    [H_FIVE] = MARKET_ACTION("Serve 5 Rusty on Ryes to Old Man Jenkins",5),      // 2048
    [H_SCARECROW] = DISPLAY("Place a Scarecrow",HP_SCARECROW),                 // 2050
    [H_BOAT] = DISPLAY("Place the Old Boatmobile",HP_BOAT),                     // 2052
    [H_GRAVE1] = DISPLAY("Place Grave Stone #1",HP_GRAVE1),                     // 2054
    [H_GRAVE2] = DISPLAY("Place Grave Stone #2",HP_GRAVE2),
    [H_SHIP] = DISPLAY("Place a Sunken Ship",HP_SHIP),                          // 2056
    [H_CAULDRON] = DISPLAY("Place a Witch's Cauldron",HP_CAULDRON),             // 2058
    [H_KEBOBS] = {.name="Make and serve 5 Ketchup Kebobs to ghosts", .type=GOAL_EVENT,
                  .amount=5, .cast=CAST(DAVE)},                                // 2032
    [H_EXPIRY] = {.name="Wait for the ketchup to expire", .type=GOAL_DATE, .date=1101} // 2033
};

// No Ectoplasm track was supplied. Keep the two episode payments separate
// so the house and table can't be earned just by repeating jobs.
const SeasonReward halloween_rewards[H_REWARDS] = {
    [HP_PATCH]={60,PUMPKIN_PATCH,0,0}, [HP_TREE1]={120,SCARY_TREE_1,0,0},
    [HP_TREE2]={180,SCARY_TREE_2,0,0}, [HP_HOUSE]={240,HAUNTED_HOUSE,0,0},
    [HP_PUMPKIN]={300,BLACK_PUMPKIN,0,0}, [HP_BOAT]={360,OLD_BOATMOBILE,0,0},
    [HP_GRAVE1]={420,GRAVESTONE_1,0,0}, [HP_GRAVE2]={480,GRAVESTONE_2,0,0},
    [HP_GRAVE3]={540,GRAVESTONE_3,0,0}, [HP_POLE]={600,SKULL_POLE,0,0},
    [HP_SHIP]={720,SUNKEN_SHIP,0,0}, [HP_CAULDRON]={840,WITCH_CAULDRON,0,0},
    [HP_ROCK]={960,SKULL_ROCK,0,0}, [HP_OUTHOUSE]={1080,HAUNTED_OUTHOUSE,0,0},
    [HP_SPOOKY]={1200,SPOOKY_HOUSE,0,0},
    [HP_CLOCK]={270,CLOCK_TOWER,0,0}, [HP_TENT]={315,FORTUNE_TENT,0,0}, [HP_SCARECROW]={345,SCARECROW,0,0}
};

// Keep the first fifteen claim and debt bits stable across the cast join.
const int halloween_track[H_REWARDS] = {
    HP_PATCH, HP_TREE1, HP_TREE2, HP_HOUSE, HP_CLOCK, HP_PUMPKIN, HP_TENT, HP_SCARECROW,
    HP_BOAT, HP_GRAVE1, HP_GRAVE2, HP_GRAVE3, HP_POLE, HP_SHIP, HP_CAULDRON, HP_ROCK, HP_OUTHOUSE, HP_SPOOKY
};

// Recipes.csv. One shopping trip for the five ingredients of 9020.
// Buy the exact quantities for one sandwich in batches at ten coins per unit.
const HalloweenRecipe halloween_menu[H_ORDERS] = {
    [H_CART] = {"Séance Shopping",0,120,50,5,1},
    [H_YELLOW_MUSTARD] = {"Mustard",9020,60,0,5,1},
    [H_SHELLAC] = {"Shellac",9009,90,30,3,3},
    [H_SPACKLE] = {"Spackle",9010,60,20,2,2},
    [H_WOOD] = {"Driftwood",9004,90,30,3,3},
    [H_RYE] = {"Rusty on Rye",9016,60,0,24,1},
    [H_SPICY_SAUCE] = {"Spicy Spackle Sauce",9017,10,10,1,1},
    [H_KEBOB] = {"Ketchup Kebob",95,30,0,18,1}
};

static bool october(const FirstDay *day)
{
    const SeasonDef *def = season_def(day);
    return def && def->rules == halloween_rules && !day->season.over;
}

bool halloween_recipe(const FirstDay *day)
{
    return day && (day->halloween.recipe || (october(day) && day->season.placed));
}

bool halloween_poltergeist(const FirstDay *day)
{
    return october(day) && !day->halloween.expired && day->season.goal < H_GOALS;
}

bool halloween_guest(const FirstDay *day, int guest)
{
    if (!halloween_poltergeist(day) || (unsigned)guest >= H_GUESTS) return false;
    if (guest == H_JENKINS_GUEST) return true;
    if (guest == H_SLASHER_GUEST) return day->season.goal >= H_BURGERS;
    if (guest == H_ANGLER_GUEST) return day->season.goal >= H_GRAVE1;
    return day->season.placed;
}

void halloween_deliver(FirstDay *day)
{
    Halloween *h = &day->halloween;
    while (h->tables && prize_win(day,FORTUNE_TABLE)) --h->tables;
    while (h->houses && prize_win(day,HAUNTED_FISH_HOUSE)) --h->houses;
}

void halloween_rules(FirstDay *day, int today, SeasonChange change)
{
    Season *s = &day->season;
    Halloween *h = &day->halloween;
    if (change == SEASON_STARTED && h->recipe && s->goal < H_SITE)
        s->goal = H_SITE; // Only the summoning lines and placement on a return visit.
    // A date goal stops at an unplaced site. Remember the cutoff even if
    // the clock is rewound between showing the site and placing it.
    if (today >= s->opened/10000*10000+halloween_goals[H_EXPIRY].date && !s->placed) h->expired = 1;
    if (h->expired && s->placed) {
        s->goal = H_GOALS;
        s->done = s->told = 0;
    }
    if (s->goal == H_GOALS || change == SEASON_ENDED || h->expired) {
        *h = (Halloween){.recipe=h->recipe || s->placed, .spent=h->spent,
                         .tables=h->tables, .houses=h->houses,
                         .expired=h->expired && !s->placed && change != SEASON_ENDED};
    }
}

bool halloween_run(FirstDay *day, int ticks)
{
    if (!day || ticks <= 0 || !day->halloween.ticks || !halloween_poltergeist(day)) return false;
    int *left = &day->halloween.ticks;
    *left = ticks < *left ? *left-ticks : 0;
    return !*left;
}

// One order at a time, independent of the normal kitchens and their queues.
static bool offered(const FirstDay *day, int order)
{
    const Halloween *h = &day->halloween;
    int goal = day->season.goal;
    if (order == H_KEBOB) return goal == H_KEBOBS;
    if (!day_built(day,MARKET_LOT)) return false;
    if (order == H_CART) return goal == H_SHOP;
    if (order == H_YELLOW_MUSTARD) return goal == H_MUSTARD;
    if (!day->season.placed) return false;
    if (goal == H_SUPPLIES || (!h->first && goal >= H_PATCH)) {
        // The market can open after the story skipped the first order. Keep
        // the recipe and Jenkins's priority even on that shorter route.
        if (order == H_WOOD) return h->recipe && day->finds.driftwood;
        if (h->rye) return false;
        if (order == H_RYE && goal != H_SUPPLIES) return true;
        return order == (!h->shellac ? H_SHELLAC : H_SPACKLE) && !h->spackle;
    }
    if (goal == H_COOK) return order == H_RYE;
    if (goal < H_CASPER) return false;
    switch (order) {
        case H_WOOD: return day->finds.driftwood != 0;
        case H_SHELLAC: return !h->shellac;
        case H_SPACKLE: return h->spackle < 2;
        case H_RYE: return !h->rye;
        case H_SPICY_SAUCE: return goal == H_SAUCE;
        default: return false;
    }
}

bool halloween_can_start(const FirstDay *day, int order)
{
    if (order <= H_EMPTY || order >= H_ORDERS || !halloween_poltergeist(day) ||
        !day->season.told || day->halloween.order || !offered(day,order) ||
        day->kitchen.coins < halloween_menu[order].coins) return false;
    const Halloween *h = &day->halloween;
    if (!h->first && (order == H_SHELLAC || order == H_SPACKLE) && day_driftwood(day) < 3) return false;
    if (order == H_RYE) return day_driftwood(day) >= 3 && h->shellac >= 3 && h->spackle >= 2;
    if (order == H_WOOD) return day_driftwood(day) < 3 && day->finds.driftwood <= INT_MAX-3;
    if (order == H_SPICY_SAUCE) return h->spackle > 0;
    if (order == H_KEBOB) return day->kitchen.stock[KETCHUP] >= 4;
    return true;
}

bool halloween_start(FirstDay *day, int order)
{
    if (!halloween_can_start(day,order)) return false;
    Halloween *h = &day->halloween;
    const HalloweenRecipe *item = &halloween_menu[order];
    day->kitchen.coins -= item->coins;
    if (order == H_RYE) {
        h->spent += 3;
        h->shellac -= 3;
        h->spackle -= 2;
    } else if (order == H_SPICY_SAUCE) --h->spackle;
    else if (order == H_KEBOB) day->kitchen.stock[KETCHUP] -= 4;
    h->order = order;
    h->ticks = item->seconds*SIM_HZ;
    return true;
}

bool halloween_collect(FirstDay *day)
{
    if (!halloween_poltergeist(day)) return false;
    Halloween *h = &day->halloween;
    int order = h->order, goal = day->season.goal;
    if (order <= H_EMPTY || order >= H_ORDERS || order == H_KEBOB || h->ticks ||
        (order == H_WOOD && day->finds.driftwood > INT_MAX-3)) return false;
    const HalloweenRecipe *item = &halloween_menu[order];
    if (!day_credit(day,(Payout){0,item->xp,0})) return false;
    if (order == H_WOOD) day->finds.driftwood += item->quantity;
    if (order == H_SHELLAC) h->shellac += item->quantity;
    if (order == H_SPACKLE) h->spackle += item->quantity;
    if (order == H_RYE) ++h->rye;
    h->order = H_EMPTY;
    if (order == H_CART || order == H_YELLOW_MUSTARD || order == H_SPICY_SAUCE ||
        (goal == H_SUPPLIES && order != H_WOOD) || goal == H_COOK) season_action(day);
    return true;
}

static void fed(FirstDay *day, int guest)
{
    day->halloween.served |= 1 << (guest-HAUNT_CASPER);
    season_action(day);
    if (!day->season.done) day->halloween.served = 0;
}

bool halloween_serve(FirstDay *day, int guest)
{
    if (!halloween_guest(day,guest) || !day->season.told) return false;
    Halloween *h = &day->halloween;
    int goal = day->season.goal;
    if (guest == H_SLASHER_GUEST) {
        if (goal != H_SLASHER || !day->kitchen.stock[BURGER]) return false;
        --day->kitchen.stock[BURGER];
        season_action(day);
        return true;
    }
    if (guest == H_JENKINS_GUEST) {
        bool first = !h->first;
        if (!h->rye || (first ? goal != H_FIRST && goal < H_PATCH : goal != H_FIVE) ||
            !day_credit(day,(Payout){130,first ? 101 : 1,0})) return false;
        --h->rye;
        if (first) {
            h->first = 1;
            ++h->tables;
            halloween_deliver(day);
            season_earn(day,10);
        }
        if (!first || goal == H_FIRST) season_action(day);
        return true;
    }
    if (guest < HAUNT_CASPER || guest > HAUNT_GOOBER || goal < H_CASPER ||
        (h->served & (1 << (guest-HAUNT_CASPER)))) return false;
    if (goal == H_KEBOBS) {
        if (h->order != H_KEBOB || h->ticks || !day_credit(day,(Payout){0,halloween_menu[H_KEBOB].xp,0}))
            return false;
        h->order = H_EMPTY;
        fed(day,guest);
        return true;
    }
    if (!h->first || !h->rye || (goal == H_CASPER && guest != HAUNT_CASPER) ||
        !day_credit(day,(Payout){130,1,0})) return false;
    --h->rye;
    // Median of BonusPaytables 100 for 9016, paid in resource 51 here.
    season_earn(day,30);
    if (goal == H_ROUND) fed(day,guest);
    else if (goal == H_CASPER) season_action(day);
    return true;
}

bool halloween_claim_episode(FirstDay *day)
{
    if (!halloween_poltergeist(day) || day->season.goal != H_PESKY || !day->season.told ||
        !day_credit(day,(Payout){0,100,0})) return false;
    ++day->halloween.houses;
    halloween_deliver(day);
    season_earn(day,150);
    season_action(day);
    return true;
}

bool halloween_valid(const FirstDay *day)
{
    const Halloween *h = &day->halloween;
    const Season *s = &day->season;
    int years = s->opened ? s->opened/10000-1969-(s->opened%10000 < 1001) : 0;
    if ((unsigned)h->recipe > 1 || (h->recipe && !years) ||
        (unsigned)h->expired > 1 || (h->expired && (!october(day) ||
            (s->goal != H_SITE && s->goal != H_SUPPLIES && s->goal != H_PATCH))) ||
        h->spent < 0 || h->spent%3 || h->spent > day->finds.driftwood ||
        (unsigned)h->tables > (unsigned)years || (unsigned)h->houses > (unsigned)years ||
        h->tables > h->spent/3 || h->houses > h->spent/3 || (h->spent && !halloween_recipe(day))) return false;
    if (!halloween_poltergeist(day))
        return !h->order && !h->ticks && !h->shellac && !h->spackle && !h->rye && !h->served && !h->first;
    const SeasonGoal *goal = &halloween_goals[s->goal];
    if ((s->goal < H_SITE && h->recipe) || (goal->building && !day_built(day,goal->building-1)) ||
        (goal->type == GOAL_EVENT && s->done >= goal->amount)) return false;
    if ((unsigned)h->first > 1 || (h->first && (s->goal <= H_FIRST || !h->spent || s->count < 10 ||
                                              (!h->tables && !prize_count(day,FORTUNE_TABLE)))) ||
        (!h->first && (s->goal == H_CASPER || s->goal == H_SAUCE || s->goal == H_PESKY ||
                      ((s->goal == H_ROUND || s->goal == H_FIVE) && s->done)))) return false;
    if ((unsigned)h->order >= H_ORDERS || h->ticks < 0 || h->ticks > halloween_menu[h->order].seconds*SIM_HZ ||
        (unsigned)h->shellac > 3 || (h->shellac && h->shellac != 3) ||
        (unsigned)h->spackle > 3 || (unsigned)h->rye > 1 || (unsigned)h->served > 31) return false;
    if (h->order && !offered(day,h->order)) return false;
    if ((h->shellac || h->spackle || h->rye || h->first) && (!s->placed || !day_built(day,MARKET_LOT))) return false;
    if ((h->order == H_RYE || h->rye) && (!h->spent || h->rye + (h->order == H_RYE) > 1)) return false;
    if (!h->first && (h->shellac || h->order == H_SHELLAC) && day_driftwood(day) < 3) return false;
    if (s->goal == H_SUPPLIES && (h->shellac != 3*s->done || h->spackle || h->rye)) return false;
    if (s->goal == H_COOK && (h->shellac != (h->order ? 0 : 3) || h->spackle != (h->order ? 0 : 2) || h->rye)) return false;
    if (s->goal == H_FIRST && (!h->rye || h->shellac || h->spackle)) return false;
    if (s->goal != H_ROUND && s->goal != H_KEBOBS) return !h->served;
    int count = 0;
    for (int mask = h->served; mask; mask >>= 1) count += mask & 1;
    return count == s->done;
}
