/* HEX-791: screen-coordinate presses through the trial menu. The host supplies
 * the map, conversation and visitor callbacks. No save path or audio device. */
#include "ui/toy_menu.h"
#include "ui/widgets.h"
#include "core/level.h"
#include "core/selling.h"
#include "editor.h"
#include "render/boardwalk.h"
#include "render/scenery.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Game game;
static Art art;
static ToyWorld w;
static ToyQuests q;
static ToyMenu menu;
static Viewport view;
static bool trace, probe, graphics, quick;
static const char *pictures;
static int seed, presses, repeats, actions, served, frames;
static FirstDay *const day = &game.day;
static ToyKitchen *const k = &q.kitchen;

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s (width %d seed %d goal %d row %d serial %u press %d)\n", \
            __FILE__,__LINE__,#expr,view.width,seed,q.goal,q.line,k->serial,presses); exit(1); \
} } while (0)
#define SAME(x,y) (memcmp(&(x),&(y),sizeof(x)) == 0)

// Inspect the ink drawn by the game widgets, omitting outline and shadow passes.
static struct { char text[180]; Rectangle ink; } lines[160];
static int written;
static bool reading;
static void record(Font f, const char *text, Vector2 at, float size, float gap, Color tint)
{
    DrawTextEx(f,text,at,size,gap,tint);
    if (!reading || tint.r == UI_INK.r) return;
    Vector2 extent = MeasureTextEx(f,text,size,gap);
    Rectangle ink = {at.x,at.y+.18f*size,extent.x,.64f*size};
    CHECK(written < 160 && size >= 16 && ink.x >= 60 && ink.y >= 10 &&
          ink.x+ink.width <= 1220 && ink.y+ink.height <= 684);
    for (int i = 0; i < written; ++i) {
        if (!CheckCollisionRecs(ink,lines[i].ink)) continue;
        fprintf(stderr,"%s overlaps %s\n",text,lines[i].text);
        CHECK(false);
    }
    lines[written].ink = ink;
    snprintf(lines[written++].text,sizeof lines[0].text,"%s",text);
}
#define DrawTextEx record
#include "ui/widgets.c"
#undef DrawTextEx

static int says(const char *text)
{
    int total = 0;
    for (int i = 0; i < written; ++i) total += strstr(lines[i].text,text) != NULL;
    return total;
}

static bool shot(const char *name)
{
    if (!graphics || (seed != 165 && !(seed == 4 && name && strstr(name,"surplus")))) return false;
    Vector2 pointer = game.pointer;
    game.pointer = (Vector2){-1,-1};
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    written = 0;
    reading = true;
    toy_menu_panel(&menu,&q,&w,&game,&art,true);
    reading = false;
    EndMode2D();
    if (pictures && name) {
        Image image = LoadImageFromScreen();
        CHECK(image.width == view.width && image.height == view.height);
        CHECK(ExportImage(image,TextFormat("%s/%s-%d-%dx.png",pictures,name,view.width,game.fast ? 20 : 1)));
        UnloadImage(image);
    }
    EndDrawing();
    game.pointer = pointer;
    ++frames;
    if (menu.open) CHECK(says("Recipes   ") && says("Finish orders"));
    else CHECK(says("Holiday kitchen") || says("Finish orders"));
    return true;
}

static void step(int ticks)
{
    CHECK(ticks >= 0);
    day_production_step(day,ticks,game.fast);
    toy_quest_step(&q,&w,ticks,!menu.open);
    game.clock.ticks += ticks;
    CHECK(toy_quests_valid(&q));
}

static ToyPress ticket(void) { return toy_press(&q,&w); }

static void site(ToyPlacement event, int did)
{
    ToyPress confirm = ticket();
    CHECK(!menu.open && toy_site(&q,&w,confirm,event,did));
    CHECK(!toy_site(&q,&w,confirm,event,did));
    if (q.build_ticks) {
        step(q.build_ticks);
        CHECK(toy_site(&q,&w,ticket(),TOY_FINISH,did));
    }
}

