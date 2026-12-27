/* HEX-280: the player's own town during a visit to Patchy's. Two copies of one
 * full town run side by side, one with its player in Jellyfish Fields, the other
 * with its player at Patchy's. They have to agree on every tick.
 *
 * This town to visit has neither title nor lines. No window, sound or save. */
#define TINY_TOWN_WORDLESS
#include "editor.h"
#include "patchy_visit.h"
#include "core/housing.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/patchy.h"
#include "core/prizes.h"
#include "core/quests.h"
#include "render/hunt.h"
#include "render/party.h"
#include "tiny_town.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { FIELDS, PATCHY, TOWNS };
enum { TODAY = 20261227, CROSSING = SIM_HZ*3/2, DUE = 60*SIM_HZ, STAY = 5*60*SIM_HZ, AFTER = 60*SIM_HZ };
static Game game[TOWNS];
static Art art;
const bool prize_kinds[MAX_KINDS] = {[BENCH]=true}; // Test prize, as in prizes_test.

/* ---- comparing --------------------------------------------------------------- */

typedef struct { const char *name; size_t at, size; } Part;
#define PART(field) {#field,offsetof(Game,field),sizeof ((Game *)0)->field}

// Says where the player is and what they saw, heard and pointed at last.
static const Part whereabouts[] = {
    PART(panel), PART(destination), PART(visit), PART(pointer), PART(cue), PART(message), PART(message_time),
    PART(fisher), PART(city) // The city is compared on its own.
};
// Only names a difference. Everything else in Game counts as well.
static const Part known[] = {
    PART(day), PART(town), PART(walkers), PART(gait), PART(moods), PART(meals), PART(encounters), PART(jellies),
    PART(gary), PART(coin), PART(clock), PART(camera), PART(pickups), PART(tray_scroll), PART(overview), PART(sound)
};

static void same(const Game *a, const Game *b, const char *when, int tick)
{
    static Game pair[2]; // Too large for the stack on Windows.
    memcpy(&pair[0],a,sizeof *a);
    memcpy(&pair[1],b,sizeof *b);
    for (size_t i = 0; i < sizeof whereabouts/sizeof *whereabouts; ++i)
        for (int k = 0; k < 2; ++k) memset((char *)&pair[k]+whereabouts[i].at,0,whereabouts[i].size);
    if (!memcmp(&pair[0],&pair[1],sizeof *pair)) return;
    const char *x = (const char *)&pair[0], *y = (const char *)&pair[1], *name = "Game";
    size_t at = 0;
    while (x[at] == y[at]) ++at;
    for (size_t i = 0; i < sizeof known/sizeof *known; ++i)
        if (at >= known[i].at && at < known[i].at+known[i].size) {
            name = known[i].name;
            at -= known[i].at;
            break;
        }
    fprintf(stderr,"%s, tick %d: %s differs at byte %zu\n",when,tick,name,at);
    exit(EXIT_FAILURE);
}

static void same_city(const City *a, const City *b)
{
    CHECK(city_home_count(a) == city_home_count(b));
    for (size_t i = 0; i < city_home_count(a); ++i) {
        const CityHome *x = city_home(a,i), *y = city_home(b,i);
        CHECK(x->rent == y->rent && x->phase == y->phase && x->elapsed == y->elapsed && x->rest == y->rest);
        CHECK(x->cell.x == y->cell.x && x->cell.y == y->cell.y && x->next.x == y->next.x && x->next.y == y->next.y);
        CHECK(x->wish.food == y->wish.food && x->wish.age == y->wish.age && x->wish.offer == y->wish.offer);
    }
}

/* ---- one town with everything going ------------------------------------------- */

static void place(Game *g, int kind)
{
    for (int y = 1; y < TOWN_SIZE; ++y)
        for (int x = 1; x < TOWN_SIZE; ++x) {
            const Object object = {kind,x,y};
            if (day_check(&g->day,&g->town,object,-1) != PLACE_OK) continue;
            CHECK(day_build(&g->day,&g->town,object));
            return;
        }
    CHECK(!"no room");
}

