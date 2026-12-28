/* HEX-309: the rules of the Bikini Bottom Games, on the annual calendar: the cans, who eats
 * them, the ranking, the four competitions and the GAME part of a save. */
#include "core/city.h"
#include "core/daily.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/games.h"
#include "core/level.h"
#include "core/prizes.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#include "games_town.h"

enum { MINUTE = 60*SIM_HZ, HOUR = 60*MINUTE, OPENED = 20270523 };

static FirstDay day, small, full; // The town in play, and the two that every test starts from
static const char cast[] = "KSDPQYJHNL"; // Mr. Krabs to Larry, in the order of the residents
static const char kinds[] = "mbf";       // Milk, Bread, Squidflakes

/* ---- towns ---------------------------------------------------------------- */

static void build(int kind, int x, int y)
{
    Town t;
    CHECK(day_town(&day,&t) && day_build(&day,&t,(Object){kind,x,y}));
}

// Wherever there's room
static void move_in(int who)
{
    Town t;
    int kind = lot_kinds[day_home_lot(who)];
    CHECK(day_town(&day,&t));
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            if (day_check_facing(&day,&t,(Object){kind,x,y},-1,0) != PLACE_OK) continue;
            CHECK(day_build(&day,&t,(Object){kind,x,y}) && day_present(&day,who));
            return;
        }
    CHECK(!"no room");
}

static void towns(void)
{
    // Squilliam moves in once Squidward's quest is over. So the smallest town with the Games has
    // Mr. Krabs, SpongeBob, Dave and Squidward in it, and their judge.
    before_tower(&day);
    build(TOWER_HOME,12,33);
    CHECK(day_valid(&day) && day_population(&day) == 5 && day_present(&day,SQUILLIAM));
    small = day;

    static const Object sites[] = {
        {ROCK_HOME,15,1}, {NET_STORE,12,5}, {JUDY_HOME,24,13}, {HARRY_HOME,26,13}, {JAIL,9,9}, {GOO_SIGN,16,4},
        {CINEMA,23,17}, {TREEDOME,18,0}, {POLICE_STATION,25,0}, {ANCHOR_HOME,28,0}, {BOATING_SCHOOL,0,9},
        {PUFF_HOME,0,16}, {MUSEUM,0,20}, {CHUM_BUCKET,0,29}, {FLOWER_SHOP,31,0}, {CHUMINATOR,4,29}
    };
    day.kitchen.xp = passport_xp(PASSPORT_LAST);
    for (size_t i = 0; i < sizeof sites/sizeof *sites; ++i) build(sites[i].kind,sites[i].x,sites[i].y);
    day.larry_met = 1;
    day.kelp_harvests = 4;
    day.kitchen.stock[FOOD_KELP] = 8;
    day.kitchen.stock[POTATO] = 10;
    day.kitchen.stock[TOAST] = 1;
    day.wishes[KRABS].food = TOAST;
    CHECK(day_deliver(&day,KRABS,0,NULL));
    build(GYM,0,25);
    // What Plankton did before he built his robots
    day.chum_made = day.chum_served = day.lab_done = day.work_done[PLANKTON] = day.wishes[PLANKTON].served = 1;
    CHECK(day_welcome_gene(&day) && day_welcome_neptune(&day));
    // Everybody else, and whoever joins the cast after this was written.
    for (int who = 0; who < RESIDENT_COUNT; ++who)
        if (!day_present(&day,who) && day_unlocked(&day,day_home_lot(who))) move_in(who);
    CHECK(day_valid(&day) && day_population(&day) >= 25);
    full = day;
}

// Every state on the way has to survive a save, and look the same afterwards.
static void reload(void)
{
    static uint8_t one[DAY_SAVE_BYTES], two[DAY_SAVE_BYTES];
    static FirstDay back;
    size_t size = day_encode(&day,one);
    CHECK(size && day_decode(&back,one,size) && day_encode(&back,two) == size && !memcmp(one,two,size));
    CHECK(!memcmp(&back.games,&day.games,sizeof day.games));
    day = back;
}

/* ---- the ranking, checked the slow way ------------------------------------ */

static bool listed(int who)
{
    return games_places(day.games.round) ? games_racing(&day,who) : games_eater(&day,who);
}

// How many of the others are better?
static int beaten_by(int who)
{
    const Eater *me = &day.games.eaters[who];
    int count = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        const Eater *e = &day.games.eaters[i];
        if (i == who || !listed(i)) continue;
        const int theirs[] = {e->rounds,e->today,e->total,-e->last,-i};
        const int mine[] = {me->rounds,me->today,me->total,-me->last,-who};
        int n = 0;
        while (theirs[n] == mine[n]) ++n;
        count += theirs[n] > mine[n];
    }
    return count;
}

// How many doorknobs lift this one over the line? Try one after the other.
static int missing(int who, int places)
{
    Eater *e = &day.games.eaters[who], old = *e;
    int extra = 0;
    do {
        ++extra;
        *e = old;
        e->today += extra;
        e->total += extra;
        e->last = day.games.eaten+1;
    } while (beaten_by(who) >= places);
    *e = old;
    return extra;
}

static void check_ranking(void)
{
    GamesPlace list[RESIDENT_COUNT];
    const Eater *eaters = day.games.eaters;
    const int places = games_places(day.games.round), count = games_ranking(&day,list);
    const bool line = places && count > places;
    int all = 0;
    for (int who = 0; who < RESIDENT_COUNT; ++who) all += listed(who);
    CHECK(count == all);
    for (int i = 0; i < count; ++i) {
        int who = list[i].who;
        CHECK(listed(who) && beaten_by(who) == i && list[i].ahead == (i < places));
        CHECK(list[i].gap == (!line ? 0 : i < places ? eaters[who].today-eaters[list[places].who].today : missing(who,places)));
    }
    GamesLine reason = LINE_NONE;
    if (line) {
        const Eater *in = &eaters[list[places-1].who], *out = &eaters[list[places].who];
        reason = in->today > out->today ? LINE_TODAY : in->total > out->total ? LINE_TOTAL :
                 in->last ? LINE_FIRST : LINE_CAST;
    }
    CHECK(games_line(&day) == reason && games_valid(&day));
}

/* ---- playing -------------------------------------------------------------- */

static int date_of(int round)
{
    return round ? 20270618+round : OPENED;
}

static bool turn(FirstDay *d, int round)
{
    if (round <= d->games.round || round > GAMES_OVER || d->season.id != SEASON_GAMES) return false;
    int was = d->games.round;
    CHECK(season_date(d,date_of(round)) == SEASON_SAME);
    return d->games.round > was;
}

static void seen(void)
{
    const GamesReport *news = games_read(&day);
    CHECK(news && games_seen(&day,news->round));
}

static void refuse(int who, int can)
{
    static FirstDay before;
    before = day;
    SeasonPay paid = {{0},99};
    CHECK(!games_eat(&day,who,can,date_of(day.games.round),&paid) && !memcmp(&before,&day,sizeof day) && paid.count == 99);
}

// The can, its pay and their own row. Nothing else in town may change, least of all their wish.
static void eat(int who, int can)
{
    static FirstDay after;
    after = day;
    const CanDef *def = &can_defs[can];
    Games *g = &after.games;
    Eater *e = &g->eaters[who];
    after.season.count += def->knobs;
    after.kitchen.coins += def->reward.coins;
    after.kitchen.xp += def->reward.xp;
    if (games_cans(&day) == CAN_LIMIT) g->filling = CAN_TICKS;
    --g->cans[can];
    e->total += def->knobs;
    if (games_racing(&day,who)) e->today += def->knobs;
    e->last = ++g->eaten;
    e->full = def->seconds*SIM_HZ;
    SeasonPay paid;
    CHECK(games_can_eat(&day,who) && games_eat(&day,who,can,date_of(day.games.round),&paid) && !memcmp(&after,&day,sizeof day));
    CHECK(paid.count == def->knobs && !memcmp(&paid.pay,&def->reward,sizeof paid.pay) && games_valid(&day));
    CHECK(!games_can_eat(&day,who));
    refuse(who,can);
}

