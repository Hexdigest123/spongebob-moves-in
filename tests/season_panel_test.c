/* HEX-285 / 307 / 309 / 304. Alternate tables live only in this test.
 * Run with --pictures FOLDER for both sizes. Silent; uses disposable City slots. */
#include "ui/season.h"
#include "core/elapsed.h"
#include "core/level.h"
#include "core/prizes.h"
#include "dialogue.h"
#include "editor.h"
#include "render/boardwalk.h"
#include "render/scenery.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static int test_button, keycode, scroll;
#define IsMouseButtonPressed(b)  ((b) == MOUSE_BUTTON_LEFT && test_button == 1)
#define IsMouseButtonDown(b)     ((b) == MOUSE_BUTTON_LEFT && (test_button == 1 || test_button == 3))
#define IsMouseButtonReleased(b) ((b) == MOUSE_BUTTON_LEFT && test_button == 2)
#define IsKeyPressed(k) ((k) == keycode)
#define IsKeyPressedRepeat(k) false
#define IsKeyDown(k) false
#define GetMouseWheelMove() scroll
#include "platform/input.c"
#include "ui/season.c"

// Use the town's existing pieces as stand-ins. The job and reward keys have
// the same ranges as the two February tables. Only the fixtures can win these.
const bool prize_kinds[MAX_KINDS] = {
    [GLOVE_BALLOON]=true, [SIGN]=true, [HAMMOCK]=true, [WISHING_WELL]=true,
    [JELLY_HIVE]=true, [LIFEGUARD_TOWER]=true, [BEACH_UMBRELLA]=true,
    [MUSSEL_SIGN]=true, [JUKEBOX]=true, [GOLDEN_SPATULA]=true, [SPONGEBUCK]=true,
    [ROCKET]=true, [DUTCHMAN_STATUE]=true
};
static SeasonTask shifts[74];
static const int cast[] = {SPONGEBOB,PATRICK,KRABS,DAVE,BILL,JUDY,OFFICER_TALL,OFFICER_SHORT,
    SQUIDWARD,GENE,PEARL,FRANK,MARTHA,PUFF,TOMMY,SANDY,LARRY,HARRY,MAN_RAY,SQUILLIAM,NEPTUNE};

static void tasks(void)
{
    for (int i = 0; i < 11; ++i)
        shifts[i] = (SeasonTask){.name="Solder Sweet Nothings",.who=SPONGEBOB,.seconds=60,.reward={50,11,0}};
    const char *names[] = {"Load Boxes with Love","Solder Sweet Nothings","Forklift Giggly Girders"};
    for (int i = 0; i < 63; ++i)
        shifts[11+i] = (SeasonTask){.name=names[i%3],.who=cast[i/3],.seconds=(45+15*(i%3))*60,
            .indoors=true,.reward={0,11,0},.count=50,.opens=1,.place=AT_EVENT};
    shifts[13].seconds = 20*3600;
    shifts[73].name = "Bend Hand-Holders into Shape";
}

#define GIFT(n,k) {.count=(n),.kind=(k)}
static const SeasonReward first_fair[] = {
    GIFT(130,GLOVE_BALLOON),GIFT(300,SIGN),GIFT(600,HAMMOCK),GIFT(900,WISHING_WELL),
    GIFT(1200,JELLY_HIVE),GIFT(1500,LIFEGUARD_TOWER),GIFT(1800,BEACH_UMBRELLA),
    GIFT(2100,MUSSEL_SIGN),GIFT(2400,JUKEBOX),GIFT(2700,GOLDEN_SPATULA),
    {.count=3000,.ride=FERRIS_WHEEL+1,.coins=3600},GIFT(4000,ROCKET),GIFT(5000,DUTCHMAN_STATUE)
};
static const SeasonReward fair[] = {
    GIFT(60,GLOVE_BALLOON),GIFT(150,SIGN),GIFT(150,HAMMOCK),GIFT(150,WISHING_WELL),
    GIFT(270,JELLY_HIVE),GIFT(390,LIFEGUARD_TOWER),GIFT(600,BEACH_UMBRELLA),
    GIFT(1200,MUSSEL_SIGN),GIFT(1800,JUKEBOX),GIFT(2400,GOLDEN_SPATULA),GIFT(3300,SPONGEBUCK),
    {.count=3600,.ride=FERRIS_WHEEL+1,.coins=3600},GIFT(4500,ROCKET),GIFT(7200,DUTCHMAN_STATUE),
    {.count=8000,.ride=ROLLERCOASTER+1,.coins=4000}
};
static const SeasonGoal booth[] = {
    {.name="Place the Bubble Stand",.type=GOAL_PLACE},
    {.name="Try out the new stand",.type=GOAL_TASKS,.tasks={1}},
    {.name="Put up the Town Sign",.type=GOAL_PRIZE,.prize=2,.reward={10,0,0}}
};
static const SeasonGoal second[] = {
    {.name="Place the Bubble Stand",.type=GOAL_PLACE},
    {.name="Earn Hearts by doing jobs in the Fun Factory to unlock these Carnival Prizes!",.type=GOAL_TOTAL,.amount=8000}
};
static const int halloween_track[] = {0,1,2,3,15,4,16,17,5,6,7,8,9,10,11,12,13,14};
static SeasonReward fall[18];
static const SeasonGoal october[] = {
    {.name="Place the Palm Hammock",.type=GOAL_PRIZE,.prize=16},
    {.name="Wait for November",.type=GOAL_DATE,.date=1101}
};
static const SeasonReward sports[] = {
    GIFT(50,SIGN),GIFT(100,HAMMOCK),GIFT(200,JUKEBOX),GIFT(300,JELLY_HIVE),
    GIFT(400,BEACH_UMBRELLA),GIFT(500,ROCKET),GIFT(1000,MUSSEL_SIGN),{.count=1500,.coins=450},
    GIFT(2000,GOLDEN_SPATULA),GIFT(3000,SPONGEBUCK),GIFT(SEASON_TOP+1,GLOVE_BALLOON)
};
static const SeasonGoal rounds[] = {
    {.name="Place the Bubble Stand",.type=GOAL_PLACE},
    {.name="Wait for the Games",.type=GOAL_DATE,.date=619},
    {.name="The Games",.type=GOAL_DATE,.date=623}
};

static int round_calls, round_date;
static void check_round(FirstDay *day, int date, SeasonChange change)
{
    CHECK(day->season.id == SEASON_GAMES && !!day->season.closed == (change == SEASON_ENDED));
    ++round_calls;
    round_date = date;
}

