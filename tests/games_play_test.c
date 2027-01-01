/* HEX-309: enter via the real calendar, speak on the free map, serve and settle.
 * No display, sound, wall clock or player save. */
#include "dialogue.h"
#include "editor.h"
#include "core/city_clear.h"
#include "core/daily.h"
#include "core/day_codec.h"
#include "core/elapsed.h"
#include "core/games.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#include "games_town.h"

enum { START = 20270523, FIRST = 20270619, FINAL = 20270623, END = 20270624, MINUTE = 60*SIM_HZ };
static Game game;
static FirstDay base;
static FirstDay *const d = &game.day;
static const Object tower = {TOWER_HOME,12,33};

static void reload(void)
{
    static FirstDay back;
    static uint8_t bytes[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    size_t n = day_encode(d,bytes);
    CHECK(n && day_decode(&back,bytes,n));
    CHECK(day_encode(&back,again) == n && !memcmp(bytes,again,n));
    CHECK(!memcmp(&d->games,&back.games,sizeof d->games));
    CHECK(!memcmp(&d->season,&back.season,sizeof d->season));
    CHECK(!memcmp(d->prizes,back.prizes,sizeof d->prizes));
    *d = back;
    CHECK(day_town(d,&game.town));
}

static Object site_facing(int kind, int facing)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object o = {kind,x,y};
            if (day_check_facing(d,&game.town,o,-1,facing) == PLACE_OK) return o;
        }
    CHECK(!"no site");
    return (Object){0};
}

static Object site(int kind) { return site_facing(kind,0); }

static void start(int date)
{
    game_init(&game);
    game.mode = STORY;
    game.local_date = date;
    *d = base;
    CHECK(day_town(d,&game.town));
    season_opened(&game);
    CHECK(!game.winter.snow && !game.winter.visitor && !game.winter.loading);
}

static void listen(int scene, int lines)
{
    CHECK(season_scene(d) == scene && game.panel == NO_PANEL);
    game.message_time = 0;
    season_live(&game,1,false);
    CHECK(game.talk_scene == scene && game.panel == TALK_PANEL);
    for (int i = 0; i < lines; ++i) {
        char words[STORY_WORDS];
        StoryLine line = story_spoken(d,scene,i,words);
        CHECK(line.text && !strstr(line.text,"{0}") && !strstr(line.text,"Full of Health store now"));
        CHECK(day_present(d,line.who));
        if ((scene == TALK_GAMES_WIN || scene == TALK_GAMES_BOTH) && !i)
            CHECK(strstr(line.text,resident_mention(games_winner(d))));
        CHECK(game.panel == TALK_PANEL && game.talk_index == i);
        editor_action(&game,(Action){ACT_TALK_NEXT,0});
    }
    if (season_running(d) && scene != TALK_GAMES_MISSED && !(scene == TALK_GAMES_CANS && d->games.round == 1)) {
        CHECK(game.panel == SEASON_PANEL && !game.season_menu);
        editor_action(&game,(Action){ACT_CLOSE,0});
    }
    CHECK(game.panel == NO_PANEL && !story_line(scene,lines));
    reload();
}

static void place(void)
{
    CHECK(!season_can_place(d) && !games_can_eat(d,KRABS));
    listen(TALK_GAMES_STORE,8);
    CHECK(season_can_place(d));
    int coins = d->kitchen.coins;
    CHECK(day_facings(d,FULL_OF_HEALTH) == 1 && day_facings(NULL,FULL_OF_HEALTH) == 2);
    CHECK(!season_place_facing(d,&game.town,site(FULL_OF_HEALTH),1));
    CHECK(season_place(d,&game.town,site(FULL_OF_HEALTH)));
    CHECK(d->kitchen.coins == coins && games_cans(d) == 16 && !season_can_place(d));
    CHECK(!games_eat(d,DAVE,CAN_MILK,game.local_date,NULL));
    reload();
    listen(TALK_GAMES_CANS,11);
    if (game.local_date == FIRST) listen(TALK_GAMES_OPEN,9);
    CHECK(season_scene(d) == -1 && games_can_eat(d,DAVE));
}

static void no_sale(int date)
{
    static FirstDay before;
    before = *d;
    SeasonPay paid = {.count=-1};
    CHECK(!games_eat(d,KRABS,CAN_BREAD,date,&paid) && paid.count == -1);
    CHECK(!memcmp(d,&before,sizeof before));
}

