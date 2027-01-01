/* HEX-285, HEX-307, HEX-309: what the events can do beyond winter, shown with events that don't exist. */
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/prizes.h"
#include "core/rides.h"
#include "core/season.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)
#define LIST(list) (int)(sizeof (list)/sizeof *(list))

enum { MINUTE = 60*SIM_HZ, HOUR = 60*MINUTE, RENT = 75*MINUTE, PAUSE = 8*HOUR };

/* ---- the events ----------------------------------------------------------- */

// This table takes the place of season_table.c. The fair needs everything at once.
enum { GATE, NAP, SWEEP, PAINT, NAILS, ROLLS, CONES, CHEER, DANCE, SUNDAE,
       SPONGE_SHIFT, STAR_SHIFT, SQUID_SHIFT, SPONGE_SCOOPS, SPONGE_FLYERS, FAIR_TASKS };
enum { F_GATE, F_NAP, F_PLACE, F_RENT, F_THREE, F_BOOTH, F_ROLLS, F_CONES, F_CHEER, F_DANCE, F_RICH, F_PERMIT, F_ARCH, F_SUNDAE, F_LAST, F_END };

static const SeasonTask fair_tasks[FAIR_TASKS] = {
    [GATE]   = {.name="Lift the gate",   .who=BILL,      .seconds=60,  .count=5},
    [NAP]    = {.name="Take a nap",      .who=SPONGEBOB, .seconds=60,  .count=5, .indoors=true, .reward={10,1,0}},
    [SWEEP]  = {.name="Sweep the stall", .who=SPONGEBOB, .seconds=120, .count=5, .indoors=true, .place=AT_EVENT},
    [PAINT]  = {.name="Paint the stall", .who=PATRICK,   .seconds=120, .count=5, .indoors=true, .place=AT_EVENT},
    [NAILS]  = {.name="Count the nails", .who=SQUIDWARD, .seconds=120, .count=5, .indoors=true, .place=AT_EVENT},
    [ROLLS]  = {.name="Fetch the rolls", .who=PATRICK,   .seconds=60,  .count=5, .indoors=true, .place=BAKERY_LOT+1},
    [CONES]  = {.name="Fetch the cones", .who=PATRICK,   .seconds=60,  .count=5, .indoors=true, .place=ICE_CREAM_LOT+1},
    [CHEER]  = {.name="Learn a cheer",   .who=PEARL,     .seconds=60,  .count=5, .indoors=true},
    [DANCE]  = {.name="Learn a dance",   .who=PEARL,     .seconds=60,  .count=5, .indoors=true, .place=BILL_LOT+1},
    [SUNDAE] = {.name="Eat a sundae",    .who=PATRICK,   .seconds=60,  .count=5, .indoors=true, .place=ICE_CREAM_LOT+1},

    [SPONGE_SHIFT]  = {.name="Work", .who=SPONGEBOB, .seconds=3600, .count=9, .indoors=true, .place=AT_EVENT, .opens=F_THREE},
    [STAR_SHIFT]    = {.name="Work", .who=PATRICK,   .seconds=3600, .count=9, .indoors=true, .place=AT_EVENT, .opens=F_THREE, .reward={50,11,0}},
    [SQUID_SHIFT]   = {.name="Work", .who=SQUIDWARD, .seconds=3600, .count=9, .indoors=true, .place=AT_EVENT, .opens=F_THREE},
    [SPONGE_SCOOPS] = {.name="Scoop", .who=SPONGEBOB, .seconds=3600, .count=9, .indoors=true, .place=ICE_CREAM_LOT+1, .opens=F_THREE},
    [SPONGE_FLYERS] = {.name="Hand out flyers", .who=SPONGEBOB, .seconds=3600, .count=9, .opens=F_THREE}
};

#define SHOW CAST(PEARL)|CAST(BILL)
static const SeasonGoal fair_goals[F_END] = {
    [F_GATE]   = {.name="Lift the gate",      .type=GOAL_TASKS, .tasks={GATE+1}, .cast=CAST(BILL)},
    [F_NAP]    = {.name="Take a nap",         .type=GOAL_TASKS, .tasks={NAP+1}},
    [F_PLACE]  = {.name="Place the stall",    .type=GOAL_PLACE},
    [F_RENT]   = {.name="Collect the rent",   .type=GOAL_LAUNCH},
    [F_THREE]  = {.name="Get the stall done", .type=GOAL_TASKS, .tasks={SWEEP+1,PAINT+1,NAILS+1}},
    [F_BOOTH]  = {.name="Show the plant",     .type=GOAL_PRIZE, .prize=1, .reward={100,0,0}},
    [F_ROLLS]  = {.name="Fetch the rolls",    .type=GOAL_TASKS, .tasks={ROLLS+1}},
    [F_CONES]  = {.name="Fetch the cones",    .type=GOAL_TASKS, .tasks={CONES+1}},
    [F_CHEER]  = {.name="Learn a cheer",      .type=GOAL_TASKS, .tasks={CHEER+1}, .cast=SHOW},
    [F_DANCE]  = {.name="Learn a dance",      .type=GOAL_TASKS, .tasks={DANCE+1}, .cast=SHOW},
    [F_RICH]   = {.name="Earn 60 tickets",    .type=GOAL_TOTAL, .amount=60, .cast=SHOW},
    [F_PERMIT] = {.name="Earn the permit",    .type=GOAL_TOTAL, .amount=70, .building=POLICE_LOT+1},
    [F_ARCH]   = {.name="Show the arch",      .type=GOAL_PRIZE, .prize=3},
    [F_SUNDAE] = {.name="Eat a sundae",       .type=GOAL_TASKS, .tasks={SUNDAE+1}, .cast=CAST(SQUIDWARD), .waits=true},
    [F_LAST]   = {.name="Win everything",     .type=GOAL_TOTAL, .amount=300}
};

enum { R_PLANT, R_WHEEL, R_ARCH, R_COASTER, R_WHEEL_AGAIN, FAIR_REWARDS };
static const SeasonReward fair_rewards[FAIR_REWARDS] = {
    [R_PLANT]       = {.count=10,  .kind=WINTER_PLANT_2},
    [R_WHEEL]       = {.count=40,  .ride=FERRIS_WHEEL+1, .coins=3600},
    [R_ARCH]        = {.count=100, .kind=CANDY_ARCH},
    [R_COASTER]     = {.count=200, .ride=ROLLERCOASTER+1, .coins=4000},
    [R_WHEEL_AGAIN] = {.count=300, .ride=FERRIS_WHEEL+1, .coins=3600}
};

static const SeasonTask tide_tasks[] = {{.name="Report a crab", .who=PATRICK, .seconds=60, .count=5, .indoors=true, .place=POLICE_LOT+1}};
static const SeasonGoal tide_goals[] = {
    {.name="Place the pier", .type=GOAL_PLACE},
    {.name="Report a crab", .type=GOAL_TASKS, .tasks={1}, .cast=CAST(SQUIDWARD), .waits=true},
    {.name="Stock up", .type=GOAL_TOTAL, .amount=20, .building=MARKET_LOT+1, .waits=true}
};
static const SeasonReward tide_rewards[] = {{.count=5, .ride=FERRIS_WHEEL+1, .coins=3600}};
static const SeasonTask ebb_tasks[] = {{.name="Collect shells", .who=SPONGEBOB, .seconds=60, .count=5}};
static const SeasonGoal ebb_goals[] = {{.name="Collect shells", .type=GOAL_TASKS, .tasks={1}}};
static const SeasonReward ebb_rewards[] = {{.count=5, .kind=WINTER_PLANT_5}};

