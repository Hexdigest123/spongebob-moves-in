/* HEX-791: one input stream from the first greeting through retirement.
 * The trial supplies placement, handoff and chase callbacks, never a page
 * acknowledgement or a successful kitchen transaction on behalf of the UI. */
#include "ui/toy_panels.h"
#include "ui/widgets.h"
#include "core/level.h"
#include "editor.h"
#include "render/boardwalk.h"
#include "render/scenery.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Game game;
static FirstDay *const day = &game.day;
static ToyQuests q;
static ToyKitchen *const kitchen = &q.kitchen;
static ToyWorld world;
static ToyPanels panels;
static Art art;
static Viewport view;
static RenderTexture2D target;
static const char *pictures;
static bool trace;
static int seed, speed, pages, groups, goals, discoveries, clicks;
static bool seen[772];

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s (%d px, %dx, seed %d, goal %d, line %d, reading %d, serial %u)\n", \
            __FILE__,__LINE__,#expr,view.width,speed,seed,q.goal,q.line,q.reading,kitchen->serial); \
    exit(1); \
} } while (0)
#define SAME(x,y) (memcmp(&(x),&(y),sizeof(x)) == 0)

static void record(const char *event, int did, int unit)
{
    if (trace) printf("%d\t%d\t%d\t%llu\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%u\t%u\t%u\t%d\t%d\t%d\t%d\t%d\n",
                      view.width,speed,seed,(unsigned long long)game.clock.ticks,event,did,unit,
                      q.phase,q.goal,q.line,q.reading,q.quiet,kitchen->serial,q.readiness,kitchen->random,
                      kitchen->learned,kitchen->owed_recipe,day->kitchen.coins,day->kitchen.xp,day->jelly);
}

// Look at the labels actually issued by the combined draw. Hidden panels
// must not contribute a speaker, an objective or kitchen controls.
static int names, instructions, orders, entry, next, skip;
static void inspect_label(Font f, const char *s, Vector2 at, float size, float gap, Color tint)
{
    DrawTextEx(f,s,at,size,gap,tint);
    if (tint.r == UI_INK.r || tint.a != 255) return;
    if (q.reading && at.y > 610 && ColorIsEqual(tint,UI_HONEY)) {
        CHECK(!strcmp(s,toy_speakers[toy_line(q.reading)->role].name));
        ++names;
    }
    const ToyInstruction *task = toy_instruction(q.goal);
    if (task && instructions < 3 && task->steps[instructions] && !strcmp(s,task->steps[instructions]))
        ++instructions;
    if (!strncmp(s,"Recipes   ",10)) ++orders;
    if (!strcmp(s,"Holiday kitchen") || !strcmp(s,"Finish orders")) ++entry;
    if (!strcmp(s,"Skip")) ++skip;
    if (!strcmp(s,"Next") || !strcmp(s,"Finish")) ++next;
}
#define DrawTextEx inspect_label
#include "ui/widgets.c"
#undef DrawTextEx

static void draw(const char *example)
{
    if (!target.id) return;
    bool keep = pictures && example;
    Vector2 save = game.pointer;
    game.pointer = (Vector2){-1,-1};
    if (keep) pose_actors(&game,&art);
    BeginTextureMode(target);
    ClearBackground(UI_SEA);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    if (keep) {
        draw_landscape(&game,&art);
        draw_boardwalk(&game,boardwalk_state(&game),&art);
        draw_scenery(&game,&art);
        draw_town(&game,&art);
    }
    names = instructions = orders = entry = next = skip = 0;
    toy_panels_draw(&panels,&q,&world,&game,&art);
    EndMode2D();
    EndTextureMode();
    game.pointer = save;
    bool reader = !panels.suspended && panels.reader.row;
    bool menu = !panels.suspended && panels.menu.open;
    CHECK(names == reader && next == reader && skip == reader && orders == menu);
    if (menu || reader || panels.suspended) CHECK(!instructions);
    if (reader || panels.suspended) CHECK(!entry);
    if (keep) {
        Image image = LoadImageFromTexture(target.texture);
        CHECK(image.width == view.width && image.height == view.height);
        ImageFlipVertical(&image);
        CHECK(ExportImage(image,TextFormat("%s/%s-%d.png",pictures,example,view.width)));
        UnloadImage(image);
    }
}

static ToyDispatch input(int x, int y, bool down, bool up, int key, bool focused)
{
    Vector2 pixel = {floorf(view.x+x*view.scale),floorf(view.y+y*view.scale)};
    ToyFrame frame = {view,pixel,focused,{down,up,key}};
    ToyDispatch out = toy_panels_update(&panels,&q,&world,&game,&art,frame);
    CHECK(!(panels.reader.row && panels.menu.open));
    CHECK(!panels.reader.row || panels.reader.row == q.reading);
    CHECK(!panels.menu.open || !q.reading);
    CHECK(toy_quests_valid(&q));
    return out;
}