static void entry(void)
{
    start(START-1);
    CHECK(!d->season.id);
    for (int date = START; date <= END; date = daily_next_date(date)) {
        start(date);
        if (date == END) {
            CHECK(!d->season.id && !season_running(d));
            continue;
        }
        CHECK(d->season.id == SEASON_GAMES && d->season.opened == START);
        int round = date < FIRST ? 0 : date-FIRST+1;
        CHECK(d->games.first == round && d->games.round == round);
        CHECK(season_days_left(d,date) == (date < 20270601 ? 32-(date-START) : END-date));
        reload();
        if (date == FINAL) {
            listen(TALK_GAMES_MISSED,1);
            CHECK(!season_can_place(d) && !games_cans(d) && games_winner(d) < 0);
            no_sale(date);
        } else {
            place();
            no_sale(START-1);
            no_sale(20270532);
            no_sale(round ? date-1 : FIRST);
            no_sale(END);
            CHECK(games_eat(d,DAVE,CAN_FLAKES,date,NULL) && games_eat(d,SQUIDWARD,CAN_MILK,date,NULL));
            CHECK(d->season.count == 15 && d->games.eaten == 2 && games_cans(d) == 14);
            CHECK(d->games.eaters[DAVE].today == (round ? 10 : 0));
            reload();
            CHECK(season_date(d,FINAL) == SEASON_SAME && games_winner(d) == DAVE);
            CHECK(prizes_stored(d,GILDED_TORCH) == 1 && !season_claim(d,GAMES_TORCH));
            game.local_date = FINAL;
            reload();
            listen(TALK_GAMES_WIN,3);
        }
        CHECK(season_date(d,END) == SEASON_ENDED);
        game.local_date = END;
        reload();
        if (date < FINAL) listen(TALK_GAMES_END,5);
        CHECK(season_scene(d) < 0 && !d->season.placed && !games_cans(d));
        CHECK(!d->games.filling && !d->games.eaters[DAVE].full && prize_count(d,-1) == (date < FINAL));
        CHECK(season_date(d,START) == SEASON_SAME && season_date(d,FINAL) == SEASON_SAME);
        CHECK(d->season.over && prize_count(d,-1) == (date < FINAL));
    }

    // Arriving in the last competition is enough. An unfinished tower isn't.
    start(FIRST);
    before_tower(d);
    CHECK(day_town(d,&game.town) && day_begin_build(d,&game.town,tower,0));
    CHECK(!day_build_step(d,build_ticks(SQUILLIAM_LOT)-1));
    game.local_date = FINAL-1;
    CHECK(season_date(d,game.local_date) == SEASON_SAME && !d->season.id);
    reload();
    CHECK(day_build_step(d,1) && season_date(d,game.local_date) == SEASON_STARTED);
    place();
    CHECK(games_eat(d,SQUIDWARD,CAN_BREAD,game.local_date,NULL));
    CHECK(season_date(d,END) == SEASON_ENDED && games_winner(d) == SQUIDWARD);
    game.local_date = END;
    reload();
    listen(TALK_GAMES_BOTH,8);
    CHECK(prize_count(d,GILDED_TORCH) == 1 && season_scene(d) < 0);
}