#define FEBRUARY .name="Valentine's Day Carnival",.units={"Heart","Hearts"},.opens=201,.closes=229, \
    .resident=PATRICK,.prop=BUBBLE_STAND,.load_limit=1,.load_seconds=4500,.load_reward={75,4,0},.rent=true
const SeasonDef season_defs[SEASON_COUNT] = {
    [SEASON_CARNIVAL]={FEBRUARY,.turns=SEASON_SWEETHEARTS,.tasks=shifts,.task_count=74,.places=2,
        .goals=booth,.goal_count=3,.rewards=first_fair,.reward_count=13},
    [SEASON_SWEETHEARTS]={FEBRUARY,.turns=SEASON_CARNIVAL,.tasks=shifts+11,.task_count=63,.places=3,
        .goals=second,.goal_count=2,.rewards=fair,.reward_count=15},
    [SEASON_HALLOWEEN]={.name="Halloween",.opens=1001,.closes=1101,.units={"Ectoplasm","Ectoplasm"},
        .resident=SPONGEBOB,.goals=october,.goal_count=2,.rewards=fall,.reward_count=18},
    [SEASON_GAMES]={.name="Bikini Bottom Games",.opens=523,.closes=623,.resident=SPONGEBOB,
        .units={"Gilded Doorknob","Gilded Doorknobs"},.prop=BUBBLE_STAND,.goals=rounds,.goal_count=3,
        .rewards=sports,.reward_count=11,.rules=check_round},
    [SEASON_WINTER]={.name="Empty track",.opens=1201,.closes=106,.units={"Point","Points"},.resident=KRABS,
        .aim="No gifts to collect."}
};

static int option, visits;
static void visitor_step(Game *g, int ticks) { CHECK(g->day.season.id == SEASON_GAMES); visits += ticks; }
static const StoryLine *sample_scene(const FirstDay *d, int index)
{
    if (!season_untold(d) || d->season.over || d->season.goal || (unsigned)index >= 20) return NULL;
    return story_line(TALK_INTRO,index%2);
}
static void submenu(Ui *ui)
{
    ui_bar_button(ui,UI_GREEN,(Rectangle){440,320,400,80},"Test choice",(Action){ACT_SEASON_OPTION,42},true);
}
static void choose_option(Game *g, int value)
{
    CHECK(g->season_menu);
    if (g->day.season.id == SEASON_GAMES) CHECK(round_date == g->local_date);
    option = value;
}
static bool take_outfit(FirstDay *d, int key)
{
    CHECK(key == 7 && season_can_claim(d,key));
    if (!outfit_earn(d,OUTFIT_ANCHOR) && !day_credit(d,(Payout){.coins=sports[key].coins})) return false;
    d->season.claimed |= 1<<key;
    return true;
}

const SeasonLook season_looks[SEASON_COUNT] = {
    [SEASON_WINTER]={.label="Holidays",.button=UI_HOLIDAYS,.unit=UI_BOTTLE},
    [SEASON_CARNIVAL]={.label="Fair",.button=UI_HEART,.unit=UI_HEART},
    [SEASON_SWEETHEARTS]={.label="Fair",.button=UI_HEART,.unit=UI_HEART},
    [SEASON_HALLOWEEN]={.label="Ghosts",.button=UI_BUBBLE,.unit=UI_BUBBLE,.track=halloween_track,
        .menu_label="Kitchen",.menu=submenu,.option=choose_option},
    [SEASON_GAMES]={.label="Games",.button=UI_STADIUM,.unit=UI_TREASURE,.menu_label="Standings",
        .menu=submenu,.option=choose_option,.street=visitor_step,.scene=sample_scene,
        .outfit_key=8,.outfit=OUTFIT_ANCHOR,.claim_outfit=take_outfit}
};

static Game game;
static FirstDay *const d = &game.day;
static Art art;
static const Vector2 next_button = {290,76}, first_job = {260,283}, menu_button = {640,431}, goal_button = {1060,162};

static void input(Vector2 at, int mouse, int key, int wheel)
{
    game.pointer = at;
    test_button = mouse;
    keycode = key;
    scroll = wheel;
    editor_update(&game,&art,1.f/60);
    test_button = keycode = scroll = 0;
}
static void press(int key) { input(game.pointer,0,key,0); }
static void click(Vector2 at) { input(at,1,0,0); input(at,2,0,0); }
static Action hit(Vector2 at)
{
    game.pointer = at;
    return menus(&game,&art,false);
}
static Vector2 tile(int position, int count) { return (Vector2){104+1072.f*(position+.5f)/count,566}; }

static void town(int date, bool city)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.local_date = date;
    game.sky_ticks = 300*SIM_HZ;
    day_init(d);
    d->lots[PINEAPPLE_LOT] = (Cell){11,21};
    d->lots[DAVE_LOT] = (Cell){16,13};
    d->lots[BAKERY_LOT] = (Cell){20,9};
    d->lots[PATRICK_LOT] = (Cell){15,21};
    d->lots[SQUIDWARD_LOT] = (Cell){13,5};
    d->wishes[DAVE].served = 1;
    d->harvests = 63;
    d->kitchen.coins = 5000;
    d->kitchen.xp = 900;
    d->sectors |= 1<<1;
    CHECK(day_clear(d,(Cell){10,2},0) && day_valid(d) && day_town(d,&game.town));
    if (city) {
        game.city = city_import(d,11);
        CHECK(game.city && city_attach(game.city,d));
    }
    story_camera(&game.camera);
    story_neighbors(&game);
    season_opened(&game);
    CHECK(season_running(d));
    game.message_time = 0;
}

static void place(void)
{
    season_told(d);
    CHECK(season_place(d,&game.town,(Object){BUBBLE_STAND,19,21}));
    CHECK(story_layout_changed(&game,BUBBLE_STAND));
    season_told(d);
    CHECK(day_valid(d));
}

static void open_panel_for_test(void)
{
    season_action(&game,(Action){ACT_SEASON,0});
    CHECK(game.panel == SEASON_PANEL && !game.season_menu);
    game.pointer = (Vector2){-1,-1};
}

static void february(bool second_turn, bool city)
{
    town(20270201,city);
    CHECK(d->season.id == SEASON_CARNIVAL && season_days_left(d,game.local_date) == 28);
    place();
    if (second_turn) {
        game.local_date = 20270301;
        season_live(&game,1,false);
        CHECK(d->season.over);
        game.local_date = 20280201;
        season_live(&game,1,false);
        CHECK(d->season.id == SEASON_SWEETHEARTS && season_days_left(d,game.local_date) == 29);
        place();
    }
    open_panel_for_test();
}