// "Sf" gives SpongeBob Squidflakes, as soon as he's hungry and there are some. "|" is midnight.
static void play(const char *script)
{
    for (const char *p = script; *p; ++p) {
        if (*p == ' ') continue;
        if (*p == '|') {
            CHECK(turn(&day,day.games.round+1));
            check_ranking();
            continue;
        }
        const char *name = strchr(cast,*p), *kind = strchr(kinds,p[1]);
        CHECK(name && p[1] && kind);
        int who = (int)(name-cast), can = (int)(kind-kinds);
        CHECK(games_eater(&day,who));
        while (!games_can_eat(&day,who) || !day.games.cans[can]) {
            CHECK(day.games.eaters[who].full || day.games.filling);
            games_run(&day,MINUTE);
        }
        eat(who,can);
        check_ranking();
        ++p;
    }
}

static void open_store(const FirstDay *start)
{
    day = *start;
    CHECK(season_date(&day,OPENED) == SEASON_STARTED && day.season.id == SEASON_GAMES);
    season_told(&day);
    Town town;
    CHECK(day_town(&day,&town));
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (season_place(&day,&town,(Object){FULL_OF_HEALTH,x,y})) {
                CHECK(day.games.intro && day_valid(&day));
                season_told(&day);
                CHECK(day_valid(&day));
                return;
            }
    CHECK(!"no site");
}

// The best of a list, with the letters of the script
static void expect(const char *best, bool results)
{
    GamesPlace list[RESIDENT_COUNT];
    int who[RESIDENT_COUNT];
    int count = results ? games_results(&day,who) : games_ranking(&day,list);
    CHECK(count >= (int)strlen(best));
    for (int i = 0; best[i]; ++i) {
        int found = results ? who[i] : list[i].who;
        if (found >= (int)sizeof cast-1 || cast[found] != best[i])
            fprintf(stderr,"place %d in %s: %s\n",i+1,best,resident_names[found]);
        CHECK(found < (int)sizeof cast-1 && cast[found] == best[i]);
    }
}

// Independently enumerate which totals can be reached from these shelves.
// The same qualification line applies even to the last resident in the list.
static void targets(void)
{
    open_store(&full);
    CHECK(turn(&day,1));
    for (int n = CAN_LIMIT; n >= 0; --n) {
        bool possible[CAN_LIMIT*10+1] = {true};
        const int value[] = {5,7,10};
        for (int kind = 0; kind < CAN_COUNT; ++kind)
            for (int c = 0; c < day.games.cans[kind]; ++c)
                for (int i = CAN_LIMIT*10; i >= value[kind]; --i)
                    possible[i] |= possible[i-value[kind]];
        int next = -1;
        for (int i = CAN_LIMIT*10; i >= 0; --i) {
            if (possible[i]) next = i;
            CHECK(games_target(&day,i) == next);
        }
        GamesPlace list[RESIDENT_COUNT];
        int count = games_ranking(&day,list);
        CHECK(count == day_population(&day)-1 && list[count-1].gap == missing(list[count-1].who,4));
        if (n) {
            int kind = day.games.cans[CAN_MILK] ? CAN_MILK : day.games.cans[CAN_BREAD] ? CAN_BREAD : CAN_FLAKES;
            eat(n-1,kind);
        }
    }
}

/* ---- the store ------------------------------------------------------------ */

static void store(void)
{
    static const struct { const char *name; int knobs, minutes, coins; } supplied[CAN_COUNT] = {
        {"Canned Milk",5,4,20}, {"Canned Bread",7,4,25}, {"Squidflakes",10,7,32}
    };
    for (int i = 0; i < CAN_COUNT; ++i) {
        const CanDef *def = &can_defs[i];
        CHECK(!strcmp(def->name,supplied[i].name) && def->knobs == supplied[i].knobs);
        CHECK(def->seconds == 60*supplied[i].minutes && def->reward.coins == supplied[i].coins);
        CHECK(def->reward.xp == 1 && !def->reward.jelly);
    }

    // Without the store there's nothing to wait for.
    day_init(&day);
    CHECK(games_valid(&day));
    games_open(&day);
    CHECK(!games_cans(&day) && !turn(&day,1));
    day.games.round = day.games.first = 1;
    CHECK(!games_valid(&day) && !day_valid(&day)); // The judge hasn't moved in.
    day = small;
    CHECK(!games_cans(&day) && !games_run(&day,INT_MAX) && !memcmp(&day,&small,sizeof day));
    for (int can = 0; can < CAN_COUNT; ++can) refuse(SPONGEBOB,can);

    open_store(&small);
    const int *cans = day.games.cans;
    CHECK(games_cans(&day) == 16 && CAN_LIMIT == 16 && cans[CAN_MILK] == 6 && cans[CAN_BREAD] == 5 && cans[CAN_FLAKES] == 5);
    FirstDay opened = day;
    CHECK(!games_run(&day,INT_MAX) && !games_run(&day,0) && !games_run(&day,-1) && !memcmp(&day,&opened,sizeof day));
    reload();

    // The next can starts when there's room for it, and takes 70 minutes.
    eat(KRABS,CAN_FLAKES);
    games_open(&day); // Revisiting can't refill the shelves.
    CHECK(day.games.filling == 70*MINUTE && !games_run(&day,70*MINUTE-1) && games_cans(&day) == 15);
    reload();
    CHECK(games_run(&day,1) && games_cans(&day) == 16 && !day.games.filling); // Full is news.
    CHECK(cans[CAN_MILK] == 6 && cans[CAN_BREAD] == 6 && cans[CAN_FLAKES] == 4); // The last one had been Milk.
    reload();

    // One after the other, in turn. Another can taken meanwhile doesn't delay the next one.
    eat(KRABS,CAN_MILK);
    CHECK(!games_run(&day,30*MINUTE));
    eat(SPONGEBOB,CAN_MILK);
    eat(DAVE,CAN_MILK);
    eat(SQUIDWARD,CAN_MILK);
    CHECK(day.games.filling == 40*MINUTE && cans[CAN_MILK] == 2 && cans[CAN_BREAD] == 6 && cans[CAN_FLAKES] == 4);
    CHECK(!games_run(&day,40*MINUTE) && cans[CAN_FLAKES] == 5 && day.games.filling == 70*MINUTE);
    CHECK(!games_run(&day,70*MINUTE) && cans[CAN_MILK] == 3);
    CHECK(!games_run(&day,70*MINUTE) && cans[CAN_BREAD] == 7 && games_run(&day,70*MINUTE) && cans[CAN_FLAKES] == 6);

    // Down to the last one. Then it's the next can or none.
    for (int can = 0; can < CAN_COUNT; ++can)
        while (cans[can]) {
            for (int who = KRABS; who <= SQUIDWARD && cans[can]; ++who)
                if (games_can_eat(&day,who)) eat(who,can);
            games_run(&day,MINUTE);
        }
    CHECK(!games_cans(&day));
    reload();
    CHECK(day.games.filling && !games_run(&day,day.games.filling-1) && games_can_eat(&day,DAVE));
    for (int can = 0; can < CAN_COUNT; ++can) refuse(DAVE,can);
    CHECK(!games_run(&day,1) && games_cans(&day) == 1);

    // One long night or many short moments, it comes to the same.
    static const int steps[] = {1,7,SIM_HZ,3*MINUTE+11,70*MINUTE,5*HOUR};
    for (size_t i = 0; i < sizeof steps/sizeof *steps; ++i) {
        const int night = steps[i] < SIM_HZ ? 2*HOUR : 30*HOUR;
        FirstDay slow = day, fast = day;
        games_run(&slow,night);
        for (int left = night; left > 0; left -= steps[i]) games_run(&fast,left < steps[i] ? left : steps[i]);
        CHECK(!memcmp(&slow,&fast,sizeof slow));
    }

    // When it goes, only what was won stays.
    eat(DAVE,cans[CAN_MILK] ? CAN_MILK : cans[CAN_BREAD] ? CAN_BREAD : CAN_FLAKES);
    CHECK(turn(&day,GAMES_OVER));
    Games before = day.games;
    CHECK(season_date(&day,20270624) == SEASON_ENDED);
    CHECK(!games_cans(&day) && !day.games.filling && !day.games.next && day.games.eaten == before.eaten);
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        before.eaters[who].full = 0;
        CHECK(!memcmp(&before.eaters[who],&day.games.eaters[who],sizeof(Eater)));
    }
    reload();
    CHECK(!games_run(&day,INT_MAX) && !games_cans(&day) && !games_can_eat(&day,DAVE));
    refuse(DAVE,CAN_MILK);
}