static ToyReply edge(ToyOwner owner, int x, int y, bool press, bool release)
{
    ToyDispatch out = input(x,y,press,release,0,true);
    CHECK(out.owner == owner);
    return out.reply;
}

static void elapse(int ticks, bool away)
{
    int64_t left = world.left;
    day_production_step(day,ticks,game.fast);
    toy_panels_step(&panels,&q,&world,ticks,away);
    game.clock.ticks += ticks;
    CHECK(world.left == (ticks >= left ? 0 : left-ticks) && toy_quests_valid(&q));
}

static ToyPress ticket(void) { return toy_press(&q,&world); }

static void site(ToyPlacement event, int did)
{
    CHECK(!panels.menu.open && !panels.reader.row && !game.pressed);
    ToyPress press = ticket();
    CHECK(toy_site(&q,&world,press,event,did) && !toy_site(&q,&world,press,event,did));
    record("site",did,event);
    if (q.build_ticks) {
        elapse(q.build_ticks,false);
        CHECK(toy_site(&q,&world,ticket(),TOY_FINISH,did));
        record("built",did,0);
    }
}

static void objective(int goal)
{
    CHECK(goals < TOY_GOALS && goal == toy_goals[goals++].start && q.goal == goal);
    CHECK(q.phase == TOY_ACTIVE && !q.reading && !q.line && !panels.menu.open);
    edge(TOY_MAP_INPUT,0,0,false,false);
    if (seed == 165 && speed == 1) {
        draw(goal == 2072 ? "cookie-goal" : goal == 2092111 ? "bush" : goal == 2102 ? "finish-entry" : NULL);
        if (target.id) {
            const ToyInstruction *task = toy_instruction(goal);
            CHECK(instructions && (instructions == 3 || !task->steps[instructions]));
            CHECK(entry == !!(q.built & toy_site_bit(TOY_CAFE_SITE)));
        }
    }
    record("objective",goal,0);
}

static void cutoff(void)
{
    world.today = game.local_date = (q.opened/10000+1)*10000+107;
    world.left = 0;
    CHECK(season_date(day,world.today) == SEASON_ENDED);
    season_told(day);
    toy_sync(&q,&world);
    record("cutoff",0,0);
}

static void reader_interruptions(void)
{
    CHECK(q.reading == 590);
    ToyQuests saved = q;
    ToyPanels keep = panels;
    edge(TOY_READER_INPUT,1100,648,true,false);
    CHECK(input(1100,648,false,true,KEY_ENTER,true).owner == TOY_READER_INPUT);
    CHECK(q.reading == 591 && !game.pressed);
    CHECK(input(0,0,false,false,KEY_ESCAPE,true).owner == TOY_READER_INPUT);
    CHECK(!q.reading && !q.line && !panels.menu.open);
    q = saved;
    panels = keep;
    edge(TOY_READER_INPUT,1100,648,true,false);
    CHECK(panels.reader.held == ACT_TALK_NEXT && !toy_ack(&q,&world,panels.reader.ticket,591));
    edge(TOY_READER_INPUT,840,648,false,false);
    edge(TOY_READER_INPUT,1100,648,false,true);
    CHECK(!game.pressed && q.reading == 590);
    for (int i = 0; i < 7; ++i) {
        edge(TOY_READER_INPUT,1100,648,true,false);
        CHECK(game.pressed && panels.reader.row == 590);
        ToyPress old = panels.reader.ticket;
        switch (i) {
        case 0:
            CHECK(input(0,0,false,false,KEY_ENTER,false).owner == TOY_DISCARD);
            CHECK(!game.pressed && !panels.reader.row);
            break;
        case 1:
            world.priority = true;
            CHECK(input(840,648,false,false,KEY_ESCAPE,true).owner == TOY_OTHER_INPUT);
            draw(NULL);
            world.priority = false;
            break;
        case 2:
            toy_panels_close(&panels,&q,&game);
            elapse(350,true);
            break;
        case 3: toy_interrupt(&q); break;
        case 4: ++panels.reader.ticket.serial; break;
        case 5: {
            int width = view.width;
            view = viewport_fit(960,540);
            edge(TOY_READER_INPUT,1100,648,false,false);
            view = viewport_fit(width,width*9/16);
            break;
        }
        case 6:
            world.covered = true;
            edge(TOY_DISCARD,1100,648,false,false);
            world.covered = false;
            break;
        }
        edge(TOY_READER_INPUT,1100,648,false,true);
        CHECK(!game.pressed && q.reading == 590);
        if (i != 4) CHECK(!toy_ack(&q,&world,old,590));
    }
    edge(TOY_READER_INPUT,840,648,true,false);
    edge(TOY_READER_INPUT,1100,648,false,true);
    CHECK(q.reading == 590);
}