static void midnight(void)
{
    start(FIRST-1);
    place();
    CHECK(day_build(d,&game.town,site(ROCK_HOME)));
    CHECK(games_eat(d,KRABS,CAN_MILK,FIRST-1,NULL));
    game.panel = PRODUCTION_PANEL;
    game.local_date = FIRST;
    game.dirty = false;
    season_round(&game);
    CHECK(game.panel == PRODUCTION_PANEL && game.dirty && d->games.round == 1);
    game.panel = NO_PANEL;
    listen(TALK_GAMES_OPEN,9);
    CHECK(games_eat(d,DAVE,CAN_FLAKES,FIRST,NULL));
    CHECK(games_eat(d,SQUIDWARD,CAN_FLAKES,FIRST,NULL));
    CHECK(games_eat(d,PATRICK,CAN_BREAD,FIRST,NULL));
    CHECK(games_eat(d,SPONGEBOB,CAN_MILK,FIRST,NULL));
    no_sale(FIRST+1);
    game.local_date = FIRST+1;
    game.panel = BUILD_PANEL;
    season_live(&game,1,false);
    CHECK(game.panel == BUILD_PANEL && !games_racing(d,KRABS));
    CHECK(games_read(d) && d->games.reading.round == 2);
    GamesReport first = d->games.reading;
    CHECK(first.rows[0].resident == DAVE+1 && first.rows[0].score == 10 && first.rows[0].total == 10);
    CHECK(first.rows[4].resident == KRABS+1 && !first.rows[4].score && first.rows[4].total == 5);
    day_advance(d,7*MINUTE,true);
    CHECK(games_eat(d,SQUIDWARD,CAN_BREAD,FIRST+1,NULL) && games_eat(d,KRABS,CAN_BREAD,FIRST+1,NULL));
    reload();
    CHECK(d->games.eaters[SQUIDWARD].today == 7 && d->games.eaters[SQUIDWARD].total == 17);
    CHECK(d->games.eaters[SQUIDWARD].prior_total == 10 && d->games.eaters[SQUIDWARD].place == 2);
    CHECK(!d->games.eaters[KRABS].today && d->games.eaters[KRABS].total == 12 && d->season.count == 51);
    CHECK(!memcmp(&first,games_read(d),sizeof first));
    game.local_date = FIRST+2;
    game.dirty = false;
    season_round(&game);
    CHECK(game.dirty && d->games.round == 3 && !games_seen(d,3));
    reload();
    CHECK(!memcmp(&first,games_read(d),sizeof first));
    CHECK(games_seen(d,2) && !games_seen(d,2) && games_news(d));
    reload();
    const GamesReport *second = games_read(d);
    CHECK(second && second->round == 3 && second->rows[0].resident == SQUIDWARD+1 &&
          second->rows[0].score == 7 && second->rows[0].total == 17);
    CHECK(games_seen(d,3) && !games_news(d) && !games_read(d));
    game.local_date = FIRST;
    season_live(&game,1,false);
    no_sale(FIRST);
    CHECK(d->games.round == 3 && !games_news(d));
    // No visits until next winter. Hold the farewell through the reload.
    game.local_date = 20271201;
    season_live(&game,1,false);
    CHECK(d->season.closed && d->season.placed && !games_can_eat(d,SPONGEBOB));
    reload();
    game.panel = NO_PANEL;
    season_opened(&game);
    CHECK(d->season.over && prize_count(d,GILDED_TORCH) == 1 && prize_count(d,TETHERBALL) == 1);
    reload();
    season_opened(&game);
    CHECK(d->season.id == SEASON_GAMES && games_winner(d) == SQUIDWARD);
    listen(TALK_GAMES_BOTH,8);
    season_live(&game,1,false);
    CHECK(d->season.id == SEASON_WINTER && !memcmp(&d->games,&(Games){0},sizeof d->games));
    reload();
    CHECK(prize_count(d,GILDED_TORCH) == 1 && prize_count(d,TETHERBALL) == 1);
}

static void interruptions(void)
{
    start(FINAL-1);
    listen(TALK_GAMES_STORE,8);
    story_place_season(&game);
    CHECK(game.tool == PLACE && game.season_prop);
    game.local_date = FINAL;
    game.pressed = true;
    season_round(&game);
    CHECK(editor_expire_season_preview(&game) && !game.pressed && game.tool == BROWSE);
    CHECK(!season_can_place(d) && !games_news(d) && !games_read(d));
    listen(TALK_GAMES_MISSED,1);

    for (int meals = 0; meals <= 1; ++meals) {
        start(FINAL-1);
        place();
        if (meals) CHECK(games_eat(d,DAVE,CAN_MILK,FINAL-1,NULL));
        game.local_date = FINAL;
        season_round(&game);
        game.message_time = 0;
        season_live(&game,1,false);
        CHECK(game.panel == TALK_PANEL && game.talk_scene == (meals ? TALK_GAMES_WIN : TALK_GAMES_MISSED));
        game.local_date = END;
        season_live(&game,1,false);
        CHECK(d->season.closed && game.panel == TALK_PANEL && d->season.placed);
        editor_action(&game,(Action){ACT_TALK_SKIP,0});
        CHECK(d->games.announced && game.panel == NO_PANEL);
        reload();
        season_opened(&game);
        CHECK(d->season.over && !games_cans(d) && prize_count(d,GILDED_TORCH) == meals);
        if (meals) listen(TALK_GAMES_END,5);
        CHECK(season_scene(d) < 0);
    }
}

static int64_t midnight_ticks(int june)
{
    struct tm next = {.tm_year=127,.tm_mon=5,.tm_mday=june,.tm_isdst=-1};
    time_t time = mktime(&next);
    CHECK(time > 0);
    return (int64_t)time*SIM_HZ;
}