static void real_time(void)
{
    open_store(&small);
    eat(DAVE,CAN_FLAKES);
    eat(KRABS,CAN_BREAD);
    day.saved_at = 1;
    day.saved_fast = true;
    reload();
    FirstDay slow = day, fast = day;
    const int steps[] = {4*MINUTE-1, 1, 3*MINUTE, 63*MINUTE, 70*MINUTE};
    for (size_t i = 0; i < sizeof steps/sizeof *steps; ++i) {
        int ticks = steps[i];
        day_advance(&slow,ticks,false);
        day_advance(&fast,ticks,true);
        day_elapsed(&day,day.saved_at+ticks);
        CHECK(!memcmp(&slow.games,&fast.games,sizeof day.games) && !memcmp(&slow.games,&day.games,sizeof day.games));
        if (!i) CHECK(day.games.eaters[KRABS].full == 1 && day.games.eaters[DAVE].full == 3*MINUTE+1);
        if (i == 3) CHECK(games_cans(&day) == 15 && day.games.filling == CAN_TICKS);
        reload();
    }
    CHECK(games_cans(&day) == CAN_LIMIT && !day.games.filling);
}

/* ---- eating --------------------------------------------------------------- */

static void eating(void)
{
    open_store(&small);
    // As many as like, at the same time. Each has their own clock.
    eat(KRABS,CAN_MILK);
    eat(SPONGEBOB,CAN_BREAD);
    eat(DAVE,CAN_FLAKES);
    eat(SQUIDWARD,CAN_MILK);
    games_run(&day,4*MINUTE-1);
    for (int who = KRABS; who <= SQUIDWARD; ++who) if (who != PATRICK) refuse(who,CAN_BREAD);
    reload();
    games_run(&day,1);
    CHECK(games_can_eat(&day,KRABS) && games_can_eat(&day,SPONGEBOB) && games_can_eat(&day,SQUIDWARD) && !games_can_eat(&day,DAVE));
    games_run(&day,3*MINUTE-1);
    CHECK(!games_can_eat(&day,DAVE));
    games_run(&day,1);
    eat(DAVE,CAN_BREAD);

    // Not the judge, not someone who doesn't live here, and nothing that isn't a can.
    static const int nobody[] = {SQUILLIAM,PATRICK,BILL,-1,RESIDENT_COUNT,INT_MAX,INT_MIN};
    for (size_t i = 0; i < sizeof nobody/sizeof *nobody; ++i) {
        CHECK(!games_eater(&day,nobody[i]) && !games_can_eat(&day,nobody[i]) && !games_racing(&day,nobody[i]));
        refuse(nobody[i],CAN_MILK);
    }
    static const int nothing[] = {-1,CAN_COUNT,INT_MAX,INT_MIN};
    for (size_t i = 0; i < sizeof nothing/sizeof *nothing; ++i) refuse(KRABS,nothing[i]);

    // They get exactly what the player picked, or nothing.
    play("Km Km Km Km");
    games_run(&day,4*MINUTE);
    refuse(KRABS,CAN_MILK);
    eat(KRABS,CAN_BREAD);

    // A wallet without room doesn't cost a can.
    const int coins = day.kitchen.coins, xp = day.kitchen.xp;
    day.kitchen.coins = INT_MAX-31;
    refuse(SPONGEBOB,CAN_FLAKES);
    day.kitchen.coins = INT_MAX-32;
    eat(SPONGEBOB,CAN_FLAKES);
    CHECK(day.kitchen.coins == INT_MAX);
    day.kitchen.coins = coins;
    day.kitchen.xp = INT_MAX;
    refuse(SQUIDWARD,CAN_BREAD);
    day.kitchen.xp = xp;

    // Meals and cans have nothing to do with each other. eat() has checked the other direction.
    games_run(&day,HOUR);
    Wish *wish = &day.wishes[DAVE];
    wish->wait = 0;
    ++day.kitchen.stock[wish->food];
    Games before = day.games;
    CHECK(day_hungry(&day,DAVE) && day_deliver(&day,DAVE,wish->served,NULL) && !day_hungry(&day,DAVE));
    CHECK(!memcmp(&before,&day.games,sizeof before) && games_can_eat(&day,DAVE));
    eat(DAVE,CAN_FLAKES);
    CHECK(day_valid(&day));
}

// Whoever is indoors at work or on a trip eats later. Whoever works outside can come over.
static void away(void)
{
    open_store(&full);
    int inside = 0, outside = 0;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        FirstDay d = day;
        bool eligible = day_present(&d,who) && who != SQUILLIAM;
        CHECK(games_eater(&d,who) == eligible && games_can_eat(&d,who) == eligible);
        if (!eligible || !day_work_start(&d,who)) continue;
        day_work_enter(&d,who);
        CHECK(games_eater(&d,who) && games_can_eat(&d,who) == !day_away(&d,who));
        CHECK(games_eat(&d,who,CAN_MILK,OPENED,NULL) == !day_away(&d,who) && day_valid(&d));
        *(day_away(&d,who) ? &inside : &outside) += 1;
    }
    CHECK(inside && outside);
    // At Goo Lagoon
    day.wishes[BILL].wait = 0;
    CHECK(day_lagoon_visit(&day,BILL) && !games_can_eat(&day,BILL));
    refuse(BILL,CAN_MILK);
    // On the way home to pay the rent, then at home, then outside again
    static const int visits[] = {-1,0,20};
    for (int i = 0; i < 3; ++i) {
        FirstDay d = day;
        d.rent = 0;
        d.visits[SPONGEBOB] = visits[i];
        CHECK(day_valid(&d) && games_can_eat(&d,SPONGEBOB) == (visits[i] <= 0));
        CHECK(games_eat(&d,SPONGEBOB,CAN_MILK,OPENED,NULL) == (visits[i] <= 0));
    }
}

/* ---- the ranking ---------------------------------------------------------- */

// June 20 in the smallest town: all four are still in, and three go on. play() checks every step
// the slow way, too.
static void one_rule(void)
{
    static const struct { const char *cans, *order; GamesLine line; int gaps[4]; } cases[] = {
        // Today counts first, however much somebody had before.
        {"Kf Kf Kf Sm | | Sm Dm Qm", "SDQK", LINE_TODAY, {5,5,5,5}},
        // A tie: whoever has more in all.
        {"Kf Sb Dm | | Kb Sb Db Qb", "KSDQ", LINE_TOTAL, {0,0,0,1}},
        // A tie there, too: whoever got there first.
        {"| | Qb Db Sb Kb", "QDSK", LINE_FIRST, {0,0,0,1}},
        // Nobody has eaten today. The doorknobs from before decide.
        {"Dm Kb Sf | |", "SKDQ", LINE_TOTAL, {0,0,0,1}},
        // Two who never had a can. The first one will do.
        {"Sm | |", "SKDQ", LINE_CAST, {0,0,0,1}},
        // Mr. Krabs has more in all, so a tie is enough for him.
        {"Kf Kf Sm Dm Qm | | Sf Df Qf Km", "SDQK", LINE_TODAY, {5,5,5,5}},
        // Here he has less, so he needs one more than a tie.
        {"Sf Df Qf | | Sf Df Qf Km", "SDQK", LINE_TODAY, {5,5,5,6}},
        // Here he'd have the same, but Squidward would have been there first.
        {"Km Qm | | Sf Df Qb Km", "SDQK", LINE_TODAY, {5,5,2,3}}
    };
    for (size_t i = 0; i < sizeof cases/sizeof *cases; ++i) {
        open_store(&small);
        play(cases[i].cans);
        GamesPlace list[RESIDENT_COUNT];
        CHECK(day.games.round == 2 && games_ranking(&day,list) == 4 && games_line(&day) == cases[i].line);
        expect(cases[i].order,false);
        for (int n = 0; n < 4; ++n) CHECK(list[n].gap == cases[i].gaps[n] && list[n].ahead == (n < 3));
        reload();
        expect(cases[i].order,false);
        play("|");
        expect(cases[i].order,true); // It ends the way it stood.
        for (int n = 0; n < 4; ++n) CHECK(games_racing(&day,list[n].who) == (n < 3));
    }
}