// Put the last growing tick between the two real button edges. The page
// ticket must survive that change, but must be spent exactly once.
static void ripen(ToyStation station, int x)
{
    int row = q.reading;
    ToyBatch *job = &kitchen->batch[station];
    CHECK(job->did && job->ticks);
    elapse(job->ticks-1,false);
    CHECK(job->ticks == 1);
    edge(TOY_READER_INPUT,x,648,true,false);
    ToyPress old = panels.reader.ticket;
    CHECK(panels.reader.held == (x == 840 ? ACT_TALK_SKIP : ACT_TALK_NEXT));
    elapse(1,false);
    CHECK(!job->ticks && q.readiness == old.readiness+1);
    CHECK(q.revision == old.revision && kitchen->serial == old.serial && q.reading == row);
    edge(TOY_READER_INPUT,x,648,false,true);
    int expected = x == 840 || row == toy_group(row)->last ? 0 : row+1;
    CHECK(q.reading == expected && !toy_ack(&q,&world,old,row));
    record(x == 840 ? "ripe-skip" : expected ? "ripe-next" : "ripe-finish",row,job->did);
}

static void salt_controls(void)
{
    // Two disposable alternatives from the same press boundary. The main
    // route still reads all four pages with the ready Salt in the cafe.
    CHECK(q.reading == 705 && kitchen->batch[TOY_CAFE].ticks == 750);
    elapse(749,false);
    ToyQuests saved = q;
    ToyPanels saved_panels = panels;
    int64_t left = world.left;
    SimClock clock = game.clock;
    for (int i = 0; i < 2; ++i) {
        if (i) {
            for (int j = 705; j < 708; ++j) {
                CHECK(q.reading == j);
                edge(TOY_READER_INPUT,1100,648,true,false);
                edge(TOY_READER_INPUT,1100,648,false,true);
            }
        }
        FirstDay old = *day;
        ripen(TOY_CAFE,i ? 1100 : 840);
        CHECK(!q.reading && !q.line && q.goal == 2096 && SAME(old,*day));
        q = saved;
        panels = saved_panels;
        world.left = left;
        game.clock = clock;
    }
    ripen(TOY_CAFE,1100);
}

static void wait_for_map(void)
{
    CHECK(q.quiet == TOY_QUIET);
    elapse(150,true);
    world.priority = true;
    edge(TOY_OTHER_INPUT,1100,648,true,false);
    elapse(150,false);
    edge(TOY_OTHER_INPUT,1100,648,false,true);
    world.priority = false;
    world.covered = true;
    edge(TOY_DISCARD,0,0,false,false);
    elapse(150,false);
    world.covered = false;
    edge(TOY_MAP_INPUT,0,0,false,false);
    CHECK(q.quiet == TOY_QUIET && !q.reading);
    if (seed == 165 && speed == 1) draw("quiet");
}

static void exchange(int scene)
{
    CHECK(!panels.menu.open && !q.reading);
    if (scene == 2072) wait_for_map();
    if (q.quiet) {
        elapse(q.quiet-1,false);
        edge(TOY_MAP_INPUT,0,0,scene == 2072,false);
        CHECK(q.quiet == 1 && !q.reading);
        elapse(1,false);
    }
    if (scene == 2072) {
        // Open and finish a one-page exchange without lifting a map press.
        ToyQuests saved = q;
        CHECK(input(0,0,false,false,KEY_ENTER,true).owner == TOY_READER_INPUT && q.reading == 636);
        CHECK(input(0,0,false,false,KEY_KP_ENTER,true).owner == TOY_READER_INPUT && !q.reading);
        edge(TOY_DISCARD,0,0,false,true);
        q = saved;
    }
    // A click and key coinciding with the opening don't spend its first row.
    CHECK(input(1100,648,true,false,KEY_ESCAPE,true).owner == TOY_READER_INPUT);
    edge(TOY_READER_INPUT,1100,648,false,true);
    const ToyGroup *group = toy_group(q.reading);
    CHECK(group && group->scene == scene && q.reading == group->first);
    ++groups;
    if (scene == 2064) reader_interruptions();
    for (int row = group->first; row <= group->last; ++row) {
        CHECK(q.reading == row && !seen[row] && panels.reader.row == row && toy_line(row));
        seen[row] = true;
        ++pages;
        record("page",row,scene);
        if (speed == 1 && (seed == 165 || (seed == 192 && row == 771))) {
            const char *name = row == 636 ? "cookie-page" : row == 659 ? "fran" : row == 705 ? "salt-next" :
                               row == 771 && seed == 192 ? "timeout" : row == 745 ? "robot" : NULL;
            draw(name);
        }
        if (row == 745) {
            edge(TOY_READER_INPUT,1100,648,true,false);
            cutoff();
            edge(TOY_READER_INPUT,1100,648,false,true);
            CHECK(q.phase == TOY_CAPTURED && q.reading == 745);
            toy_panels_close(&panels,&q,&game);
            CHECK(input(0,0,false,false,KEY_ESCAPE,true).owner == TOY_READER_INPUT);
            CHECK(q.reading == 745);
        }
        if (row == 654) ripen(TOY_TREE,1100);
        else if (row == 692) ripen(TOY_BUSH,1100);
        else if (row == 705) salt_controls();
        else {
            edge(TOY_READER_INPUT,1100,648,true,false);
            CHECK(panels.reader.held == ACT_TALK_NEXT && game.pressed);
            edge(TOY_READER_INPUT,1100,648,false,false);
            CHECK(q.reading == row);
            edge(TOY_READER_INPUT,1100,648,false,true);
        }
        CHECK(!game.pressed && q.reading == (row == group->last ? 0 : row+1));
        edge(row == group->last ? TOY_DISCARD : TOY_READER_INPUT,1100,648,false,true);
    }
    CHECK(!panels.reader.row && q.quiet == TOY_QUIET && !panels.menu.open);
}