// Patrick beats Squidward in a zero-point tie, but only if his home
// actually opened before the cutoff. The order must survive a long absence.
static void arrivals(void)
{
    int64_t at = midnight_ticks(20);
    for (int fast = 0; fast <= 1; ++fast) {
        int rate = fast ? 20 : 1;
        for (int diff = -1; diff <= 1; ++diff) {
            start(FIRST);
            place();
            CHECK(games_eat(d,DAVE,CAN_MILK,FIRST,NULL));
            CHECK(day_begin_build(d,&game.town,site(ROCK_HOME),0));
            CHECK(!day_present(d,PATRICK));
            int duration = (build_ticks(PATRICK_LOT)+rate-1)/rate;
            d->saved_fast = fast;
            day_checkpoint(d,at-duration+diff);
            reload();
            static FirstDay start_day;
            start_day = *d;
            CHECK(day_elapsed(d,at+1) == (UINT64_C(1)<<PATRICK_LOT));
            game.local_date = FIRST+1;
            season_round(&game);
            reload();
            CHECK(day_present(d,PATRICK) && games_racing(d,PATRICK) == (diff < 0));
            CHECK(games_racing(d,SQUIDWARD) == (diff >= 0));
            CHECK(d->games.eaters[PATRICK].place == (diff < 0 ? 4 : 0));
            Games away = d->games;
            // Same boundary live. The loop settles the date before input
            // and before the construction step on the midnight frame.
            *d = start_day;
            CHECK(day_town(d,&game.town));
            game.local_date = FIRST;
            game.panel = BUILD_PANEL;
            int before = duration-diff-1;
            day_advance(d,before,fast);
            story_build_step(&game,before*rate);
            CHECK(day_present(d,PATRICK) == (diff < 0));
            game.local_date = FIRST+1;
            season_round(&game);
            for (int tick = 0; tick < 2; ++tick) {
                season_live(&game,1,false);
                day_advance(d,1,fast);
                story_build_step(&game,rate);
            }
            CHECK(day_present(d,PATRICK) && !memcmp(&away,&d->games,sizeof away));
            reload();
            CHECK(games_eat(d,PATRICK,CAN_BREAD,FIRST+1,NULL));
            CHECK(d->games.eaters[PATRICK].today == (diff < 0 ? 7 : 0));
            reload();
        }
    }
}

// A can served on the last tick of Jelly Juggling belongs to that
// competition. The next serving at midnight belongs to Boxing.
static void last_tick(void)
{
    int64_t at = midnight_ticks(20);
    for (int fast = 0; fast <= 1; ++fast) {
        start(FIRST);
        place();
        d->saved_fast = fast;
        day_checkpoint(d,at-1);
        CHECK(games_eat(d,DAVE,CAN_FLAKES,FIRST,NULL));
        CHECK(games_eat(d,SQUIDWARD,CAN_FLAKES,FIRST,NULL));
        reload();
        static FirstDay away;
        away = *d;
        day_elapsed(&away,at);
        game.panel = BUILD_PANEL;
        game.local_date = FIRST+1;
        season_round(&game);
        no_sale(FIRST);
        CHECK(games_eat(d,SPONGEBOB,CAN_BREAD,FIRST+1,NULL));
        day_advance(d,1,fast);
        CHECK(games_eat(&away,SPONGEBOB,CAN_BREAD,FIRST+1,NULL));
        CHECK(d->games.eaters[SPONGEBOB].full == 4*MINUTE-1);
        CHECK(away.games.eaters[SPONGEBOB].full == 4*MINUTE);
        CHECK(away.games.filling == CAN_TICKS-1 && away.games.eaters[DAVE].full == 7*MINUTE-1);
        CHECK(away.games.eaters[SPONGEBOB].today == 7 && away.season.count == 27);
        CHECK(away.games.eaters[DAVE].place == 1 && away.games.eaters[SQUIDWARD].place == 2);
        reload();
        CHECK(d->games.eaters[DAVE].place == 1 && d->games.eaters[SQUIDWARD].place == 2);
        CHECK(d->games.eaters[SPONGEBOB].today == 7 && d->season.count == 27);
        CHECK(d->games.filling == CAN_TICKS-1 && d->games.eaters[DAVE].full == 7*MINUTE-1);
        CHECK(games_read(d)->rows[0].resident == DAVE+1);
        reload();
    }
}