/* ---- the four days -------------------------------------------------------- */

static int racing(void)
{
    int count = 0;
    for (int who = 0; who < RESIDENT_COUNT; ++who) count += games_racing(&day,who);
    return count;
}

static void four_days(void)
{
    static const char *const names[GAMES_DAYS] = {"Jelly Juggling","Suckerpunch Boxing","High Brow Diving","Cephalopod Sailing"};
    for (int i = 0; i < GAMES_DAYS; ++i) CHECK(!strcmp(games_names[i],names[i]) && games_places(i+1) == 4-i);
    CHECK(!games_places(0) && !games_places(GAMES_OVER) && !games_places(-1) && !games_places(INT_MAX));

    // Until June 19 it's one long list without a line.
    open_store(&full);
    const int everyone = day_population(&day)-1;
    GamesPlace list[RESIDENT_COUNT];
    int who[RESIDENT_COUNT];
    play("Sf Qb");
    expect("SQKDPYJH",false);
    CHECK(games_ranking(&day,list) == everyone && !racing() && !games_news(&day));
    CHECK(games_line(&day) == LINE_NONE && !games_results(&day,who) && games_winner(&day) == -1);
    CHECK(!turn(&day,0) && !turn(&day,-1));

    // June 19. Everybody is in and starts at zero. A round begins only once.
    CHECK(turn(&day,1) && racing() == everyone && games_news(&day) && !games_results(&day,who));
    FirstDay before = day;
    CHECK(!turn(&day,1) && !turn(&day,0) && !memcmp(&before,&day,sizeof day));
    seen();
    CHECK(!games_news(&day));
    play("Sm Pf Yb Dm Hm Lm");
    expect("PYSDHLQK",false); // SpongeBob had some before. Dave was faster than Harry and Larry.
    CHECK(games_line(&day) == LINE_FIRST && games_winner(&day) == -1);
    reload();

    // June 20
    play("|");
    expect("PYSDHLQK",true);
    CHECK(games_news(&day) && games_results(&day,who) == everyone && racing() == 4);
    static const int evening[] = {10,7,5,5,5,5,0};
    for (int i = 0; i < 7; ++i) CHECK(day.games.eaters[who[i]].before == evening[i] && !day.games.eaters[who[i]].today);
    games_run(&day,10*MINUTE);
    CHECK(!games_racing(&day,HARRY) && games_can_eat(&day,HARRY));
    seen();
    play("Hf Db Df Sb"); // Harry is out. He still eats for the town.
    CHECK(day.games.eaters[HARRY].total == 15 && !day.games.eaters[HARRY].today && games_ranking(&day,list) == 4);
    expect("DSPY",false);
    CHECK(games_line(&day) == LINE_TOTAL);
    reload();

    // June 21, and nobody comes. Dave and SpongeBob have 22 each, Patrick has 10.
    play("|");
    expect("DSPY",true);
    CHECK(racing() == 3 && games_results(&day,who) == 4 && !day.games.eaters[HARRY].place);
    CHECK(day.games.eaters[DAVE].total == 22 && day.games.eaters[SPONGEBOB].total == 22);
    expect("DSP",false);
    reload();

    // June 22
    play("|");
    expect("DSP",true);
    CHECK(racing() == 2 && games_winner(&day) == -1);
    play("Sm");
    expect("SD",false);
    reload();

    // June 23. The list shows how far everybody got.
    play("|");
    expect("SD",true);
    CHECK(!racing() && games_winner(&day) == SPONGEBOB && games_ranking(&day,list) == everyone);
    expect("SDPYHQLK",false);
    CHECK(games_line(&day) == LINE_NONE && !turn(&day,GAMES_OVER+1) && !turn(&day,INT_MAX));
    play("Df Df Df Hf"); // Too late for the title, but not for the town.
    expect("SDPYHQLK",false);
    CHECK(games_winner(&day) == SPONGEBOB && !day.games.eaters[DAVE].today);
    CHECK(day.games.torch == 1);
    reload();
}

// In the smallest town the first day is only a warm-up.
static void town_of_four(void)
{
    open_store(&small);
    play("Km | Qf Sb Db");
    GamesPlace list[RESIDENT_COUNT];
    CHECK(games_ranking(&day,list) == 4 && games_line(&day) == LINE_NONE);
    for (int i = 0; i < 4; ++i) CHECK(list[i].ahead && !list[i].gap);
    play("|");
    expect("QSDK",true);
    CHECK(racing() == 4 && games_line(&day) == LINE_TOTAL);
    reload();
}

/* ---- days without a visit, late starts, newcomers ------------------------- */

static void quiet_days(void)
{
    // Away from May to July: the doorknobs from before decide all four days.
    open_store(&full);
    play("Sf Qb Dm Qm Pm Yf Sm");
    FirstDay visited = day;
    CHECK(turn(&day,GAMES_OVER) && games_winner(&day) == SPONGEBOB);
    expect("SQ",true);
    expect("SQYDPK",false);
    reload();
    // Looking in every day without giving out a can makes no difference.
    for (int round = 1; round <= GAMES_OVER; ++round) CHECK(turn(&visited,round));
    CHECK(!memcmp(&visited,&day,sizeof day));

    // Nobody ever had a can, so there's nothing to win.
    open_store(&full);
    for (int round = 1; round <= GAMES_OVER; ++round) {
        CHECK(turn(&day,round) && games_winner(&day) == -1 && racing() == (round < GAMES_OVER ? day_population(&day)-1 : 0));
        for (int who = 0; who < RESIDENT_COUNT; ++who) CHECK(!day.games.eaters[who].place && !day.games.eaters[who].rounds);
        reload();
    }
    play("Sf"); // On June 23 it's only for the town.
    CHECK(games_winner(&day) == -1);
    reload();

    // The first can on any of the four days: everybody takes part from there on.
    for (int first = 1; first < GAMES_OVER; ++first) {
        open_store(&full);
        CHECK(turn(&day,first) && racing() == day_population(&day)-1);
        play("Yb Db Pf");
        expect("PYDK",false);
        reload();
        for (int round = first; round < GAMES_OVER; ++round) {
            play("|");
            CHECK(racing() == games_places(round+1)+(round+1 < GAMES_OVER));
            reload();
        }
        CHECK(games_winner(&day) == PATRICK && day.games.first == first);
    }
}

static void newcomers(void)
{
    // Patrick arrives on the first day and is in. Bill comes a day later and only eats.
    open_store(&small);
    play("Sm | Kb");
    move_in(PATRICK);
    CHECK(games_racing(&day,PATRICK) && racing() == 5);
    play("Pf");
    expect("PKSD",false);
    CHECK(games_line(&day) == LINE_CAST); // Dave and Squidward
    play("|");
    expect("PKSDQ",true);
    move_in(BILL);
    CHECK(!games_racing(&day,BILL) && games_can_eat(&day,BILL) && racing() == 4);
    games_run(&day,HOUR);
    eat(BILL,CAN_FLAKES);
    CHECK(!day.games.eaters[BILL].today && day.games.eaters[BILL].total == 10);
    check_ranking();
    reload();
    play("| | |");
    CHECK(games_winner(&day) == PATRICK && !day.games.eaters[BILL].rounds);
    reload();
    // As long as nobody has eaten, nobody has missed anything.
    open_store(&small);
    CHECK(turn(&day,3));
    move_in(BILL);
    CHECK(games_racing(&day,BILL) && turn(&day,4));
    move_in(PATRICK);
    CHECK(games_racing(&day,PATRICK) && racing() == 6);
    play("Pm |");
    CHECK(games_winner(&day) == PATRICK);
    reload();
}