// A race against the calendar. No rent, no loads, and the final two points
// come from the rules just before the prizes go into storage.
enum { P_WOOD, P_ROUTE, P_SITE, P_POINTS, P_FLAGS, P_EVE, P_GUEST, P_NEW_YEAR, P_SCORE, P_CLOSE, P_END };
static const SeasonTask parade_tasks[] = {
    {.name="Raise a flag", .who=PATRICK, .seconds=60, .count=3, .indoors=true, .place=AT_EVENT},
    {.name="Paint a flag", .who=SPONGEBOB, .seconds=120, .count=4},
    {.name="Play a tune", .who=DAVE, .seconds=180, .count=5, .opens=P_POINTS, .indoors=true, .place=AT_EVENT},
    {.name="Plan the route", .who=PEARL, .seconds=60, .count=2}
};
static const SeasonGoal parade_goals[P_END] = {
    [P_WOOD]     = {.name="Collect wood", .type=GOAL_WOOD, .amount=10, .reward={100,0,0}},
    [P_ROUTE]    = {.name="Plan the route", .type=GOAL_TASKS, .tasks={4}, .cast=CAST(PEARL)},
    [P_SITE]     = {.name="Place the stage", .type=GOAL_PLACE},
    [P_POINTS]   = {.name="Earn six points", .type=GOAL_TOTAL, .amount=6},
    [P_FLAGS]    = {.name="Prepare the flags", .type=GOAL_TASKS, .tasks={1,2}, .reward={200,0,0}},
    [P_EVE]      = {.name="Wait for the parade", .type=GOAL_DATE, .date=1230, .reward={13,0,0}},
    [P_GUEST]    = {.name="Find a marshal", .type=GOAL_TOTAL, .amount=40, .building=POLICE_LOT+1, .waits=true},
    [P_NEW_YEAR] = {.name="Wait for New Year", .type=GOAL_DATE, .date=101, .reward={17,0,0}},
    [P_SCORE]    = {.name="Score 20", .type=GOAL_TOTAL, .amount=20},
    [P_CLOSE]    = {.name="Wait until midnight", .type=GOAL_DATE, .date=104}
};
static const SeasonReward parade_rewards[] = {{.count=20, .kind=CANDY_ARCH}};
static int calls, called_on, seen_goal, seen_site;
static SeasonChange seen_change;

static void parade(FirstDay *d, int today, SeasonChange change)
{
    CHECK(season_running(d) && d->season.id == SEASON_WINTER);
    ++calls;
    called_on = today;
    seen_goal = d->season.goal;
    seen_site = d->season.placed;
    seen_change = change;
    if (change == SEASON_STARTED) CHECK(!d->season.count && !d->season.placed);
    if (change == SEASON_ENDED && d->season.placed) {
        CHECK(!season_task_start(d,2) && !season_run(d,MINUTE) && !season_free_places(d));
        season_earn(d,2);
    }
}

const SeasonDef season_defs[SEASON_COUNT] = {
    [SEASON_WINTER] = {
        .name="Parade", .units={"Point","Points"}, .opens=1227, .closes=103, .resident=SANDY,
        .tasks=parade_tasks, .goals=parade_goals, .rewards=parade_rewards,
        .task_count=LIST(parade_tasks), .goal_count=P_END, .reward_count=LIST(parade_rewards),
        .prop=BOTTLE_SHOOTER, .load_limit=0, .places=1, .rules=parade
    },
    [SEASON_HALLOWEEN] = {
        .name="The Fair", .units={"Ticket","Tickets"}, .opens=1001, .closes=1031, .resident=PATRICK, .aim="Win everything!",
        .tasks=fair_tasks, .goals=fair_goals, .rewards=fair_rewards,
        .task_count=FAIR_TASKS, .goal_count=F_END, .reward_count=FAIR_REWARDS,
        .prop=BOTTLE_SHOOTER, .load_seconds=RENT/SIM_HZ, .load_limit=1, .load_reward={75,4,0}, .rent=true, .places=2,
        .gift=BOUQUET, .gift_count=15, .gift_seconds=PAUSE/SIM_HZ,
        .turns=SEASON_GAMES // Which doesn't exist, so the fair comes every year.
    },
    // Two in the same month. The first has a building that makes nothing, the second has none.
    [SEASON_CARNIVAL] = {
        .name="High Tide", .units={"Drop","Drops"}, .opens=201, .closes=229, .resident=PATRICK, .turns=SEASON_SWEETHEARTS,
        .tasks=tide_tasks, .goals=tide_goals, .rewards=tide_rewards, .task_count=1, .goal_count=LIST(tide_goals), .reward_count=1,
        .prop=BOTTLE_SHOOTER, .gift=BOUQUET, .gift_count=4
    },
    [SEASON_SWEETHEARTS] = {
        .name="Low Tide", .units={"Shell","Shells"}, .opens=201, .closes=229, .resident=PATRICK, .turns=SEASON_CARNIVAL,
        .tasks=ebb_tasks, .goals=ebb_goals, .rewards=ebb_rewards, .task_count=1, .goal_count=1, .reward_count=1
    },
    // Everything but a name, and all year round
    [SEASON_GAMES] = {
        .units={"Nothing","Nothing"}, .opens=101, .closes=1231, .resident=KRABS,
        .tasks=ebb_tasks, .goals=ebb_goals, .rewards=ebb_rewards, .task_count=1, .goal_count=1, .reward_count=1
    }
};

/* ---- towns ---------------------------------------------------------------- */

static FirstDay day;
static Town town;

static Cell room(int kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (day_check_facing(&day,&town,(Object){kind,x,y},-1,0) == PLACE_OK) return (Cell){x,y};
    CHECK(!"no room");
    return (Cell){0};
}

static void add(int lot)
{
    day.lots[lot] = room(lot_kinds[lot]);
    CHECK(day_valid(&day) && day_town(&day,&town));
}

// SpongeBob, Dave, Patrick and a Bakery, at a level where everything else can follow in any order
static void settle(void)
{
    static const int first[] = {PINEAPPLE_LOT,DAVE_LOT,BAKERY_LOT};
    day_init(&day);
    day.kitchen.coins = 5000;
    day.kitchen.xp = 200000;
    day.harvests = 63;
    day.sectors = 0xffff;
    CHECK(day_clear(&day,(Cell){10,2},0));
    day.wishes[DAVE].served = 1;
    CHECK(day_town(&day,&town));
    for (int i = 0; i < LIST(first); ++i) {
        day.lots[first[i]] = room(lot_kinds[first[i]]);
        CHECK(day_town(&day,&town));
    }
    add(PATRICK_LOT);
}

static size_t encode(uint8_t data[DAY_SAVE_BYTES])
{
    size_t size = day_encode(&day,data);
    CHECK(size);
    return size;
}

// Where a part of the save begins, or zero
static size_t part(const uint8_t *data, size_t size, const char *tag)
{
    for (size_t i = 0; i+8 < size; ++i)
        if (!memcmp(data+i,tag,4)) return i;
    return 0;
}

static void reload(void)
{
    static uint8_t data[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    size_t size = encode(data);
    FirstDay back;
    CHECK(day_decode(&back,data,size) && !back.rides_built);
    CHECK(!memcmp(&back.season,&day.season,sizeof day.season));
    CHECK(!memcmp(&back.season_kept,&day.season_kept,sizeof day.season_kept));
    CHECK(!memcmp(back.prizes,day.prizes,sizeof day.prizes));
    const SeasonKept *kept = &day.season_kept;
    CHECK(!part(data,size,"CARN") == (!kept->held && !kept->rides && !kept->rest));
    back.rides_built = day.rides_built; // The City knows them.
    day = back;
    CHECK(encode(again) == size && !memcmp(data,again,size) && day_town(&day,&town));
}

/* ---- playing -------------------------------------------------------------- */

static void open_goal(int number)
{
    CHECK(day.season.goal == number && season_untold(&day) && !season_waiting(&day));
    season_told(&day);
    CHECK(day.season.goal == number && !season_untold(&day));
    reload();
}

static void work(int task)
{
    const SeasonTask *t = &season_def(&day)->tasks[task];
    int count = day.season.count;
    day.visits[t->who] = 0;
    CHECK(season_task_open(&day,task) && season_task_start(&day,task));
    CHECK(day_away(&day,t->who) == t->indoors && !season_run(&day,t->seconds*SIM_HZ-1));
    reload();
    CHECK(season_run(&day,1) && !season_task_start(&day,task));
    reload();
    CHECK(season_task_claim(&day,t->who,NULL) && day.season.count == count+t->count);
    reload();
}

static void build(void)
{
    int kind = season_def(&day)->prop;
    Cell at = room(kind);
    CHECK(season_can_place(&day) && season_place(&day,&town,(Object){kind,at.x,at.y}));
    reload();
}

static void show(int kind)
{
    Cell at = room(kind);
    int slot = 0;
    while (slot < PRIZE_LIMIT && (day.prizes[slot].kind != kind || day.prizes[slot].placed)) ++slot;
    CHECK(slot < PRIZE_LIMIT && prize_place(&day,&town,slot,(Object){kind,at.x,at.y},0));
}

// The fair up to a goal, in a town that has everyone it needs
static void play_to(int goal)
{
    while (day.season.goal < goal) {
        int number = day.season.goal;
        if (fair_goals[number].type == GOAL_TOTAL && day.season.count >= fair_goals[number].amount) {
            season_told(&day); // It has that much already.
            CHECK(day.season.goal > number);
            continue;
        }
        open_goal(number);
        if (number == F_PLACE) build();
        else if (number == F_RENT) CHECK(season_run(&day,RENT) && season_launch(&day,NULL));
        else if (number == F_BOOTH || number == F_ARCH) {
            int prize = number == F_BOOTH ? R_PLANT : R_ARCH;
            if (day.season.count < fair_rewards[prize].count) season_earn(&day,fair_rewards[prize].count-day.season.count);
            if (!season_claimed(&day,prize)) CHECK(season_claim(&day,prize));
            show(fair_rewards[prize].kind);
            CHECK(season_run(&day,1));
        }
        else if (fair_goals[number].type == GOAL_TOTAL) season_earn(&day,fair_goals[number].amount-day.season.count);
        else for (int i = 0; i < GOAL_JOBS && fair_goals[number].tasks[i]; ++i) work(fair_goals[number].tasks[i]-1);
        CHECK(day.season.goal > number);
        reload();
    }
}

static void big_town(void)
{
    settle();
    add(SQUIDWARD_LOT);
    add(ANCHOR_LOT);
    add(BILL_LOT);
    add(ICE_CREAM_LOT);
    add(POLICE_LOT);
}

static void fair(int goal)
{
    big_town();
    CHECK(season_date(&day,20271001) == SEASON_STARTED && day.season.id == SEASON_HALLOWEEN);
    play_to(goal);
}

/* ---- names and turns ------------------------------------------------------ */

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static void sign(uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size-4; ++i) hash = (hash ^ data[i])*16777619u;
    put32(data+size-4,hash);
}