static void clocks(void)
{
    for (int fast = 0; fast <= 1; ++fast) {
        start(FIRST-1);
        place();
        for (int date = FIRST; date <= END; ++date) {
            int64_t at = midnight_ticks(date%100);
            d->saved_fast = fast;
            day_checkpoint(d,at-2*MINUTE);
            CHECK(games_eat(d,DAVE,CAN_FLAKES,date-1,NULL));
            CHECK(games_eat(d,SQUIDWARD,CAN_MILK,date-1,NULL));
            reload();
            // Same two minutes in single steps, grouped and split live/away.
            static FirstDay one, group;
            one = group = *d;
            for (int i = 0; i < 2*MINUTE; ++i) day_advance(&one,1,fast);
            day_advance(&group,2*MINUTE,!fast);
            day_advance(d,MINUTE,fast);
            day_checkpoint(d,at-MINUTE);
            day_elapsed(d,at+1);
            if (date != END) {
                day_advance(&one,1,fast);
                day_advance(&group,1,!fast);
                // The first qualification can already be decided by the offline clock.
                CHECK(season_date(d,date) == SEASON_SAME);
                CHECK(season_date(&one,date) == SEASON_SAME && season_date(&group,date) == SEASON_SAME);
            }
            CHECK(!memcmp(&one.games,&d->games,sizeof one.games) && !memcmp(&group.games,&d->games,sizeof group.games));
            CHECK(d->games.filling == CAN_TICKS-2*MINUTE-(date < END));
            CHECK(d->games.eaters[DAVE].full == 5*MINUTE-(date < END));
            CHECK(!!d->season.closed == (date == END));
            reload();
            if (date == END) {
                day_elapsed(d,at+CAN_TICKS);
                day_advance(d,CAN_TICKS,fast);
                CHECK(!memcmp(&group.games,&d->games,sizeof group.games));
                CHECK(season_date(d,FIRST) == SEASON_ENDED && !games_cans(d));
                CHECK(prize_count(d,GILDED_TORCH) == 1);
                reload();
                break;
            }
            CHECK(season_date(d,date) == SEASON_SAME && d->games.round == date-FIRST+1);
            Games before = d->games;
            day_elapsed(d,at-10*MINUTE);
            reload();
            CHECK(d->season.credited_until == at+1);
            day_elapsed(d,at+1);
            CHECK(!d->season.credited_until && !memcmp(&before,&d->games,sizeof before));
            day_elapsed(d,at+68*MINUTE);
            CHECK(games_cans(d) == 15 && d->games.filling == CAN_TICKS);
            day_elapsed(d,at+138*MINUTE);
            CHECK(games_cans(d) == 16 && !d->games.filling);
        }
    }
}

static void serve(int can)
{
    CHECK(games_eat(d,SQUIDWARD,can,game.local_date,NULL));
    CHECK(season_run(d,CAN_TICKS) && games_cans(d) == CAN_LIMIT);
}

static void capped(void)
{
    start(START);
    place();
    while (d->season.count < SEASON_TOP) serve(d->games.next);
    reload();
    int total = d->games.eaters[SQUIDWARD].total;
    serve(CAN_MILK);
    CHECK(d->season.count == SEASON_TOP && d->games.eaters[SQUIDWARD].total == total+5);
    CHECK(!season_can_claim(d,GAMES_TORCH));
    reload();
    CHECK(season_date(d,END) == SEASON_ENDED);
    CHECK(prize_count(d,-1) == 10 && prize_count(d,GILDED_TORCH) == 1 && outfit_owned(d,OUTFIT_ANCHOR));
    reload();
}