static void calendar(void)
{
    int round = 0, days[GAMES_OVER+1] = {0};
    for (int date = OPENED; date <= 20270731; date = daily_next_date(date)) {
        int next = games_round(OPENED,date);
        CHECK(next == round || next == round+1);
        ++days[round = next];
    }
    CHECK(days[0] == 27 && days[1] == 1 && days[2] == 1 && days[3] == 1 && days[4] == 1 && round == GAMES_OVER);
    CHECK(games_round(OPENED,20270618) == 0 && games_round(OPENED,20270619) == 1 && games_round(OPENED,20270622) == 4);
    CHECK(games_round(OPENED,20270623) == GAMES_OVER && games_round(OPENED,20280101) == GAMES_OVER);
    CHECK(games_round(OPENED,20270101) == 0 && games_round(OPENED,20260621) == 0); // The clock was set back.
    CHECK(games_round(20280523,20280619) == 1 && games_round(20280523,20270622) == 0);

    // Set back and forth, no day comes twice.
    open_store(&full);
    play("Sf Pm");
    static const int dates[] = {20270620,20270519,20270619,20270620,20260620,20270618};
    turn(&day,games_round(OPENED,dates[0]));
    play("Pf");
    FirstDay before = day;
    for (int i = 1; i < 6; ++i) CHECK(!turn(&day,games_round(OPENED,dates[i])) && !memcmp(&before,&day,sizeof day));
}

/* ---- any town, next to a second set of books ------------------------------ */

static unsigned seed = 309;
static int pick(int n)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (int)(seed % (unsigned)n);
}

// The same month as the plan tells it: by the clock on the wall, and with whole lists.
static struct {
    struct { int total, today, last; int64_t hungry; } page[RESIDENT_COUNT];
    int64_t now, due;                          // When the next can is done. Zero with full shelves.
    int cans[CAN_COUNT], made, eaten;
    bool begun;                                // Somebody has had a can by the evening of a competition.
    int in[RESIDENT_COUNT], count;             // Who competes from then on
    int placed[RESIDENT_COUNT], knobs[RESIDENT_COUNT], places; // The last evening
} books;

static int shelf(void) { return books.cans[0]+books.cans[1]+books.cans[2]; }

static void wait(int ticks)
{
    bool filling = books.due != 0;
    books.now += ticks;
    while (books.due && books.due <= books.now) {
        ++books.cans[books.made++ % CAN_COUNT];
        books.due = shelf() < CAN_LIMIT ? books.due+70*MINUTE : 0;
    }
    CHECK(games_run(&day,ticks) == (filling && !books.due));
}

static void serve(int who, int can)
{
    if (!day_present(&day,who) || who == SQUILLIAM || books.page[who].hungry > books.now || !books.cans[can]) {
        refuse(who,can);
        return;
    }
    static const int knobs[] = {5,7,10}, minutes[] = {4,4,7};
    if (shelf() == CAN_LIMIT) books.due = books.now+70*MINUTE;
    --books.cans[can];
    books.page[who].total += knobs[can];
    books.page[who].today += knobs[can];
    books.page[who].last = ++books.eaten;
    books.page[who].hungry = books.now+minutes[can]*MINUTE;
    eat(who,can);
}

static int by_books(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    if (books.page[x].today != books.page[y].today) return books.page[y].today-books.page[x].today;
    if (books.page[x].total != books.page[y].total) return books.page[y].total-books.page[x].total;
    return books.page[x].last != books.page[y].last ? books.page[x].last-books.page[y].last : x-y;
}

static void evening(int round)
{
    if (round && books.eaten) {
        for (int who = 0; !books.begun && who < RESIDENT_COUNT; ++who)
            if (day_present(&day,who) && who != SQUILLIAM) books.in[books.count++] = who;
        books.begun = true;
        qsort(books.in,(size_t)books.count,sizeof *books.in,by_books);
        books.places = books.count;
        for (int i = 0; i < books.count; ++i) {
            books.placed[i] = books.in[i];
            books.knobs[i] = books.page[books.in[i]].today;
        }
        if (books.count > 5-round) books.count = 5-round;
    }
    for (int who = 0; who < RESIDENT_COUNT; ++who) books.page[who].today = 0;
}

static void same_books(void)
{
    const Games *g = &day.games;
    CHECK(!memcmp(g->cans,books.cans,sizeof g->cans) && g->eaten == books.eaten);
    CHECK(g->filling == (books.due ? books.due-books.now : 0));
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        const Eater *e = &g->eaters[who];
        bool in = !books.begun && games_eater(&day,who);
        for (int i = 0; books.begun && i < books.count; ++i) in |= books.in[i] == who;
        in = in && g->round && g->round < GAMES_OVER;
        CHECK(games_racing(&day,who) == in && e->today == (in ? books.page[who].today : 0));
        CHECK(e->total == books.page[who].total && e->last == books.page[who].last);
        CHECK(e->full == (books.page[who].hungry > books.now ? books.page[who].hungry-books.now : 0));
    }
    int who[RESIDENT_COUNT];
    CHECK(games_results(&day,who) == books.places);
    for (int i = 0; i < books.places; ++i) CHECK(who[i] == books.placed[i] && g->eaters[who[i]].before == books.knobs[i]);
    CHECK(games_winner(&day) == (g->round == GAMES_OVER && books.begun ? books.in[0] : -1));
    check_ranking();
}

static void moments(int count)
{
    while (count--) {
        int who = pick(2) ? pick(RESIDENT_COUNT) : pick(SQUIDWARD+1);
        switch (pick(12)) {
        case 0: wait(1+pick(3*HOUR)); break;
        case 1: case 2: wait(1+pick(8*MINUTE)); break;
        case 3: reload(); break;
        case 4:
            who = pick(2) ? PATRICK : BILL;
            if (!pick(3) && !day_present(&day,who)) move_in(who);
            break;
        default: serve(who,pick(CAN_COUNT));
        }
        same_books();
    }
}

static void any_town(void)
{
    int winners = 0, lines[LINE_CAST+1] = {0};
    for (int n = 0; n < 500; ++n) {
        open_store(pick(3) ? &small : &full);
        memset(&books,0,sizeof books);
        while (books.made < CAN_LIMIT) ++books.cans[books.made++ % CAN_COUNT];
        const int busy = 1+pick(25);
        if (pick(4)) moments(pick(3*busy)); // Else nobody comes before the first day.
        while (day.games.round < GAMES_OVER) {
            int round = day.games.round, next = pick(4) ? round+1 : round+1+pick(GAMES_OVER-round);
            for (int i = round; i < next; ++i) evening(i);
            CHECK(turn(&day,next) && day.games.round == next);
            CHECK(games_news(&day) == (next < GAMES_OVER || books.begun));
            same_books();
            reload();
            if (pick(3) && games_news(&day)) seen();
            if (pick(3)) moments(pick(busy));
            ++lines[games_line(&day)];
        }
        winners += games_winner(&day) >= 0;
    }
    // Every reason has to come up, or this test isn't worth much.
    for (int i = 0; i <= LINE_CAST; ++i) CHECK(lines[i] > 10);
    CHECK(winners > 250 && winners < 500);
}

/* ---- the save ------------------------------------------------------------- */

enum { SHELF_FIELDS = 10, ROW_FIELDS = 9,
       FILLING = CAN_COUNT, NEXT, ROUND, FIRST, SHOWN, EATEN, TORCH,       // After the three kinds
       TOTAL = 0, TODAY, BEFORE, PLACE, LAST, FULL, ROUNDS, PRIOR_TOTAL, PRIOR_LAST };
static uint8_t data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES+4096];
static size_t size, part; // The whole save, and where the fields of GAME begin in it

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static uint32_t get32(const uint8_t *p)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8*i);
    return v;
}

static void sign(uint8_t *file, size_t bytes)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < bytes-4; ++i) hash = (hash ^ file[i])*16777619u;
    put32(file+bytes-4,hash);
}

static int field(int n) { return (int)(int32_t)get32(data+part+4*(size_t)n); }
static int row(int who, int n) { return SHELF_FIELDS+ROW_FIELDS*who+n; }
static int fields(void) { return (int)get32(data+part-4)/4; }