static void renew(void)
{
    int goal = q.goal, line = q.line;
    ToyKitchen work = *kitchen;
    CHECK(q.phase == TOY_TIMEOUT);
    exchange(2105);
    CHECK(q.phase == TOY_PAUSED && !toy_begin(&q,&world));
    elapse(TOY_QUIET,false);
    edge(TOY_MAP_INPUT,640,654,false,false);
    CHECK(!q.reading && !panels.menu.open && SAME(work,*kitchen));
    world.today = game.local_date = q.opened+10000;
    world.left = 86400*SIM_HZ;
    CHECK(season_date(day,world.today) == SEASON_STARTED);
    CHECK(season_untold(day) && !toy_begin(&q,&world));
    edge(TOY_OTHER_INPUT,640,654,true,true);
    season_told(day);
    CHECK(toy_begin(&q,&world) && q.goal == goal && q.line == line && SAME(work,*kitchen));
    if (!line) edge(TOY_MAP_INPUT,0,0,false,false);
    record("renew",goal,line);
}

static ToyReply click(int x, int y, ToyControl control, int did)
{
    ToyKitchen before = *kitchen;
    FirstDay old = *day;
    CHECK(!edge(TOY_MENU_INPUT,x,y,true,false).button.control);
    CHECK(game.pressed && panels.menu.held.control == control && panels.menu.held.did == did);
    CHECK(!edge(TOY_MENU_INPUT,x,y,false,false).button.control);
    CHECK(SAME(before,*kitchen) && SAME(old,*day));
    ToyReply reply = edge(TOY_MENU_INPUT,x,y,false,true);
    CHECK(!game.pressed && reply.button.control == control && reply.button.did == did);
    ++clicks;
    if (reply.cooking.status == TOY_DONE) CHECK(kitchen->serial == before.serial+1);
    else {
        CHECK(SAME(old,*day) && before.serial == kitchen->serial && SAME(before.stock,kitchen->stock));
        if (reply.cooking.status != TOY_OWED) CHECK(SAME(before,*kitchen));
    }
    if (panels.menu.open) {
        ToyQuests after = q;
        CHECK(!edge(TOY_MENU_INPUT,x,y,false,true).button.control && SAME(q,after));
    }
    const char *event = reply.cooking.status == TOY_OWED ? "owed" :
                        control == TM_START ? "start" : control == TM_COLLECT ? "collect" :
                        control == TM_SERVE ? "serve" : control == TM_RETRY ? "retry" : "menu";
    record(event,did,reply.button.unit);
    return reply;
}

static void enter(ToyControl page)
{
    CHECK(!panels.menu.open && !panels.reader.row);
    click(640,654,page,0);
    CHECK(panels.menu.open && panels.menu.page == page);
}

static void leave(void)
{
    click(1076,638,TM_CLOSE,0);
    CHECK(!panels.menu.open && !q.reading);
}

static void listen(int scene)
{
    CHECK(panels.menu.open && q.line && !q.reading);
    int waiting = q.quiet;
    elapse(180,false);
    edge(TOY_MENU_INPUT,1100,648,false,false);
    CHECK(!q.reading && q.quiet == waiting);
    if (scene == 2072 && seed == 165 && speed == 1) draw("listen");
    click(640,162,TM_CLOSE,0);
    CHECK(!panels.menu.open && !q.reading);
    exchange(scene);
}