// Return directly from the last second of winter with Squidward's suit
// ready and a single loaded bottle. The two payments still belong to winter.
static void from_winter(bool fast)
{
    enum { SUIT_GOAL = 14, SUIT_TASK = 9 };
    struct tm end = {.tm_year=127,.tm_mon=0,.tm_mday=7,.tm_isdst=-1};
    int64_t at = (int64_t)mktime(&end)*SIM_HZ;
    for (int count = 112; count <= 119; count += 7)
        for (int blocked = 0; blocked <= 1; ++blocked) {
            start(START-1);
            CHECK(day_build(d,&game.town,site(ROCK_HOME)));
            CHECK(season_date(d,20270106) == SEASON_STARTED && d->season.id == SEASON_WINTER);
            CHECK(outfit_earn(d,OUTFIT_SANTA) && outfit_earn(d,OUTFIT_TREE));
            Object shooter = site(BOTTLE_SHOOTER);
            d->season.goal = SUIT_GOAL;
            d->season.count = count;
            d->season.placed = 1;
            d->season.x = shooter.x;
            d->season.y = shooter.y;
            d->season.loading = 10*MINUTE;
            d->kitchen.xp = passport_xp(PASSPORT_LAST);
            season_told(d);
            CHECK(season_claim(d,0) && season_task_start(d,SUIT_TASK));
            CHECK(season_run(d,10*MINUTE) && day_job(d,SQUIDWARD).phase == WORK_READY && d->season.loaded == 1);
            int xp = d->kitchen.xp;
            d->kitchen.coins = blocked ? INT_MAX : 0;
            d->saved_fast = fast;
            day_checkpoint(d,at-SIM_HZ);
            reload();
            game.local_date = START;
            day_elapsed(d,midnight_ticks(1)-9*24*60*MINUTE);
            CHECK(d->season.closed && d->season.placed && d->season.loaded == 1);
            season_opened(&game);
            CHECK(d->season.over && d->season.id == SEASON_WINTER && d->season.count == count+1);
            // The first gift was already claimed. At 119 the last bottle
            // earns the second; at 112 it takes the suit pickup as well.
            CHECK(prizes_stored(d,WINTER_PLANT_5) == (count == 119));
            CHECK(!!strstr(game.message,"1 gift is in Build > Decor > Storage") == (count == 119));
            reload();
            season_live(&game,1,false);
            CHECK(d->season.id == SEASON_GAMES && !d->season.count && !d->season.claimed);
            CHECK(game.panel == NO_PANEL && game.message_time > 0);
            CHECK(strstr(game.message,"1 gift is in Build > Decor > Storage"));
            CHECK(!season_task(d,SQUIDWARD) && outfit_owned(d,OUTFIT_SQUIDWARD_SANTA));
            CHECK(prizes_stored(d,WINTER_PLANT_2) == 1 && prizes_stored(d,WINTER_PLANT_5) == 1);
            CHECK(d->season.owed[SEASON_WINTER][SEASON_LOAD] == (uint32_t)blocked);
            CHECK(d->season.owed[SEASON_WINTER][SEASON_TASK_PAY+SUIT_TASK] == (uint32_t)blocked);
            CHECK(!d->season.owed[SEASON_GAMES][SEASON_LOAD] && !d->games.eaten);
            reload();
            if (blocked) {
                CHECK(d->kitchen.xp == xp);
                d->kitchen.coins = 0;
            }
            for (int i = 0; i < 2; ++i) {
                CHECK(season_date(d,START) == SEASON_SAME);
                CHECK(d->kitchen.xp == xp+19 && d->kitchen.coins == 76 && prize_count(d,-1) == 2);
                CHECK(!d->season.count && !d->season.owed[SEASON_WINTER][SEASON_TASK_PAY+SUIT_TASK]);
                reload();
            }
            place();
        }
}

// 67 complete rotations and four more cans, stopping just short of each gate.
static void half_track(void)
{
    int from = d->season.count;
    for (int i = 0; i < 67*3; ++i) serve(d->games.next);
    for (int i = 0; i < 3; ++i) serve(CAN_BREAD);
    CHECK(d->season.count == from+1495);
    CHECK(!season_can_claim(d,from ? GAMES_COLISEUM : GAMES_ARMS));
    serve(CAN_MILK);
    CHECK(d->season.count == from+1500);
    reload();
}