// The parade needs Sandy. The games have no name, even though Krabs is always here.
static void nameless(void)
{
    static uint8_t data[DAY_SAVE_BYTES];
    settle();
    FirstDay quiet = day, back;
    static const int dates[] = {20270101,20270131,20270315,20270523,20270930,20271224};
    for (int i = 0; i < LIST(dates); ++i)
        CHECK(season_date(&day,dates[i]) == SEASON_SAME && !memcmp(&day,&quiet,sizeof day));
    CHECK(season_date(&day,20271001) == SEASON_STARTED);
    size_t size = encode(data), seas = part(data,size,"SEAS");
    CHECK(seas && day_decode(&back,data,size));
    static const int numbers[] = {SEASON_WINTER,SEASON_GAMES,SEASON_COUNT};
    for (int i = 0; i < LIST(numbers); ++i) {
        put32(data+seas+8,(uint32_t)numbers[i]);
        sign(data,size);
        CHECK(!day_decode(&back,data,size));
    }
    day.season.owed[SEASON_GAMES][0] = 1;
    CHECK(!day_valid(&day));
    // Everything else about it would be right.
    day.season = (Season){.id=SEASON_GAMES,.opened=20270101};
    CHECK(!day_valid(&day) && !season_def(&day) && !season_running(&day));
    day.season = (Season){.id=SEASON_HALLOWEEN,.opened=20271001};
    CHECK(day_valid(&day) && season_running(&day));
}

static int february(int year, bool place)
{
    int before = day.season.opened;
    CHECK(season_date(&day,year*10000+131) == SEASON_SAME);
    CHECK(season_date(&day,year*10000+203) == SEASON_STARTED && day.season.opened == year*10000+201);
    CHECK(day.season.opened > before && season_date(&day,year*10000+204) == SEASON_SAME);
    int id = day.season.id;
    reload();
    FirstDay wrong = day;
    wrong.season_kept.held ^= 1u << id;
    CHECK(!day_valid(&wrong));
    if (place && season_def(&day)->prop) {
        open_goal(0);
        build();
        wrong = day;
        wrong.season_kept.held = 1u << SEASON_SWEETHEARTS;
        CHECK(!day_valid(&wrong));
    }
    int last = year*10000 + (year%4 ? 228 : 229); // These years span two leap days.
    CHECK(season_date(&day,last) == SEASON_SAME && season_days_left(&day,last) == 1);
    CHECK(season_date(&day,year*10000+301) == SEASON_ENDED);
    wrong = day;
    wrong.season_kept.held ^= 1u << id;
    CHECK(!day_valid(&wrong));
    // The other one doesn't use what's left of the month, not even with a clock that was set back.
    CHECK(season_date(&day,year*10000+203) == SEASON_SAME && season_date(&day,year*10000+201) == SEASON_SAME);
    CHECK(day_town(&day,&town));
    reload();
    return id;
}

static void turns(void)
{
    settle();
    CHECK(february(2027,false) == SEASON_CARNIVAL && !day.season_kept.held);
    CHECK(february(2028,false) == SEASON_CARNIVAL && !day.season_kept.held); // It never stood, so it comes again.
    CHECK(february(2029,true) == SEASON_CARNIVAL && day.season_kept.held == 1u << SEASON_CARNIVAL);
    CHECK(february(2030,true) == SEASON_SWEETHEARTS && day.season_kept.held == 1u << SEASON_SWEETHEARTS);
    CHECK(february(2032,false) == SEASON_CARNIVAL && day.season_kept.held == 1u << SEASON_SWEETHEARTS); // 2031 was missed.
    CHECK(february(2033,true) == SEASON_CARNIVAL && february(2034,true) == SEASON_SWEETHEARTS);
    // Other events in between don't matter.
    CHECK(season_date(&day,20341005) == SEASON_STARTED && day.season.id == SEASON_HALLOWEEN);
    CHECK(season_date(&day,20341101) == SEASON_ENDED && february(2035,true) == SEASON_CARNIVAL);
    for (int year = 2035; year < 2038; ++year) {
        CHECK(season_date(&day,year*10000+1002) == SEASON_STARTED && day.season.id == SEASON_HALLOWEEN);
        play_to(F_RENT);
        CHECK(season_date(&day,year*10000+1101) == SEASON_ENDED && day_town(&day,&town));
        CHECK(day.season_kept.held == 1u << SEASON_CARNIVAL);
    }
}

/* ---- cast ----------------------------------------------------------------- */

static void small_town(void)
{
    settle();
    CHECK(season_date(&day,20271001) == SEASON_STARTED);
    CHECK(day.season.goal == F_NAP); // Bill's goal never came up, although it's the first.
    play_to(F_THREE);
    // Squidward isn't in the cast, so his job waits for him, like in winter.
    CHECK(season_missing(&day) == SQUIDWARD && season_goal(&day) == &fair_goals[F_THREE] && !season_waiting(&day));
    CHECK(!season_untold(&day));
    add(SQUIDWARD_LOT);
    play_to(F_ROLLS);
    open_goal(F_ROLLS);
    work(ROLLS);
    // No ice cream, no Pearl, no Bill, no police: one goal goes because of its job's place, three because of
    // their cast, one because of its building.
    CHECK(day.season.goal == F_ARCH && season_untold(&day) && !season_waiting(&day));
    reload();
    // Whoever comes too late doesn't bring them back.
    add(ANCHOR_LOT);
    add(BILL_LOT);
    add(ICE_CREAM_LOT);
    add(POLICE_LOT);
    CHECK(day.season.goal == F_ARCH && !season_task_open(&day,CHEER) && !season_task_open(&day,CONES));
    play_to(F_END);
    CHECK(!season_goal(&day) && season_untold(&day)); // The last scene
}

static void whole_cast(void)
{
    fair(F_CHEER);
    CHECK(season_goal(&day) == &fair_goals[F_CHEER]);
    play_to(F_END);
    // Half of the cast is none of it.
    settle();
    add(SQUIDWARD_LOT);
    add(ANCHOR_LOT);
    CHECK(season_date(&day,20271001) == SEASON_STARTED);
    play_to(F_ROLLS);
    open_goal(F_ROLLS);
    work(ROLLS);
    CHECK(day.season.goal == F_ARCH);
}