enum { MAIN = -1, SERVE = -2 };
static ToyReply use(int row, ToyControl control, int did)
{
    int x = row == MAIN ? 292 : row == SERVE ? 640 : 1090;
    int y = row == MAIN ? 492 : row == SERVE ? 162 : 278+108*row;
    ToyReply reply = click(x,y,control,did);
    CHECK(reply.cooking.status == TOY_DONE);
    return reply;
}

static void ready(int did)
{
    ToyBatch job = kitchen->batch[toy_recipe(did)->station];
    CHECK(job.did == did);
    elapse(job.ticks,false);
}

static void make(int row, int did)
{
    use(row,TM_START,did);
    ready(did);
    use(row,TM_COLLECT,did);
}

static void plant(int row, int did)
{
    click(row == MAIN ? 292 : 1090,row == MAIN ? 492 : 278,TM_PLANT,did);
    CHECK(!panels.menu.open && !(q.owned & toy_site_bit(did)));
    site(TOY_PURCHASE,did);
    enter(TM_ORDER);
    ready(did);
    use(row,TM_COLLECT,did);
}

static void kitchen_interruptions(void)
{
    // The entry bar lies under Finish orders in the open kitchen.
    edge(TOY_MENU_INPUT,640,654,true,false);
    edge(TOY_MENU_INPUT,120,240,false,false);
    edge(TOY_MENU_INPUT,640,654,false,true);
    CHECK(!panels.menu.open);
    edge(TOY_MAP_INPUT,20,20,true,false);
    edge(TOY_MAP_INPUT,640,654,false,true);
    CHECK(!panels.menu.open);
    enter(TM_ORDER);
    ToyKitchen old = *kitchen;
    edge(TOY_MENU_INPUT,1090,494,true,false);
    world.priority = true;
    edge(TOY_OTHER_INPUT,0,0,false,false);
    CHECK(!game.pressed && panels.menu.open);
    world.priority = false;
    CHECK(!edge(TOY_MENU_INPUT,1090,494,false,true).button.control);
    edge(TOY_MENU_INPUT,1090,494,true,false);
    world.coins_held = 1;
    toy_panels_interrupt(&panels,&q,&game);
    CHECK(!edge(TOY_MENU_INPUT,1090,494,false,true).button.control);
    world.coins_held = 0;
    toy_panels_interrupt(&panels,&q,&game);
    edge(TOY_MENU_INPUT,1090,494,true,false);
    CHECK(input(1090,494,false,true,KEY_ESCAPE,true).owner == TOY_MENU_INPUT);
    CHECK(!panels.menu.open && !game.pressed);
    edge(TOY_DISCARD,1090,494,false,true);
    enter(TM_ORDER);
    click(1192,68,TM_CLOSE,0);
    enter(TM_ORDER);
    edge(TOY_MENU_INPUT,1090,494,true,false);
    toy_panels_close(&panels,&q,&game);
    edge(TOY_DISCARD,1090,494,false,true);
    CHECK(!panels.menu.open && !game.pressed && SAME(old,*kitchen));

    // Even if release finds Collect under the old Cancel, it cannot pay.
    enter(TM_ORDER);
    int slot = job_slot(OVEN,0);
    CHECK(day_start(day,slot,TOAST));
    use(2,TM_START,TOY_CINNAMON);
    elapse(45,false);
    CHECK(day->kitchen.jobs[slot].ticks == (game.fast ? 0 : 855));
    CHECK(kitchen->batch[TOY_CAFE].ticks == 855);
    elapse(854,false);
    edge(TOY_MENU_INPUT,1090,494,true,false);
    CHECK(panels.menu.held.control == TM_CANCEL);
    ToyPress early = panels.menu.ticket;
    elapse(1,false);
    CHECK(!edge(TOY_MENU_INPUT,1090,494,false,true).button.control);
    ToyAction pickup = {TOY_COLLECT,TOY_CINNAMON,0,early.serial};
    CHECK(toy_cook(&q,&world,early,pickup).status == TOY_REFUSED && !toy_stock(kitchen,TOY_CINNAMON));
    use(2,TM_COLLECT,TOY_CINNAMON);
}

static void cookie(bool first, int unit)
{
    if (!first) make(2,TOY_CINNAMON);
    use(0,TM_START,9106);
    make(1,9107);
    use(0,TM_COLLECT,9106);
    make(MAIN,TOY_SNICKERDOODLES);
    if (first) {
        listen(2074);
        objective(2074);
        enter(TM_ORDER);
        if (seed == 165 && speed == 1) draw("serve");
    }
    if (unit == TOY_KRABS) {
        edge(TOY_MENU_INPUT,640,162,true,false);
        CHECK(panels.menu.held.unit == unit && day_work_start(day,KRABS));
        edge(TOY_MENU_INPUT,640,162,false,false);
        day_work_abandon(day,KRABS);
        CHECK(!edge(TOY_MENU_INPUT,640,162,false,true).button.control);
    }
    CHECK(use(SERVE,TM_SERVE,TOY_SNICKERDOODLES).button.unit == unit);
}