// The full town of camera_sim_test, with the sign to the Fields.
static void build(Game *g, bool returning)
{
    static const int sites[] = {
        BOATING_SCHOOL,PUFF_HOME,MUSEUM,MARKET,JUICE_BAR,APPLE_TREE,LEMON_TREE,LIME_TREE,ICE_CREAM,FLOWER_SHOP,
        FLOWER_POT,PERFUME_SHOP,JUDY_HOME,HARRY_HOME,TREEDOME,POLICE_STATION,CHUM_BUCKET,CHUMINATOR,GOO_SIGN,
        ANCHOR_HOME,CINEMA,JAIL,FRANK_HOME,MARTHA_HOME,TOMMY_HOME,WORKSHOP,GYM,BILL_HOME,HAMMOCK
    };
    FirstDay *d = &g->day;
    game_init(g);
    g->mode = STORY;
    g->walk_seed = 1357;
    g->local_date = TODAY;
    day_init(d);
    d->random = 4173;
    CHECK(day_town(d,&g->town) && day_build(d,&g->town,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 200000;
    d->kitchen.stock[BURGER] = 4;
    d->kitchen.stock[SALAD] = 1;
    CHECK(day_build(d,&g->town,(Object){DAVE_HOME,24,13}) && day_deliver(d,DAVE,0,NULL));
    CHECK(day_build(d,&g->town,(Object){BAKERY,20,9}));
    d->sectors = 0xffff;
    CHECK(day_start_clearing(d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(d,&g->town,(Object){MOAI,10,16}) && day_build(d,&g->town,(Object){ROCK_HOME,15,21}));
    CHECK(day_build(d,&g->town,(Object){NET_STORE,12,6}));
    d->kitchen.xp = 754075;
    d->chum_made = d->chum_served = d->lab_done = d->larry_met = 1;
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) {
        if (sites[i] == WORKSHOP) d->wishes[PLANKTON].served = d->work_done[PLANKTON] = 1;
        place(g,sites[i]);
    }
    d->wishes[SQUIDWARD].served = 2;
    for (int i = 0; i < QUEST_STEPS; ++i) CHECK(day_quest_claim(d,QUEST_STEPS*PEACE_AT_LAST+i,NULL));
    place(g,TOWER_HOME);
    CHECK(day_welcome_neptune(d) && day_welcome_gene(d));
    d->police_welcome = d->workshop_welcome = d->pearl_line = 0;
    for (int i = 0; i < NEWCOMERS; ++i) d->newcomer_line[i] = LINES_DONE;
    CHECK(day_fish_start(d,SPONGEBOB,false) && day_step(d,FISH_TICKS) && day_fish_claim(d,SPONGEBOB,NULL));
    place(g,FIELDS_SIGN);
    CHECK(patchy_invite(d) && day_population(d) == RESIDENT_COUNT);
    if (returning) CHECK(patchy_arrive(d) && day_patchy_quest(d,NULL));
    CHECK(day_valid(d));
}

// A parcel in the west with one civilian home.
static void settle(Game *g)
{
    CityQuote quote;
    CHECK(passport_claim(&g->day,35,NULL)); // Civilians can move in from here on.
    g->city = city_import(&g->day,42);
    CHECK(g->city && city_attach(g->city,&g->day));
    CHECK(city_quote(g->city,(Cell){-1,1},&quote) && city_purchase(g->city,quote));
    for (int i = 0; i < DAY_EDGE*DAY_EDGE; ++i) {
        const Cell c = {i%DAY_EDGE-DAY_EDGE,DAY_EDGE+i/DAY_EDGE};
        if (!city_obstacle(g->city,c)) continue;
        CHECK(city_clear(g->city,c,0));
        g->day.outer_cleared = true;
    }
    CHECK(city_house_buy(g->city,&g->town,(Cell){3-DAY_EDGE,DAY_EDGE+3},0));
    city_houses_away(g->city,HOUSE_BUILD,false);
    CHECK(city_occupied_homes(g->city) == 1);
}

// Menus and views as nobody finds them on a fresh start.
static void rearrange(Game *g)
{
    g->camera.center.x += 137;
    g->camera.center.y -= 41;
    g->camera.zoom = 4;
    g->tray_scroll = 3;
    g->tab = 2;
    g->build_page = g->move_page = g->quest_page = g->storage_page = g->pantry_page = g->garden_page = 1;
    g->gift_page[1] = 1;
    g->focus_who = SQUIDWARD;
    g->overview.tab = CITY_SHOPS;
    g->grid = true;
    g->bubbles = false;
    g->sound.level[0] = 40;
}

static void start(Game *g, bool fast)
{
    build(g,true);
    settle(g);
    story_neighbors(g);
    story_camera(&g->camera);
    rearrange(g);
    if (fast) editor_action(g,(Action){ACT_SPEED,0});
    CHECK(g->fast == fast);

    // Production, jobs, a trip with the net and a meal. Rent and wishes are due soon.
    FirstDay *d = &g->day;
    CHECK(day_start(d,0,LETTUCE) && day_start(d,job_slot(OVEN,0),BUN));
    CHECK(day_work_start(d,KRABS) && day_work_start(d,DAVE) && day_fish_start(d,PATRICK,false));
    CHECK(day_critic_start(d) && day_tuxedo_start(d));
    g->drag_food = SALAD;
    story_drop(g,SPONGEBOB);
    g->drag_food = -1;
    CHECK(g->meals[SPONGEBOB].left == MEAL_TICKS);
    d->rent = d->dave_rent = production_ticks(DUE,g->fast);
    for (int who = 0; who < RESIDENT_COUNT; ++who)
        if (day_timed_wish(d,who)) d->wish_age[who] = WISH_TICKS-DUE-who*2*SIM_HZ;
}

/* ---- time -------------------------------------------------------------------- */

// One tick in the order of platform/loop.c. Returns the wishes that ran out.
static unsigned frame(Game *g)
{
    CHECK(sim_advance(&g->clock,1.0/SIM_HZ,false) == 1);
    jelly_step(g,1);
    patchy_step(g,1);
    const FirstDay before = g->day;
    const int pause = shore_reaction(g);
    mood_step(g,1);
    animate_steps(g,1);
    const unsigned expired = day_wish_step(&g->day,1);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (expired & (1u << i)) g->moods[i].hungry_ticks = 0;
    story_finds_step(g,1);
    city_street_step(g->city,1,g->fast);
    if (day_advance_meal(&g->day,1,g->fast,pause)) fields_end(g,&before);
    companion_step(g,1);
    story_build_step(g,production_ticks(1,g->fast));
    g->party_ticks = party_active(g) ? g->party_ticks+1 : 0;
    encounter_step(g,1);
    return expired;
}

// The player pans, zooms, points and clicks on both trips.
static void look_around(int t)
{
    const Vector2 delta = {t%7-3,t%5-2};
    destination_camera(&game[FIELDS],delta,!(t%90) ? (t/90)%3-1 : 0,(Vector2){400,300});
    patchy_camera(&game[PATCHY],delta,!(t%90) ? (t/90)%3-1 : 0,(Vector2){400,300});
    if (t%20) return;
    for (int i = 0; i < TOWNS; ++i) {
        game[i].pointer = (Vector2){200+t%800,200+t%300};
        menus(&game[i],&art,false);
    }
    const Action there[] = {{ACT_PATCHY_THING,t/20%TINY_THINGS}, {ACT_PATCHY_WALKER,t/20%3}, {ACT_PATCHY_GROUND,0}};
    if (game[PATCHY].visit.phase == VISIT_THERE) editor_action(&game[PATCHY],there[t/20%3]);
}

static void both(int t, unsigned *expired)
{
    const unsigned a = frame(&game[FIELDS]), b = frame(&game[PATCHY]);
    CHECK(a == b);
    if (expired) *expired |= a;
    same(&game[FIELDS],&game[PATCHY],"Fields and Patchy's town",t);
    same_city(game[FIELDS].city,game[PATCHY].city);
}

static void away(bool fast)
{
    static Game before;
    for (int i = 0; i < TOWNS; ++i) start(&game[i],fast);
    memcpy(&before,&game[PATCHY],sizeof before);
    const FirstDay *d = &game[PATCHY].day;
    const CityHome *home = city_home(game[PATCHY].city,0);
    const int home_rent = home->rent;
    const uint64_t home_offer = home->wish.offer;

    destination_open(&game[FIELDS],MEADOW);
    editor_action(&game[PATCHY],(Action){ACT_PATCHY,0});
    CHECK(game[FIELDS].panel == DESTINATION_PANEL && game[PATCHY].panel == PATCHY_PANEL);
    unsigned expired = 0;
    float walked[RESIDENT_COUNT] = {0};
    bool worked = false;
    for (int t = 0; t < STAY; ++t) {
        look_around(t);
        if (t == STAY-CROSSING) editor_action(&game[PATCHY],(Action){ACT_PATCHY_HOME,0});
        CHECK(game[PATCHY].panel == PATCHY_PANEL);
        if (t == STAY-1) editor_action(&game[FIELDS],(Action){ACT_DEST_RETURN,0});
        both(t,&expired);
        worked |= d->work[KRABS].phase == WORK_INSIDE;
        for (int i = 0; i < RESIDENT_COUNT; ++i) walked[i] += hypotf(game[PATCHY].gait[i].step.x,game[PATCHY].gait[i].step.y);
    }
    CHECK(game[FIELDS].panel == NO_PANEL && game[PATCHY].panel == NO_PANEL);

    // All of it went on in the meantime.
    CHECK(game[PATCHY].clock.ticks == before.clock.ticks+STAY);
    CHECK(!d->kitchen.jobs[0].ticks && !d->kitchen.jobs[job_slot(OVEN,0)].ticks && d->kitchen.jobs[0].food == LETTUCE);
    CHECK(!d->rent && !d->dave_rent && worked && d->work[DAVE].phase == WORK_READY);
    CHECK(d->critic.phase == (fast ? CRITIC_READY : CRITIC_INSIDE));
    CHECK(day_job(d,SQUIDWARD).phase == (fast ? WORK_READY : WORK_INSIDE));
    CHECK(expired && home->rent < home_rent && home->wish.offer > home_offer);
    int strolled = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) strolled += walked[i] > 10;
    CHECK(strolled > day_population(d)/2);

    // The view and the menus are as they were, and life goes on the same way.
#define KEPT(field) CHECK(!memcmp(&before.field,&game[PATCHY].field,sizeof before.field))
    KEPT(camera); KEPT(panel); KEPT(tool); KEPT(mode); KEPT(fast); KEPT(tab); KEPT(selected); KEPT(moving);
    KEPT(tray_scroll); KEPT(gift_tray); KEPT(build_page); KEPT(move_page); KEPT(quest_page); KEPT(gift_page);
    KEPT(storage_page); KEPT(pantry_page); KEPT(garden_page); KEPT(house_page); KEPT(focus_who); KEPT(overview);
    KEPT(grid); KEPT(bubbles); KEPT(sound); KEPT(destination); KEPT(drag_food); KEPT(town_slot);
#undef KEPT
    for (int t = STAY; t < STAY+AFTER; ++t) both(t,NULL);
    CHECK(day_valid(d));
    for (int i = 0; i < TOWNS; ++i) city_free(game[i].city);
}

// With the town standing still, a trip leaves nothing behind but its own record.
static void traceless(void)
{
    static Game before;
    Game *g = &game[PATCHY];
    build(g,true);
    story_neighbors(g);
    rearrange(g);
    memcpy(&before,g,sizeof before);
    for (int trip = 0; trip < 2; ++trip) {
        editor_action(g,(Action){ACT_PATCHY,0});
        patchy_step(g,CROSSING);
        CHECK(g->visit.phase == VISIT_THERE && !g->visit.line);
        patchy_camera(g,(Vector2){90,-50},1,(Vector2){10,20});
        editor_action(g,(Action){ACT_PATCHY_THING,TINY_SHOP});
        editor_action(g,(Action){ACT_PATCHY_WALKER,1});
        editor_action(g,(Action){trip ? ACT_CLOSE : ACT_PATCHY_HOME,0});
        patchy_step(g,CROSSING);
        CHECK(g->panel == NO_PANEL && g->visit.phase == VISIT_OFF);
        same(&before,g,"Before and after a trip",trip);
    }
}

// The discovery board still works after a trip and comes before the welcome back.
static void discovery(void)
{
    Game *g = &game[PATCHY];
    FirstDay *d = &g->day;
    build(g,false);
    CHECK(prize_win(d,BENCH) && prize_win(d,BENCH));
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE && !d->prizes[1].placed; ++i)
        prize_place(d,&g->town,1,(Object){BENCH,i%TOWN_SIZE,i/TOWN_SIZE},1);
    const int bench = prize_index(d,&g->town,1);
    CHECK(bench >= 0 && day_critic_start(d) && day_critic_arrive(d));
    story_neighbors(g);
    story_camera(&g->camera);
    story_outfits(g);
    CHECK(g->new_outfit == OUTFIT_ABRASIVE+1 && g->discovery_ticks > 0);
    editor_action(g,(Action){ACT_PATCHY,0});
    patchy_step(g,CROSSING);
    CHECK(g->visit.phase == VISIT_THERE && d->patchy.stage == PATCHY_VISITED);
    CHECK(day_critic_step(d,CRITIC_LOOK_TICKS,false,false) && day_work_enter(d,GENE));
    editor_action(g,(Action){ACT_PATCHY_HOME,0});
    patchy_step(g,CROSSING);
    patchy_step(g,2*SIM_HZ);
    CHECK(!d->patchy.notice && g->discovery_ticks > 0 && g->panel == NO_PANEL);
    CHECK(day_job(d,GENE).phase == WORK_INSIDE && prize_slot(d,&g->town,bench) == 1);
    CHECK(prizes_stored(d,BENCH) == 1 && d->prizes[1].facing == 1);
    g->pointer = (Vector2){640,555};
    Action board = menus(g,&art,false);
    CHECK(board.type == ACT_OUTFITS && board.value == SPONGEBOB);
    editor_action(g,board);
    CHECK(g->panel == WARDROBE_PANEL && !g->discovery_ticks);
    editor_action(g,(Action){ACT_WEAR,OUTFIT_ABRASIVE});
    editor_action(g,(Action){ACT_CLOSE,0});
    CHECK(outfit_worn(d,SPONGEBOB) == OUTFIT_ABRASIVE && g->panel == NO_PANEL);
    patchy_step(g,2*SIM_HZ);
    CHECK(d->patchy.notice == PATCHY_THANKED);
    patchy_step(g,1);
    CHECK(d->patchy.stage == PATCHY_REWARDED && day_valid(d));
}