// The story stops, the fair goes on.
static void waiting(void)
{
    settle();
    add(SQUIDWARD_LOT);
    CHECK(season_date(&day,20271001) == SEASON_STARTED);
    play_to(F_ARCH);
    open_goal(F_ARCH);
    season_earn(&day,100);
    CHECK(season_claim(&day,R_ARCH));
    show(CANDY_ARCH);
    CHECK(season_run(&day,1) && day.season.goal == F_SUNDAE);
    // Squidward is here, the ice cream isn't.
    int total = -1;
    CHECK(season_waiting(&day) && !season_goal(&day) && !season_untold(&day) && season_missing(&day) == -1);
    CHECK(season_progress(&day,&total) == 0 && total == 0 && season_def(&day)->aim);
    season_told(&day);
    CHECK(!day.season.told && !season_task_open(&day,SUNDAE) && !season_can_place(&day));
    season_earn(&day,1000);
    work(SPONGE_SHIFT);
    CHECK(day.season.goal == F_SUNDAE && season_waiting(&day) && season_claim(&day,R_COASTER));
    // The shift ran down the rent clock too. A full load is news even while the story waits.
    int left = day.season.loading, coins = day.kitchen.coins, tickets = day.season.count;
    CHECK(left > 1 && left < HOUR && !season_run(&day,left-1) && !season_launch(&day,NULL));
    CHECK(season_run(&day,1) && day.season.loaded == 1 && !season_run(&day,HOUR-left));
    CHECK(season_launch(&day,NULL) && day.kitchen.coins == coins+75 && day.season.count == tickets);
    CHECK(day.season.goal == F_SUNDAE && season_waiting(&day) && !season_run(&day,HOUR));
    FirstDay end = day;
    add(ICE_CREAM_LOT);
    CHECK(!season_waiting(&day) && season_goal(&day) == &fair_goals[F_SUNDAE]);
    play_to(F_END);
    // If nobody comes, the event ends like any other.
    CHECK(season_date(&end,20271101) == SEASON_ENDED && !season_waiting(&end) && season_untold(&end) && day_valid(&end));
}

// A building counts like a person, whether a job takes place in it or not.
static void a_building(void)
{
    settle();
    add(POLICE_LOT);
    add(SQUIDWARD_LOT);
    CHECK(season_date(&day,20271001) == SEASON_STARTED);
    play_to(F_ROLLS);
    open_goal(F_ROLLS);
    work(ROLLS);
    CHECK(day.season.goal == F_PERMIT && season_goal(&day) == &fair_goals[F_PERMIT]);
    play_to(F_ARCH);

    // Bought is not built yet.
    settle();
    CHECK(season_date(&day,20270201) == SEASON_STARTED);
    open_goal(0);
    build();
    CHECK(season_waiting(&day) && day.season.goal == 1);
    day.lots[POLICE_LOT] = room(POLICE_STATION);
    day.construction[POLICE_LOT] = 1;
    CHECK(day_valid(&day) && season_waiting(&day));
    CHECK(day_build_step(&day,1) && day_town(&day,&town));
    CHECK(season_waiting(&day) && !season_untold(&day)); // The job has a place, but the cast isn't here yet.
    add(SQUIDWARD_LOT);
    open_goal(1);
    work(0);
    season_earn(&day,50);
    CHECK(day.season.goal == 2 && season_waiting(&day) && !season_goal(&day) && !season_untold(&day));

    // Nobody works at Barg'N-Mart. Even with enough drops the scene waits for opening day.
    Cell at = room(NET_STORE);
    CHECK(day_build(&day,&town,(Object){NET_STORE,at.x,at.y}));
    at = room(MARKET);
    CHECK(day_begin_build(&day,&town,(Object){MARKET,at.x,at.y},0));
    CHECK(!day_build_step(&day,build_ticks(MARKET_LOT)-1));
    reload();
    season_told(&day);
    CHECK(day.season.goal == 2 && !day.season.told && season_waiting(&day));
    CHECK(day_build_step(&day,1) && !season_waiting(&day) && season_goal(&day) == &tide_goals[2]);
    CHECK(season_untold(&day));
    season_told(&day);
    CHECK(day.season.goal == LIST(tide_goals) && day_valid(&day)); // It has the drops already.
}

// A job that's picked up after the end still counts. The goals that didn't fit this town don't.
static void late_pickup(void)
{
    settle();
    add(SQUIDWARD_LOT);
    CHECK(season_date(&day,20271001) == SEASON_STARTED);
    play_to(F_ROLLS);
    open_goal(F_ROLLS);
    CHECK(season_task_start(&day,ROLLS));
    season_earn(&day,90-day.season.count);
    CHECK(season_date(&day,20271101) == SEASON_ENDED && day_town(&day,&town) && day.season.goal == F_ROLLS);
    reload();
    CHECK(season_task_claim(&day,PATRICK,NULL) && day.season.goal == F_ARCH && !season_goal(&day));
    reload();
}

/* ---- places --------------------------------------------------------------- */

static int shifts(void)
{
    int open = 0;
    for (int i = SPONGE_SHIFT; i < FAIR_TASKS; ++i) open += season_task_open(&day,i);
    return open;
}

static void places(void)
{
    fair(F_THREE);
    CHECK(!shifts() && season_free_places(&day) == 2);
    open_goal(F_THREE);
    CHECK(shifts() == 5);
    // Two shifts fill the stall. The story still finds room there, all others don't.
    CHECK(season_task_start(&day,STAR_SHIFT) && season_free_places(&day) == 1);
    CHECK(season_task_start(&day,SQUID_SHIFT) && season_free_places(&day) == 0);
    CHECK(season_task_open(&day,SPONGE_SHIFT) && !season_task_start(&day,SPONGE_SHIFT) && day_idle(&day,SPONGEBOB));
    CHECK(season_task_start(&day,SWEEP) && season_free_places(&day) == 0);
    reload();
    CHECK(season_run(&day,2*MINUTE) && season_task_claim(&day,SPONGEBOB,NULL));
    // Elsewhere there's room, too. A place is free again once the shift is paid.
    CHECK(season_task_start(&day,SPONGE_SCOOPS) && season_run(&day,58*MINUTE) && season_free_places(&day) == 0);
    CHECK(season_task_claim(&day,PATRICK,NULL) && season_free_places(&day) == 1 && season_task_start(&day,PAINT));
    CHECK(season_task_claim(&day,SQUIDWARD,NULL) && season_free_places(&day) == 2 && season_task_start(&day,NAILS));
    int total;
    CHECK(season_progress(&day,&total) == 1 && total == 3);
    CHECK(season_run(&day,2*MINUTE) && season_task_claim(&day,SQUIDWARD,NULL) && season_task_claim(&day,SPONGEBOB,NULL));
    CHECK(season_progress(&day,NULL) == 2 && !season_task_start(&day,NAILS));
    reload();
    CHECK(season_task_claim(&day,PATRICK,NULL) && day.season.goal == F_BOOTH);

    // At the end everyone comes home, wherever they were.
    CHECK(season_task_start(&day,STAR_SHIFT) && season_task_start(&day,SQUID_SHIFT) && season_task_start(&day,SPONGE_SCOOPS));
    CHECK(season_date(&day,20271101) == SEASON_ENDED && !season_free_places(&day) && day_town(&day,&town));
    reload();
    int count = day.season.count;
    CHECK(season_task_claim(&day,PATRICK,NULL) && season_task_claim(&day,SQUIDWARD,NULL) && season_task_claim(&day,SPONGEBOB,NULL));
    CHECK(day.season.count == count+27 && day_valid(&day));
}

// A job in a building that the town doesn't have is not on offer.
static void no_such_building(void)
{
    settle();
    add(SQUIDWARD_LOT);
    CHECK(season_date(&day,20271001) == SEASON_STARTED && !season_free_places(&day));
    play_to(F_BOOTH);
    CHECK(shifts() == 4 && !season_task_open(&day,SPONGE_SCOOPS) && !season_task_start(&day,SPONGE_SCOOPS));
    day.lots[ICE_CREAM_LOT] = room(ICE_CREAM);
    day.construction[ICE_CREAM_LOT] = 1;
    CHECK(!season_task_open(&day,SPONGE_SCOOPS));
    day.construction[ICE_CREAM_LOT] = 0;
    CHECK(season_task_start(&day,SPONGE_SCOOPS) && day_valid(&day));
}

/* ---- the goal that wants to see a prize ----------------------------------- */