static void lessons(void)
{
    for (int i = 0; i < 3; ++i) {
        exchange(toy_sites[i].goal);
        objective(toy_sites[i].goal);
        site(TOY_PURCHASE,toy_sites[i].did);
    }
    CHECK(q.earned == 1 && q.paid == 1);
    exchange(2070);
    objective(2070);
    kitchen_interruptions();
    listen(2072);
    objective(2072);
    enter(TM_ORDER);
    cookie(true,TOY_FRAN);
    listen(2076);
    objective(2076);
    site(TOY_PURCHASE,20068);
    exchange(2078);
    objective(2078);
    enter(TM_ORDER);
    cookie(false,TOY_KRABS);
    listen(2080);
    objective(2080);
    enter(TM_ORDER);
    plant(0,TOY_CHESTNUTS);
    listen(2080999);
    objective(2080999);
    enter(TM_ORDER);
    make(MAIN,TOY_ROASTED);
    use(SERVE,TM_SERVE,TOY_ROASTED);
    CHECK(q.line == 659 && q.earned == 1);
    if (seed == 192) cutoff();
    listen(2081999);
    CHECK(q.line == 661 && q.earned == 3 && q.paid == 3);
    if (seed == 192) renew(); // 771 is displayed over the suspended 661.
    exchange(2082);
    objective(2082);
    enter(TM_ORDER);
    for (int i = 0; i < 5; ++i) cookie(false,TOY_FRAN);
    for (int i = 0; i < 2; ++i) {
        int goal = i ? 2086 : 2084;
        listen(goal);
        objective(goal);
        ToyPress t = ticket();
        ToyAction handoff = {TOY_HANDOFF,0,i ? 0 : 3048,t.serial};
        CHECK(toy_cook(&q,&world,t,handoff).status == TOY_DONE);
        enter(TM_ORDER);
        if (i) CHECK(click(682,482,TM_GUEST,0).button.unit == 3050);
        for (int j = 0; j < (i ? 5 : 1); ++j) {
            make(MAIN,TOY_CHEER);
            int who = use(SERVE,TM_SERVE,TOY_CHEER).button.unit;
            CHECK(!toy_irritable(kitchen,who) && (j || who == (i ? 3050 : 3048)));
        }
    }
    listen(2088);
    objective(2088);
    enter(TM_ORDER);
}

// The final Fudge roll is one coin short of fitting. Make room by starting
// Salt. Both the unpaid serving and the ready batch must survive winter.
static ToyReply last_payment(void)
{
    day->kitchen.coins = INT_MAX-82;
    CHECK(click(640,162,TM_SERVE,TOY_BRITTLE).cooking.status == TOY_OWED);
    ToyKitchen owed = *kitchen;
    CHECK(owed.owed_unit == TOY_FRAN && owed.owed_recipe == 9126 && owed.owed_bonus == 2);
    CHECK(owed.misses == 2 && toy_stock(kitchen,TOY_BRITTLE) == 1 && q.goal == 2092);
    CHECK(click(640,162,TM_RETRY,TOY_BRITTLE).cooking.status == TOY_OWED && SAME(owed,*kitchen));
    use(1,TM_START,TOY_SALT);
    leave();
    enter(TM_FINISH);
    edge(TOY_MENU_INPUT,1090,278,true,false);
    CHECK(panels.menu.held.control == TM_CANCEL);
    world.left = 900;
    elapse(901,false);
    cutoff();
    CHECK(!edge(TOY_MENU_INPUT,1090,278,false,true).button.control);
    CHECK(panels.menu.open && q.phase == TOY_TIMEOUT && !q.reading);
    leave();
    renew();
    site(TOY_STORE,TOY_CAFE_SITE);
    enter(TM_FINISH);
    ToyPendingOrders pending;
    CHECK(!toy_orders_finished(&q,&pending) && pending.ready == (1 << TOY_CAFE));
    CHECK(pending.ready == pending.stored && pending.recipient == TOY_FRAN && pending.delivery == TOY_BRITTLE);
    if (speed == 1) draw("owed-stored");
    click(1090,278,TM_RESTORE,TOY_CAFE_SITE);
    int coins = day->kitchen.coins;
    site(TOY_RESTORE,TOY_CAFE_SITE);
    CHECK(day->kitchen.coins == coins && coins == INT_MAX-92);
    enter(TM_FINISH);
    if (speed == 1) draw("owed-ready");
    use(0,TM_COLLECT,TOY_SALT);
    CHECK(kitchen->learned == owed.learned && kitchen->owed_recipe == owed.owed_recipe);
    ToyReply paid = use(SERVE,TM_RETRY,TOY_BRITTLE);
    CHECK(paid.button.unit == TOY_FRAN && paid.cooking.learned == owed.owed_recipe);
    CHECK(day->kitchen.coins == coins+83 && kitchen->random == owed.random);
    CHECK(!kitchen->owed_dish && !toy_stock(kitchen,TOY_BRITTLE) && toy_orders_finished(&q,NULL));
    return paid;
}