// Without lines nobody talks, but the player still learns about the button and gets the reward.
static void wordless(void)
{
    Game *g = &game[PATCHY];
    game_init(g);
    g->mode = STORY;
    day_init(&g->day);
    g->day.kitchen.coins = 500;
    CHECK(day_expand(&g->day,1) && day_town(&g->day,&g->town));
    story_neighbors(g);
    patchy_step(g,2*SIM_HZ);
    CHECK(g->panel == NO_PANEL && g->message_time > 0 && g->day.patchy.stage == PATCHY_INVITED && patchy_ready(g));
    editor_action(g,(Action){ACT_PATCHY,0});
    CHECK(g->message_time <= 0);
    patchy_step(g,CROSSING);
    CHECK(g->visit.phase == VISIT_THERE && !patchy_line(g,0) && g->day.patchy.stage == PATCHY_VISITED);
    menus(g,&art,false);

    // At home again with a full wallet: a message now, the reward once there's room.
    editor_action(g,(Action){ACT_CLOSE,0});
    patchy_step(g,CROSSING);
    const int jelly = g->day.jelly, xp = g->day.kitchen.xp;
    g->day.jelly = INT_MAX;
    patchy_step(g,2*SIM_HZ);
    CHECK(g->panel == NO_PANEL && g->message_time > 0 && g->day.jelly == INT_MAX && g->day.kitchen.xp == xp);
    g->message_time = 0;
    patchy_step(g,60*SIM_HZ);
    CHECK(g->message_time <= 0 && g->day.patchy.stage == PATCHY_VISITED);
    g->day.jelly = jelly;
    for (int i = 0; i < 100; ++i) {
        patchy_step(g,SIM_HZ);
        CHECK(g->panel == NO_PANEL && g->day.jelly == jelly+10 && g->day.kitchen.xp == xp+25);
        CHECK(i || g->message_time > 0);
        g->message_time = 0;
    }
    CHECK(g->day.patchy.stage == PATCHY_REWARDED && day_valid(&g->day));
}

int main(void)
{
    viewport_fit(VIEW_W,VIEW_H);
    wordless();
    discovery();
    traceless();
    for (int fast = 0; fast <= 1; ++fast) away(fast);
    puts("The player's own town went on as during a trip to Jellyfish Fields.");
    return 0;
}