static void setup(int number, int speed)
{
    seed = number;
    presses = repeats = actions = served = 0;
    menu = (ToyMenu){0};
    q = (ToyQuests){0};
    game_init(&game);
    game.mode = STORY;
    game.sky_ticks = 300*SIM_HZ;
    game.local_date = 20270106;
    game.fast = speed == 20;
    game.walk_seed = 1357;
    game.winter = (Winter){.snow=true,.flurry=1};
    day_init(day);
    day->kitchen.coins = 25000;
    CHECK(day_town(day,&game.town) && day_build(day,&game.town,(Object){PINEAPPLE,11,22}));
    day->harvests = 63;
    day->kitchen.stock[BURGER] = 1;
    CHECK(day_build(day,&game.town,(Object){DAVE_HOME,20,21}) && day_deliver(day,DAVE,0,NULL));
    CHECK(day_build(day,&game.town,(Object){BAKERY,20,9}) && day_expand(day,1));
    CHECK(day_start_clearing(day,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(day,&game.town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(day,&game.town,(Object){MOAI,10,1}));
    day->kitchen.xp = 1875;
    day->kitchen.coins = 18000;
    day->random = 0x9e3779b9u ^ seed;
    CHECK(season_date(day,game.local_date) == SEASON_STARTED);
    season_told(day);
    CHECK(day_valid(day) && day_town(day,&game.town) && town_level(day->kitchen.xp).number == 8);
    if (game.fast) {
        game.city = city_import(day,11);
        CHECK(game.city && city_attach(game.city,day));
    }
    story_camera(&game.camera);
    story_neighbors(&game);
    w = (ToyWorld){.day=day,.town=&game.town,.city=game.city,.today=game.local_date,.left=86400*SIM_HZ};
    for (int i = 0; i < TOY_PRODUCTS; ++i) CHECK(!k->stock[i]);
    CHECK(!day_built(day,JUICE_LOT) && !day_recipe(day,APPLE) && toy_begin(&q,&w));
}

// The same physical pixel is pressed and released on consecutive input frames.
static ToyReply edge(int x, int y, bool down, bool up)
{
    Vector2 pixel = {floorf(view.x+x*view.scale),floorf(view.y+y*view.scale)};
    game.pointer = viewport_pointer(view,pixel);
    if (down && !probe) {
        ++presses;
        if (q.goal == 2092 && !q.line) ++repeats;
    }
    return toy_menu_update(&menu,&q,&w,&game,&art,(ToyMenuInput){down,up,false});
}

static ToyReply click(int x, int y, ToyControl expected, int did)
{
    int goal = q.goal, line = q.line;
    ToyKitchen before = *k;
    FirstDay old = *day;
    CHECK(!edge(x,y,true,false).button.control);
    CHECK(SAME(before,*k) && SAME(old,*day));
    if ((expected >= TM_START && expected <= TM_RETRY) || expected >= TM_PREPARE) {
        CHECK(menu.ticket.revision == q.revision && menu.ticket.serial == k->serial &&
              menu.ticket.readiness == q.readiness);
    }
    if (menu.held.control != expected || menu.held.did != did) {
        fprintf(stderr,"(%d,%d) expected %d:%d, got %d:%d\n",x,y,expected,did,menu.held.control,menu.held.did);
        CHECK(false);
    }
    // Holding over the same button must not auto-repeat.
    CHECK(!edge(x,y,false,false).button.control && SAME(before,*k) && SAME(old,*day));
    ToyReply reply = edge(x,y,false,true);
    CHECK(reply.button.control == expected && reply.button.did == did && !game.pressed);
    ToyQuests after = q;
    FirstDay paid = *day;
    CHECK(!edge(x,y,false,true).button.control && SAME(after,q) && SAME(paid,*day));
    CHECK(toy_quests_valid(&q));
    CHECK(k->serial == before.serial+reply.completed);
    if (reply.cooking.status == TOY_REFUSED && !reply.completed) CHECK(SAME(before,*k) && SAME(old,*day));
    if (reply.cooking.status == TOY_OWED) {
        CHECK(k->owed_unit == reply.button.unit && k->owed_dish == did);
        if (expected == TM_DELIVER) {
            CHECK(reply.completed == 1 && toy_stock(k,did) == toy_stock(&before,did)+1);
            CHECK(day->kitchen.xp == old.kitchen.xp+toy_recipe(did)->xp);
        } else CHECK(SAME(old,*day) && SAME(before.stock,k->stock) && before.irritable == k->irritable);
    }
    if (trace) {
        static const char *const names[] = {"none","close","order","book","recipe","finish","guest",
            "start","cancel","collect","serve","retry","restore","plant","find",
            "prepare","start-sugar","take-sugar","brittle","brittle-next","deliver"};
        printf("%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%s\t%d\t%d\t%d\t%u\t%d\t%d\t%d\t%d\t%d\t%d\t%u"
               "\t%d\t%d\t%d\t%d\t%d\t%d\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%s\n",
               view.width,game.fast ? 20 : 1,seed,probe,presses,goal,line,(int)(x*view.scale),(int)(y*view.scale),
               names[expected],did,reply.button.unit,reply.cooking.status,k->serial,day->kitchen.coins,
               day->kitchen.xp,day->jelly,reply.cooking.learned,k->learned,k->misses,k->random,
               (int)(86400*SIM_HZ-w.left),toy_stock(&before,did),toy_stock(k,did),
               k->owed_unit,k->owed_recipe,k->owed_bonus,quick ? "quick" : "manual",reply.completed,reply.spent,
               toy_stock(k,TOY_PEANUTS),toy_stock(k,TOY_SALT),toy_stock(k,9107),toy_stock(k,TOY_BRITTLE),
               k->batch[TOY_SEED].did,k->batch[TOY_SEED].ticks,k->batch[TOY_CAFE].did,k->batch[TOY_CAFE].ticks,
               menu.receipt);
    }
    if (reply.cooking.status == TOY_DONE) {
        CHECK(menu.open && (expected >= TM_PREPARE || reply.completed == 1));
        if (goal == 2092 && !probe) actions += reply.completed;
        if (expected == TM_SERVE || expected == TM_RETRY || expected == TM_DELIVER) {
            int pickup = expected == TM_DELIVER;
            Payout reward = level_rewards(old.kitchen.xp,day->kitchen.xp);
            CHECK(reply.cooking.count == 1 && toy_stock(k,did) == toy_stock(&before,did)-1+pickup);
            CHECK(day->kitchen.coins == old.kitchen.coins+reward.coins+toy_recipe(did)->coins);
            CHECK(day->kitchen.xp == old.kitchen.xp+reply.cooking.paid.xp+pickup*toy_recipe(did)->xp);
            CHECK(day->jelly == old.jelly+reward.jelly+reply.cooking.paid.jelly);
            if (did == TOY_BRITTLE && !probe) ++served;
        }
    }
    return reply;
}

static void enter(void)
{
    CHECK(!menu.open);
    click(640,654,TM_ORDER,0);
    CHECK(menu.open && menu.page == TM_ORDER);
}

static void leave(void)
{
    click(1076,638,TM_CLOSE,0);
    CHECK(!menu.open);
}

static void exchange(int scene)
{
    if (menu.open) leave();
    step(q.quiet);
    int line = toy_speak(&q,&w);
    const ToyGroup *group = toy_group(line);
    CHECK(group && group->scene == scene);
    for (; line <= group->last; ++line) CHECK(toy_ack(&q,&w,ticket(),line));
    CHECK(q.line == (scene == 2081999 ? 661 : 0) && !q.reading);
}

// Fixed anchors in design space, independent of the menu's hit-testing code.
enum { START = -1, DELIVERY = -2 };
static ToyReply use(int row, ToyControl button, int did)
{
    int x = row == DELIVERY ? 640 : row == START ? 292 : 1090;
    int y = row == DELIVERY ? 162 : row == START ? 492 : 278+108*row;
    ToyReply r = click(x,y,button,did);
    CHECK(r.cooking.status == TOY_DONE);
    return r;
}

static void ready(int did)
{
    ToyBatch job = k->batch[toy_recipe(did)->station];
    CHECK(job.did == did);
    step(job.ticks);
}

static void make(int row, int did)
{
    use(row,TM_START,did);
    ready(did);
    use(row,TM_COLLECT,did);
}

static void plant(int row, int did)
{
    int coins = day->kitchen.coins;
    click(row == START ? 292 : 1090,row == START ? 492 : 278,TM_PLANT,did);
    CHECK(!menu.open && day->kitchen.coins == coins);
    site(TOY_PURCHASE,did);
    enter();
    ready(did);
}

typedef struct {
    FirstDay day;
    ToyWorld world;
    ToyQuests quests;
    ToyMenu menu;
    SimClock clock;
    bool parent_probe;
} Fork;

static Fork branch(void)
{
    CHECK(!menu.held.control);
    bool parent = probe;
    probe = true;
    return (Fork){*day,w,q,menu,game.clock,parent};
}

static void restore(const Fork *f)
{
    *day = f->day;
    w = f->world;
    q = f->quests;
    menu = f->menu;
    game.clock = f->clock;
    toy_menu_interrupt(&menu,&q,&game);
    probe = f->parent_probe;
}

// Jump directly between aliases without a frame in the gap. A small motion
// within each original control must still deliver its unchanged action.
static void aliases(ToyControl control, int did, const int at[3][2])
{
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) {
        Fork f = branch();
        edge(at[i][0],at[i][1],true,false);
        CHECK(menu.held.control == control && menu.held.did == did && !menu.held.unit);
        ToyButton result = edge(at[j][0]+(i == j ? 12 : 0),at[j][1],false,true).button;
        CHECK(!game.pressed && !menu.held.control && SAME(*day,f.day) && SAME(*k,f.quests.kitchen));
        if (i == j) CHECK(!menu.open && result.control == control && result.did == did && !result.unit);
        else CHECK(menu.open && !result.control && SAME(q,f.quests));
        restore(&f);
    }
}

static void blocked(void)
{
    probe = true;
    ToyKitchen before = *k;
    int coins = day->kitchen.coins;
    click(292,492,TM_NONE,0); // Missing ingredients
    w.coins_held = coins-1;
    click(1090,494,TM_NONE,0);
    w.coins_held = 0;
    edge(1090,494,true,false);
    CHECK(menu.held.control == TM_START);
    CHECK(!edge(1090,386,false,true).button.control); // Released over Sugar
    edge(1090,494,true,false);
    --w.today;
    edge(1090,494,false,false);
    CHECK(!game.pressed && !menu.held.control);
    ++w.today;
    CHECK(!edge(1090,494,false,true).button.control);
    edge(1090,494,true,false);
    edge(1090,386,false,false); // Pass over a different control and come back.
    CHECK(!edge(1090,494,false,true).button.control);
    edge(1090,494,true,false);
    toy_menu_interrupt(&menu,&q,&game);
    CHECK(!edge(1090,494,false,true).button.control);
    CHECK(SAME(*k,before) && day->kitchen.coins == coins);
    if (!quick && seed == 165) {
        click(482,638,TM_BOOK,0);
        click(270,414,TM_RECIPE,TOY_BRITTLE);
        if (shot("later")) CHECK(!says("Serve Peanut Brittle") && says("Finish the Peanuts lesson") && says("Later"));
        click(1060,566,TM_NONE,0);
        click(210,638,TM_ORDER,0);
    }
    probe = false;
}

static void cookie(bool first, int unit)
{
    if (!first) make(2,TOY_CINNAMON);
    use(0,TM_START,9106);
    make(1,9107);
    use(0,TM_COLLECT,9106);
    make(START,TOY_SNICKERDOODLES);
    if (first) {
        if (shot("conversation")) CHECK(says("Conversation waiting") && says("Listen"));
        exchange(2074);
        enter();
    }
    if (unit == TOY_KRABS) {
        probe = true;
        ToyKitchen made = *k;
        edge(640,162,true,false);
        CHECK(menu.held.unit == TOY_KRABS && day_work_start(day,KRABS));
        edge(640,162,false,false);
        CHECK(!menu.held.control && !game.pressed);
        if (shot("away")) CHECK(says("Mr. Krabs is busy") && !says("Serve ("));
        day_work_abandon(day,KRABS);
        CHECK(day_idle(day,KRABS) && !edge(640,162,false,true).button.control && SAME(made,*k));
        probe = false;
        if (!quick && seed == 165) {
            Fork f = branch();
            day->kitchen.coins = INT_MAX;
            CHECK(click(640,162,TM_SERVE,TOY_SNICKERDOODLES).cooking.status == TOY_OWED);
            uint32_t roll = k->random;
            day->kitchen.coins = f.day.kitchen.coins;
            CHECK(day_work_start(day,KRABS));
            click(785,638,TM_FINISH,0);
            if (shot("krabs-owed")) CHECK(says("Mr. Krabs is busy") && !says("Make room"));
            click(640,162,TM_NONE,0);
            day_work_abandon(day,KRABS);
            CHECK(use(DELIVERY,TM_RETRY,TOY_SNICKERDOODLES).button.unit == TOY_KRABS && k->random == roll);
            restore(&f);
        }
    }
    CHECK(use(DELIVERY,TM_SERVE,TOY_SNICKERDOODLES).button.unit == unit);
}

// Closing forgets the menu selection. Reopening must still find Elf 4's
// unpaid Cheer, even when four other visitors are waiting.
static void cheer_retry(void)
{
    probe = true;
    ToyQuests original = q;
    FirstDay old = *day;
    ToyMenu selected = menu;
    day->kitchen.xp = day->jelly = INT_MAX;
    CHECK(click(640,162,TM_SERVE,TOY_CHEER).cooking.status == TOY_OWED && k->owed_unit == 3050);
    uint32_t rolled = k->random;
    leave();
    click(640,654,TM_FINISH,0);
    CHECK(!menu.guest && k->irritable == 31);
    if (shot("cheer-retry")) CHECK(says("Order for Elf 4") && says("Retry") == 1 && says("Holiday Cheer"));
    *day = old;
    CHECK(use(DELIVERY,TM_RETRY,TOY_CHEER).button.unit == 3050);
    CHECK(k->irritable == 15 && !k->owed_unit && k->random == rolled);
    q = original;
    *day = old;
    menu = selected;
    toy_menu_interrupt(&menu,&q,&game);
    probe = false;
}

static void lessons(void)
{
    exchange(2064); site(TOY_PURCHASE,9042);
    exchange(2066); site(TOY_PURCHASE,9043);
    exchange(2068); site(TOY_PURCHASE,TOY_CAFE_SITE);
    exchange(2070);
    enter();
    blocked();
    use(2,TM_START,TOY_CINNAMON);
    step(45);
    CHECK(k->batch[TOY_CAFE].ticks == 855);
    // A held cancel cannot turn into a pickup.
    probe = true;
    edge(1090,494,true,false);
    CHECK(menu.held.control == TM_CANCEL);
    ready(TOY_CINNAMON);
    CHECK(!edge(1090,494,false,true).button.control && !toy_stock(k,TOY_CINNAMON));
    probe = false;
    use(2,TM_COLLECT,TOY_CINNAMON);
    aliases(TM_CLOSE,0,(const int[][2]){{640,162},{1192,68},{1076,638}});
    exchange(2072);
    enter();
    cookie(true,TOY_FRAN);
    exchange(2076); site(TOY_PURCHASE,20068);
    exchange(2078);
    enter();
    shot("krabs");
    cookie(false,TOY_KRABS);
    exchange(2080);
    enter();
    plant(0,TOY_CHESTNUTS);
    use(0,TM_COLLECT,TOY_CHESTNUTS);
    exchange(2080999);
    enter();
    make(START,TOY_ROASTED);
    use(DELIVERY,TM_SERVE,TOY_ROASTED);
    exchange(2081999);
    exchange(2082);
    enter();
    for (int i = 1; i <= 5; ++i) {
        cookie(false,TOY_FRAN);
        if (!quick && shot(i == 3 ? "served" : NULL))
            CHECK(says(TextFormat("Snickerdoodles served: %d / 5",i)) && says("Served Fran"));
    }
    for (int wave = 0; wave < 2; ++wave) {
        exchange(wave ? 2086 : 2084);
        ToyPress t = ticket();
        CHECK(toy_cook(&q,&w,t,(ToyAction){TOY_HANDOFF,0,wave ? 0 : 3048,t.serial}).status == TOY_DONE);
        enter();
        if (wave) {
            CHECK(click(682,482,TM_GUEST,0).button.unit == 3050);
            if (shot("cheer")) CHECK(says("Irritable") == 5);
        }
        for (int i = 0; i < (wave ? 5 : 1); ++i) {
            make(START,TOY_CHEER);
            if (wave && !i) cheer_retry();
            ToyReply r = use(DELIVERY,TM_SERVE,TOY_CHEER);
            CHECK(!toy_irritable(k,r.button.unit) && !r.cooking.paid.coins);
            if (!i) CHECK(r.button.unit == (wave ? 3050 : 3048));
        }
    }
    exchange(2088);
    enter();
}

// Disposable fork on the last guaranteed recipe. The controller owns RNG,
// stock and rewards. The menu may only retry the same dish and recipient.
static void debt(void)
{
    Fork f = branch();
    CHECK(k->misses == 2 && toy_stock(k,TOY_BRITTLE) == 1);
    for (int i = 0; i < 3; ++i) {
        edge(640,162,true,false);
        CHECK(menu.held.control == TM_SERVE);
        if (!i) w.covered = true;
        if (i == 1) w.priority = true;
        if (i == 2) toy_menu_interrupt(&menu,&q,&game);
        edge(640,162,false,false);
        w.covered = w.priority = false;
        CHECK(!edge(640,162,false,true).button.control && SAME(*k,f.quests.kitchen));
    }
    day->kitchen.coins = INT_MAX;
    CHECK(click(640,162,TM_SERVE,TOY_BRITTLE).cooking.status == TOY_OWED);
    ToyKitchen owed = *k;
    CHECK(owed.owed_unit == TOY_FRAN && owed.owed_recipe && owed.owed_bonus);
    CHECK(toy_stock(k,TOY_BRITTLE) == 1 && k->learned == f.quests.kitchen.learned);
    CHECK(click(640,162,TM_RETRY,TOY_BRITTLE).cooking.status == TOY_OWED && SAME(*k,owed));
    use(0,TM_START,TOY_PEANUTS);
    ready(TOY_PEANUTS);
    use(1,TM_START,TOY_SALT);
    leave();
    site(TOY_STORE,TOY_CAFE_SITE);
    step(900);
    if (shot("finish-entry")) CHECK(says("Finish orders") == 1);
    click(640,654,TM_FINISH,0);
    CHECK(menu.open && k->batch[TOY_CAFE].ticks == 900);
    Fork stored = branch();
    edge(210,638,true,false);
    CHECK(edge(210,638,false,true).button.control == TM_ORDER);
    aliases(TM_RESTORE,TOY_CAFE_SITE,(const int[][2]){{1090,386},{1090,494},{292,492}});
    restore(&stored);
    if (shot("retry")) {
        CHECK(says("Retry") == 1 && says("Restore") && says("Stored") && says("Ready!"));
        CHECK(says("Unclaimed:") == 1 && says(toy_recipe(owed.owed_recipe)->name) == 1);
    }
    day->kitchen.coins = f.day.kitchen.coins-18;
    ToyReply result = use(DELIVERY,TM_RETRY,TOY_BRITTLE);
    CHECK(result.button.unit == owed.owed_unit && result.cooking.learned == owed.owed_recipe);
    CHECK(k->learned == TOY_ALL && !k->owed_recipe && !k->owed_unit && k->random == owed.random);
    CHECK(!toy_stock(k,TOY_BRITTLE) && !toy_orders_finished(&q,NULL));
    if (shot("restoration")) CHECK(!says("Retry") && says("Restore") && says("New recipe"));
    int coins = day->kitchen.coins;
    click(1090,278,TM_RESTORE,TOY_CAFE_SITE);
    CHECK(!menu.open && !(q.placed & toy_site_bit(TOY_CAFE_SITE)));
    site(TOY_RESTORE,TOY_CAFE_SITE);
    CHECK(day->kitchen.coins == coins);
    click(640,654,TM_FINISH,0);
    day->kitchen.coins = INT_MAX;
    ToyKitchen running = *k;
    CHECK(click(1090,278,TM_CANCEL,TOY_SALT).cooking.status == TOY_REFUSED);
    CHECK(SAME(running,*k) && day->kitchen.coins == INT_MAX);
    if (shot("refund")) CHECK(says("No room for a full refund"));
    Fork wait = branch();
    step(900);
    if (shot("refund-ready")) CHECK(says("Ready to collect: Salt of the Sea") && !says("running") && says("Collect"));
    CHECK(click(1090,278,TM_COLLECT,TOY_SALT).cooking.status == TOY_DONE);
    restore(&wait);
    day->kitchen.coins = coins;
    CHECK(click(1090,278,TM_CANCEL,TOY_SALT).cooking.status == TOY_DONE);
    CHECK(day->kitchen.coins == coins+10);
    CHECK(click(534,386,TM_COLLECT,TOY_PEANUTS).cooking.status == TOY_DONE);
    CHECK(toy_orders_finished(&q,NULL));
    // A ready order in storage must also lead back to placement, without
    // any pending delivery to trigger the recovery view.
    click(482,638,TM_BOOK,0);
    click(270,414,TM_RECIPE,TOY_BRITTLE);
    use(1,TM_START,TOY_SALT);
    ready(TOY_SALT);
    leave();
    site(TOY_STORE,TOY_CAFE_SITE);
    click(640,654,TM_FINISH,0);
    if (shot("stored-ready")) CHECK(says("Stored   Ready!") && says("Restore") && !says("Collect"));
    click(1090,278,TM_RESTORE,TOY_CAFE_SITE);
    site(TOY_RESTORE,TOY_CAFE_SITE);
    click(640,654,TM_FINISH,0);
    CHECK(click(1090,278,TM_COLLECT,TOY_SALT).cooking.status == TOY_DONE);
    CHECK(toy_orders_finished(&q,NULL) && toy_stock(k,TOY_SALT) == 1);
    // The real season cutoff clips an in-flight batch and cancels input.
    click(482,638,TM_BOOK,0);
    click(270,414,TM_RECIPE,TOY_BRITTLE);
    use(1,TM_START,TOY_SALT);
    edge(1090,386,true,false);
    CHECK(menu.held.control == TM_CANCEL);
    w.left = 899;
    step(1800);
    CHECK(!edge(1090,386,false,true).button.control && !game.pressed && q.phase == TOY_TIMEOUT);
    CHECK(k->batch[TOY_CAFE].ticks == 1 && !toy_orders_finished(&q,NULL));
    if (shot("paused")) CHECK(says("Orders paused until next winter."));
    restore(&f);
}

enum { CONFIRM = 1060, DECLINE = 830, HAND_OVER = 220, STRIP = 566 };

static ToyReply confirm(ToyControl control, int did, int completed, int spent)
{
    ToyReply reply = click(control == TM_DELIVER ? HAND_OVER : CONFIRM,STRIP,control,did);
    CHECK(reply.button.unit == TOY_FRAN && reply.cooking.status == TOY_DONE);
    CHECK(reply.completed == completed && reply.spent == spent);
    return reply;
}

// Keep a manual reference after every group of actions, including each wait.
// Compare all holiday stock, orders, rolls, timings and automatic level rewards.
static void compare(int i, int stage)
{
    typedef struct {
        ToyKitchen kitchen;
        int coins, xp, jelly, goal, line;
        int64_t left;
    } Sample;
    static Sample manual[34][5];
    Sample *s = &manual[i][stage];
    if (!quick) {
        *s = (Sample){*k,day->kitchen.coins,day->kitchen.xp,day->jelly,q.goal,q.line,w.left};
        return;
    }
    CHECK(SAME(s->kitchen,*k) && s->coins == day->kitchen.coins && s->xp == day->kitchen.xp);
    CHECK(s->jelly == day->jelly && s->goal == q.goal && s->line == q.line && s->left == w.left);
}

static void first_brittle(void)
{
    use(0,TM_START,TOY_PEANUTS);
    make(1,TOY_SALT);
    make(2,9107);
    ready(TOY_PEANUTS);
    use(0,TM_COLLECT,TOY_PEANUTS);
    use(0,TM_START,TOY_PEANUTS);
    if (!quick && shot("second")) CHECK(says("second batch") && !says("Start Peanuts twice"));
    ready(TOY_PEANUTS);
    use(0,TM_COLLECT,TOY_PEANUTS);
    CHECK(!toy_offer(&q,&w,TOY_BRITTLE));
    exchange(2090);
    enter();
    CHECK(town_level(day->kitchen.xp).number < 13);
    use(START,TM_START,TOY_BRITTLE);
    use(0,TM_START,TOY_PEANUTS);
    ready(TOY_BRITTLE);
    probe = true;
    click(CONFIRM,STRIP,TM_NONE,0);
    click(HAND_OVER,STRIP,TM_NONE,0);
    probe = false;
    use(START,TM_COLLECT,TOY_BRITTLE);
    if (seed == 74) CHECK(town_level(day->kitchen.xp).number == 8);
    CHECK(use(DELIVERY,TM_SERVE,TOY_BRITTLE).button.unit == TOY_FRAN);
    if (seed == 74) CHECK(town_level(day->kitchen.xp).number == 8);
    if (!quick && shot("first-recipe")) CHECK(says("Conversation waiting") && says("New recipe: Bread Pudding"));
    CHECK(q.line == 687);
    exchange(2092);
}

static void interrupted_step(void)
{
    Fork f = branch();
    int coins = day->kitchen.coins;
    for (int i = 0; i < 9; ++i) {
        edge(CONFIRM,STRIP,true,false);
        CHECK(menu.held.control == TM_PREPARE);
        switch (i) {
        case 0: w.coins_held = 1; break; // Still enough, but the quote has changed.
        case 1: --day->kitchen.coins; break;
        case 2: w.covered = true; break;
        case 3: w.priority = true; break;
        case 4: toy_menu_interrupt(&menu,&q,&game); break;
        case 5: --w.today; break;
        case 6: ++q.readiness; break;
        case 7: menu.guest = 3046; break;
        case 8: edge(640,162,false,false); break;
        }
        edge(CONFIRM,STRIP,false,false);
        CHECK(!menu.held.control && !game.pressed);
        w = f.world;
        menu.guest = f.menu.guest;
        day->kitchen.coins = coins;
        CHECK(!edge(CONFIRM,STRIP,false,true).button.control && SAME(*k,f.quests.kitchen));
    }
    // Another real controller action invalidates the pressed price and serial.
    edge(CONFIRM,STRIP,true,false);
    ToyPress t = ticket();
    CHECK(toy_cook(&q,&w,t,(ToyAction){TOY_COLLECT,TOY_PEANUTS,0,t.serial}).status == TOY_DONE);
    ToyKitchen picked = *k;
    CHECK(!edge(CONFIRM,STRIP,false,true).button.control && SAME(picked,*k) && day->kitchen.coins == coins);
    confirm(TM_PREPARE,0,2,18);
    CHECK(day->kitchen.coins == coins-18 && toy_stock(k,TOY_PEANUTS) == 1);
    restore(&f);

    f = branch();
    day->kitchen.coins = INT_MAX;
    day->kitchen.xp = 2924; // Pickup would also pay the level 10 reward.
    CHECK(click(CONFIRM,STRIP,TM_PREPARE,TOY_PEANUTS).cooking.status == TOY_REFUSED);
    CHECK(SAME(*k,f.quests.kitchen) && day->kitchen.coins == INT_MAX);
    restore(&f);

    f = branch();
    w.coins_held = coins-17;
    click(CONFIRM,STRIP,TM_NONE,0);
    if (shot("short")) CHECK(says("Need coins") && says("18 coins") && says("17 available"));
    w.coins_held = coins-18;
    confirm(TM_PREPARE,TOY_PEANUTS,3,18);
    CHECK(day->kitchen.coins == w.coins_held);
    // Waiting and holding through readiness cannot spend or collect.
    edge(CONFIRM,STRIP,true,false);
    step(900);
    w.coins_held -= 2;
    CHECK(!edge(CONFIRM,STRIP,false,true).button.control && !toy_stock(k,TOY_SALT));
    ++w.coins_held;
    click(CONFIRM,STRIP,TM_NONE,0);
    --w.coins_held;
    confirm(TM_START_SUGAR,TOY_SALT,2,2);
    CHECK(day->kitchen.coins == w.coins_held);
    use(2,TM_CANCEL,9107);
    use(0,TM_CANCEL,TOY_PEANUTS);
    CHECK(day->kitchen.coins == coins-10 && toy_stock(k,TOY_SALT) == 1 && toy_orders_finished(&q,NULL));
    restore(&f);

    f = branch();
    edge(CONFIRM,STRIP,true,false);
    toy_menu_update(&menu,&q,&w,&game,&art,(ToyMenuInput){.escape=true});
    CHECK(!menu.open && !edge(CONFIRM,STRIP,false,true).button.control);
    enter();
    edge(CONFIRM,STRIP,true,false);
    w.left = 1;
    step(1);
    CHECK(!edge(CONFIRM,STRIP,false,true).button.control && q.phase == TOY_TIMEOUT);
    CHECK(k->serial == f.quests.kitchen.serial && day->kitchen.coins == coins);
    CHECK(k->batch[TOY_SEED].did == TOY_PEANUTS && !k->batch[TOY_SEED].ticks && !k->batch[TOY_CAFE].did);
    restore(&f);
}

static void choose_next(void)
{
    Fork f = branch();
    int coins = day->kitchen.coins;
    edge(CONFIRM,STRIP,true,false);
    CHECK(!edge(DECLINE,STRIP,false,true).button.control && SAME(*k,f.quests.kitchen));
    w.coins_held = coins-7;
    click(CONFIRM,STRIP,TM_NONE,0);
    ToyReply result = click(DECLINE,STRIP,TM_BRITTLE,TOY_PEANUTS);
    CHECK(result.completed == 2 && !result.spent && !k->batch[TOY_SEED].did);
    CHECK(day->kitchen.coins == coins && k->batch[TOY_CAFE].ticks == 3600);
    Fork no_extra = branch();
    ready(TOY_BRITTLE);
    confirm(TM_DELIVER,TOY_BRITTLE,2,0);
    if (shot("no-extra")) CHECK(says("Start Peanuts for quick steps") && !says("Confirm"));
    w.coins_held = 0;
    use(0,TM_START,TOY_PEANUTS);
    ready(TOY_PEANUTS);
    confirm(TM_PREPARE,TOY_PEANUTS,3,18);
    restore(&no_extra);
    use(START,TM_CANCEL,TOY_BRITTLE);
    CHECK(toy_stock(k,TOY_PEANUTS) == 2 && toy_stock(k,TOY_SALT) == 1 && toy_stock(k,9107) == 1);
    restore(&f);

    // An over-reserved wallet blocks even a free start in the controller.
    // Keep the successful pickup; never claim that Brittle started.
    f = branch();
    w.coins_held = coins+1;
    result = click(DECLINE,STRIP,TM_BRITTLE,TOY_PEANUTS);
    CHECK(result.completed == 1 && result.cooking.status == TOY_REFUSED && !result.spent);
    CHECK(toy_stock(k,TOY_PEANUTS) == 2 && !k->batch[TOY_CAFE].did && day->kitchen.coins == coins);
    if (shot("partial")) CHECK(says("Collected: Peanuts") && says("Brittle was not started"));
    w.coins_held = 0;
    use(START,TM_START,TOY_BRITTLE);
    CHECK(!k->batch[TOY_SEED].did);
    restore(&f);

    f = branch();
    confirm(TM_BRITTLE_NEXT,TOY_PEANUTS,3,8);
    step(3600);
    use(0,TM_COLLECT,TOY_PEANUTS);
    confirm(TM_DELIVER,TOY_BRITTLE,2,0);
    CHECK(!k->batch[TOY_SEED].did && toy_stock(k,TOY_PEANUTS) == 1);
    click(HAND_OVER,STRIP,TM_NONE,0); // A second fresh press must not start a batch.
    confirm(TM_PREPARE,0,2,18);
    restore(&f);
}

static void unpaid_step(void)
{
    Fork f = branch();
    day->kitchen.xp = INT_MAX;
    CHECK(day_valid(day) && click(HAND_OVER,STRIP,TM_DELIVER,TOY_BRITTLE).cooking.status == TOY_REFUSED);
    if (shot("xp-pickup")) CHECK(says("XP limit reached") && says("still ready"));
    day->kitchen.xp -= toy_recipe(TOY_BRITTLE)->xp;
    CHECK(click(HAND_OVER,STRIP,TM_DELIVER,TOY_BRITTLE).cooking.status == TOY_OWED);
    CHECK(day->kitchen.xp == INT_MAX && toy_stock(k,TOY_BRITTLE) == 1);
    if (shot("xp-partial")) CHECK(says("Collected: Peanut Brittle") && says("Delivery unpaid") && says("XP limit reached"));
    ToyKitchen owed = *k;
    CHECK(click(640,162,TM_RETRY,TOY_BRITTLE).cooking.status == TOY_OWED && SAME(*k,owed));
    if (shot("xp-retry")) CHECK(says("XP limit reached") && says("Retry") == 1 && !says("Confirm"));
    restore(&f);

    f = branch();
    day->kitchen.coins = INT_MAX;
    CHECK(click(HAND_OVER,STRIP,TM_DELIVER,TOY_BRITTLE).cooking.status == TOY_OWED);
    owed = *k;
    CHECK(owed.owed_unit == TOY_FRAN && owed.owed_recipe == 9126 && owed.owed_bonus == 2 && owed.misses == 2);
    CHECK(owed.learned == f.quests.kitchen.learned && owed.random == 3545595154u);
    if (shot("step-owed")) CHECK(says("Collected: Peanut Brittle") && says("Delivery unpaid") && says("Retry") == 1);
    click(CONFIRM,STRIP,TM_NONE,0);
    day->kitchen.coins = INT_MAX-82;
    CHECK(click(640,162,TM_RETRY,TOY_BRITTLE).cooking.status == TOY_OWED && SAME(owed,*k));
    use(1,TM_START,TOY_SALT);
    edge(640,162,true,false);
    CHECK(menu.held.control == TM_RETRY);
    w.left = 900;
    step(1800);
    CHECK(!edge(640,162,false,true).button.control && q.phase == TOY_TIMEOUT);
    CHECK(k->owed_recipe == owed.owed_recipe && k->random == owed.random && !k->batch[TOY_CAFE].ticks);
    click(785,638,TM_FINISH,0);
    click(640,162,TM_NONE,0);
    if (shot("step-expired")) CHECK(says("Retry") == 1 && says("Orders paused") && says("Ready!"));
    leave();
    w.today = 20270107;
    CHECK(season_date(day,w.today) == SEASON_ENDED);
    if (season_untold(day)) season_told(day);
    exchange(2105);
    CHECK(q.phase == TOY_PAUSED);
    w.today = q.opened+10000;
    w.left = 86400*SIM_HZ;
    CHECK(season_date(day,w.today) == SEASON_STARTED);
    season_told(day);
    CHECK(toy_begin(&q,&w));
    click(640,654,TM_FINISH,0);
    CHECK(click(1090,278,TM_COLLECT,TOY_SALT).cooking.status == TOY_DONE);
    CHECK(use(DELIVERY,TM_RETRY,TOY_BRITTLE).cooking.learned == owed.owed_recipe);
    CHECK(day->kitchen.coins == INT_MAX-9 && !toy_stock(k,TOY_BRITTLE) && toy_orders_finished(&q,NULL));
    CHECK(k->random == owed.random && k->learned == TOY_ALL);
    click(640,162,TM_NONE,0);
    restore(&f);
}

static ToyReply repeat(int i, bool last)
{
    if (quick && i == 2 && seed == 165) interrupted_step();
    if (quick && i == 2 && shot("prepare"))
        CHECK(says("1/5") && says("Collect Peanuts. Start Peanuts + Salt.") && says("18 coins") && says("Order for Fran"));
    if (quick) confirm(TM_PREPARE,TOY_PEANUTS,3,18);
    else {
        use(0,TM_COLLECT,TOY_PEANUTS);
        use(0,TM_START,TOY_PEANUTS);
        use(1,TM_START,TOY_SALT);
    }
    CHECK(k->batch[TOY_SEED].ticks == 3600 && k->batch[TOY_CAFE].ticks == 900);
    compare(i,0);
    if (quick && i == 2 && shot("waiting")) CHECK(says("Wait 0:30") && says("Started Salt (10 coins)"));
    step(900);
    if (quick && i == 2 && shot("salt")) CHECK(says("2/5") && says("Collect Salt. Start Sugar.") && says("2 coins"));
    if (quick) confirm(TM_START_SUGAR,TOY_SALT,2,2);
    else {
        use(1,TM_COLLECT,TOY_SALT);
        use(2,TM_START,9107);
    }
    compare(i,1);
    step(900);
    if (quick && i == 2 && shot("sugar")) CHECK(says("3/5") && says("Collect Sugar.") && says("0 coins"));
    if (quick) confirm(TM_TAKE_SUGAR,9107,1,0);
    else use(2,TM_COLLECT,9107);
    compare(i,2);
    CHECK(k->batch[TOY_SEED].ticks == 1800 && !toy_offer(&q,&w,TOY_BRITTLE));
    if (i == 3 && shot("missing")) {
        CHECK(says("Need: Peanuts × 1") && says("Seed Store") && says("Milk & Cookie Cafe"));
        CHECK(says("1:00 left") && says("0:30") == 2 && says("Have 1   Use 2"));
    }
    if (i == 3) {
        probe = true;
        click(292,492,TM_NONE,0);
        click(640,162,TM_NONE,0);
        click(CONFIRM,STRIP,TM_NONE,0);
        click(DECLINE,STRIP,TM_NONE,0);
        probe = false;
    }
    step(1800);
    if (quick && i == 2 && seed == 165) choose_next();
    if (quick && i == 2 && shot("choice"))
        CHECK(says("4/5") && says("Start next Peanuts?") && says("Yes: 8 coins") && says("No: 0 coins"));
    if (quick && last && shot("last")) CHECK(says("Guaranteed on the next") && !says("Yes:") && says("0 coins"));
    if (quick) confirm(last ? TM_BRITTLE : TM_BRITTLE_NEXT,TOY_PEANUTS,last ? 2 : 3,last ? 0 : 8);
    else {
        use(0,TM_COLLECT,TOY_PEANUTS);
        CHECK(toy_offer(&q,&w,TOY_BRITTLE));
        use(START,TM_START,TOY_BRITTLE);
        if (!last) use(0,TM_START,TOY_PEANUTS);
    }
    CHECK(k->batch[TOY_CAFE].ticks == 3600 && k->batch[TOY_SEED].ticks == (last ? 0 : 3600));
    compare(i,3);
    if (i == 8 && shot("parallel")) CHECK(says("2:00 left") == 2);
    step(3600);
    if (quick && i == 2 && shot("deliver"))
        CHECK(says("5/5") && says("Collect Brittle. Serve Fran.") && says("0 coins") && says("Collect & serve"));
    if (i == 7 && shot("ready")) CHECK(says("Collect") >= 2);
    if (quick) {
        if (last && seed == 165) unpaid_step();
        return confirm(TM_DELIVER,TOY_BRITTLE,2,0);
    }
    use(START,TM_COLLECT,TOY_BRITTLE);
    if (last && seed != 74) {
        if (shot("guarantee")) CHECK(says("10 / 11") && says("Guaranteed on the next") && says("Serve (1)"));
        debt();
    }
    return use(DELIVERY,TM_SERVE,TOY_BRITTLE);
}

static void discoveries(void)
{
    bool early = seed == 4 || seed == 55;
    int total = early ? 25 : seed == 165 ? 28 : seed == 192 ? 33 : 26;
    first_brittle();
    int64_t start = w.left;
    enter();
    for (int i = 2; i <= total; ++i) {
        int missing = TOY_ALL^k->learned;
        bool last = !(missing & (missing-1)) && k->misses == 2;
        int misses = k->misses;
        ToyReply r = repeat(i,last);
        compare(i,4);
        CHECK(r.button.unit == TOY_FRAN && menu.open && menu.page == TM_ORDER);
        CHECK(r.cooking.learned ? !k->misses : k->misses == misses+1);
        if (seed == 192) CHECK(!!r.cooking.learned == (i%3 == 0));
        CHECK(k->misses <= 2 && (k->learned == TOY_ALL) == (i == total));
        if (seed == 165 && i == 25) CHECK(r.cooking.learned == 9127 && r.cooking.paid.jelly == 3);
        CHECK(last == (!early && i == total));
        if (i == total && shot("learned")) CHECK(says("11 / 11") && says("New recipe"));
    }
    CHECK(served == total && actions == 11*(total-1)-!early);
    CHECK(repeats == 1+(quick ? 5*(total-1) : actions));
    if (quick) CHECK(100*repeats <= 55*(actions+1));
    CHECK(start-w.left == (total-1)*240*SIM_HZ);
    CHECK(k->serial == (unsigned)(actions+100) && q.goal == 2092111);
    CHECK(!day_built(day,JUICE_LOT) && !day_recipe(day,APPLE));
    if (early) {
        CHECK(k->batch[TOY_SEED].did == TOY_PEANUTS && !k->batch[TOY_SEED].ticks && !toy_stock(k,TOY_PEANUTS));
        if (shot("surplus")) CHECK(says("Peanuts ready in Finish orders") && says("New recipe") && says("11 / 11"));
        click(785,638,TM_FINISH,0);
        if (shot("surplus-finish")) CHECK(says("Ready!") && says("Collect") && says("Seed Store"));
        CHECK(click(534,386,TM_COLLECT,TOY_PEANUTS).cooking.status == TOY_DONE);
        click(210,638,TM_ORDER,0);
        CHECK(toy_stock(k,TOY_PEANUTS) == 1);
    }
    CHECK(toy_orders_finished(&q,NULL));
    plant(START,TOY_CRANBERRIES);
    int fruit = use(START,TM_COLLECT,TOY_CRANBERRIES).cooking.count;
    CHECK((fruit == 3 || fruit == 4) && (seed != 165 || fruit == 4) && (seed != 192 || fruit == 3));
    CHECK(k->serial == (unsigned)(actions+102+early) && q.goal == 2094 && toy_orders_finished(&q,NULL));
    CHECK(presses == repeats+125+3*early);
}

static void toast(void)
{
    int slot = job_slot(OVEN,0);
    CHECK(day_start(day,slot,TOAST));
    step(game.fast ? 45 : 900);
    CHECK(day_collect(day,slot));
}

static void optional(void)
{
    probe = true;
    exchange(2094);
    enter();
    click(482,638,TM_BOOK,0);
    if (shot("book")) CHECK(says("Bread Pudding") && says("Sugar Plum"));
    click(1010,414,TM_RECIPE,9126);
    if (shot("fudge")) CHECK(says("Marshmallow") && says("Level 13"));
    click(482,638,TM_BOOK,0);
    click(640,414,TM_RECIPE,9120);
    if (shot("cider")) CHECK(says("Apple") && says("Locked") && says("Juice Bar"));
    click(292,492,TM_NONE,0);
    click(482,638,TM_BOOK,0);
    click(270,520,TM_RECIPE,TOY_CRANBERRIES);
    ready(TOY_CRANBERRIES);
    use(START,TM_COLLECT,TOY_CRANBERRIES);
    CHECK(toy_stock(k,TOY_CRANBERRIES) >= 6 && toy_orders_finished(&q,NULL));
    click(482,638,TM_BOOK,0);
    click(640,255,TM_RECIPE,9104);
    CHECK(day_credit(day,(Payout){.xp=4775-day->kitchen.xp}));
    click(768,294,TM_FIND,recipes[TOAST].did);
    CHECK(!menu.open);
    for (int i = 0; i < 3; ++i) toast();
    enter();
    click(482,638,TM_BOOK,0);
    click(640,255,TM_RECIPE,9104);
    for (int i = 0; i < 2; ++i) {
        int did = i ? 9117 : 9107, x = i ? 768 : 1116, y = i ? 402 : 294;
        CHECK(click(x,y,TM_START,did).cooking.status == TOY_DONE);
        ready(did);
        CHECK(click(x,y,TM_COLLECT,did).cooking.status == TOY_DONE);
    }
    w.toast_held = 1;
    toy_menu_interrupt(&menu,&q,&game);
    CHECK(!toy_offer(&q,&w,9104));
    click(292,492,TM_NONE,0);
    if (shot("reserved")) CHECK(says("2 free   Use 3") && says("Need: Toast × 1"));
    w.toast_held = 0;
    toy_menu_interrupt(&menu,&q,&game);
    edge(292,492,true,false);
    CHECK(menu.held.control == TM_START);
    w.toast_held = 1;
    toy_menu_interrupt(&menu,&q,&game);
    w.toast_held = 0;
    CHECK(!edge(292,492,false,true).button.control && day->kitchen.stock[TOAST] == 3);
    use(START,TM_START,9104);
    CHECK(!day->kitchen.stock[TOAST]);
    click(785,638,TM_FINISH,0);
    if (shot("pudding")) CHECK(says("24:00 left") && says("Bread Pudding") && !says("Chestnut Tree"));
    int limit = city_stock_limit(w.city,day,TOAST);
    for (int i = 0; i < limit-2; ++i) toast();
    CHECK(click(1090,386,TM_CANCEL,9104).cooking.status == TOY_REFUSED);
    CHECK(k->batch[TOY_BAKERY].ticks && day->kitchen.stock[TOAST] == limit-2);
    CHECK(day_sell(day,TOAST,1));
    CHECK(click(1090,386,TM_CANCEL,9104).cooking.status == TOY_DONE);
    CHECK(day->kitchen.stock[TOAST] == limit && toy_orders_finished(&q,NULL));
    CHECK(toy_stock(k,9107) == 1 && toy_stock(k,9117) == 1 && day_valid(day));
    toy_menu_update(&menu,&q,&w,&game,&art,(ToyMenuInput){.escape=true});
    CHECK(!menu.open && !game.pressed);
    probe = false;
}

static void play(int number, int speed, bool shortcut)
{
    quick = shortcut;
    setup(number,speed);
    FirstDay before = *day;
    lessons();
    discoveries();
    CHECK(day_valid(day) && SAME(before.wishes,day->wishes) && before.random == day->random);
    CHECK(SAME(before.kitchen.stock,day->kitchen.stock) && SAME(before.kitchen.jobs,day->kitchen.jobs));
    CHECK(SAME(before.season,day->season) && SAME(before.learned,day->learned));
    fprintf(stderr,"width=%d speed=%d seed=%d quick=%d menu_presses=%d 2092_presses=%d 2092_actions=%d "
            "brittle=%d learned=%d serial=%u coins=%d xp=%d jelly=%d\n",view.width,speed,seed,quick,presses,
            repeats,actions,served,k->learned,k->serial,day->kitchen.coins,day->kitchen.xp,day->jelly);
    if (!quick && seed != 4 && seed != 55) optional();
    city_free(game.city);
    game.city = NULL;
}

static void window(void)
{
    // Let the window system deliver its framebuffer resize before reading pixels.
    for (int i = 0, steady = 0; i < 200 && steady < 5; ++i) {
        bool fits = GetRenderWidth() == view.width && GetRenderHeight() == view.height;
        steady = fits ? steady+1 : 0;
        if (!fits) SetWindowSize(view.width,view.height);
        BeginDrawing();
        EndDrawing();
        WaitTime(.01);
    }
    CHECK(GetRenderWidth() == view.width && GetRenderHeight() == view.height);
}

int main(int argc, char **argv)
{
    trace = argc == 2 && !strcmp(argv[1],"--trace");
    if (argc == 3 && !strcmp(argv[1],"--pictures")) pictures = argv[2];
    CHECK(argc == 1 || trace || pictures);
    if (trace) puts("width\tspeed\tseed\tprobe\tpress\tgoal\tline\tx\ty\tbutton\tdid\tunit\tresult\tserial"
                    "\tcoins\txp\tjelly\tnew\tmask\tmisses\trng\ttick\tbefore\tafter\towed_unit\towed_recipe\towed_bonus"
                    "\tmethod\tdone\tspent\tpeanuts\tsalt\tsugar\tbrittle\tseed_job\tseed_ticks\tcafe_job\tcafe_ticks\treceipt");
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Holiday kitchen");
    graphics = IsWindowReady();
    if (graphics) CHECK(art_load(&art));
    for (int width = VIEW_W; width >= VIEW_W/2; width -= 320) {
        view = viewport_fit(width,width*9/16);
        if (graphics) window();
        for (int speed = 1; speed <= 20; speed *= 20) {
            const int seeds[] = {165,192,74,4,55};
            for (size_t i = 0; i < sizeof seeds/sizeof seeds[0]; ++i) {
                play(seeds[i],speed,false);
                play(seeds[i],speed,true);
            }
        }
    }
    if (!graphics) return 77;
    fprintf(stderr,"Checked %d hidden frames.\n",frames);
    art_unload(&art);
    CloseWindow();
    return 0;
}