static void prize_goal(void)
{
    fair(F_BOOTH);
    CHECK(day.season.count >= 10 && !season_claimed(&day,R_PLANT));
    // The scene hands it over. Then it has to stand somewhere.
    open_goal(F_BOOTH);
    CHECK(season_claimed(&day,R_PLANT) && prizes_stored(&day,WINTER_PLANT_2) == 1 && !season_run(&day,HOUR));
    int coins = day.kitchen.coins, total;
    CHECK(season_progress(&day,&total) == 0 && total == 1);
    show(WINTER_PLANT_2);
    reload();
    CHECK(season_run(&day,1) && day.season.goal == F_ROLLS && day.kitchen.coins == coins+100);

    // This one isn't reached yet when the story asks for it.
    play_to(F_ARCH);
    open_goal(F_ARCH);
    CHECK(day.season.count < 100 && !season_claim(&day,R_ARCH) && !season_run(&day,1));
    season_run(&day,HOUR);
    CHECK(day.season.goal == F_ARCH && day.season.told);
    season_earn(&day,100-day.season.count);
    CHECK(!season_run(&day,1) && season_claim(&day,R_ARCH) && !season_run(&day,1));
    show(CANDY_ARCH);
    CHECK(season_run(&day,1) && day.season.goal == F_SUNDAE);

    // One that already stands from another year counts at once.
    fair(F_BOOTH);
    CHECK(prize_win(&day,WINTER_PLANT_2));
    show(WINTER_PLANT_2);
    season_told(&day);
    CHECK(day.season.goal == F_ROLLS && prizes_stored(&day,WINTER_PLANT_2) == 1);

    // A full storage can't take it. The goal doesn't insist, and the prize stays on offer.
    fair(F_BOOTH);
    while (prize_count(&day,-1) < PRIZE_LIMIT) CHECK(prize_win(&day,HOLIDAY_TREE));
    season_told(&day);
    CHECK(day.season.goal == F_ROLLS && !season_claimed(&day,R_PLANT) && season_can_claim(&day,R_PLANT));
    reload();
}

/* ---- rides ---------------------------------------------------------------- */

static void check_rides(unsigned copies)
{
    const uint32_t *owed = day.season.owed[SEASON_HALLOWEEN];
    for (int i = 0; i < SEASON_REWARDS; ++i)
        CHECK(owed[i] == (i == R_WHEEL || i == R_COASTER || i == R_WHEEL_AGAIN ? copies : 0));
}

static void rides(void)
{
    enum { WHEEL = 1 << FERRIS_WHEEL, COASTER = 1 << ROLLERCOASTER };
    fair(F_ROLLS);
    season_earn(&day,300);
    int coins = day.kitchen.coins, prizes = prize_count(&day,-1);
    FirstDay before = day;
    // The first one is free to build, some day. A second one is worth its price.
    CHECK(!season_coins(&day,R_WHEEL) && !season_coins(&day,R_PLANT) && !season_coins(&day,-1) && !season_coins(&day,FAIR_REWARDS));
    CHECK(season_claim(&day,R_WHEEL) && !season_claim(&day,R_WHEEL) && !season_coins(&day,R_WHEEL));
    CHECK(day.season_kept.rides == WHEEL && day.kitchen.coins == coins && prize_count(&day,-1) == prizes);
    reload();
    CHECK(season_coins(&day,R_WHEEL_AGAIN) == 3600 && season_claim(&day,R_WHEEL_AGAIN) && !season_claim(&day,R_WHEEL_AGAIN));
    CHECK(day.season_kept.rides == WHEEL && day.kitchen.coins == coins+3600);

    // The town built one itself. A full wallet keeps the offer open.
    day = before;
    day.rides_built = COASTER;
    CHECK(season_coins(&day,R_COASTER) == 4000);
    day.kitchen.coins = INT_MAX;
    CHECK(!season_claim(&day,R_COASTER) && season_can_claim(&day,R_COASTER) && season_claim(&day,R_WHEEL));
    day.kitchen.coins = coins;
    CHECK(season_claim(&day,R_COASTER) && day.kitchen.coins == coins+4000 && day.season_kept.rides == WHEEL);
    reload();

    // Nobody claimed them. The end hands them over, and they outlast it.
    day = before;
    CHECK(season_date(&day,20271101) == SEASON_ENDED && day_town(&day,&town));
    CHECK(day.season_kept.rides == (WHEEL|COASTER) && day.kitchen.coins == coins+3600);
    check_rides(0);
    CHECK(prize_count(&day,CANDY_ARCH) == 1);
    reload();
    // Another event, another wheel, and the town still has no boardwalk.
    CHECK(season_date(&day,20280201) == SEASON_STARTED && day.season_kept.rides == (WHEEL|COASTER));
    season_earn(&day,5);
    coins = day.kitchen.coins;
    CHECK(season_coins(&day,0) == 3600 && season_claim(&day,0) && day.kitchen.coins == coins+3600);
    reload();

    // Owed to a full wallet, and paid as soon as it has room.
    day = before;
    day.season_kept.rides = WHEEL|COASTER;
    day.kitchen.coins = INT_MAX;
    CHECK(season_date(&day,20271101) == SEASON_ENDED && day_town(&day,&town));
    check_rides(1);
    reload();
    day.kitchen.coins = 0;
    CHECK(season_date(&day,20271102) == SEASON_SAME && day.kitchen.coins == 3600+4000+3600);
    check_rides(0);
}

/* ---- gifts ---------------------------------------------------------------- */

static void flower_shop(void)
{
    day.gifts[0].recipient = SPONGEBOB+1; // Its first order comes with the building.
    add(FLOWER_LOT);
    add(FIRST_POT);
}

static bool give(void)
{
    int who = gift_recipient(&day,BOUQUET);
    CHECK(who >= 0);
    day.visits[who] = 0;
    day.kitchen.stock[BOUQUET] = 1;
    day.gifts[0].cooldown = 0;
    return day_give(&day,who,BOUQUET,day.gifts[0].delivered,NULL);
}

static void gifts(void)
{
    static uint8_t data[DAY_SAVE_BYTES];
    fair(F_THREE);
    flower_shop();
    int count = day.season.count, coins = day.kitchen.coins;
    CHECK(!part(data,encode(data),"CARN") && season_gift(&day,BOUQUET) == 15 && !season_gift(&day,CAPSIZE));
    CHECK(give() && day.season.count == count+15 && day.season_kept.rest == PAUSE && !season_gift(&day,BOUQUET));
    CHECK(day.kitchen.coins == coins+180); // The Flower Shop pays as always.
    reload();
    // During the pause it's an ordinary bouquet.
    CHECK(give() && day.season.count == count+15 && day.kitchen.coins == coins+360 && day.season_kept.rest == PAUSE);
    season_run(&day,PAUSE-1);
    CHECK(!season_gift(&day,BOUQUET) && give() && day.season.count == count+15);
    season_run(&day,1);
    CHECK(!part(data,encode(data),"CARN") && season_gift(&day,BOUQUET) == 15);
    CHECK(give() && day.season.count == count+30);
    season_run(&day,INT_MAX);
    CHECK(!day.season_kept.rest);
    // It counts for goals, like all currency, and the pause ends with the event.
    play_to(F_LAST);
    open_goal(F_LAST);
    season_earn(&day,299-day.season.count);
    CHECK(day.season.goal == F_LAST && give() && day.season.goal == F_END && day.season_kept.rest == PAUSE);
    CHECK(season_date(&day,20271101) == SEASON_ENDED && !day.season_kept.rest && !season_gift(&day,BOUQUET) && day_town(&day,&town));
    count = day.season.count;
    CHECK(give() && day.season.count == count);
    // Without a pause every single one counts.
    CHECK(season_date(&day,20280203) == SEASON_STARTED && day.season.id == SEASON_CARNIVAL);
    CHECK(give() && give() && give() && day.season.count == 12 && !day.season_kept.rest);
}

/* ---- a building that pays rent -------------------------------------------- */

static void rent(void)
{
    fair(F_PLACE);
    open_goal(F_PLACE);
    build();
    CHECK(day.season.goal == F_RENT && !day.season.loaded && day.season.loading == RENT);
    CHECK(!season_run(&day,RENT-1) && !season_launch(&day,NULL) && season_run(&day,1) && day.season.loaded == 1);
    CHECK(!season_launch(&day,NULL)); // The first one has its scene.
    open_goal(F_RENT);
    int count = day.season.count, coins = day.kitchen.coins, xp = day.kitchen.xp;
    SeasonPay paid;
    CHECK(season_launch(&day,&paid) && !paid.count && paid.pay.coins == 75 && paid.pay.xp == 4);
    CHECK(day.season.count == count && day.kitchen.coins == coins+75 && day.kitchen.xp == xp+4);
    CHECK(day.season.goal == F_THREE && !season_launch(&day,NULL) && day.season.loading == RENT);
    reload();
    // What it holds at the end is paid, still without any tickets.
    season_run(&day,RENT);
    CHECK(season_date(&day,20271101) == SEASON_ENDED && day.season.count == count && day.kitchen.coins == coins+150);
    // Another one makes nothing at all.
    settle();
    CHECK(season_date(&day,20270201) == SEASON_STARTED);
    open_goal(0);
    build();
    CHECK(!season_run(&day,INT_MAX) && !day.season.loaded && !day.season.loading && !season_launch(&day,NULL));
    reload();
}