static void encode(void)
{
    size = day_encode(&day,data);
    part = 0;
    for (size_t i = 0; i+8 < size; ++i) if (!memcmp(data+i,"GAME",4)) part = i+8;
    CHECK(size && part && !memcmp(data,"BBF1",4) && part+4*(size_t)fields()+4 == size);
}

static void unreadable(size_t bytes)
{
    FirstDay keep = {.name="keep"};
    sign(bad,bytes);
    CHECK(!day_decode(&keep,bad,bytes) && !strcmp(keep.name,"keep"));
}

static size_t payload(const char *tag)
{
    size_t at = 8+get32(data+4);
    uint32_t count = get32(data+at);
    at += 4;
    for (uint32_t i = 0; i < count; ++i) {
        CHECK(at+8 <= size-4);
        if (!memcmp(data+at,tag,4)) return at+8;
        at += 8+get32(data+at+4);
    }
    return 0;
}

static void corrupt(size_t at, int value)
{
    CHECK(at && at+4 <= size-4 && get32(data+at) != (uint32_t)value);
    memcpy(bad,data,size);
    put32(bad+at,(uint32_t)value);
    unreadable(size);
}

static void prize_codes(void)
{
    static const int did[] = {
        CLIMBING_WALL,KARATE_DOJO,COLISEUM,TETHERBALL,VOLLEYBALL_COURT,
        SPIN_CLASS,HALF_PIPE,DANCE_STUDIO,SWIMMING_POOL,GILDED_TORCH
    };
    open_store(&small);
    CHECK(prize_win(&day,WINTER_PLANT_2) && prize_win(&day,NUTCRACKER_PLANKTON));
    for (int i = 0; i < 10; ++i) {
        CHECK(prize_win(&day,did[i]));
        day.prizes[i+2].facing = i%2;
    }
    encode();
    size_t prizes = payload("PRIZ");
    CHECK(prizes && get32(data+prizes) == 12);
    CHECK(get32(data+prizes+4) == 118 && get32(data+prizes+24) == 131);
    for (int i = 0; i < 10; ++i) {
        size_t at = prizes+44+20*i;
        CHECK(get32(data+at) == 20401u+i);
        corrupt(at,did[i]);
    }
    const int invalid[] = {132,BOTTLE_SHOOTER,FULL_OF_HEALTH,20400,20411,INT_MAX,-1};
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i) corrupt(prizes+4,invalid[i]);
    reload();
    for (int i = 0; i < 10; ++i) {
        Prize p = day.prizes[i+2];
        CHECK(p.kind == did[i] && !p.placed && p.facing == i%2);
    }
}

static void consistency(void)
{
    open_store(&small);
    encode();
    // Drop GAME from a placed shop or SEAS from an otherwise valid store.
    size_t count = 8+get32(data+4), seas = payload("SEAS");
    CHECK(seas == count+12 && get32(data+count) == 2);
    memcpy(bad,data,size);
    put32(bad+count,1);
    unreadable(part-8+4);
    memcpy(bad+count+4,data+part-8,size-part+8);
    unreadable(count+4+size-part+8);

    play("| Df Qb Sm Km |");
    CHECK(games_read(&day));
    encode();
    seas = payload("SEAS");
    corrupt(seas+12,day.season.count+1);
    corrupt(seas+20,GAMES_FINAL);
    corrupt(part+4*SHOWN,2 | (2<<8)); // Cannot read what was acknowledged.
    corrupt(part+4*SHOWN,1<<18);
    corrupt(size-4-12*GAMES_PLACES,DAVE); // Wrong winner in an open report.
    corrupt(size-4-12*GAMES_PLACES+4,9);
    CHECK(turn(&day,3));
    reload();
    encode();
    corrupt(size-4-12*GAMES_PLACES,SQUILLIAM+1);
    corrupt(size-4-12*GAMES_PLACES+12,DAVE+1); // Duplicate.
    corrupt(size-4-12*GAMES_PLACES+8,INT_MAX);
    CHECK(turn(&day,GAMES_OVER));
    encode();
    corrupt(payload("SEAS")+16,0); // A disappearing claim would pay the Torch again.
    corrupt(part+4*TORCH,0);
    corrupt(payload("PRIZ")+4,20401);
    reload();
    CHECK(games_seen(&day,2) && games_news(&day) && games_read(&day)->round == GAMES_OVER);
    reload();

    // Earn more while the last report is still open. Even within the new
    // total, yesterday's reported total must equal today's starting point.
    open_store(&small);
    play("Db | Dm |");
    CHECK(games_read(&day)->rows[0].total == 12);
    play("Df |");
    encode();
    corrupt(size-4-12*GAMES_PLACES+8,11);
    corrupt(size-4-12*GAMES_PLACES+8,13);
    reload();

    // Neither winter nor the Games can supply an unbuilt ride. The paired
    // CARN / GAME round trip uses a real ride source in games_parts_test.
    day.season_kept.rides = 1;
    CHECK(!day_valid(&day) && !day_encode(&day,data));
}

// Another number of fields. New ones are zero.
static void resized(int count)
{
    size_t end = part+4*(size_t)count;
    memset(bad,0,sizeof bad);
    memcpy(bad,data,end < size-4 ? end : size-4);
    put32(bad+part-4,4*(uint32_t)count);
    unreadable(end+4);
}

static void layout(void)
{
    // A town without the Games keeps its bytes.
    static uint8_t plain[DAY_SAVE_BYTES];
    day = small;
    const size_t before = day_encode(&day,plain);
    CHECK(before && memcmp(plain,"BBF",3));
    open_store(&small);
    encode();
    static const int fresh[SHELF_FIELDS] = {6,5,5,0,1,0,0,0,0,0};
    CHECK(fields() == SHELF_FIELDS && get32(data+8+get32(data+4)) == 2); // SEAS, GAME
    for (int i = 0; i < SHELF_FIELDS; ++i) CHECK(field(i) == fresh[i]);
    day = small;
    CHECK(day_encode(&day,data) == before && !memcmp(data,plain,before));

    // Rows go up to the last one who had a can. So more residents need no new layout.
    open_store(&small);
    eat(DAVE,CAN_BREAD);
    encode();
    CHECK(fields() == SHELF_FIELDS+ROW_FIELDS*(DAVE+1) && field(row(DAVE,TOTAL)) == 7 && field(row(DAVE,LAST)) == 1);
    for (int n = 0; n < ROW_FIELDS; ++n) CHECK(!field(row(KRABS,n)) && !field(row(SPONGEBOB,n)));
    reload();

    // One town has one image: no empty row at the end, no broken one, no more than there are residents.
    for (int count = 0; count <= SHELF_FIELDS+ROW_FIELDS*(RESIDENT_COUNT+1); ++count)
        if (count != fields()) resized(count);
    memcpy(bad,data,size); // No part twice
    memcpy(bad+size-4,data+part-8,size-4-(part-8));
    put32(bad+8+get32(bad+4),3);
    unreadable(size+size-4-(part-8));
    memcpy(bad,data,size); // Nor one that says nothing
    memset(bad+part,0,SHELF_FIELDS*4);
    put32(bad+part-4,SHELF_FIELDS*4);
    unreadable(part+SHELF_FIELDS*4+4);

    // Every field in its place
    open_store(&full);
    play("Sf Qb Ym | Sm Pf Yb Dm Hm Lm |");
    seen();
    play("Hf Db Df Pb |");
    encode();
    const Games *g = &day.games;
    const int own[SHELF_FIELDS] = {g->cans[0],g->cans[1],g->cans[2],g->filling,g->next,g->round,g->first,g->shown,g->eaten,g->torch};
    CHECK(g->round == 3 && g->first == 1 && g->shown == 2 && g->filling && games_news(&day));
    for (int i = 0; i < SHELF_FIELDS; ++i) CHECK(field(i) == own[i]);
    for (int who = 0; SHELF_FIELDS+ROW_FIELDS*who < fields(); ++who) {
        const Eater *e = &g->eaters[who];
        const int values[ROW_FIELDS] = {e->total,e->today,e->before,e->place,e->last,e->full,e->rounds,
                                        e->prior_total,e->prior_last};
        for (int n = 0; n < ROW_FIELDS; ++n) CHECK(field(row(who,n)) == values[n]);
    }
}