// Supply the full cast to the panel without adding their homes to the map.
static void all_helpers(void)
{
    for (int i = 0; i < 21; ++i) {
        int lot = day_home_lot(cast[i]);
        if (lot >= 0 && !day_built(d,lot)) d->lots[lot] = (Cell){8,8};
    }
    d->neptune_joined = d->gene_joined = 1;
}

static void roster_test(void)
{
    for (int turn = 0; turn < 2; ++turn) {
        february(turn,turn);
        all_helpers();
        int seen[SEASON_TASKS] = {0};
        Roster list;
        for (int page = 0; page < 7; ++page) {
            helpers(&game,&list);
            CHECK(list.count == 21 && list.page == page);
            for (int c = 0; c < HELPERS; ++c) {
                const Helper *h = &list.cards[page*HELPERS+c];
                for (int i = 0; i < h->count; ++i) {
                    float y = h->count == 4 ? 299 : 323;
                    Action a = hit((Vector2){260+370*c,y+i*48});
                    CHECK(a.type == ACT_SEASON_START && a.value == h->tasks[i] && !seen[a.value]++);
                }
            }
            CHECK((hit(next_button).type == ACT_SEASON_PAGE) == (page < 6));
            if (page == 0) CHECK(list.cards[0].count == (turn ? 3 : 4));
            if (page == 1) input(next_button,0,0,-1);
            else if (page == 2) press(KEY_RIGHT);
            else click(next_button);
        }
        int last = turn ? 62 : 73;
        for (int i = 0; i <= last; ++i) CHECK(seen[i] == (turn || !i || i >= 11));
        CHECK(!season_helper_page(&game,1));
        CHECK(hit((Vector2){1000,416}).value == last);
        press(KEY_KP_ENTER);
        CHECK(season_task(d,NEPTUNE) == &season_def(d)->tasks[last] && game.season_focus == last+1);
        helpers(&game,&list);
        CHECK(list.page == 0 && list.cards[0].who == NEPTUNE);
        CHECK(season_task_start(d,turn ? 3 : 14));
        season_run(d,45*60*SIM_HZ);
        helpers(&game,&list);
        CHECK(list.cards[0].who == PATRICK && list.cards[1].who == NEPTUNE);
        if (!turn) CHECK(list.cards[2].tasks[0] == 0);
        click((Vector2){260,405});
        CHECK(!season_task(d,PATRICK) && d->season.count == 50);
        CHECK(!strstr(game.message,"+0 coins"));
        press(KEY_RIGHT);
        press(KEY_LEFT);
        helpers(&game,&list);
        CHECK(list.page == 0);
    }
}

static void stale_test(void)
{
    february(false,false);
    all_helpers();
    for (int i = 0; i < 6; ++i) press(KEY_PAGE_DOWN);
    Vector2 last_job = {1000,416};
    CHECK(hit(last_job).value == 73);
    input(last_job,1,0,0);
    d->neptune_joined = 0;
    d->lots[JAIL_LOT] = d->lots[day_home_lot(SQUILLIAM)] = (Cell){-1,-1};
    input(last_job,2,0,0);
    Roster list;
    helpers(&game,&list);
    CHECK(!list.page && list.count == 18 && !d->season.jobs[0].task);
    february(false,false);
    CHECK(hit(first_job).type == ACT_SEASON_START && hit(first_job).value == 0);
    input(first_job,1,0,0);
    CHECK(season_task_start(d,14));
    input(first_job,2,0,0);
    CHECK(!season_task(d,SPONGEBOB) && !game.pressed);
    CHECK(season_task_start(d,17) && !season_free_places(d));
    CHECK(hit((Vector2){1000,346}).type == ACT_BLOCK);
    CHECK(hit((Vector2){1000,300}).type == ACT_SEASON_START);
    click((Vector2){1000,300});
    CHECK(season_task(d,SPONGEBOB) == shifts && !season_task_start(d,20));
    input((Vector2){1000,410},1,0,0);
    CHECK(season_run(d,60*SIM_HZ));
    input((Vector2){1000,410},2,0,0);
    CHECK(day_job(d,SPONGEBOB).phase == WORK_READY && !d->season.count);
    // The same resident's next pickup can occupy exactly the same card.
    Vector2 collect = {260,405};
    CHECK(hit(collect).type == ACT_SEASON_CLAIM && hit(collect).value == SPONGEBOB);
    input(collect,1,0,0);
    CHECK(season_task_claim(d,SPONGEBOB,NULL) && season_run(d,45*60*SIM_HZ));
    CHECK(season_task_claim(d,PATRICK,NULL) && season_task_start(d,11));
    CHECK(season_run(d,45*60*SIM_HZ));
    CHECK(hit(collect).type == ACT_SEASON_CLAIM && hit(collect).value == SPONGEBOB);
    input(collect,2,0,0);
    CHECK(season_task(d,SPONGEBOB) == shifts+11);
    d->kitchen.xp = INT_MAX;
    click(collect);
    CHECK(strstr(game.message,"Wallet full") && season_task(d,SPONGEBOB) == shifts+11);
    february(false,true);
    input(first_job,1,0,0);
    game.local_date = 20270301;
    season_live(&game,5,false);
    input(first_job,2,0,0);
    CHECK(d->season.closed && !season_task(d,SPONGEBOB) && game.panel == SEASON_PANEL);
    season_action(&game,(Action){ACT_SEASON_START,0});
    CHECK(!season_task(d,SPONGEBOB));
    press(KEY_ESCAPE);
    season_live(&game,1,false);
    CHECK(d->season.over && !d->season.placed);
}

static void first_placement_test(void)
{
    for (int city = 0; city < 2; ++city) for (int focus = 0; focus < 2; ++focus) {
        town(20270623,city);
        season_told(d);
        open_panel_for_test();
        CHECK(hit(goal_button).type == ACT_SEASON_PLACE);
        click(goal_button);
        CHECK(game.season_prop && game.tool == PLACE && game.panel == NO_PANEL);
        game.pinned = true;
        game.preview = (Object){BUBBLE_STAND,19,21};
        game.local_date = 20270624;
        if (focus) {
            editor_cancel_pointer(&game);
            CHECK(season_close(d,game.local_date,0));
        } else season_live(&game,1,false);
        press(KEY_KP_ENTER);
        CHECK(!game.season_prop && !d->season.placed && d->season.closed && !game.pinned);
        CHECK(game.panel == SEASON_PANEL);
        CHECK(game.tool == BROWSE);
        CHECK(hit(menu_button).type == ACT_BLOCK);
        press(KEY_ESCAPE);
        season_live(&game,1,false);
        CHECK(d->season.over && !game.season_menu && day_valid(d));
    }
}