/* ---- dates and an event's own rules --------------------------------------- */

static void check_date(int date, SeasonChange change, int goal)
{
    int before = calls, placed = day.season.placed;
    CHECK(season_date(&day,date) == change && day.season.goal == goal);
    CHECK(calls == before+1 && called_on == date && seen_change == change);
    CHECK(seen_goal == goal && seen_site == placed);
    reload();
    CHECK(calls == before+1);
}

static void parade_town(void)
{
    settle();
    add(SQUIDWARD_LOT);
    Cell at = room(NET_STORE);
    CHECK(day_build(&day,&town,(Object){NET_STORE,at.x,at.y}));
    add(SANDY_LOT);
    calls = 0;
    season_earn(&day,INT_MAX);
    CHECK(!day.season.count && season_date(&day,20271226) == SEASON_SAME && !calls);
}

static void stage_up(void)
{
    parade_town();
    check_date(20271227,SEASON_STARTED,P_WOOD);
    open_goal(P_WOOD);
    season_wood(&day,10);
    open_goal(P_SITE);
    build();
    open_goal(P_POINTS);
    int coins = day.kitchen.coins;
    CHECK(!season_run(&day,INT_MAX) && !season_launch(&day,NULL));
    CHECK(day.kitchen.coins == coins && !day.season.loaded && !day.season.loading);
    season_earn(&day,INT_MIN);
    season_earn(&day,0);
    CHECK(day.season.count == 0 && calls == 1);
    season_earn(&day,5);
    reload();
    CHECK(day.season.goal == P_POINTS && season_progress(&day,NULL) == 5);
    season_earn(&day,1);
    CHECK(day.season.goal == P_FLAGS && season_untold(&day));
    open_goal(P_FLAGS);
}

static void date_goals(void)
{
    stage_up();
    work(0);
    work(1);
    open_goal(P_EVE);
    int coins = day.kitchen.coins, total;
    CHECK(!season_progress(&day,&total) && total == 1);
    CHECK(!season_run(&day,INT_MAX) && day.season.goal == P_EVE);
    check_date(20271229,SEASON_SAME,P_EVE);
    CHECK(day.season.told && !season_untold(&day));
    day.season.done = 1;
    CHECK(!day_valid(&day)); // The calendar is the only way through a date.
    day.season.done = 0;
    day.kitchen.coins = INT_MAX;
    check_date(20271230,SEASON_SAME,P_EVE); // The reward doesn't fit.
    day.kitchen.coins = coins;
    check_date(20271230,SEASON_SAME,P_GUEST);
    CHECK(season_waiting(&day) && !season_untold(&day) && day.kitchen.coins == coins+13);
    check_date(20271230,SEASON_SAME,P_GUEST);
    check_date(20261230,SEASON_SAME,P_GUEST);
    check_date(20271231,SEASON_SAME,P_GUEST);
    check_date(20280101,SEASON_SAME,P_SCORE); // No police station, so the intervening wait expires.
    CHECK(day.kitchen.coins == coins+30 && season_untold(&day));
    check_date(20271231,SEASON_SAME,P_SCORE);
    int before = calls;
    CHECK(season_date(&day,20271301) == SEASON_SAME && calls == before);
    open_goal(P_SCORE);
    season_earn(&day,INT_MAX);
    CHECK(day.season.count == SEASON_TOP && day.season.goal == P_CLOSE);
    open_goal(P_CLOSE);
    check_date(20280103,SEASON_SAME,P_CLOSE);
    check_date(20280104,SEASON_ENDED,P_END);
    CHECK(day.kitchen.coins == coins+30 && !day.season.placed && !season_running(&day));
    CHECK(day.season.count == SEASON_TOP && prizes_stored(&day,CANDY_ARCH) == 1);
    before = calls;
    CHECK(season_date(&day,20280102) == SEASON_SAME && season_date(&day,20280105) == SEASON_SAME);
    CHECK(calls == before && prizes_stored(&day,CANDY_ARCH) == 1);
    check_date(20281228,SEASON_STARTED,P_WOOD);
}

static void late_dates(void)
{
    // Both dates have passed. A first visit stops at the building, even with no scene read.
    parade_town();
    check_date(20280102,SEASON_STARTED,P_SITE);
    CHECK(day.season.opened == 20271227 && season_untold(&day));
    open_goal(P_SITE);
    check_date(20280102,SEASON_SAME,P_SITE);
    int coins = day.kitchen.coins;
    build();
    int before = calls;
    season_resume_date(&day,0);
    season_resume_date(&day,20280104); // A panel can't close the event.
    CHECK(day.season.goal == P_POINTS && day.kitchen.coins == coins);
    season_resume_date(&day,20280102);
    CHECK(calls == before && day.season.goal == P_SCORE && day.kitchen.coins == coins+30);
    check_date(20280102,SEASON_SAME,P_SCORE);
    CHECK(day.kitchen.coins == coins+30 && !day.season.count && season_untold(&day));
    season_earn(&day,18);
    CHECK(!season_can_claim(&day,0));
    check_date(20280215,SEASON_ENDED,P_END); // The callback sees the stage and earns the last two.
    CHECK(day.season.count == 20 && !day.season.placed && prizes_stored(&day,CANDY_ARCH) == 1);
    season_earn(&day,INT_MAX);
    CHECK(day.season.count == 20);

    // A half-finished goal loses its progress and pays nothing. The stage is never forced.
    parade_town();
    check_date(20271228,SEASON_STARTED,P_WOOD);
    open_goal(P_WOOD);
    season_wood(&day,4);
    coins = day.kitchen.coins;
    check_date(20271230,SEASON_SAME,P_SITE);
    CHECK(!day.season.done && season_untold(&day));
    check_date(20280104,SEASON_ENDED,P_SITE);
    CHECK(!day.season.count && day.kitchen.coins == coins && !day.season.placed);
}

static void interrupted_jobs(void)
{
    // A job before the site can still be running both before and after placement.
    parade_town();
    add(ANCHOR_LOT);
    check_date(20271229,SEASON_STARTED,P_WOOD);
    open_goal(P_WOOD);
    season_wood(&day,10);
    open_goal(P_ROUTE);
    CHECK(season_task_start(&day,3));
    check_date(20271230,SEASON_SAME,P_SITE);
    open_goal(P_SITE);
    build();
    season_resume_date(&day,20271230);
    IndoorJob *job = season_errand(&day,PEARL);
    CHECK(day.season.goal == P_GUEST && job && job->ticks == MINUTE);
    check_date(20271230,SEASON_SAME,P_GUEST);
    CHECK(season_run(&day,MINUTE) && season_task_claim(&day,PEARL,NULL) && day.season.count == 2);
    reload();

    stage_up();
    int coins = day.kitchen.coins;
    for (int i = 0; i < 3; ++i) CHECK(season_task_start(&day,i));
    CHECK(season_run(&day,MINUTE) && !season_free_places(&day));
    // One pickup, one unfinished job and one shift. The date leaves all three intact.
    check_date(20271230,SEASON_SAME,P_GUEST);
    CHECK(season_waiting(&day) && !season_task_open(&day,0));
    CHECK(season_task_claim(&day,PATRICK,NULL) && !season_task_claim(&day,PATRICK,NULL));
    CHECK(!season_task_claim(&day,SPONGEBOB,NULL) && !season_run(&day,MINUTE-1));
    check_date(20280101,SEASON_SAME,P_SCORE);
    CHECK(season_run(&day,1) && season_task_claim(&day,SPONGEBOB,NULL));
    CHECK(!season_task_claim(&day,DAVE,NULL) && season_run(&day,MINUTE));
    CHECK(season_task_claim(&day,DAVE,NULL) && season_free_places(&day) == 1);
    CHECK(day.season.count == 18 && !day.season.done && day.kitchen.coins == coins+30);
    reload();
    check_date(20280104,SEASON_ENDED,P_END);
    CHECK(prizes_stored(&day,CANDY_ARCH) == 1);
}