static void prizes(void)
{
    static const int thresholds[] = {50,100,200,300,400,500,1000,1500,2000,3000};
    static const int kinds[] = {
        TETHERBALL,VOLLEYBALL_COURT,SPIN_CLASS,HALF_PIPE,DANCE_STUDIO,SWIMMING_POOL,
        CLIMBING_WALL,0,KARATE_DOJO,COLISEUM,GILDED_TORCH
    };
    start(START);
    place();
    const SeasonDef *def = season_def(d);
    CHECK(def->reward_count == GAMES_TORCH+1);
    for (int i = 0; i <= GAMES_TORCH; ++i) {
        CHECK(def->rewards[i].kind == kinds[i] && !season_claim(d,i));
        if (i < GAMES_TORCH) CHECK(def->rewards[i].count == thresholds[i]);
    }
    half_track();
    int coins = d->kitchen.coins;
    CHECK(!outfit_owned(d,OUTFIT_ANCHOR) && !season_coins(d,GAMES_ARMS));
    CHECK(season_claim(d,GAMES_ARMS) && outfit_owned(d,OUTFIT_ANCHOR));
    CHECK(!season_claim(d,GAMES_ARMS) && d->kitchen.coins == coins && !prize_count(d,-1));
    half_track();
    CHECK(d->season.goal == GAMES_SITE && season_untold(d) && season_scene(d) < 0);
    for (int i = 0; i < GAMES_COLISEUM; ++i) {
        if (i == GAMES_ARMS) continue;
        CHECK(season_claim(d,i) && !season_claim(d,i) && prizes_stored(d,kinds[i]) == 1);
        reload();
    }
    CHECK(!season_claim(d,GAMES_TORCH));
    season_live(&game,1,false);
    CHECK(prizes_stored(d,COLISEUM) == 1 && d->season.goal == GAMES_SITE);
    CHECK(season_claimed(d,GAMES_COLISEUM) && !season_claim(d,GAMES_COLISEUM));
    int slot = prize_count(d,-1)-1;
    CHECK(prize_place(d,&game.town,slot,site_facing(COLISEUM,1),1));
    CHECK(season_run(d,1) && d->season.goal == GAMES_WAIT);
    reload();
    listen(TALK_GAMES_SITE,4);
    CHECK(prize_store(d,&game.town,slot) && d->prizes[slot].facing == 1);
    reload();
    CHECK(season_scene(d) < 0);
    game.local_date = FIRST;
    season_round(&game);
    listen(TALK_GAMES_OPEN,9);
    CHECK(d->season.goal == GAMES_COMPETE && games_racing(d,DAVE));
    game.local_date = FINAL;
    season_round(&game);
    CHECK(games_winner(d) == SQUIDWARD && d->season.claimed == (1<<(GAMES_TORCH+1))-1);
    listen(TALK_GAMES_WIN,3);
    CHECK(season_date(d,END) == SEASON_ENDED);
    reload();
    for (int i = 0; i <= GAMES_TORCH; ++i)
        if (kinds[i]) CHECK(prizes_stored(d,kinds[i]) == 1);
    CHECK(prize_count(d,-1) == 10);
    // Same town one year later. The previous prizes stay put, the shop starts empty of history.
    game.local_date = END;
    listen(TALK_GAMES_END,5);
    game.local_date = START+10000;
    CHECK(season_date(d,game.local_date) == SEASON_STARTED);
    CHECK(!d->season.count && !d->season.claimed && !memcmp(&d->games,&(Games){0},sizeof d->games));
    reload();
    place();
    half_track();
    CHECK(season_coins(d,GAMES_ARMS) == 450);
    d->kitchen.coins = INT_MAX-449;
    CHECK(!season_claim(d,GAMES_ARMS) && season_can_claim(d,GAMES_ARMS));
    reload();
    --d->kitchen.coins;
    CHECK(season_claim(d,GAMES_ARMS) && d->kitchen.coins == INT_MAX && !season_claim(d,GAMES_ARMS));
    CHECK(season_date(d,END+10000) == SEASON_ENDED && prize_count(d,GILDED_TORCH) == 2);
    CHECK(prize_count(d,TETHERBALL) == 2 && prize_count(d,COLISEUM) == 1);
    reload();
}

static void full_storage(void)
{
    start(START);
    place();
    CHECK(day_build(d,&game.town,site(ROCK_HOME)) && outfit_earn(d,OUTFIT_ANCHOR));
    for (int i = 0; i < PRIZE_LIMIT; ++i) CHECK(prize_win(d,WINTER_PLANT_5));
    half_track();
    half_track();
    d->kitchen.coins = INT_MAX;
    CHECK(!season_claim(d,GAMES_ARMS) && !season_claim(d,GAMES_COLISEUM));
    season_live(&game,1,false);
    CHECK(d->season.goal == GAMES_WAIT && season_scene(d) < 0); // Nothing to put on display.
    reload();
    CHECK(season_date(d,FINAL) == SEASON_SAME && games_winner(d) == SQUIDWARD);
    CHECK(d->games.torch && season_can_claim(d,GAMES_TORCH) && !season_claim(d,GAMES_TORCH));
    reload();
    CHECK(season_date(d,END) == SEASON_ENDED);
    reload();
    uint32_t *due = d->season.owed[SEASON_GAMES];
    for (int i = 0; i < SEASON_DUES; ++i) CHECK(due[i] == (i <= GAMES_TORCH));
    // Full for a second year. Skip June 23 and jump straight into winter.
    game.local_date = START+10000;
    CHECK(season_date(d,game.local_date) == SEASON_STARTED);
    place();
    d->kitchen.coins -= 10000;
    half_track();
    d->kitchen.coins = INT_MAX;
    CHECK(season_date(d,20281201) == SEASON_ENDED);
    reload();
    CHECK(season_date(d,20281201) == SEASON_STARTED && d->season.id == SEASON_WINTER);
    CHECK(!memcmp(&d->games,&(Games){0},sizeof d->games));
    reload();
    for (int i = 0; i <= GAMES_TORCH; ++i)
        CHECK(due[i] == (i <= GAMES_ARMS || i == GAMES_TORCH ? 2 : 1));
    CHECK(!d->season.count && !d->season.claimed && !d->season.owed[SEASON_WINTER][GAMES_ARMS]);
    d->kitchen.coins -= 899;
    CHECK(season_date(d,20281201) == SEASON_SAME && d->kitchen.coins == INT_MAX-449 && due[GAMES_ARMS] == 1);
    reload();
    --d->kitchen.coins;
    // Model a future increase in capacity by removing only the test padding.
    // Storing or moving real prizes never frees an address.
    for (int i = PRIZE_LIMIT-18; i < PRIZE_LIMIT; ++i) d->prizes[i] = (Prize){0};
    for (int pass = 0; pass < 3; ++pass) {
        CHECK(season_date(d,20281201) == SEASON_SAME && d->kitchen.coins == INT_MAX);
        CHECK(prize_count(d,-1) == PRIZE_LIMIT && prize_count(d,GILDED_TORCH) == 2);
        CHECK(prize_count(d,TETHERBALL) == 2 && prize_count(d,COLISEUM) == 1);
        for (int i = 0; i < SEASON_DUES; ++i) CHECK(!due[i]);
        reload();
    }

    // At capacity with a stored copy, the goal waits for actual placement.
    start(START);
    place();
    CHECK(prize_win(d,COLISEUM));
    while (prize_count(d,-1) < PRIZE_LIMIT) CHECK(prize_win(d,WINTER_PLANT_2));
    half_track();
    half_track();
    season_live(&game,1,false);
    CHECK(d->season.goal == GAMES_SITE && !season_claimed(d,GAMES_COLISEUM));
    CHECK(prize_place(d,&game.town,0,site(COLISEUM),0) && season_run(d,1));
    listen(TALK_GAMES_SITE,4);
    CHECK(season_date(d,END) == SEASON_ENDED && due[GAMES_COLISEUM] == 1 && due[GAMES_TORCH] == 1);
    CHECK(outfit_owned(d,OUTFIT_ANCHOR) && !due[GAMES_ARMS]);
    reload();
}

