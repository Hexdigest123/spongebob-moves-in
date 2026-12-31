/* HEX-285, HEX-307: three different work doors, both on foot and after a reload. */
#include "game.h"
#include "core/day_codec.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static const SeasonTask tasks[] = {
    {.who=KRABS, .seconds=300, .indoors=true, .place=AT_EVENT},
    {.who=SPONGEBOB, .seconds=300, .indoors=true, .place=BAKERY_LOT+1},
    {.who=DAVE, .seconds=300, .indoors=true},
    {.who=PLANKTON, .seconds=300, .indoors=true, .place=AT_EVENT, .opens=1},
    {.who=SPONGEBOB, .seconds=300, .indoors=true, .place=AT_EVENT, .opens=1, .count=50, .reward={0,11,0}}
};
static const SeasonGoal goals[] = {
    {.type=GOAL_PLACE}, {.type=GOAL_TASKS, .tasks={1,2,3}}, {.type=GOAL_DATE, .date=215}
};

static void award(FirstDay *d, int today, SeasonChange change)
{
    if (change == SEASON_SAME && today == 20270202 && !d->season.count) season_earn(d,1);
}

const SeasonDef season_defs[SEASON_COUNT] = {
    [SEASON_CARNIVAL] = {
        .name="Doors", .resident=DAVE, .opens=201, .closes=229, .prop=BOTTLE_SHOOTER,
        .tasks=tasks, .task_count=5, .goals=goals, .goal_count=3, .rules=award
    }
};

static Game game;

static void add(int lot)
{
    FirstDay *d = &game.day;
    for (int y = 0; y < TOWN_SIZE; ++y) {
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object o = {lot_kinds[lot],x,y};
            if (day_check_facing(d,&game.town,o,-1,0) != PLACE_OK) continue;
            CHECK(day_build(d,&game.town,o));
            return;
        }
    }
    CHECK(!"no free site");
}

static void check_doors(void)
{
    const int venues[] = {EVENT_VENUE,BAKERY_LOT+1,DAVE_LOT+1,EVENT_VENUE};
    for (int i = 0; i < 4; ++i) {
        const Walker *w = &game.walkers[tasks[i].who];
        CHECK(w->at_work && w->venue == venues[i]);
        int site = venues[i] == EVENT_VENUE ? season_index(&game.day,&game.town) :
                   day_lot_index(&game.day,venues[i]-1);
        CHECK(site >= 0);
        Vector2 p = building_door(game.town.objects[site],game.town.flipped[site]);
        CHECK(w->position.x == p.x && w->position.y == p.y);
    }
}

// Production closes under the board. The layout can change on any tick of
// the walk out, including after a claim has already cleared the job.
static void check_removal(int delay, bool paid)
{
    FirstDay *d = &game.day;
    CHECK(season_task_start(d,4));
    d->rent = 1;
    CHECK(day_rent_step(d,1) && d->visits[SPONGEBOB] == -1);
    walk_reset(&game);
    Walker *w = &game.walkers[SPONGEBOB];
    CHECK(w->at_work && w->venue == EVENT_VENUE);
    game.local_date = 20270301;
    game.panel = SEASON_PANEL;
    season_live(&game,1,false);
    CHECK(d->season.closed && d->season.placed && day_job(d,SPONGEBOB).phase == WORK_READY);
    walk_step(&game,delay);
    if (delay && delay <= DOOR_TICKS) {
        CHECK(w->phase == EXIT_HOUSE && w->doorway == delay-1 && w->venue == EVENT_VENUE);
        CHECK(hypotf(w->position.x-d->season.x,w->position.y-d->season.y) < 3);
    }
    int xp = d->kitchen.xp;
    if (paid) CHECK(season_task_claim(d,SPONGEBOB,NULL));
    Vector2 before = w->position;
    game.panel = NO_PANEL;
    season_live(&game,1,false);
    CHECK(d->season.over && !d->season.placed);
    if (delay <= DOOR_TICKS) {
        walk_step(&game,1);
        int home = day_lot_index(d,PINEAPPLE_LOT);
        CHECK(home >= 0);
        Vector2 door = building_door(game.town.objects[home],game.town.flipped[home]);
        Cell step = w->cell;
        CHECK(hypotf(step.x-door.x,step.y-door.y) < 3);
        CHECK(town_land(&game,step) && town_at(&game.town,footprints,step) < 0);
        for (int tick = 0; tick < DOOR_TICKS; ++tick) {
            CHECK(w->phase == EXIT_HOUSE && w->venue == EVENT_VENUE && w->doorway == tick);
            CHECK(fabsf(w->position.x-door.x-(step.x-door.x)*tick/DOOR_TICKS) < .001f);
            CHECK(fabsf(w->position.y-door.y-(step.y-door.y)*tick/DOOR_TICKS) < .001f);
            walk_step(&game,1);
        }
        CHECK(w->position.x == step.x && w->position.y == step.y);
    }
    CHECK(w->phase == STROLL && !w->venue && !w->at_work);
    CHECK(!d->rent && d->visits[SPONGEBOB] == -1);
    if (delay > DOOR_TICKS) {
        // A completed exit can start the rent walk from the street.
        walk_step(&game,1);
        CHECK(w->phase != EXIT_HOUSE && !w->venue);
        CHECK(hypotf(w->position.x-before.x,w->position.y-before.y) < 1);
    }
    if (!paid) CHECK(season_task_claim(d,SPONGEBOB,NULL));
    CHECK(!season_task_claim(d,SPONGEBOB,NULL));
    CHECK(d->kitchen.xp == xp+11 && d->season.count == 50 && day_valid(d));
}