// A second annual award of the same prize must survive both a full list
// and a full wallet. One failing key must not block a later one.
static void repeated_debts(void)
{
    settle();
    day.kitchen.coins = INT_MAX;
    day.season_kept.rides = 0;
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(&day,HOLIDAY_TREE));
    for (int year = 2027; year <= 2028; ++year) {
        CHECK(season_date(&day,year*10000+1001) == SEASON_STARTED);
        if (year == 2027) day.season_kept.rides = (1u<<FERRIS_WHEEL) | (1u<<ROLLERCOASTER);
        season_earn(&day,300);
        CHECK(season_date(&day,year*10000+1101) == SEASON_ENDED);
        reload();
        for (int i = 0; i < FAIR_REWARDS; ++i)
            CHECK(day.season.owed[SEASON_HALLOWEEN][i] == (unsigned)(year-2026));
    }
    CHECK(season_date(&day,20290201) == SEASON_STARTED);
    // Simulate one free storage slot and only enough wallet space for one ride.
    day.prizes[PRIZE_LIMIT-1] = (Prize){0};
    day.kitchen.coins = INT_MAX-3600;
    CHECK(season_date(&day,20290201) == SEASON_SAME);
    CHECK(prizes_stored(&day,WINTER_PLANT_2) == 1 && day.kitchen.coins == INT_MAX);
    CHECK(day.season.owed[SEASON_HALLOWEEN][R_PLANT] == 1 && day.season.owed[SEASON_HALLOWEEN][R_WHEEL] == 1);
    reload();
    day.kitchen.coins = 0;
    CHECK(season_date(&day,20290201) == SEASON_SAME && day.kitchen.coins == 3*3600+2*4000);
    CHECK(day.season.owed[SEASON_HALLOWEEN][R_ARCH] == 2);
    memmove(day.prizes,day.prizes+3,(PRIZE_LIMIT-3)*sizeof(Prize));
    memset(day.prizes+PRIZE_LIMIT-3,0,3*sizeof(Prize));
    for (int i = 0; i < 2; ++i) {
        CHECK(season_date(&day,20290201) == SEASON_SAME && day.kitchen.coins == 3*3600+2*4000);
        CHECK(prizes_stored(&day,WINTER_PLANT_2) == 2 && prizes_stored(&day,CANDY_ARCH) == 2);
        check_rides(0);
        reload();
    }
}

static void real_clocks(void)
{
    struct tm end = {.tm_year=127,.tm_mon=10,.tm_mday=1,.tm_isdst=-1};
    int64_t midnight = (int64_t)mktime(&end)*SIM_HZ;
    CHECK(midnight > 0);
    fair(F_THREE);
    open_goal(F_THREE);
    CHECK(season_task_start(&day,STAR_SHIFT));
    season_give(&day,BOUQUET);
    day.saved_fast = 1;
    day_advance(&day,1,true);
    CHECK(day_job(&day,PATRICK).ticks == HOUR-1 && day.season.loading == RENT-1 && day.season_kept.rest == PAUSE-1);
    day.saved_at = midnight-3*HOUR;
    day_elapsed(&day,midnight-5*HOUR);
    reload();
    day_elapsed(&day,midnight-3*HOUR);
    CHECK(day_job(&day,PATRICK).ticks == HOUR-1 && day.season.loading == RENT-1 && day.season_kept.rest == PAUSE-1);
    day_elapsed(&day,midnight-2*HOUR);
    CHECK(day_job(&day,PATRICK).phase == WORK_READY && day.season.loading == RENT-HOUR-1);
    CHECK(day.season_kept.rest == PAUSE-HOUR-1);
    reload();
    CHECK(season_task_claim(&day,PATRICK,NULL));
    day.visits[PATRICK] = 0;
    CHECK(season_task_start(&day,STAR_SHIFT));
    day.kitchen.coins = INT_MAX;
    int xp = day.kitchen.xp, count = day.season.count;
    day_elapsed(&day,midnight+HOUR);
    CHECK(day.season.closed && day.season.loaded == 1 && day_job(&day,PATRICK).phase == WORK_READY);
    CHECK(!season_task_start(&day,SPONGE_SHIFT) && !season_free_places(&day) && !season_launch(&day,NULL));
    reload();
    CHECK(season_date(&day,20271031) == SEASON_ENDED && day.season.count == count);
    CHECK(season_date(&day,20280201) == SEASON_STARTED && !day.season_kept.rest);
    CHECK(day.season.owed[SEASON_HALLOWEEN][SEASON_LOAD] == 1);
    CHECK(day.season.owed[SEASON_HALLOWEEN][SEASON_TASK_PAY+STAR_SHIFT] == 1);
    reload();
    day.kitchen.coins = 0;
    for (int i = 0; i < 2; ++i) {
        CHECK(season_date(&day,20280201) == SEASON_SAME);
        CHECK(day.kitchen.coins == 125 && day.kitchen.xp == xp+15 && !day.season.count);
        reload();
    }
    // Only the last tick belongs to the event, even with the panel open for hours.
    fair(F_THREE);
    open_goal(F_THREE);
    CHECK(season_task_start(&day,STAR_SHIFT));
    day.saved_at = midnight-1;
    day_elapsed(&day,midnight+2*HOUR);
    CHECK(day.season.closed && !day.season.loaded && day.season.loading == RENT-1);
    CHECK(!season_gift(&day,BOUQUET) && !season_run(&day,HOUR));
    count = day.season.count;
    season_give(&day,BOUQUET);
    season_earn(&day,7);
    CHECK(day.season.count == count && !day.season_kept.rest && season_task_claim(&day,PATRICK,NULL));
    CHECK(day.season.count == count+9 && !season_task_claim(&day,PATRICK,NULL));
    reload();
}

static void closed_wallet(void)
{
    // A date can skip an unfinished scene, but cannot discard a completed one.
    parade_town();
    check_date(20271227,SEASON_STARTED,P_WOOD);
    open_goal(P_WOOD);
    day.kitchen.coins = INT_MAX;
    season_wood(&day,10);
    check_date(20271230,SEASON_SAME,P_WOOD);
    CHECK(day.season.done == 10);
    check_date(20280104,SEASON_ENDED,P_SITE);
    CHECK(day.season.owed[SEASON_WINTER][SEASON_GOAL_PAY+P_WOOD] == 1);
    day.kitchen.coins = 0;
    CHECK(season_date(&day,20280104) == SEASON_SAME && day.kitchen.coins == 100);

    // An earned placement reward can be blocked even though done is zero.
    fair(F_BOOTH);
    open_goal(F_BOOTH);
    show(WINTER_PLANT_2);
    day.kitchen.coins = INT_MAX;
    CHECK(!season_run(&day,1) && day.season.goal == F_BOOTH);
    CHECK(season_date(&day,20271101) == SEASON_ENDED);
    CHECK(day.season.owed[SEASON_HALLOWEEN][SEASON_GOAL_PAY+F_BOOTH] == 1);
    reload();
    day.kitchen.coins = 0;
    CHECK(season_date(&day,20271102) == SEASON_SAME && day.kitchen.coins == 100);

    // The local cutoff has already happened, then the clock goes back while a panel is open.
    stage_up();
    season_earn(&day,12);
    day.kitchen.coins = INT_MAX;
    CHECK(season_close(&day,20280104,0));
    reload();
    season_earn(&day,3);
    CHECK(day.season.count == 18);
    check_date(20271229,SEASON_ENDED,P_END);
    CHECK(day.season.count == 20 && prizes_stored(&day,CANDY_ARCH) == 1);
    CHECK(day.season.owed[SEASON_WINTER][SEASON_GOAL_PAY+P_EVE] == 1);
    CHECK(day.season.owed[SEASON_WINTER][SEASON_GOAL_PAY+P_NEW_YEAR] == 1);
    day.kitchen.coins = 0;
    for (int i = 0; i < 2; ++i) {
        CHECK(season_date(&day,20280104) == SEASON_SAME && day.kitchen.coins == 30);
        reload();
    }
}

// An earlier save can carry a completed cumulative goal through the farewell.
// Only its saved progress counts. Keep an incomplete one unpaid.
static void prior_progress(void)
{
    for (int done = 9; done <= 10; ++done) {
        parade_town();
        check_date(20271227,SEASON_STARTED,P_WOOD);
        day.season.done = done;
        day.season.over = 1;
        day.kitchen.coins = INT_MAX;
        reload();
        CHECK(day.season.done == done && day.season.goal == P_WOOD);
        CHECK(season_date(&day,20280201) == SEASON_STARTED);
        CHECK(day.season.owed[SEASON_WINTER][SEASON_GOAL_PAY+P_WOOD] == (unsigned)(done == 10));
        reload();
        day.kitchen.coins = 0;
        for (int i = 0; i < 2; ++i) {
            CHECK(season_date(&day,20280201) == SEASON_SAME);
            CHECK(day.kitchen.coins == (done == 10 ? 100 : 0));
            reload();
        }
    }
}

/* ---- saves ---------------------------------------------------------------- */