static void outer_city(void)
{
    static const char path[] = "games-play-test.town1";
    start(FINAL-1);
    listen(TALK_GAMES_STORE,8);
    City *city = city_import(d,37);
    CityQuote quote;
    CHECK(city && city_attach(city,d) && city_quote(city,(Cell){-1,1},&quote) && city_purchase(city,quote));
    for (int y = 9; y < 18; ++y)
        for (int x = -9; x < 0; ++x) {
            Cell c = {x,y};
            if (!city_obstacle(city,c)) continue;
            CHECK(city_clear(city,c,0));
            d->outer_cleared = true;
        }
    Object shop = {FULL_OF_HEALTH,-8,10};
    CHECK(day_town(d,&game.town) && city_check_story(city,&game.town,shop,-1,0) == PLACE_OK);
    CHECK(season_place(d,&game.town,shop) && city_sync_story(city,&game.town));
    season_told(d);
    CHECK(games_eat(d,DAVE,CAN_FLAKES,FINAL-1,NULL));
    CHECK(games_eat(d,SQUIDWARD,CAN_MILK,FINAL-1,NULL));
    CHECK(season_date(d,FINAL) == SEASON_SAME && games_read(d));
    CHECK(prize_place(d,&game.town,0,(Object){GILDED_TORCH,-3,10},1));
    CHECK(city_sync_story(city,&game.town) && city_at(city,(Cell){-3,10}) == 3840);
    CHECK(city_slot_save(city,path));
    city_free(city);
    city = NULL;
    CHECK(city_slot_load(&city,path,11) && city_attach(city,d) && day_town(d,&game.town));
    CHECK(games_winner(d) == DAVE && games_read(d)->rows[0].resident == DAVE+1);
    CHECK(d->prizes[0].kind == GILDED_TORCH && d->prizes[0].facing == 1 && d->prizes[0].placed);
    CHECK(season_date(d,END) == SEASON_ENDED && day_town(d,&game.town) && city_sync_story(city,&game.town));
    CHECK(!city_at(city,(Cell){-8,10}) && city_at(city,(Cell){-3,10}) == 3840);
    CHECK(city_validate_layout(city,&game.town) && city_slot_update(city,path));
    city_free(city);
    CHECK(!remove(path));
}

int main(void)
{
    before_tower(&base);
    CHECK(day_town(&base,&game.town) && day_build(&base,&game.town,tower));
    entry();
    midnight();
    interruptions();
    arrivals();
    last_tick();
    clocks();
    capped();
    from_winter(false);
    from_winter(true);
    prizes();
    full_storage();
    outer_city();
    puts("Games calendar, servings, results, scenes, prizes and storage passed.");
    return 0;
}