static void wrong(int n, int value)
{
    memcpy(bad,data,size);
    CHECK(n < fields() && field(n) != value);
    put32(bad+part+4*(size_t)n,(uint32_t)value);
    FirstDay keep = {.name="keep"};
    sign(bad,size);
    if (day_decode(&keep,bad,size)) fprintf(stderr,"field %d took %d\n",n,value);
    CHECK(!strcmp(keep.name,"keep"));
}

// Whatever else a file may claim: it's refused, or it's one consistent town.
static void any_value(void)
{
    static uint8_t again[DAY_SAVE_BYTES];
    static FirstDay kept, back;
    int taken = 0, refused = 0;
    kept = day;
    for (int n = 0; n < fields(); ++n) {
        const int old = field(n);
        const int values[] = {0,1,2,3,4,5,6,7,10,16,17,24,25,-1,old-1,old+1,old+5,2*old,CAN_TICKS,CAN_TICKS+1,INT_MAX,INT_MIN};
        for (size_t i = 0; i < sizeof values/sizeof *values; ++i) {
            if (values[i] == old) continue;
            memcpy(bad,data,size);
            put32(bad+part+4*(size_t)n,(uint32_t)values[i]);
            sign(bad,size);
            if (!day_decode(&back,bad,size)) {
                ++refused;
                continue;
            }
            ++taken;
            CHECK(day_encode(&back,again) == size && !memcmp(again,bad,size));
            day = back;
            check_ranking();
            int who[RESIDENT_COUNT], count = games_results(&day,who);
            for (int p = 0; p < count; ++p) CHECK(games_eater(&day,who[p]) && day.games.eaters[who[p]].place == p+1);
            day = kept;
        }
    }
    CHECK(taken && refused > taken);
}

// Swap two places without changing the scores. The file still has a valid checksum.
static void swapped_places(int a, int b)
{
    int x = row(a,PLACE), y = row(b,PLACE);
    CHECK(field(x) && field(y) && field(x) != field(y));
    memcpy(bad,data,size);
    put32(bad+part+4*(size_t)x,(uint32_t)field(y));
    put32(bad+part+4*(size_t)y,(uint32_t)field(x));
    unreadable(size);
}

static void damaged(void)
{
    // Before the Games, in the smallest town
    open_store(&small);
    play("Sf Kb Qm");
    encode();
    for (size_t i = part-8; i < size; ++i) { // Any broken bit
        memcpy(bad,data,size);
        bad[i] ^= (uint8_t)(1u << (i%8));
        CHECK(!day_decode(&(FirstDay){0},bad,size));
    }
    static const int never[] = {-1,INT_MIN,INT_MAX};
    for (int n = 0; n < fields(); ++n) // No field takes any of these.
        for (int i = 0; i < 3; ++i) wrong(n,never[i]);
    wrong(CAN_MILK,17);                                     // More than fit
    wrong(CAN_MILK,field(CAN_MILK)+4);
    wrong(CAN_MILK,field(CAN_MILK)+3);                      // Full, but still filling one
    wrong(FILLING,0);
    wrong(FILLING,CAN_TICKS+1);
    wrong(NEXT,CAN_COUNT);
    wrong(NEXT,0);                                         // Would break the rotation
    wrong(ROUND,1);                                         // Without a first one
    wrong(FIRST,1);
    wrong(SHOWN,1);
    wrong(EATEN,0);
    wrong(EATEN,2);                                         // Squidward had the third.
    wrong(EATEN,4);                                         // Nobody had the fourth.
    wrong(TORCH,1);
    wrong(TORCH,2);
    wrong(row(SPONGEBOB,TOTAL),0);
    wrong(row(SPONGEBOB,TOTAL),40);                         // More than three cans hold
    wrong(row(SPONGEBOB,TOTAL),7);                          // The wrong can for this stock
    wrong(row(SPONGEBOB,TODAY),5);                          // Before the first day
    wrong(row(SPONGEBOB,BEFORE),5);
    wrong(row(SPONGEBOB,PLACE),1);
    wrong(row(SPONGEBOB,ROUNDS),1);
    wrong(row(SPONGEBOB,PRIOR_TOTAL),5);
    wrong(row(SPONGEBOB,PRIOR_LAST),1);
    wrong(row(SPONGEBOB,LAST),0);
    wrong(row(SPONGEBOB,LAST),2);                           // That was Mr. Krabs.
    wrong(row(SPONGEBOB,FULL),7*MINUTE+1);
    wrong(row(DAVE,FULL),1);                                // He hasn't had any.
    wrong(row(DAVE,TOTAL),5);
    for (int n = 0; n < ROW_FIELDS; ++n) wrong(row(PATRICK,n),1); // Doesn't live here
    any_value();
    day.games.eaters[SQUILLIAM] = (Eater){.total=5,.last=4}; // The judge doesn't eat.
    day.games.eaten = 4;
    CHECK(!games_valid(&day));

    // June 21. Dave, Patrick and SpongeBob are in, Sandy came in fourth.
    open_store(&full);
    play("Sf Qb Ym | Sm Pf Yb Dm Hm Lm | Hf Db Df Pb Sb | Dm");
    expect("DSPY",true);
    CHECK(racing() == 3 && day.games.eaters[SPONGEBOB].before == 7 && day.games.eaters[PATRICK].before == 7);
    encode();
    wrong(ROUND,2);
    wrong(ROUND,4);
    wrong(ROUND,GAMES_OVER+1);
    wrong(FIRST,0);
    wrong(FIRST,2);
    wrong(FIRST,4);
    wrong(SHOWN,4);
    wrong(TORCH,1);                                         // Nobody has won yet.
    wrong(row(HARRY,TODAY),5);                              // He's out.
    wrong(row(HARRY,BEFORE),5);
    wrong(row(HARRY,PLACE),5);
    wrong(row(DAVE,TODAY),field(row(DAVE,TOTAL))+1);
    wrong(row(DAVE,BEFORE),field(row(DAVE,TOTAL))-4);       // With today's that's more than he has.
    wrong(row(DAVE,BEFORE),6);                              // Less than the one behind him
    wrong(row(SANDY,BEFORE),8);                             // More than the one ahead of her
    wrong(row(DAVE,PLACE),0);
    wrong(row(DAVE,PLACE),2);
    wrong(row(SANDY,PLACE),5);
    wrong(row(SANDY,PLACE),0);
    wrong(row(DAVE,ROUNDS),1);
    wrong(row(DAVE,ROUNDS),3);
    wrong(row(SANDY,ROUNDS),2);
    wrong(row(SANDY,ROUNDS),0);
    wrong(row(HARRY,ROUNDS),1);
    wrong(row(DAVE,PRIOR_TOTAL),field(row(DAVE,PRIOR_TOTAL))-1);
    wrong(row(DAVE,PRIOR_LAST),field(row(DAVE,LAST)));
    any_value();

    // Two places swapped. SpongeBob and Patrick had the same that evening, but he had more in all.
    static const int placed[] = {DAVE,SPONGEBOB,PATRICK,SANDY};
    for (int a = 0; a < 4; ++a)
        for (int b = a+1; b < 4; ++b) swapped_places(placed[a],placed[b]);

    // June 23, with a winner and his Torch
    play("| Sm |");
    CHECK(games_winner(&day) == SPONGEBOB);
    CHECK(day.games.torch == 1);
    encode();
    wrong(ROUND,4);
    wrong(FIRST,GAMES_OVER);
    wrong(TORCH,2);
    wrong(row(SPONGEBOB,ROUNDS),3);
    wrong(row(SPONGEBOB,TODAY),5);
    any_value();

    // First to a tie wins, even after both eat again in reverse order. Harry and
    // Larry are out, so their later cans don't appear in today's competition.
    open_store(&full);
    play("| Qm Dm Sm Km Hm Lm | Kb Sb Db Qb Lf Hf");
    reload();
    expect("QDSKHL",true);
    encode();
    swapped_places(DAVE,SPONGEBOB);
    swapped_places(HARRY,LARRY);
    swapped_places(JUDY,SANDY); // Both had zero.

    // A tie in the final, then more cans on the closing day. Even swapping
    // the number of rounds survived cannot change who won.
    open_store(&small);
    play("| | | | Qm Km | Kf Qb");
    CHECK(games_winner(&day) == SQUIDWARD);
    encode();
    memcpy(bad,data,size);
    put32(bad+part+4*row(SQUIDWARD,PLACE),2);
    put32(bad+part+4*row(KRABS,PLACE),1);
    put32(bad+part+4*row(SQUIDWARD,ROUNDS),0);
    put32(bad+part+4*row(KRABS,ROUNDS),1);
    unreadable(size);
}