static void saves(void)
{
    static uint8_t data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES+8];
    settle();
    size_t size = encode(data);
    CHECK(!part(data,size,"SEAS") && !part(data,size,"CARN"));
    CHECK(season_date(&day,20271001) == SEASON_STARTED);
    size = encode(data);
    CHECK(part(data,size,"SEAS") && !part(data,size,"CARN")); // An event alone doesn't need it.

    fair(F_THREE);
    flower_shop();
    season_earn(&day,40);
    CHECK(give() && season_claim(&day,R_WHEEL));
    day.season_kept.held = 1u << SEASON_CARNIVAL;
    size = encode(data);
    size_t at = part(data,size,"CARN");
    FirstDay keep;
    memset(&keep,0,sizeof keep);
    strcpy(keep.name,"keep");
    CHECK(at && at+8+12+4 == size && day_decode(&keep,data,size) && !memcmp(&keep.season_kept,&day.season_kept,sizeof day.season_kept));
    strcpy(keep.name,"keep");
    for (size_t i = at; i < size; ++i) {
        memcpy(bad,data,size);
        bad[i] ^= 1u << (i%8);
        CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));
    }
    // Signed again, every word still has to make sense.
    const struct { int word; uint32_t value; } wrong[] = {
        {0,1u << SEASON_CARNIVAL|1u << SEASON_SWEETHEARTS}, {0,1u << SEASON_HALLOWEEN}, {0,1u << SEASON_GAMES},
        {0,1u << NO_SEASON}, {0,1u << SEASON_WINTER}, {0,1u << SEASON_COUNT}, {0,1u << 31},
        {1,1u << RIDE_KINDS}, {1,UINT32_MAX}, {2,PAUSE+1}, {2,UINT32_MAX}
    };
    for (int i = 0; i < LIST(wrong); ++i) {
        memcpy(bad,data,size);
        put32(bad+at+8+4*wrong[i].word,wrong[i].value);
        sign(bad,size);
        CHECK(!day_decode(&keep,bad,size) && !strcmp(keep.name,"keep"));
    }
    // Empty, shorter or longer than it should be
    memcpy(bad,data,size);
    memset(bad+at+8,0,12);
    sign(bad,size);
    CHECK(!day_decode(&keep,bad,size));
    for (int bytes = 8; bytes <= 16; bytes += 8) {
        size_t length = size-12+(size_t)bytes;
        memset(bad,0,sizeof bad);
        memcpy(bad,data,size-4);
        put32(bad+at+4,(uint32_t)bytes);
        sign(bad,length);
        CHECK(!day_decode(&keep,bad,length) && !strcmp(keep.name,"keep"));
    }
    // A town that never had an event can't have kept anything from one.
    settle();
    day.season_kept.rides = 1;
    CHECK(!day_valid(&day));
    day.season_kept = (SeasonKept){.held=1u << SEASON_CARNIVAL};
    CHECK(!day_valid(&day));
    // The pause belongs to a running event.
    day.season_kept = (SeasonKept){0};
    CHECK(season_date(&day,20271001) == SEASON_STARTED && season_date(&day,20271101) == SEASON_ENDED && day_valid(&day));
    day.season_kept.rest = 1;
    CHECK(!day_valid(&day));
}

/* ---- any town, any order -------------------------------------------------- */

static const int homes[] = {SQUIDWARD_LOT,ANCHOR_LOT,BILL_LOT,ICE_CREAM_LOT,POLICE_LOT};

// Does everything there is to do, once.
static void busy(void)
{
    const SeasonDef *def = season_def(&day);
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        day.visits[who] = 0;
        season_task_claim(&day,who,NULL);
    }
    season_launch(&day,NULL);
    for (int i = 0; i < def->reward_count; ++i) season_claim(&day,i);
    if (season_can_place(&day)) build();
    for (int i = 0; i < PRIZE_LIMIT && day.prizes[i].kind; ++i)
        if (!day.prizes[i].placed) show(day.prizes[i].kind);
    for (int i = 0; i < def->task_count; ++i) season_task_start(&day,i);
    season_run(&day,RENT);
}

// In every possible town the fair either gets to its end or stops where it says it does.
static void every_town(void)
{
    for (int mask = 0; mask < 1 << LIST(homes); ++mask) {
        settle();
        for (int i = 0; i < LIST(homes); ++i)
            if (mask & 1 << i) add(homes[i]);
        CHECK(season_date(&day,20271001) == SEASON_STARTED);
        int seen = 0;
        for (int round = 0; round < 80 && day.season.goal < F_END; ++round) {
            if (season_goal(&day)) seen |= 1 << day.season.goal;
            season_told(&day);
            busy();
            reload();
        }
        const bool squidward = mask & 1, pearl = mask & 2, bill = mask & 4, ice_cream = mask & 8, police = mask & 16;
        int fit = 1 << F_NAP|1 << F_PLACE|1 << F_RENT|1 << F_THREE;
        if (bill) fit |= 1 << F_GATE;
        if (squidward) fit |= 1 << F_BOOTH|1 << F_ROLLS|1 << F_ARCH;
        if (squidward && pearl && bill) fit |= 1 << F_CHEER|1 << F_DANCE|1 << F_RICH;
        if (squidward && police) fit |= 1 << F_PERMIT;
        if (squidward && ice_cream) fit |= 1 << F_CONES|1 << F_SUNDAE|1 << F_LAST;
        CHECK(seen == fit && day.season.goal == (!squidward ? F_THREE : !ice_cream ? F_SUNDAE : F_END));
        CHECK(squidward || season_missing(&day) == SQUIDWARD);
        CHECK(season_waiting(&day) == (squidward && !ice_cream));
        unsigned rides = (1u << FERRIS_WHEEL) | (1u << ROLLERCOASTER);
        CHECK(day.season_kept.rides == (squidward ? rides : 0));
    }
}

static unsigned noise;
static int pick(int count)
{
    noise ^= noise << 13;
    noise ^= noise >> 17;
    noise ^= noise << 5;
    return (int)(noise%(unsigned)count);
}

// Some years of a player who does things in no order at all. Whatever they do has to be a town that loads.
static void at_random(void)
{
    static const int next_month[] = {201,1001,1215};
    int started[SEASON_COUNT] = {0};
    for (unsigned seed = 1; seed <= 24; ++seed) {
        noise = seed*2654435761u;
        settle();
        flower_shop();
        int year = 2027, month = 0, date = 20270115;
        for (int step = 0; step < 500; ++step) {
            int who = pick(RESIDENT_COUNT), action = pick(13), coins = day.kitchen.coins;
            if (action == 0) {
                // The days go by, and now and then somebody sets the clock back.
                if (pick(4)) date = pick(3) ? date/100*100+1+pick(28) : year*10000+next_month[month];
                else if (++month == LIST(next_month)) month = 0, ++year;
                SeasonChange change = season_date(&day,date);
                if (change == SEASON_STARTED) ++started[day.season.id];
                CHECK(change == SEASON_SAME || day_town(&day,&town));
            } else if (action == 1) season_told(&day);
            else if (action < 5 && season_def(&day)) season_task_start(&day,pick(season_def(&day)->task_count));
            else if (action < 7) season_task_claim(&day,who,NULL);
            else if (action == 7) season_run(&day,1+pick(2*HOUR));
            else if (action == 8) season_launch(&day,NULL);
            else if (action == 9) season_claim(&day,pick(FAIR_REWARDS));
            else if (action == 10) give();
            else if (action == 11) season_earn(&day,pick(30));
            else if (season_can_place(&day)) build();
            else if (prizes_stored(&day,-1) && !pick(3)) busy();
            else if (!pick(20) && !day_placed(&day,homes[who%LIST(homes)])) add(homes[who%LIST(homes)]);
            day.visits[who] = 0;
            CHECK(day.kitchen.coins >= coins && day.season_kept.rides < 1u << RIDE_KINDS);
            reload();
        }
    }
    CHECK(started[SEASON_HALLOWEEN] && started[SEASON_CARNIVAL] && started[SEASON_SWEETHEARTS]);
    CHECK(!started[SEASON_WINTER] && !started[SEASON_GAMES]);
}

int main(void)
{
    nameless();
    turns();
    small_town();
    whole_cast();
    waiting();
    a_building();
    late_pickup();
    places();
    no_such_building();
    prize_goal();
    rides();
    gifts();
    rent();
    date_goals();
    late_dates();
    interrupted_jobs();
    repeated_debts();
    real_clocks();
    closed_wallet();
    prior_progress();
    saves();
    every_town();
    at_random();
    puts("The frame holds.");
    return 0;
}
