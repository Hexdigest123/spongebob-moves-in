#include "core/elapsed.h"
#include "editor.h"
#include "ui/widgets.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static FirstDay beach(void)
{
    FirstDay d;
    day_init(&d);
    CHECK(day_valid(&d) && !day_lagoon_visit(&d,KRABS));
    d.lots[PINEAPPLE_LOT] = (Cell){13,21};
    d.harvests = 3;
    d.lots[DAVE_LOT] = (Cell){20,21};
    d.wishes[DAVE].served = 1;
    d.lots[BAKERY_LOT] = (Cell){20,9};
    d.sectors |= 1<<1;
    CHECK(day_clear(&d,(Cell){10,2},0));
    d.lots[PATRICK_LOT] = (Cell){10,4};
    d.lots[SQUIDWARD_LOT] = (Cell){13,4};
    d.lots[NET_LOT] = (Cell){10,9};
    d.fishing_seed = 1;
    d.fishing_done = 1;
    d.lots[FIELDS_LOT] = (Cell){16,5};
    d.lots[TICKI_LOT] = (Cell){16,6};
    CHECK(!day_lagoon_visit(&d,SPONGEBOB));
    d.lots[LAGOON_LOT] = (Cell){16,7};
    CHECK(day_valid(&d));
    return d;
}

static void trip(FirstDay d)
{
    int coins = d.kitchen.coins, xp = d.kitchen.xp, jelly = d.jelly;
    d.rent = 1;
    d.wish_age[SPONGEBOB] = WISH_TICKS-1;
    CHECK(day_hungry(&d,SPONGEBOB) && day_lagoon_visit(&d,SPONGEBOB));
    CHECK(!day_lagoon_visit(&d,DAVE) && !day_lagoon_return(&d));
    CHECK(day_working(&d,SPONGEBOB) && day_away(&d,SPONGEBOB));
    CHECK(!day_hungry(&d,SPONGEBOB) && !day_moment_ready(&d,SPONGEBOB,0));
    CHECK(!day_deliver(&d,SPONGEBOB,0,NULL));
    day_wish_step(&d,100);
    CHECK(d.wish_age[SPONGEBOB] == WISH_TICKS-1);
    d.saved_at = 1;
    d.saved_fast = 1;
    day_elapsed(&d,10000);
    CHECK(d.lagoon.phase == LAGOON_ARRIVING && d.lagoon.ticks == LAGOON_TRAVEL);
    CHECK(d.visits[SPONGEBOB] == -1 && day_valid(&d));
    CHECK(day_advance(&d,LAGOON_TRAVEL,true));
    CHECK(d.lagoon.phase == LAGOON_STROLL && d.lagoon.ticks == LAGOON_TICKS);
    CHECK(day_hungry(&d,SPONGEBOB) && day_away(&d,SPONGEBOB));
    CHECK(day_wish_step(&d,1) & (1u<<SPONGEBOB));
    CHECK(d.wish_age[SPONGEBOB] == 0);
    day_elapsed(&d,20000);
    day_advance(&d,LAGOON_TICKS-1,true);
    CHECK(d.lagoon.phase == LAGOON_STROLL && d.lagoon.ticks == 1);
    CHECK(day_step(&d,1) && d.lagoon.phase == LAGOON_RETURN && !day_lagoon_return(&d));
    CHECK(!day_hungry(&d,SPONGEBOB));
    day_elapsed(&d,30000);
    day_advance(&d,LAGOON_TRAVEL-1,true);
    CHECK(lagoon_busy(&d,SPONGEBOB) && !day_lagoon_visit(&d,DAVE));
    CHECK(day_step(&d,1) && !day_away(&d,SPONGEBOB) && day_hungry(&d,SPONGEBOB));
    CHECK(d.visits[SPONGEBOB] == -1 && !day_lagoon_visit(&d,SPONGEBOB));
    CHECK(d.kitchen.coins == coins && d.kitchen.xp == xp && d.jelly == jelly && day_valid(&d));
}

static void hunger(FirstDay d)
{
    d.wishes[DAVE].wait = 100;
    CHECK(day_lagoon_visit(&d,DAVE));
    CHECK(day_step(&d,LAGOON_TRAVEL+5) && d.lagoon.ticks == LAGOON_TICKS-5);
    CHECK(day_lagoon_return(&d) && !day_lagoon_return(&d));
    CHECK(day_step(&d,LAGOON_TRAVEL) && d.wishes[DAVE].wait == 95);
    CHECK(day_lagoon_visit(&d,DAVE));
    CHECK(day_advance(&d,LAGOON_TRAVEL+4,true));
    CHECK(d.wishes[DAVE].wait == 15 && !day_hungry(&d,DAVE));
    CHECK(day_advance(&d,1,true) && day_hungry(&d,DAVE));
    CHECK(day_advance(&d,LAGOON_TRAVEL+LAGOON_TICKS-3,true));
    CHECK(d.lagoon.phase == LAGOON_HOME && day_valid(&d));
}

static Game game;
static Art art;

static Action hit(Vector2 point)
{
    game.pointer = point;
    return menus(&game,&art,false);
}