/* ---- three slots ---------------------------------------------------------- */

static uint32_t file_sum(const char *path)
{
    uint32_t hash = 2166136261u;
    FILE *f = fopen(path,"rb");
    CHECK(f);
    for (int c; (c = fgetc(f)) != EOF;) hash = (hash ^ (uint8_t)c)*16777619u;
    CHECK(!ferror(f) && !fclose(f));
    return hash;
}

static void slots(void)
{
    static const char *const paths[SAVE_COUNT] = {"games-test.town1","games-test.town2","games-test.town3"};
    static const char *const scripts[SAVE_COUNT] = {"Sf Kb","Sf Kb Dm | Qm Pb Yf | Df","Sf | Kb | | Qm | | Dm"};
    static FirstDay kept[SAVE_COUNT], summary;
    City *city = NULL;
    Town town;
    for (int i = 0; i < SAVE_COUNT; ++i) {
        remove(paths[i]);
        open_store(&full);
        play(scripts[i]);
        if (i == 2) CHECK(day.games.torch == 1);
        // A Story slot first, then a City with land beyond the old border
        CHECK(day_save_slot(&day,paths[i],true) && day_load(&summary,paths[i]));
        CHECK(!memcmp(&summary.games,&day.games,sizeof day.games));
        kept[i] = day;
        CityQuote quote;
        CHECK(city_slot_load(&city,paths[i],7+(uint64_t)i) && city_attach(city,&day) && day_town(&day,&town));
        CHECK(city_quote(city,(Cell){-1,1},&quote) && city_purchase(city,quote) && day_town(&day,&town));
        CHECK(!memcmp(&kept[i].games,&day.games,sizeof day.games) && city_sync_story(city,&town));
        CHECK(city_slot_save(city,paths[i]));
        city_free(city);
        city = NULL;
    }
    for (int i = 0; i < SAVE_COUNT; ++i) {
        CHECK(city_slot_summary(&summary,paths[i]) && !memcmp(&summary.games,&kept[i].games,sizeof summary.games));
        CHECK(city_slot_load(&city,paths[i],99) && city_attach(city,&day) && day_town(&day,&town));
        CHECK(!memcmp(&day.games,&kept[i].games,sizeof day.games) && city_validate_layout(city,&town));
        // One more can here changes nothing in the other two.
        uint32_t sums[SAVE_COUNT];
        for (int n = 0; n < SAVE_COUNT; ++n) sums[n] = file_sum(paths[n]);
        games_run(&day,HOUR);
        eat(LARRY,CAN_BREAD);
        CHECK(city_sync_story(city,&town) && city_slot_save(city,paths[i]));
        for (int n = 0; n < SAVE_COUNT; ++n) CHECK((file_sum(paths[n]) == sums[n]) == (n != i));
        city_free(city);
        city = NULL;
        CHECK(city_slot_summary(&summary,paths[i]) && summary.games.eaten == kept[i].games.eaten+1);
    }
    for (int i = 0; i < SAVE_COUNT; ++i) CHECK(!remove(paths[i]));
}

/* ---- the balance ---------------------------------------------------------- */

// The track without the Torch. Its last three prizes belonged to the whole community.
enum { MARKS = 10 };
static const int marks[MARKS] = {50,100,200,300,400,500,1000,1500,2000,3000};

// Someone opens the town in the evening, or in the morning, too. They always have the best can for
// whoever wants one. Which day brings which prize?
static void month(int visits, int minutes, int eaters, int won[MARKS])
{
    open_store(eaters < 5 ? &small : &full);
    memset(won,0,MARKS*sizeof *won);
    int64_t left = 0;
    int number = 1;
    for (int date = OPENED; date <= 20270623; date = daily_next_date(date), ++number) {
        for (int visit = 2-visits; visit < 2; ++visit) {
            int64_t now = ((int64_t)(number-1)*24+(visit ? 19 : 9))*HOUR;
            if (left) games_run(&day,(int)(now-left));
            CHECK(season_date(&day,date) == SEASON_SAME);
            for (int minute = 0; minute < minutes; ++minute) {
                int fed = 0, total = 0;
                for (int who = 0; who < RESIDENT_COUNT && fed < eaters; ++who) {
                    if (!games_eater(&day,who)) continue;
                    ++fed;
                    for (int can = CAN_COUNT-1; can >= 0 && !games_eat(&day,who,can,date,NULL); --can) {}
                }
                for (int who = 0; who < RESIDENT_COUNT; ++who) total += day.games.eaters[who].total;
                CHECK(day.season.count == total);
                for (int i = 0; i < MARKS; ++i) if (!won[i] && total >= marks[i]) won[i] = number;
                games_run(&day,MINUTE);
            }
            left = now+minutes*(int64_t)MINUTE;
            CHECK(day_valid(&day));
        }
    }
    CHECK(number == 33 && day.games.round == GAMES_OVER && games_winner(&day) >= 0);
}

// The table in the plan. Two visits a day bring everything well before the Games, one just in time.
static void balance(void)
{
    static const struct { int visits, minutes, eaters, won[MARKS]; } table[] = {
        {2, 5,9,{1,1,2,2,3,4,7,10,14,20}},
        {2,15,9,{1,1,2,2,3,4,7,10,14,20}},
        {2,60,9,{1,1,2,2,3,4,7,10,14,20}},
        {1,15,9,{1,1,2,3,4,5,9,13,18,26}},
        {1, 5,9,{1,1,2,4,5,6,11,16,21,31}},
        {2,15,4,{1,1,2,2,3,4,7,10,14,20}},
        {1,30,4,{1,1,2,3,4,5,9,13,18,26}},
        {1,15,4,{1,2,3,4,5,6,12,17,23,0}}
    };
    puts("Day of each prize, from 50 to 3,000 doorknobs:");
    for (size_t i = 0; i < sizeof table/sizeof *table; ++i) {
        int won[MARKS];
        month(table[i].visits,table[i].minutes,table[i].eaters,won);
        printf("%d x %2d min, %d eat:",table[i].visits,table[i].minutes,table[i].eaters);
        for (int n = 0; n < MARKS; ++n) printf(" %2d",won[n]);
        puts("");
        for (int n = 0; n < MARKS; ++n) CHECK(won[n] == table[i].won[n]);
    }
}

// These are the nine facilities and the parting gift. The store goes with the event.
static void storage(void)
{
    static const int gifts[] = {
        TETHERBALL, VOLLEYBALL_COURT, SPIN_CLASS, HALF_PIPE, DANCE_STUDIO,
        SWIMMING_POOL, CLIMBING_WALL, KARATE_DOJO, COLISEUM, GILDED_TORCH
    };
    open_store(&small);
    play("Sf | | | | |");
    CHECK(!prize_win(&day,FULL_OF_HEALTH));
    for (size_t i = 0; i < sizeof gifts/sizeof *gifts-1; ++i) CHECK(prize_win(&day,gifts[i]));
    CHECK(season_date(&day,20270624) == SEASON_ENDED);
    reload();
    CHECK(prizes_stored(&day,-1) == 10 && !prizes_stored(&day,FULL_OF_HEALTH));
    for (size_t i = 0; i < sizeof gifts/sizeof *gifts; ++i) CHECK(prizes_stored(&day,gifts[i]) == 1);
}

int main(void)
{
    towns();
    store();
    targets();
    real_time();
    eating();
    away();
    one_rule();
    four_days();
    town_of_four();
    quiet_days();
    newcomers();
    calendar();
    any_town();
    layout();
    prize_codes();
    consistency();
    damaged();
    slots();
    storage();
    balance();
    puts("Games passed.");
    return 0;
}