static void brittle(void)
{
    int total = seed == 165 ? 28 : seed == 192 ? 33 : 26;
    for (int i = 1; i <= total; ++i) {
        if (i > 1) use(0,TM_COLLECT,TOY_PEANUTS);
        use(0,TM_START,TOY_PEANUTS);
        make(1,TOY_SALT);
        make(2,9107);
        ready(TOY_PEANUTS);
        use(0,TM_COLLECT,TOY_PEANUTS);
        if (i == 1) {
            make(0,TOY_PEANUTS);
            listen(2090);
            objective(2090);
            enter(TM_ORDER);
        }
        use(MAIN,TM_START,TOY_BRITTLE);
        if (i == 2) elapse(1,false);
        if (i < total) use(0,TM_START,TOY_PEANUTS);
        ready(TOY_BRITTLE);
        if (i == 2) {
            // A second batch ripening still invalidates an actual pickup.
            edge(TOY_MENU_INPUT,292,492,true,false);
            CHECK(panels.menu.held.control == TM_COLLECT && kitchen->batch[TOY_SEED].ticks == 1);
            ToyPress press = panels.menu.ticket;
            elapse(1,false);
            CHECK(!edge(TOY_MENU_INPUT,292,492,false,true).button.control);
            CHECK(press.revision == q.revision && kitchen->serial == press.serial);
            CHECK(!toy_stock(kitchen,TOY_BRITTLE) && kitchen->batch[TOY_CAFE].did == TOY_BRITTLE);
        }
        use(MAIN,TM_COLLECT,TOY_BRITTLE);
        int misses = kitchen->misses;
        bool debt = seed == 165 && i == total;
        ToyReply delivery = debt ? last_payment() : use(SERVE,TM_SERVE,TOY_BRITTLE);
        CHECK(delivery.button.unit == TOY_FRAN);
        int learned = delivery.cooking.learned;
        if (learned) {
            ++discoveries;
            CHECK(!kitchen->misses && toy_learned(kitchen,learned));
            record("learned",learned,i);
        } else CHECK(kitchen->misses == misses+1 && kitchen->misses <= 2);
        if (seed == 192) CHECK(!!learned == (i%3 == 0));
        CHECK((kitchen->learned == TOY_ALL) == (i == total));
        if (i == 1) {
            if (seed == 74) CHECK(town_level(day->kitchen.xp).number == 8);
            listen(2092);
            objective(2092);
            enter(TM_ORDER);
        }
    }
    CHECK(discoveries == 11 && q.goal == 2092111 && !q.line && !q.reading);
    if (seed == 165 && speed == 1) draw("paid");
    leave();
    objective(2092111); // No intervening dialogue before the new objective.
    enter(TM_ORDER);
    plant(MAIN,TOY_CRANBERRIES);
    listen(2094);
    objective(2094);
}

static void tap(int did, ToyMotion outcome)
{
    CHECK(!panels.reader.row && !panels.menu.open);
    CHECK(toy_motion(&q,&world,ticket(),TOY_APPROACH,TOY_DOUBLE,did));
    CHECK(toy_motion(&q,&world,ticket(),TOY_SHOULDER,TOY_DOUBLE,did));
    ToyPress press = ticket();
    if (outcome == TOY_CATCH && seed == 74) {
        cutoff();
        renew();
        CHECK(!toy_motion(&q,&world,press,outcome,TOY_DOUBLE,did));
        CHECK(q.chase == TOY_HIDDEN && (q.placed & toy_site_bit(TOY_DOLL)));
        CHECK(toy_motion(&q,&world,ticket(),TOY_APPROACH,TOY_DOUBLE,did));
        CHECK(toy_motion(&q,&world,ticket(),TOY_SHOULDER,TOY_DOUBLE,did));
        press = ticket();
    }
    CHECK(toy_motion(&q,&world,press,outcome,TOY_DOUBLE,did));
    CHECK(!toy_motion(&q,&world,press,outcome,TOY_DOUBLE,did));
    record("outcome",did,outcome);
}