int main(void)
{
    game.mode = STORY;
    game.drag_food = -1;
    FirstDay *d = &game.day;
    day_init(d);
    d->lots[PINEAPPLE_LOT] = (Cell){11,21};
    d->lots[DAVE_LOT] = (Cell){16,13};
    d->lots[BAKERY_LOT] = (Cell){20,9};
    d->wishes[DAVE].served = 1;
    d->harvests = 63;
    d->kitchen.coins = 5000;
    d->kitchen.xp = 200000;
    d->sectors = 0xffff;
    CHECK(day_clear(d,(Cell){10,2},0) && day_valid(d) && day_town(d,&game.town));
    add(PATRICK_LOT);
    add(SQUIDWARD_LOT);
    add(NET_LOT);
    add(CHUM_LOT);
    CHECK(day_valid(d));
    CHECK(season_date(d,20270201) == SEASON_STARTED);
    season_told(d);
    CHECK(season_place(d,&game.town,(Object){BOTTLE_SHOOTER,12,13}));
    season_told(d);
    static Game placed;
    placed = game;
    for (int delay = 0; delay <= DOOR_TICKS+1; ++delay) {
        for (int paid = 0; paid < 2; ++paid) {
            check_removal(delay,paid);
            game = placed;
        }
    }
    for (int i = 0; i < 4; ++i) game.neighbors[tasks[i].who] = (Cell){10+i,19};
    walk_reset(&game);
    for (int i = 0; i < 4; ++i) CHECK(season_task_start(d,i) && heading_home(&game,tasks[i].who));
    walk_step(&game,2*TRIP_LIMIT);
    check_doors();
    uint8_t bytes[DAY_SAVE_BYTES];
    size_t n = day_encode(d,bytes);
    CHECK(n && day_decode(d,bytes,n) && day_town(d,&game.town));
    walk_reset(&game);
    check_doors();
    // Neither change affects the wallet or storage, but both must be saved.
    game.local_date = 20270202;
    game.dirty = false;
    season_opened(&game);
    CHECK(game.dirty && d->season.count == 1);
    game.dirty = false;
    season_opened(&game);
    CHECK(!game.dirty);
    game.local_date = 20270215;
    season_opened(&game);
    CHECK(game.dirty && d->season.goal == 3 && day_valid(d));
    CHECK(season_date(d,20270301) == SEASON_ENDED && day_town(d,&game.town));
    walk_step(&game,DOOR_TICKS+1);
    for (int i = 0; i < 4; ++i) {
        int who = tasks[i].who;
        CHECK(!game.walkers[who].at_work && season_task_claim(d,who,NULL));
    }
    CHECK(day_valid(d));
    return 0;
}