static void placement_retry_test(void)
{
    const Vector2 badge = {1226,148}, choice = {640,360}, confirm = {966,630};
    for (int city = 0; city < 2; ++city) {
        town(20270618,city);
        season_live(&game,1,false);
        press(KEY_ESCAPE);
        round_calls = visits = option = 0;
        game.local_date = 20270619;
        input(goal_button,0,KEY_ENTER,0); // Retire the June 18 control.
        CHECK(game.panel == SEASON_PANEL && season_can_place(d) && round_calls == 1);
        click(goal_button);
        CHECK(game.season_prop);
        game.pinned = true;
        game.preview = (Object){BUBBLE_STAND,11,21}; // Occupied by the Pineapple.
        press(KEY_F);
        CHECK(game.preview_flipped && preview_result(&game) != PLACE_OK);
        press(KEY_ENTER);
        CHECK(game.tool == PLACE && !d->season.placed && !d->season.goal);
        press(KEY_ESCAPE);
        CHECK(game.panel == SEASON_PANEL && !game.season_prop && season_can_place(d));
        click(goal_button);
        CHECK(game.season_prop && !game.preview_flipped);
        click(cell_screen(game.camera,19,21.5f));
        CHECK(game.pinned && hit(confirm).type == ACT_CONFIRM);
        input(confirm,1,0,0);
        editor_cancel_pointer(&game);
        input(confirm,2,0,0);
        CHECK(!d->season.placed && round_calls == 1 && !visits);
        const Vector2 right = {800,636};
        CHECK(hit(right).type == ACT_FLIP);
        click(right);
        CHECK(game.pinned && game.preview_flipped == 1);
        click(confirm);
        CHECK(d->season.placed && game.tool == BROWSE && !game.pressed);
        int site = season_index(d,&game.town);
        CHECK(site >= 0 && d->season.facing == 1 && game.town.flipped[site] == 1);
        click(badge);
        CHECK(d->season.goal == 2 && season_untold(d) && round_calls == 1);
        click(menu_button);
        click(choice);
        CHECK(option == 42 && !visits && round_calls == 1);
        press(KEY_ESCAPE);
        press(KEY_ESCAPE);

        // Moving the same building is not another initial placement.
        story_action(&game,(Action){ACT_MOVE,site});
        CHECK(game.moving == site && !game.season_prop);
        press(KEY_F);
        CHECK(game.preview_flipped == 2);
        click(cell_screen(game.camera,20,21.5f));
        press(KEY_KP_ENTER);
        CHECK(d->season.x == 20 && d->season.facing == 2 && game.tool == BROWSE && day_valid(d));
        click(badge);
        CHECK(game.panel == SEASON_PANEL && round_calls == 1 && !visits && season_untold(d));
    }
}

static void rewards_test(void)
{
    february(true,true);
    for (int count = 149; count <= 151; ++count) {
        d->season.count = count;
        Track t = reward_track(d);
        CHECK(isfinite(t.reached) && t.ready == 0 && t.next == (count == 149 ? 1 : 4));
        CHECK(count == 149 ? t.reached < 2 : count == 150 ? t.reached == 4 : t.reached > 4);
        for (int i = 1; i <= 3; ++i) {
            Action a = hit(tile(i,15));
            CHECK(count < 150 ? a.type == ACT_BLOCK : a.type == ACT_SEASON_REWARD && a.value == i);
        }
    }
    input(tile(1,15),1,0,0);
    input(tile(3,15),2,0,0);
    CHECK(!d->season.claimed);
    for (int i = 3; i >= 1; --i) {
        click(tile(i,15));
        click(tile(i,15));
        CHECK(season_claimed(d,i) && prize_count(d,fair[i].kind) == 1 && !season_claimed(d,0));
    }
    season_earn(d,8000-d->season.count);
    season_told(d);
    CHECK(reward_track(d).next == -1 && reward_track(d).ready == 0);
    click(tile(11,15));
    CHECK(d->season_kept.rides == 1 && strstr(game.message,"boardwalk") && prize_count(d,-1) == 3);
    Track t = reward_track(d);
    CHECK(strstr(reward_text(&game,&t,11),"Build free when"));
    d->rides_built = 2;
    d->kitchen.coins = INT_MAX;
    click(tile(14,15));
    CHECK(!season_claimed(d,14) && strstr(game.message,"4000") && strstr(game.message,"Wallet"));
    CHECK(strstr(reward_text(&game,&t,14),"Wallet full"));
    d->kitchen.coins -= 4000;
    click(tile(14,15));
    CHECK(d->kitchen.coins == INT_MAX && season_claimed(d,14) && strstr(game.message,"4000"));
    while (prize_win(d,JUKEBOX)) {}
    click(tile(0,15));
    CHECK(!season_claimed(d,0) && strstr(game.message,"Storage full"));
    press(KEY_ESCAPE);
    game.local_date = 20280301;
    season_live(&game,1,false);
    CHECK(d->season.owed[SEASON_SWEETHEARTS][0] == 1);
    // Simulate a future increase in capacity. Repeated retries give just one copy.
    d->prizes[PRIZE_LIMIT-1] = (Prize){0};
    for (int i = 0; i < 2; ++i) season_live(&game,1,false);
    CHECK(!d->season.owed[SEASON_SWEETHEARTS][0] && prize_count(d,GLOVE_BALLOON) == 1);
    february(false,false);
    d->season_kept.rides = 1;
    season_earn(d,3000);
    d->kitchen.coins = INT_MAX-3599;
    click(tile(10,13));
    CHECK(!season_claimed(d,10) && strstr(game.message,"3600"));
    --d->kitchen.coins;
    for (int i = 0; i < 2; ++i) click(tile(10,13));
    CHECK(season_claimed(d,10) && d->kitchen.coins == INT_MAX && d->season_kept.rides == 1);
    town(20261201,false);
    season_told(d);
    open_panel_for_test();
    CHECK(!reward_track(d).size && hit(tile(0,1)).type == ACT_BLOCK);
    CHECK(hit(goal_button).type == ACT_BLOCK);
}