static void chase(void)
{
    site(TOY_PURCHASE,20069);
    site(TOY_PURCHASE,20070);
    enter(TM_ORDER);
    use(1,TM_START,TOY_SALT);
    leave();
    site(TOY_PURCHASE,20071);
    exchange(2096);
    objective(2096);
    tap(3048,TOY_PAPER);
    CHECK(toy_clue(&q,TOY_PAPER) && !toy_clue(&q,TOY_FRUITCAKE));
    exchange(2098);
    objective(2098);
    site(TOY_PURCHASE,TOY_DOCK);
    exchange(2100);
    objective(2100);
    tap(TOY_DOCK,TOY_FRUITCAKE);
    CHECK(toy_clue(&q,TOY_FRUITCAKE));
    exchange(2102);
    objective(2102);
    site(TOY_PURCHASE,TOY_DOLL);
    ToyPendingOrders pending;
    CHECK(!toy_orders_finished(&q,&pending) && pending.ready == (1 << TOY_CAFE));
    CHECK(!toy_motion(&q,&world,ticket(),TOY_APPROACH,TOY_DOUBLE,TOY_DOLL));
    enter(TM_FINISH);
    if (seed == 192 && speed == 20) draw("last-salt");
    use(0,TM_COLLECT,TOY_SALT);
    CHECK(toy_orders_finished(&q,NULL));
    leave();
    tap(TOY_DOLL,TOY_CATCH);
    CHECK(q.phase == TOY_CAPTURED && q.earned == 3);
    exchange(2103);
    CHECK(q.line == 759 && q.earned == 7 && q.paid == 7);
    exchange(2104);
    CHECK(q.phase == TOY_RETIRED && q.paid == 7 && !q.given);
    for (int i = 0; i < TOY_EPISODES; ++i) CHECK(toy_owed_prize(&q,i) == toy_episodes[i].prize);
    elapse(TOY_QUIET,false);
    edge(TOY_MAP_INPUT,640,654,true,true);
    CHECK(!q.reading && !panels.menu.open && !toy_begin(&q,&world));
    record("retired",0,0);
}

static void play(int number, int rate)
{
    seed = number;
    speed = rate;
    pages = groups = goals = discoveries = clicks = 0;
    memset(seen,0,sizeof seen);
    panels = (ToyPanels){0};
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
    CHECK(day_valid(day) && day_town(day,&game.town) && town_level(day->kitchen.xp).number == 8);
    if (game.fast) {
        game.city = city_import(day,11);
        CHECK(game.city && city_attach(game.city,day));
    }
    story_camera(&game.camera);
    story_neighbors(&game);
    world = (ToyWorld){.day=day,.town=&game.town,.city=game.city,.today=game.local_date,.left=86400*SIM_HZ};
    CHECK(season_date(day,world.today) == SEASON_STARTED && season_untold(day));
    CHECK(!toy_begin(&q,&world));
    edge(TOY_OTHER_INPUT,1100,648,true,true);
    season_told(day);
    CHECK(!day_built(day,JUICE_LOT) && !day_recipe(day,APPLE) && toy_begin(&q,&world));
    int residents = day_population(day);
    lessons();
    brittle();
    chase();
    CHECK(day_valid(day) && day_population(day) == residents && !day->season.count);
    CHECK(goals == 22 && groups == 25 && pages == 132 && discoveries == 11);
    for (int i = 590; i <= 771; ++i) CHECK(seen[i] == (toy_line(i) != NULL));
    fprintf(stderr,"%d px %dx seed %d: %d goals, %d exchanges, %d pages, %d learned, "
            "%d menu clicks, serial %u, retired\n",
            view.width,speed,seed,goals,groups,pages,discoveries,clicks,kitchen->serial);
    city_free(game.city);
    game.city = NULL;
}

int main(int argc, char **argv)
{
    trace = argc == 2 && !strcmp(argv[1],"--trace");
    if (argc == 3 && !strcmp(argv[1],"--pictures")) pictures = argv[2];
    CHECK(argc == 1 || trace || pictures);
    if (trace) puts("width\tspeed\tseed\ttick\tevent\tdid\tunit\tphase\tgoal\tline\treading\tquiet\tserial"
                    "\treadiness\trandom\tmask\towed_recipe\tcoins\txp\tjelly");
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(VIEW_W,VIEW_H,"Toy Factory panels");
    bool graphics = IsWindowReady();
    if (graphics) CHECK(art_load(&art));
    for (int scale = 2; scale >= 1; --scale) {
        view = viewport_fit(VIEW_W/scale,VIEW_H/scale);
        if (graphics) {
            target = LoadRenderTexture(view.width,view.height);
            CHECK(target.id);
        }
        for (int rate = 1; rate <= 20; rate *= 20) {
            play(165,rate);
            play(192,rate);
            play(74,rate);
        }
        if (graphics) UnloadRenderTexture(target);
    }
    if (!graphics) return pictures ? 1 : 77;
    art_unload(&art);
    CloseWindow();
    return 0;
}