static void carry(int food)
{
    Action row = hit(meal_center(&game,food));
    CHECK(row.type == ACT_MEAL && row.value == food);
    editor_action(&game,row);
}

static void serve(FirstDay d, int who, bool fast)
{
    Game *g = &game;
    game_init(g);
    g->mode = STORY;
    g->fast = fast;
    g->day = d;
    CHECK(day_town(&g->day,&g->town));
    story_neighbors(g);
    CHECK(day_lagoon_visit(&g->day,who));
    destination_open(g,LAGOON);
    int food = g->day.wishes[who].food;
    int wrong = food == BURGER ? SALAD : BURGER;
    carry(food);
    CHECK(g->drag_food == -1);
    g->day.kitchen.stock[food] = 2;
    g->day.kitchen.stock[wrong] = 1;
    carry(food);
    story_drop(g,who);
    CHECK(g->day.kitchen.stock[food] == 2 && !g->meals[who].left);
    CHECK(day_advance(&g->day,LAGOON_TRAVEL+LAGOON_TICKS-1,fast));
    CHECK(!resident_available(g,who) && meal_target(g,who));
    Rectangle body = lagoon_box(g,g->destination.views[LAGOON],NULL);
    Rectangle cloud = wish_box(g,who);
    Vector2 center = {body.x+body.width/2,body.y+body.height/2};
    Vector2 wish = {cloud.x+43,cloud.y+30};
    CHECK(body.width > 0 && hit(center).type == ACT_RESIDENT && hit(wish).type == ACT_RESIDENT);
    editor_action(g,(Action){ACT_GRID,0});
    CHECK(!meal_target(g,who) && hit(wish).type != ACT_RESIDENT);
    editor_action(g,(Action){ACT_GRID,0});
    carry(food);
    g->day.kitchen.stock[food] = 0;
    story_drop(g,who);
    CHECK(!g->day.wishes[who].served && g->drag_food == -1 && !shore_reaction(g));
    g->day.kitchen.stock[food] = 2;
    carry(wrong);
    story_drop(g,hit(wish).value);
    CHECK(g->day.kitchen.stock[wrong] == 1 && g->drag_food == -1 && lagoon_tray(g));
    carry(food);
    editor_action(g,(Action){ACT_DEST_RETURN,0});
    CHECK(g->drag_food == -1 && g->panel == NO_PANEL && !meal_target(g,who));
    story_action(g,(Action){ACT_MEAL,food});
    story_drop(g,who);
    CHECK(g->day.kitchen.stock[food] == 2);
    destination_open(g,LAGOON);
    carry(food);
    Action drop = hit(fast ? center : wish);
    CHECK(drop.type == ACT_RESIDENT && drop.value == who && g->drag_food == food);
    FirstDay expected = g->day;
    Payout paid;
    CHECK(day_deliver(&expected,who,0,&paid));
    story_drop(g,who);
    CHECK(g->dirty && g->cue == CUE_FEED && g->drag_food == -1 && g->meals[who].left == MEAL_TICKS);
    CHECK(g->day.kitchen.stock[food] == 1 && g->day.wishes[who].served == 1);
    CHECK(g->day.kitchen.coins == expected.kitchen.coins && g->day.kitchen.xp == expected.kitchen.xp &&
          g->day.jelly == expected.jelly && g->day.growth_orders == expected.growth_orders);
    CHECK(hit(wish).type != ACT_RESIDENT && day_valid(&g->day));
    carry(food);
    story_drop(g,who);
    CHECK(g->day.kitchen.stock[food] == 1 && g->day.wishes[who].served == 1);
    int reaction = who == SQUIDWARD ? CLARINET_TICKS : CELEBRATION_TICKS;
    CHECK(shore_reaction(g) == MEAL_TICKS+reaction);
    if (fast) editor_action(g,(Action){ACT_DEST_RETURN,0});
    int pause = shore_reaction(g);
    animate_steps(g,MEAL_TICKS);
    day_advance_meal(&g->day,MEAL_TICKS,fast,pause);
    CHECK(shore_reaction(g) == reaction && g->day.lagoon.ticks == 1);
    CHECK(g->day.wishes[who].wait == expected.wishes[who].wait-MEAL_TICKS*(fast ? 20 : 1));
    CHECK(!resident_available(g,who) && day_valid(&g->day));
    pause = shore_reaction(g);
    animate_steps(g,reaction+1);
    CHECK(day_advance_meal(&g->day,reaction+1,fast,pause));
    CHECK(!shore_reaction(g) && g->day.lagoon.phase == LAGOON_RETURN);
    if (!fast) {
        carry(food);
        story_drop(g,who);
        CHECK(g->drag_food == -1 && g->day.kitchen.stock[food] == 1 && !meal_target(g,who));
    }
    CHECK(day_step(&g->day,LAGOON_TRAVEL) && resident_available(g,who));
}