static void ordered_test(void)
{
    town(20271002,false);
    season_told(d);
    open_panel_for_test();
    d->season.count = 1200;
    for (int i = 0; i < 18; ++i) {
        Action a = hit(tile(i,18));
        CHECK(a.type == ACT_SEASON_REWARD && a.value == halloween_track[i]);
    }
    for (int i = 0; i < 8; ++i) CHECK(prize_win(d,fair[i].kind == HAMMOCK ? JUKEBOX : fair[i].kind));
    click(tile(4,18));
    CHECK(season_claimed(d,15) && !season_claimed(d,4) && prizes_stored(d,HAMMOCK) == 1);
    CHECK(hit(goal_button).value == HAMMOCK);
    click(goal_button);
    CHECK(game.panel == BUILD_PANEL && game.build_page == STORAGE_PAGE && game.storage_page == 1);
    press(KEY_ESCAPE);
    CHECK(prize_place(d,&game.town,8,(Object){HAMMOCK,19,21},0));
    open_panel_for_test();
    click(goal_button);
    CHECK(game.panel == NO_PANEL && game.find_index == prize_index(d,&game.town,8));

    town(20271002,false);
    season_earn(d,270);
    while (prize_win(d,JUKEBOX)) {}
    season_live(&game,1,false);
    CHECK(d->season.goal == 1 && !season_claimed(d,15));
    CHECK(strstr(game.message,"Storage full") && strstr(game.message,"Palm Hammock"));
    open_panel_for_test();
    Track t = reward_track(d);
    CHECK(strstr(reward_text(&game,&t,15),"Storage full"));
    click(tile(4,18));
    CHECK(strstr(game.message,"Palm Hammock") && !season_claimed(d,15));
    CHECK(hit(goal_button).type != ACT_SEASON_STORAGE);
}

static void conversation_test(void)
{
    town(20270623,false);
    game.panel = PAUSE_PANEL;
    season_live(&game,1,false);
    CHECK(game.panel == PAUSE_PANEL && season_untold(d));
    game.panel = NO_PANEL;
    game.pending_talk = TALK_BAKERY+1;
    season_live(&game,1,false);
    CHECK(game.panel == NO_PANEL && season_untold(d));
    game.pending_talk = 0;
    season_live(&game,1,false);
    for (int i = 0; i < 20; ++i) {
        if (i == 9) {
            game.local_date = 20270624;
            season_live(&game,5,false);
            CHECK(d->season.closed && !sample_scene(d,i));
        }
        CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_EVENT && game.talk_index == i);
        CHECK(story_page(&game,i) && story_page(&game,i)->text == story_line(TALK_INTRO,i%2)->text);
        CHECK(hit((Vector2){1090,554}).type == ACT_TALK_NEXT);
        if (i == 19) click(game.pointer);
        else press(i%2 ? KEY_KP_ENTER : KEY_ENTER);
    }
    CHECK(!story_page(&game,20) && game.panel == SEASON_PANEL && !d->season.told && !season_can_place(d));
    season_live(&game,1,false);
    press(KEY_ESCAPE);
    season_live(&game,1,false);
    CHECK(d->season.over && game.panel == NO_PANEL);
}

// Returning to the board can happen after input's date check and before
// another live tick. The first draw and the next fresh input need the same goal.
static void return_test(void)
{
    enum { SAVE_ERROR, TALK, CANCEL };
    for (int city = 0; city < 2; ++city) for (int route = SAVE_ERROR; route <= CANCEL; ++route) {
        town(20270618,city);
        if (route == SAVE_ERROR) {
            place();
            open_panel_for_test();
            click(menu_button);
            CHECK(game.season_menu);
            editor_save_failed(&game,false);
        } else {
            season_live(&game,1,false);
            CHECK(game.panel == TALK_PANEL);
            if (route == CANCEL) {
                press(KEY_ESCAPE);
                click(goal_button);
                CHECK(game.season_prop);
            }
        }
        round_calls = option = 0;
        game.local_date = 20270619;
        press(KEY_ESCAPE);
        CHECK(game.panel == SEASON_PANEL && !game.pressed);
        CHECK(round_calls == 1 && round_date == game.local_date);
        if (route == SAVE_ERROR) {
            CHECK(d->season.goal == 2 && season_untold(d));
            input((Vector2){640,360},0,KEY_ENTER,0);
            CHECK(option == 42);
        } else {
            CHECK(season_can_place(d));
            input(goal_button,0,KEY_ENTER,0);
            CHECK(game.season_prop);
        }
        CHECK(round_calls == 1 && day_valid(d));
    }
}

static void games_test(void)
{
    town(20270618,false);
    visits = option = 0;
    game.winter = (Winter){.due=1,.visitor=true,.snow=true,.flight=1};
    season_live(&game,3,true);
    CHECK(!game.winter.visitor && !game.winter.snow && !game.winter.flight && !game.winter.due && visits == 3);
    CHECK(game.panel == NO_PANEL);
    season_live(&game,1,false);
    CHECK(game.panel == TALK_PANEL);
    press(KEY_ESCAPE);
    CHECK(game.panel == SEASON_PANEL && d->season.told);
    season_live(&game,1,false);
    CHECK(game.panel == SEASON_PANEL);
    press(KEY_ESCAPE);
    place();
    story_click(&game,season_index(d,&game.town));
    CHECK(game.panel == SEASON_PANEL && !d->season.loaded && !d->season.loading);
    CHECK(reward_track(d).size == 10);
    d->season.count = 3000;
    CHECK(reward_track(d).next == -1);
    click(tile(7,10));
    CHECK(outfit_owned(d,OUTFIT_ANCHOR) && season_claimed(d,7) && !prize_count(d,-1));
    CHECK(strstr(game.message,"wardrobe"));
    click(menu_button);
    CHECK(game.season_menu);
    Vector2 choice = {640,360};
    input(choice,1,0,0);
    game.local_date = 20270619;
    season_live(&game,1,false);
    input(choice,2,0,0);
    CHECK(!option && game.season_menu && d->season.goal == 2);
    press(KEY_ENTER);
    CHECK(option == 42);
    press(KEY_ESCAPE);
    CHECK(game.panel == SEASON_PANEL && !game.season_menu);
    click(menu_button);
    click((Vector2){1192,70});
    CHECK(game.panel == SEASON_PANEL && !game.season_menu);
    click(menu_button);
    option = 0;
    input(choice,1,0,0);
    editor_cancel_pointer(&game);
    game.local_date = 20270624;
    CHECK(season_close(d,game.local_date,0));
    input(choice,2,0,0);
    CHECK(!option && !game.season_menu && game.panel == SEASON_PANEL);
    game.local_date = 20270601;
    click(menu_button);
    CHECK(!game.season_menu && d->season.closed);

    town(20270602,false);
    place();
    open_panel_for_test();
    CHECK(outfit_earn(d,OUTFIT_ANCHOR));
    season_earn(d,1500);
    d->kitchen.coins = INT_MAX;
    click(tile(7,10));
    CHECK(!season_claimed(d,7) && strstr(game.message,"450") && strstr(game.message,"Wallet"));
    d->kitchen.coins -= 450;
    for (int i = 0; i < 2; ++i) click(tile(7,10));
    CHECK(d->kitchen.coins == INT_MAX && season_claimed(d,7) && !prize_count(d,-1));
}

// Input can precede the first live tick. A held press also blocks the map's
// usual date visit. In either case the first board frame must be current.
static void midnight_test(void)
{
    enum { HELD, REFOCUS, ALREADY_OPEN, SLEEPING, SITE };
    const Vector2 button = {1226,148}, choice = {640,360};
    struct tm midnight = {.tm_year=127,.tm_mon=5,.tm_mday=19,.tm_isdst=-1};
    int64_t now = (int64_t)mktime(&midnight)*SIM_HZ;
    CHECK(now > 0);
    for (int city = 0; city < 2; ++city) for (int route = HELD; route <= SITE; ++route) {
        town(20270618,city);
        place();
        day_checkpoint(d,now-2*SIM_HZ);
        season_live(&game,1,false);
        CHECK(game.panel == NO_PANEL && d->season.goal == 1 && d->season.told);
        CHECK(hit(button).type == ACT_SEASON);
        if (route == ALREADY_OPEN || route == SLEEPING) click(button);
        if (route == HELD) input(button,1,0,0);
        game.local_date = 20270619;
        if (route == REFOCUS || route == SLEEPING || route == SITE) {
            editor_cancel_pointer(&game);
            day_elapsed(d,now);
        } else day_checkpoint(d,now);
        CHECK(!season_close(d,game.local_date,now));
        round_calls = visits = option = 0;
        game.dirty = false;
        if (route == HELD) {
            input(button,3,0,0);
            season_live(&game,1,false);
            CHECK(game.pressed && !round_calls);
            input(button,2,0,0);
        } else if (route == ALREADY_OPEN) {
            input(menu_button,0,KEY_ENTER,0);
            CHECK(!game.season_menu);
        } else if (route == SLEEPING) {
            click(menu_button);
            CHECK(!game.season_menu);
        } else if (route == SITE) story_click(&game,season_index(d,&game.town));
        else click(button);
        CHECK(game.panel == SEASON_PANEL && !game.pressed);
        CHECK(d->season.goal == 2 && season_untold(d) && season_days_left(d,game.local_date) == 5);
        CHECK(game.dirty && round_calls == 1 && round_date == game.local_date && visits == (route == HELD));

        // Take the very next action without any intervening simulation.
        if (route == HELD || route == SITE) input(menu_button,0,KEY_KP_ENTER,0);
        else click(menu_button);
        CHECK(game.season_menu && !option);
        if (route == HELD || route == SITE) click(choice);
        else input(choice,0,KEY_ENTER,0);
        CHECK(option == 42 && round_calls == 1);
        for (int i = 0; i < 12; ++i) season_live(&game,5,false);
        CHECK(visits == 60+(route == HELD) && round_calls == 1 && season_untold(d));

        // Refocus on yesterday with Standings asleep, then replay midnight.
        // Neither the old Return nor a held choice can reach the callback.
        Season before = d->season;
        option = 0;
        editor_cancel_pointer(&game);
        game.local_date = 20270618;
        day_elapsed(d,now-2*SIM_HZ);
        if (route == SITE) season_action(&game,(Action){ACT_SEASON_OPTION,42});
        else input(choice,0,KEY_ENTER,0);
        CHECK(!option && game.season_menu && round_calls == 2 && round_date == game.local_date);
        input(choice,1,0,0);
        game.local_date = 20270619;
        day_elapsed(d,now);
        input(choice,2,0,0);
        CHECK(!option && !game.pressed && game.season_menu && round_calls == 3 && round_date == game.local_date);
        CHECK(!memcmp(&before,&d->season,sizeof before));
        press(KEY_ESCAPE);
        press(KEY_ESCAPE);
        click(button);
        CHECK(game.panel == SEASON_PANEL && round_calls == 3 && season_untold(d));
        press(KEY_ESCAPE);
        season_live(&game,1,false);
        CHECK(game.panel == NO_PANEL && d->season.goal == 2 && d->season.told && day_valid(d));

        // Sleep through closing with the menu open. A held key cannot act
        // on the board underneath it. An earned prize is still collectible.
        open_panel_for_test();
        season_earn(d,50);
        click(menu_button);
        CHECK(game.season_menu);
        option = 0;
        game.local_date = 20270624;
        editor_cancel_pointer(&game);
        day_elapsed(d,now+6LL*24*3600*SIM_HZ);
        CHECK(d->season.closed);
        input(tile(0,10),0,KEY_ENTER,0);
        CHECK(game.panel == SEASON_PANEL && !game.season_menu && !option && !d->season.claimed);
        CHECK(season_index(d,&game.town) >= 0);
        click(tile(0,10));
        CHECK(season_claimed(d,0) && prizes_stored(d,SIGN) == 1);
        press(KEY_ESCAPE);
        season_live(&game,1,false);
        CHECK(d->season.over && season_index(d,&game.town) < 0 && prizes_stored(d,SIGN) == 1);
    }
}

static void rent_test(void)
{
    for (int city = 0; city < 2; ++city) for (int fast = 0; fast < 2; ++fast) {
        february(false,city);
        CHECK(season_task_start(d,14));
        // Compare one-tick frames against groups of five across a job pickup
        // boundary, with the panel open. No second clock on the UI path.
        int ticks = day_job(d,PATRICK).ticks;
        day_advance_meal(d,ticks-12,fast,0);
        FirstDay single = *d;
        for (int i = 0; i < 15; ++i) day_advance_meal(&single,1,fast,0);
        for (int i = 0; i < 3; ++i) {
            season_live(&game,5,false);
            day_advance_meal(d,5,fast,0);
        }
        CHECK(day_job(d,PATRICK).phase == WORK_READY && !memcmp(&single.season,&d->season,sizeof d->season));
        click((Vector2){260,405});
        CHECK(season_task_claim(&single,PATRICK,NULL));
        CHECK(d->season.count == 50 && single.season.count == 50 && single.kitchen.xp == d->kitchen.xp);
        press(KEY_ESCAPE);
        int index = season_index(d,&game.town);
        story_click(&game,index);
        CHECK(strstr(game.message,"rent") && !strstr(game.message,"Heart"));
        CHECK(d->season.loading == 4500*SIM_HZ-ticks-3);
        day_advance_meal(d,d->season.loading-1,fast,0);
        CHECK(!d->season.loaded && d->season.loading == 1);
        day_advance_meal(d,1,fast,0);
        CHECK(d->season.loaded);
        d->kitchen.xp = INT_MAX;
        story_click(&game,index);
        CHECK(d->season.loaded && strstr(game.message,"Wallet full"));
        d->kitchen.xp = single.kitchen.xp;
        int coins = d->kitchen.coins;
        story_click(&game,index);
        CHECK(!d->season.loaded && d->season.count == 50 && d->kitchen.coins == coins+75 &&
              d->kitchen.xp == single.kitchen.xp+4);
        CHECK(!strstr(game.message,"Heart") && !game.winter.due && game.cue == CUE_COLLECT);
        story_click(&game,index);
        CHECK(d->kitchen.coins == coins+75);
    }
}