// Exercise each reservation in both orders and reject a conflicting loaded trip.
#define CONFLICT(who, start) do { \
    FirstDay d = base; \
    CHECK(day_lagoon_visit(&d,who) && !(start)); \
    d = base; \
    CHECK((start) && !day_lagoon_visit(&d,who)); \
    d.lagoon = (LagoonTrip){LAGOON_STROLL,1,who,0}; \
    CHECK(!work_valid(&d)); \
} while (0)

static void reservations(FirstDay base)
{
    base.larry_met = 1;
    base.neptune_joined = 1;
    base.gene_joined = 1;
    for (int i = 0; i < LOT_COUNT; ++i)
        if (!day_placed(&base,i)) base.lots[i] = (Cell){1,1};
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        FirstDay d = base;
        CHECK(day_lagoon_visit(&d,who) && lagoon_busy(&d,who));
        CHECK(!day_lagoon_visit(&d,who) && !day_work_start(&d,who));
        if (who == NEPTUNE) CHECK(!day_contest_start(&d));
        if (who == PEARL) CHECK(!day_allowance_start(&d));
        CHECK(day_step(&d,LAGOON_TRAVEL) && day_lagoon_return(&d));
        CHECK(day_step(&d,LAGOON_TRAVEL));
        if (who == PEARL) CHECK(day_allowance_start(&d));
        else if (who == NEPTUNE) CHECK(day_contest_start(&d));
        else CHECK(day_work_start(&d,who));
        CHECK(!day_lagoon_visit(&d,who));
    }
    CONFLICT(PEARL,day_allowance_start(&d));
    CONFLICT(KRABS,day_allowance_start(&d));
    CONFLICT(LARRY,day_beach_start(&d,LIFEGUARD));
    CONFLICT(LARRY,day_beach_start(&d,CONTEST));
    CONFLICT(SANDY,day_beach_start(&d,CONTEST));
    CONFLICT(SPONGEBOB,day_leash_start(&d,LEASH_GARY));
    CONFLICT(SPONGEBOB,day_fish_start(&d,PATRICK,true));
    CONFLICT(PATRICK,day_fields_start(&d,PATRICK,false));
    CONFLICT(SPONGEBOB,day_spar_start(&d));
    CONFLICT(SQUIDWARD,day_tiki_visit_for(&d,SQUIDWARD));
    CONFLICT(PUFF,day_school_start(&d,DRIVING,0));
    CONFLICT(DAVE,day_school_start(&d,FIELD_TRIP,1<<DAVE));
    CONFLICT(DAVE,day_movie_start(&d));
    CONFLICT(GENE,day_work_start(&d,GENE));
    CONFLICT(PLANKTON,day_lab_start(&d));
    base.gene_joined = 0;
    base.construction[CINEMA_LOT] = 100;
    CONFLICT(PATRICK,day_send_builder(&d,CINEMA_LOT));

    FirstDay guard = base;
    CHECK(day_lagoon_visit(&guard,SANDY) && day_beach_start(&guard,LIFEGUARD));
    CHECK(work_valid(&guard));
    CHECK(day_beach_start(&base,CONTEST) && day_lagoon_visit(&base,KRABS));
    CHECK(day_tiki_visit(&base) && work_valid(&base));
    CHECK(day_step(&base,LAGOON_TRAVEL) && day_lagoon_return(&base));
    CHECK(day_step(&base,LAGOON_TRAVEL) && beach_busy(&base,LARRY) && beach_busy(&base,SANDY));
}

static void invalid(FirstDay d)
{
    CHECK(!day_lagoon_visit(NULL,KRABS) && !day_lagoon_return(NULL) && !lagoon_busy(NULL,KRABS));
    CHECK(!day_lagoon_visit(&d,INT_MIN) && !day_lagoon_visit(&d,RESIDENT_COUNT));
    CHECK(!day_lagoon_visit(&d,LARRY) && !day_lagoon_return(&d));
    const LagoonTrip bad[] = {
        {LAGOON_HOME,1,0,0}, {LAGOON_HOME,0,DAVE,0}, {LAGOON_RETURN+1,1,DAVE,0},
        {LAGOON_ARRIVING,0,DAVE,0}, {LAGOON_RETURN,LAGOON_TRAVEL+1,DAVE,0},
        {LAGOON_STROLL,-1,DAVE,0}, {LAGOON_STROLL,LAGOON_TICKS+1,DAVE,0},
        {LAGOON_STROLL,1,INT_MAX,0}, {LAGOON_STROLL,1,-1,0}, {LAGOON_STROLL,1,LARRY,0}
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        d.lagoon = bad[i];
        CHECK(!day_valid(&d) && !day_lagoon_return(&d));
    }
    d.lagoon = (LagoonTrip){LAGOON_STROLL,1,DAVE,0};
    d.visits[DAVE] = 1;
    CHECK(!work_valid(&d));
    d.visits[DAVE] = 0;
    d.lots[LAGOON_LOT] = (Cell){-1,-1};
    CHECK(!work_valid(&d));
}

int main(void)
{
    FirstDay d = beach();
    trip(d);
    hunger(d);
    serve(d,SPONGEBOB,false);
    serve(d,SQUIDWARD,true);
    reservations(d);
    invalid(d);
    return 0;
}