// Exercise the signed map, its saved ID for the temporary building, and
// the same worker's clock across three separate disposable slots.
static void outskirts_test(void)
{
    for (int slot = 0; slot < SAVE_COUNT; ++slot) {
        town(20270201,false);
        d->kitchen.coins = 1000000;
        d->sectors = 0xffff;
        game.city = city_import(d,12);
        CityQuote q;
        CHECK(game.city && city_attach(game.city,d));
        CHECK(city_quote(game.city,(Cell){-1,1},&q) && city_purchase(game.city,q));
        CHECK(city_quote(game.city,(Cell){BOARDWALK_COLUMN,1},&q) && city_purchase(game.city,q));
        CHECK(day_town(d,&game.town));
        season_told(d);
        Object site = {BUBBLE_STAND,0,0};
        for (int i = 0; i < 72; ++i) {
            site = (Object){BUBBLE_STAND,-9+i%9,9+i/9};
            if (city_check_story(game.city,&game.town,site,-1,0) == PLACE_OK) break;
        }
        CHECK(season_place(d,&game.town,site) && story_layout_changed(&game,site.kind));
        season_told(d);
        open_panel_for_test();
        season_earn(d,3000);
        click(tile(10,13));
        CHECK(strstr(game.message,"free on the boardwalk") && d->season_kept.rides == 1);
        click((Vector2){630,323});
        CHECK(season_task(d,PATRICK) == shifts+14);
        int ticks = day_job(d,PATRICK).ticks;
        day_advance_meal(d,ticks-1,slot != 0,0);
        CHECK(day_job(d,PATRICK).ticks == 1);
        const char *path = TextFormat("season-panel-test.town%d",slot+1);
        City *loaded = NULL;
        CHECK(city_slot_save(game.city,path) && city_slot_load(&loaded,path,11) && !remove(path));
        city_free(game.city);
        game_init(&game);
        game.mode = STORY;
        game.city = loaded;
        CHECK(city_attach(loaded,d) && day_town(d,&game.town) && city_validate_layout(loaded,&game.town));
        game.local_date = 20270201;
        story_camera(&game.camera);
        story_neighbors(&game);
        season_opened(&game);
        CHECK(season_claimed(d,10) && d->season.x == site.x && day_job(d,PATRICK).ticks == 1);
        open_panel_for_test();
        press(KEY_ESCAPE);
        open_panel_for_test();
        CHECK(day_job(d,PATRICK).ticks == 1 && d->season.count == 3000);
        day_advance_meal(d,1,slot != 0,0);
        CHECK(day_job(d,PATRICK).phase == WORK_READY);
        click((Vector2){260,405});
        CHECK(!season_task(d,PATRICK) && d->season.count == 3050);
        game.local_date = 20270301;
        season_live(&game,1,false);
        CHECK(d->season.closed && city_at(loaded,(Cell){site.x,site.y}));
        press(KEY_ESCAPE);
        season_live(&game,1,false);
        CHECK(d->season.over && !city_at(loaded,(Cell){site.x,site.y}) && city_validate_layout(loaded,&game.town));
    }
}

// Find the real HUD target, including the layout's adjustments for nearby
// pickups. The timer is inside the map, away from the town event button.
static Vector2 activity_target(ActionType type, int who)
{
    for (int y = 124; y < 548; y += 24) for (int x = 160; x < 1176; x += 24) {
        Vector2 at = {x,y};
        Action a = hit(at);
        if (a.type == type && a.value == who) return at;
    }
    CHECK(!"Missing event activity");
    return (Vector2){0};
}

static Image claim_frame(Viewport view, int who, Vector2 at)
{
    game.pointer = viewport_pointer(view,(Vector2){at.x*view.scale,at.y*view.scale});
    Action hover = menus(&game,&art,false);
    CHECK(hover.type == ACT_SEASON_CLAIM && hover.value == who);
    BeginDrawing();
    ClearBackground(UI_SEA);
    BeginMode2D((Camera2D){.zoom=view.scale});
    Action drawn = menus(&game,&art,true);
    EndMode2D();
    Image frame = LoadImageFromScreen();
    EndDrawing();
    CHECK(drawn.type == hover.type && drawn.value == who);
    CHECK(frame.width == view.width && frame.height == view.height && frame.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return frame;
}

static void exit_test(Viewport view, bool second_turn, int who, int facing)
{
    february(second_turn,true);
    press(KEY_ESCAPE);
    int task = (second_turn ? 0 : 11)+(who == KRABS ? 6 : 0);
    CHECK(season_task_start(d,task));
    if (facing) {
        game.hovered = season_index(d,&game.town);
        editor_action(&game,(Action){ACT_FLIP,0});
        press(KEY_ENTER);
    }
    // Reload with the worker inside. Both the timer and the first step
    // must use the restored door, even when the site has a different width.
    const char *path = "season-panel-exit.town1";
    CHECK(city_slot_save(game.city,path));
    city_free(game.city);
    game.city = NULL;
    CHECK(city_slot_load(&game.city,path,11) && !remove(path));
    CHECK(city_attach(game.city,d) && day_town(d,&game.town) && city_validate_layout(game.city,&game.town));
    story_neighbors(&game);
    walk_reset(&game);
    walk_step(&game,3*TRIP_LIMIT);
    Walker *w = &game.walkers[who];
    int site = season_index(d,&game.town);
    CHECK(site >= 0 && w->at_work && w->venue == EVENT_VENUE);
    CHECK(d->season.facing == facing && game.town.flipped[site] == facing);
    Vector2 door = building_door(game.town.objects[site],game.town.flipped[site]);
    CHECK(w->position.x == door.x && w->position.y == door.y);
    // Keep the stand in view with both home doors off screen.
    game.camera = (TownCamera){project(23,20),ZOOM_MAX};
    activity_target(ACT_SEASON,who);

    // The cutoff stops the job, but the standing site still owns its pickup.
    open_panel_for_test();
    game.local_date = second_turn ? 20280301 : 20270301;
    season_live(&game,1,false);
    CHECK(d->season.closed && season_index(d,&game.town) == site && day_job(d,who).phase == WORK_READY);
    CHECK(d->season.facing == facing);
    press(KEY_ESCAPE);
    activity_target(ACT_SEASON_CLAIM,who);
    season_live(&game,1,false);
    CHECK(d->season.over && !d->season.facing && season_index(d,&game.town) < 0 && game.panel == NO_PANEL);

    int lot = day_home_lot(who), home = lot < 0 ? 0 : day_lot_index(d,lot);
    CHECK((lot < 0) == (who == KRABS) && home >= 0);
    door = building_door(game.town.objects[home],game.town.flipped[home]);
    game.camera = (TownCamera){project(13,18),ZOOM_HOME};
    game.camera.center.y -= 50;
    int xp = d->kitchen.xp, hearts = d->season.count;
    Action claim = {0};
    Vector2 restaurant = {0}, at = {0};
    for (int i = 0; i < DOOR_TICKS; ++i) {
        walk_step(&game,1);
        CHECK(w->phase == EXIT_HOUSE && !w->at_work && w->venue == EVENT_VENUE);
        if (!i) CHECK(w->position.x == door.x && w->position.y == door.y);
        w->venue = -1;
        if (!i) restaurant = activity_target(ACT_SEASON_CLAIM,who);
        CHECK(hit(restaurant).type == ACT_SEASON_CLAIM);
        // Compare every pixel of the real HUD with the same frame at the
        // explicit home door. Mr. Krabs really does live at the restaurant.
        w->venue = lot < 0 ? -1 : lot+1;
        if (!i) at = activity_target(ACT_SEASON_CLAIM,who);
        Image expected = claim_frame(view,who,at);
        w->venue = EVENT_VENUE;
        Image shown = claim_frame(view,who,at);
        CHECK(!memcmp(expected.data,shown.data,(size_t)4*view.width*view.height));
        UnloadImage(expected);
        UnloadImage(shown);
        if (who != KRABS) CHECK(hit(restaurant).type != ACT_SEASON_CLAIM);
        claim = hit(at);
        CHECK(claim.type == ACT_SEASON_CLAIM && claim.value == who);
    }
    CHECK(d->kitchen.xp == xp && d->season.count == hearts);
    story_action(&game,claim);
    story_action(&game,claim);
    CHECK(!season_task(d,who) && d->kitchen.xp == xp+11 && d->season.count == hearts+50 && day_valid(d));
    walk_step(&game,2);
    CHECK(!w->venue);
}

static void capture(const char *folder, const char *name, int width)
{
    Viewport view = viewport_fit(width,width*9/16);
    Action before = menus(&game,&art,false);
    FirstDay state = *d;
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(UI_SEA);
    BeginMode2D((Camera2D){.zoom=view.scale});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    Action drawn = menus(&game,&art,true);
    EndMode2D();
    Image shot = LoadImageFromScreen();
    EndDrawing();
    CHECK(shot.width == width && shot.height == width*9/16);
    CHECK(before.type == drawn.type && before.value == drawn.value);
    CHECK(!memcmp(&state,d,sizeof state));
    if (d->season.id == SEASON_SWEETHEARTS) {
        // Check the actual lights as well as the interpolation and hit test.
        for (int i = 0; i < 15; ++i) {
            Color dot = GetImageColor(shot,tile(i,15).x*view.scale,626*view.scale);
            bool lit = dot.g > 180 && dot.r > 90;
            CHECK(lit == (d->season.count >= fair[i].count));
        }
    }
    if (folder) CHECK(ExportImage(shot,TextFormat("%s/%s-%d.png",folder,name,width)));
    UnloadImage(shot);
}

static void pictures(const char *folder, int width)
{
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(width,width*9/16,"Season panel");
    if (!IsWindowReady()) exit(77);
    CHECK(art_load(&art));
    Viewport view = viewport_fit(width,width*9/16);
    for (int turn = 0; turn < 2; ++turn) {
        for (int facing = 0; facing <= 1; ++facing) {
            exit_test(view,turn,SPONGEBOB,facing);
            exit_test(view,turn,KRABS,facing);
        }
    }
    february(false,false);
    all_helpers();
    CHECK(outfit_earn(d,OUTFIT_CUPID) && outfit_wear(d,SPONGEBOB,OUTFIT_CUPID));
    d->season.count = 150;
    capture(folder,"story-shift",width);
    for (int i = 0; i < 6; ++i) press(KEY_RIGHT);
    capture(folder,"last",width);
    february(true,true);
    game.pointer = tile(2,15);
    for (int i = 149; i <= 151; ++i) {
        d->season.count = i;
        capture(folder,i == 149 ? "below" : i == 150 ? "tied" : "above",width);
    }
    season_earn(d,8000-d->season.count);
    season_told(d);
    game.pointer = tile(14,15);
    capture(folder,"rides",width);
    d->rides_built = 2;
    capture(folder,"duplicate",width);
    d->kitchen.coins = INT_MAX;
    capture(folder,"wallet",width);
    town(20271031,false);
    season_told(d);
    open_panel_for_test();
    d->season.count = 270;
    game.pointer = tile(4,18);
    capture(folder,"order",width);
    click(game.pointer);
    capture(folder,"storage",width);
    click(menu_button);
    CHECK(game.season_menu);
    press(KEY_ESCAPE);
    CHECK(game.panel == SEASON_PANEL && !game.season_menu);
    town(20270602,false);
    place();
    open_panel_for_test();
    d->season.count = 1500;
    game.pointer = tile(7,10);
    capture(folder,"wardrobe",width);
    game.local_date = 20270624;
    season_live(&game,1,false);
    capture(folder,"closed",width);
    town(20261201,false);
    season_told(d);
    open_panel_for_test();
    capture(folder,"empty",width);
    city_free(game.city);
    game.city = NULL;
    art_unload(&art);
    CloseWindow();
}

int main(int argc, char **argv)
{
    CHECK(argc == 1 || (argc == 3 && !strcmp(argv[1],"--pictures")));
    SetTraceLogLevel(LOG_WARNING);
    viewport_fit(VIEW_W,VIEW_H);
    tasks();
    const int prices[] = {60,120,180,240,270,300,315,345,360,420,480,540,600,720,840,960,1080,1200};
    for (int i = 0; i < 18; ++i)
        fall[halloween_track[i]] = (SeasonReward){.count=prices[i],.kind=i == 4 ? HAMMOCK : fair[i%10].kind};
    roster_test();
    stale_test();
    first_placement_test();
    placement_retry_test();
    rewards_test();
    ordered_test();
    conversation_test();
    return_test();
    games_test();
    midnight_test();
    rent_test();
    outskirts_test();
    city_free(game.city);
    game.city = NULL;
    pictures(argc == 3 ? argv[2] : NULL,1280);
    pictures(argc == 3 ? argv[2] : NULL,640);
    return 0;
}
