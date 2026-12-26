/* Headless pointer tests: discover the live targets rather than assuming
 * that a moving resident always has free space on the same side. */
#include "ui/widgets.h"
#include "editor.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static Action hit(Vector2 p)
{
    game.pointer = p;
    Ui ui = {.game = &game, .art = &art, .live = true};
    activity_hud(&ui);
    return ui.act;
}

static bool matches(Vector2 p, ActionType type, int who)
{
    Action a = hit(p);
    return a.type == type && a.value == who;
}

static Vector2 target(ActionType type, int who)
{
    Rectangle view = view_bounds();
    Vector2 sum = {0};
    int n = 0;
    for (float y = view.y+8; y < view.y+view.height; y += 16) {
        for (float x = view.x+8; x < view.x+view.width; x += 16) {
            Vector2 p = {x,y};
            if (!matches(p,type,who)) continue;
            CHECK(y > view.y+110 && y < 560-view.y && !CheckCollisionPointRec(p,tray_box()));
            sum.x += x;
            sum.y += y;
            ++n;
        }
    }
    if (!n) fprintf(stderr,"Missing action %d for %d\n",type,who);
    CHECK(n >= 8);
    Vector2 p = {sum.x/n,sum.y/n};
    CHECK(matches(p,type,who));
    CHECK(matches((Vector2){p.x+12,p.y+9},type,who));
    CHECK(matches((Vector2){p.x-12,p.y-9},type,who));
    return p;
}

static void reset(void)
{
    game = (Game){.mode = STORY, .drag_food = -1};
    game.camera = (TownCamera){project(17,17),ZOOM_HOME};
    day_init(&game.day);
    game.day.lots[PINEAPPLE_LOT] = (Cell){19,13};
    game.day.lots[PATRICK_LOT] = (Cell){12,19};
    game.day.lots[SQUIDWARD_LOT] = (Cell){14,19};
    game.day.lots[NET_LOT] = (Cell){14,12};
    game.day.lots[FIELDS_LOT] = (Cell){21,17};
    game.day.wishes[DAVE].served = 1;
    game.walkers[SPONGEBOB].position = screen_grid(game.camera,(Vector2){620,433});
    game.walkers[KRABS].position = screen_grid(game.camera,(Vector2){320,405});
    game.walkers[PATRICK].position = screen_grid(game.camera,(Vector2){1010,457});
}

static void choices(void)
{
    reset();
    game.focus_who = SPONGEBOB;
    game.focus_left = 4;
    pin_activity_popup(&game);
    Vector2 dance = target(ACT_WORK_PANEL,SPONGEBOB);
    Vector2 fish = target(ACT_FISH_PANEL,SPONGEBOB);
    Vector2 fields = target(ACT_FIELDS,SPONGEBOB);
    CHECK(fabsf(fish.y-fields.y) >= 44 && fabsf(fields.y-dance.y) >= 44);
    game.day.cooldown[COOLDOWN_FIELDS_SPONGEBOB] = 90*SIM_HZ;
    CHECK(matches(fields,ACT_FIELDS,SPONGEBOB) && matches(fish,ACT_FISH_PANEL,SPONGEBOB));
    CHECK(fabsf(fish.y-dance.y) >= 44 && fabsf(fish.x-dance.x) < 16);
    CHECK(hit((Vector2){fish.x,fminf(fish.y,dance.y)-40}).type == ACT_POPUP);
    CHECK(hit((Vector2){620,411}).type == ACT_NONE);
    CHECK(hit((Vector2){695,574}).type == ACT_NONE && hit((Vector2){695,649}).type == ACT_NONE);
    game.fast = true;
    CHECK(matches(fish,ACT_FISH_PANEL,SPONGEBOB));
    game.activity_open = false;
    CHECK(hit(fish).type == ACT_NONE);
    game.activity_open = true;
    game.focus_left = 0;
    CHECK(hit(dance).type == ACT_NONE);
    game.focus_left = 2;
    game.day.lots[NET_LOT] = (Cell){-1,-1};
    pin_activity_popup(&game);
    target(ACT_FISH_PANEL,SPONGEBOB); // Opens the store before nets are purchased.
    game.focus_who = PATRICK;
    pin_activity_popup(&game);
    Vector2 patrick = target(ACT_FISH_PANEL,PATRICK);
    game.day.lots[SQUIDWARD_LOT] = (Cell){-1,-1};
    pin_activity_popup(&game);
    CHECK(!matches(patrick,ACT_FISH_PANEL,PATRICK));
    target(ACT_WORK_PANEL,PATRICK);
    game.focus_who = KRABS;
    pin_activity_popup(&game);
    Vector2 count = target(ACT_WORK_PANEL,KRABS);
    game.day.lots[PINEAPPLE_LOT] = (Cell){-1,-1};
    pin_activity_popup(&game);
    CHECK(hit(count).type == ACT_NONE);

    reset();
    game.focus_who = SPONGEBOB;
    game.focus_left = 4;
    game.camera.zoom = ZOOM_MAX;
    game.walkers[SPONGEBOB].position = screen_grid(game.camera,(Vector2){1250,220});
    pin_activity_popup(&game);
    CHECK(target(ACT_WORK_PANEL,SPONGEBOB).x < 1200);
    CHECK(target(ACT_FISH_PANEL,SPONGEBOB).x < 1200);
}

static void rewards(void)
{
    reset();
    FirstDay *d = &game.day;
    d->work[KRABS].phase = d->work[SPONGEBOB].phase = WORK_READY;
    d->trips[0] = (FishingTrip){.members = 1 << SPONGEBOB, .fields = 1};
    d->trips[1] = (FishingTrip){.members = 1 << PATRICK};
    d->moments = (1 << SPONGEBOB) | (1 << PATRICK) | (1 << (PATRICK+MOMENT_BONUS_SHIFT));
    game.focus_left = 4;
    game.focus_who = SPONGEBOB;
    pin_activity_popup(&game);
    Vector2 points[] = {
        target(ACT_WORK_CLAIM,SPONGEBOB), target(ACT_FISH_CLAIM,SPONGEBOB),
        target(ACT_MOMENT_CLAIM,SPONGEBOB), target(ACT_WORK_CLAIM,KRABS),
        target(ACT_FISH_CLAIM,PATRICK), target(ACT_MOMENT_CLAIM,PATRICK)
    };
    for (int i = 0; i < 6; ++i) {
        Vector2 p = points[i];
        for (int j = 0; j < i; ++j)
            CHECK(hypotf(points[j].x-p.x,points[j].y-p.y) > 54);
        int who = hit(p).value;
        CHECK(!CheckCollisionCircleRec(p,24,wish_box(&game,who)));
        CHECK(!CheckCollisionCircleRec(p,24,resident_box(&game,who)));
        CHECK(!matches((Vector2){p.x+28,p.y+28},hit(p).type,who));
    }
    target(ACT_WORK_PANEL,SPONGEBOB);
    target(ACT_FISH_PANEL,SPONGEBOB);
    game.drag_food = SALAD;
    CHECK(hit(points[0]).type == ACT_NONE);
    game.drag_food = -1;
    game.panning = true;
    CHECK(hit(points[1]).type == ACT_NONE);
    game.panning = false;
    game.panel = PAUSE_PANEL;
    CHECK(hit(points[2]).type == ACT_NONE);
    game.panel = NO_PANEL;
    game.tool = PLACE;
    CHECK(hit(points[3]).type == ACT_NONE);
    game.tool = BROWSE;
    d->visits[PATRICK] = VISIT_TICKS;
    CHECK(!matches(points[5],ACT_MOMENT_CLAIM,PATRICK));
    d->trips[0] = (FishingTrip){0};
    d->trips[1].members |= 1 << SPONGEBOB;
    Vector2 pair = target(ACT_FISH_CLAIM,PATRICK);
    CHECK(pair.x < 850); // Hosted by SpongeBob, still claimed by the leader.
}

static void timers(void)
{
    reset();
    FirstDay *d = &game.day;
    d->work[KRABS] = (IndoorJob){WORK_INSIDE,COUNT_TICKS};
    d->trips[0] = (FishingTrip){.members = 1 << SPONGEBOB, .ticks = FISH_TICKS};
    d->trips[1] = (FishingTrip){.members = 1 << PATRICK, .ticks = FIELDS_TICKS, .fields = 1};
    d->moments = 1 << PATRICK;
    Vector2 work = target(ACT_WORK_PANEL,KRABS);
    Vector2 trip = target(ACT_FISH_PANEL,SPONGEBOB);
    Vector2 fields = target(ACT_FIELDS,PATRICK);
    CHECK(work.y < 350 && trip.y < 400 && fields.x > 640);
    CHECK(hit(cell_screen(game.camera,13,16)).type == ACT_NONE);
    d->trips[0].fields = 1;
    target(ACT_FIELDS,SPONGEBOB);
    target(ACT_FIELDS,PATRICK);
    d->trips[1].ticks = 0;
    target(ACT_FISH_CLAIM,PATRICK);
    target(ACT_MOMENT_CLAIM,PATRICK);
}

static void crowded_street(void)
{
    reset();
    game.walkers[PATRICK].position = game.walkers[SPONGEBOB].position;
    game.day.moments = (1 << SPONGEBOB) | (1 << PATRICK);
    game.day.trips[0].members = (1 << SPONGEBOB) | (1 << PATRICK);
    Vector2 pair = target(ACT_FISH_CLAIM,SPONGEBOB);
    target(ACT_MOMENT_CLAIM,SPONGEBOB);
    target(ACT_MOMENT_CLAIM,PATRICK);
    game.pointer = pair;
    Ui ui = {.game = &game, .art = &art, .act = {ACT_RESIDENT,PATRICK}};
    activity_hud(&ui);
    CHECK(ui.act.type == ACT_RESIDENT);
    ui.live = true;
    game.drag_food = BURGER;
    activity_hud(&ui);
    CHECK(ui.act.type == ACT_RESIDENT && ui.act.value == PATRICK);
    game.drag_food = -1;
    game.day.trips[0].fields = 1;
    game.day.trips[0].ticks = FIELDS_TICKS;
    for (int y = 160; y < 550; y += 24)
        for (int x = 170; x < VIEW_W; x += 24)
            CHECK(hit((Vector2){x,y}).type != ACT_MOMENT_CLAIM);
}

static int strip_claim(float x, float y)
{
    // Reserve all street space as if a full set of pickups was visible.
    Rectangle street = {0,110,1280,450};
    game.pointer = (Vector2){x,y};
    Ui ui = {.game=&game,.art=&art,.live=true};
    activity_hud_avoiding(&ui,&street,1);
    CHECK(ui.act.type == ACT_WORK_CLAIM);
    return ui.act.value;
}

static void crowded_strip(void)
{
    reset();
    game.day.lots[DAVE_LOT] = (Cell){19,15};
    for (int i = KRABS; i <= SQUIDWARD; ++i) {
        CHECK(day_work_unlocked(&game.day,i));
        game.walkers[i].position = screen_grid(game.camera,(Vector2){320+100*i,420});
        game.day.work[i].phase = WORK_READY;
    }
    // Three claims across, two centered below. When Krabs leaves, the
    // fourth claim moves to the spot above it instead of across the strip.
    CHECK(strip_claim(572,610) == KRABS && strip_claim(636,610) == SPONGEBOB);
    CHECK(strip_claim(700,610) == DAVE);
    CHECK(strip_claim(668,674) == PATRICK && strip_claim(604,674) == SQUIDWARD);
    game.walkers[KRABS].position = screen_grid(game.camera,(Vector2){-300,420});
    CHECK(strip_claim(700,610) == PATRICK && strip_claim(636,674) == SQUIDWARD);
}

static Action work_hit(int who, Vector2 p)
{
    game.worker = who;
    game.pointer = p;
    Ui ui = {.game = &game, .art = &art, .live = true};
    work_panel(&ui);
    return ui.act;
}

static Action work_button(int who)
{
    return work_hit(who,(Vector2){640,537});
}

static void karate(void)
{
    reset();
    FirstDay *d = &game.day;
    game.focus_who = SPONGEBOB;
    game.focus_left = 4;
    d->lots[SANDY_LOT] = (Cell){9,9};
    game.walkers[SANDY].position = screen_grid(game.camera,(Vector2){684,433});
    pin_activity_popup(&game);
    Vector2 spar = target(ACT_SPAR_PANEL,SANDY);
    CHECK(spar.y > target(ACT_WORK_PANEL,SPONGEBOB).y);
    target(ACT_FISH_PANEL,SPONGEBOB);
    d->lots[SANDY_LOT] = (Cell){-1,-1};
    CHECK(hit(spar).type != ACT_SPAR_PANEL);
    d->lots[SANDY_LOT] = (Cell){9,9};
    game.activity_open = false;
    Vector2 solo = {688,271}, team = {843,271};
    Action a = work_hit(SANDY,team);
    CHECK(a.type == ACT_SPAR_PREVIEW && a.value == 1);
    game.spar_preview = true;
    a = work_hit(SANDY,solo);
    CHECK(a.type == ACT_SPAR_PREVIEW && a.value == 0);
    game.meals[SANDY].left = 1;
    CHECK(work_button(SANDY).type == ACT_BLOCK);
    game.meals[SANDY].left = 0;
    game.meals[SPONGEBOB].left = 1;
    CHECK(work_button(SANDY).type == ACT_BLOCK);
    game.meals[SPONGEBOB].left = 0;
    d->visits[SPONGEBOB] = VISIT_TICKS;
    CHECK(work_button(SANDY).type == ACT_BLOCK);
    d->visits[SPONGEBOB] = 0;
    d->trips[0].members = 1 << SPONGEBOB;
    CHECK(work_button(SANDY).type == ACT_BLOCK);
    d->trips[0].members = 0;
    d->work[SPONGEBOB].phase = WORK_READY;
    CHECK(work_button(SANDY).type == ACT_BLOCK);
    game.spar_preview = false;
    CHECK(work_button(SANDY).type == ACT_WORK_START);
    d->work[SPONGEBOB].phase = WORK_IDLE;
    game.spar_preview = true;
    a = work_button(SANDY);
    CHECK(a.type == ACT_SPAR_START && a.value == SANDY);
    CHECK(day_spar_start(d));
    game.spar_preview = false;
    CHECK(work_button(SANDY).type == ACT_CLOSE);
    CHECK(work_hit(SANDY,solo).type != ACT_SPAR_PREVIEW);
    CHECK(work_button(SPONGEBOB).type == ACT_SPAR_PANEL);
    target(ACT_WORK_PANEL,SANDY);
    CHECK(day_spar_begin(d));
    for (int zoom = ZOOM_HOME; zoom <= ZOOM_MAX; ++zoom) {
        game.camera.zoom = zoom;
        Vector2 p = target(ACT_WORK_PANEL,SANDY);
        Rectangle pill = {p.x-51,p.y-21,102,42};
        CHECK(!CheckCollisionRecs(pill,resident_box(&game,SANDY)));
        CHECK(!CheckCollisionRecs(pill,resident_box(&game,SPONGEBOB)));
    }
    CHECK(work_step(d,work_duration(SANDY)));
    Vector2 reward = target(ACT_WORK_CLAIM,SANDY);
    a = work_button(SANDY);
    CHECK(a.type == ACT_WORK_CLAIM && a.value == SANDY);
    d->kitchen.coins = INT_MAX-11;
    CHECK(work_button(SANDY).type == ACT_BLOCK);
    d->kitchen.coins = 0;
    CHECK(day_work_claim(d,SANDY,NULL));
    CHECK(hit(reward).type == ACT_NONE);
    CHECK(work_hit(SANDY,team).type == ACT_SPAR_PREVIEW);
    CHECK(work_button(SANDY).type == ACT_WORK_START);
    game.spar_preview = true;
    CHECK(work_button(SANDY).type == ACT_BLOCK);
    CHECK(work_button(SPONGEBOB).type == ACT_WORK_START);
    day_step(d,ACTIVITY_COOLDOWN_TICKS);
    CHECK(work_button(SANDY).type == ACT_SPAR_START);
}

static ActionType fish_button(int who, bool pair, bool fields)
{
    game.fisher = who;
    game.pointer = fields ? (Vector2){pair ? 1072 : 775,637} : (Vector2){pair ? 846 : 434,459};
    Ui ui = {.game = &game, .art = &art, .live = true};
    if (fields) fields_panel(&ui);
    else fishing_panel(&ui);
    return ui.act.type;
}

static void cooldowns(void)
{
    reset();
    FirstDay *d = &game.day;
    d->lots[SANDY_LOT] = (Cell){9,9};
    d->fishing_seed = d->fishing_done = 1;
    game.focus_left = 4;
    game.focus_who = SPONGEBOB;
    pin_activity_popup(&game);
    Vector2 dance = target(ACT_WORK_PANEL,SPONGEBOB);
    Vector2 fish = target(ACT_FISH_PANEL,SPONGEBOB);
    Vector2 spar = target(ACT_SPAR_PANEL,SANDY);
    d->work[SPONGEBOB].phase = WORK_READY;
    CHECK(day_work_claim(d,SPONGEBOB,NULL));
    d->work[SANDY].phase = WORK_READY;
    CHECK(day_work_claim(d,SANDY,NULL));
    CHECK(work_button(SANDY).type == ACT_BLOCK);
    CHECK(work_hit(SANDY,(Vector2){688,271}).type == ACT_SPAR_PREVIEW);
    game.spar_preview = true;
    CHECK(work_button(SANDY).type == ACT_SPAR_START);
    game.fast = true;
    CHECK(!strcmp(ui_countdown(118*SIM_HZ+1),"1:59"));
    CHECK(!strcmp(ui_countdown(MOVIE_TICKS-1),"45:00"));
    CHECK(!strcmp(ui_countdown(DRUM_TICKS-61*SIM_HZ),"58:59"));
    CHECK(!strcmp(ui_countdown(MUSEUM_TICKS),"1:30:00"));
    CHECK(!strcmp(ui_countdown(ui_job_eta(&game,MOVIE_TICKS)),"2:15"));
    CHECK(!strcmp(ui_countdown(ui_job_eta(&game,MARS_TICKS)),"1:30"));
    CHECK(!strcmp(ui_countdown(ui_job_eta(&game,LAB_TICKS)),"0:45"));
    CHECK(!strcmp(ui_countdown(ui_job_eta(&game,ALLOWANCE_TICKS)),"3:00"));
    CHECK(!strcmp(ui_countdown(ui_job_eta(&game,GRILL_CONTEST_TICKS)),"3:00"));
    CHECK(!strcmp(ui_countdown(ui_job_eta(&game,GYM_TICKS)),"3:00"));
    CHECK(!strcmp(ui_countdown(ui_job_eta(&game,STASH_TICKS)),"1:30"));
    CHECK(ui_job_eta(&game,ACTIVITY_COOLDOWN_TICKS) == 6*SIM_HZ);
    CHECK(ui_job_eta(&game,20*SIM_HZ+1) == SIM_HZ+1);
    CHECK(ui_job_eta(&game,0) == 0 && ui_job_eta(&game,1) == 1);
    CHECK(!strcmp(ui_countdown(1),"0:01"));
    for (int fields = 0; fields <= 1; ++fields) {
        d->trips[0] = (FishingTrip){.members = 1 << SPONGEBOB, .fields = fields};
        CHECK(day_fish_claim(d,SPONGEBOB,NULL));
        CHECK(fish_button(SPONGEBOB,false,fields) == ACT_BLOCK);
        CHECK(fish_button(PATRICK,false,fields) == ACT_FISH_SOLO);
        CHECK(fish_button(SPONGEBOB,true,fields) == ACT_FISH_PAIR);
        d->trips[1] = (FishingTrip){.members = (1 << PATRICK) | (1 << SPONGEBOB), .fields = fields};
        CHECK(day_fish_claim(d,PATRICK,NULL));
        CHECK(fish_button(PATRICK,true,fields) == ACT_BLOCK);
        CHECK(fish_button(SPONGEBOB,true,fields) == ACT_BLOCK);
        CHECK(fish_button(PATRICK,false,fields) == ACT_FISH_SOLO);
        if (!fields) {
            CHECK(fish_button(SPONGEBOB,false,true) == ACT_FISH_SOLO);
            CHECK(fish_button(PATRICK,true,true) == ACT_FISH_PAIR);
        }
    }
    day_step(d,ACTIVITY_COOLDOWN_TICKS-1);
    CHECK(matches(dance,ACT_WORK_PANEL,SPONGEBOB));
    CHECK(matches(fish,ACT_FISH_PANEL,SPONGEBOB));
    CHECK(matches(spar,ACT_SPAR_PANEL,SANDY));
    CHECK(work_button(SPONGEBOB).type == ACT_BLOCK);
    CHECK(fish_button(SPONGEBOB,false,false) == ACT_BLOCK);
    CHECK(fish_button(PATRICK,true,true) == ACT_BLOCK);
    day_step(d,1);
    CHECK(matches(dance,ACT_WORK_PANEL,SPONGEBOB));
    CHECK(matches(fish,ACT_FISH_PANEL,SPONGEBOB));
    CHECK(work_button(SPONGEBOB).type == ACT_WORK_START);
    CHECK(fish_button(SPONGEBOB,false,false) == ACT_FISH_SOLO);
    CHECK(fish_button(PATRICK,true,true) == ACT_FISH_PAIR);
}

static void outdoor_jobs(void)
{
    reset();
    FirstDay *d = &game.day;
    d->lots[DAVE_LOT] = (Cell){19,15};
    d->lots[SANDY_LOT] = (Cell){9,9};
    d->lots[JUDY_LOT] = (Cell){16,14};
    d->lots[HARRY_LOT] = (Cell){19,18};
    game.focus_left = 4;
    for (int who = DAVE; who <= HARRY; ++who) {
        game.walkers[who].position = screen_grid(game.camera,(Vector2){600,400});
        game.focus_who = who;
        pin_activity_popup(&game);
        target(ACT_WORK_PANEL,who);
        Action start = work_button(who);
        CHECK(start.type == ACT_WORK_START && start.value == who);
    }
    game.activity_open = false;
    game.focus_left = 0;
    game.camera.zoom = ZOOM_MAX;
    game.camera.center = project(12.5f,19.5f);
    game.walkers[PATRICK].position = (Vector2){12.5f,19.5f};
    CHECK(day_work_start(d,PATRICK));
    target(ACT_WORK_PANEL,PATRICK);
    CHECK(day_work_enter(d,PATRICK));
    Vector2 lift = target(ACT_WORK_PANEL,PATRICK);
    CHECK(!CheckCollisionRecs((Rectangle){lift.x-47,lift.y-18,94,36},
                              (Rectangle){526,34,228,326}));
    game.focus_left = 4;
    game.focus_who = PATRICK;
    pin_activity_popup(&game);
    target(ACT_FISH_PANEL,PATRICK);
    CHECK(matches(lift,ACT_WORK_PANEL,PATRICK));

    game.activity_open = false;
    game.focus_left = 0;
    game.camera = (TownCamera){project(17,17),ZOOM_HOME};
    for (int who = DAVE; who <= HARRY; ++who) {
        if (who != PATRICK) CHECK(day_work_start(d,who));
        CHECK(work_button(who).type == ACT_CLOSE);
    }
    for (int who = DAVE; who <= HARRY; ++who) {
        Vector2 p = target(ACT_WORK_PANEL,who);
        CHECK(!CheckCollisionPointRec(p,resident_box(&game,who)));
        CHECK(!CheckCollisionPointRec(p,wish_box(&game,who)));
    }
    CHECK(work_step(d,300*SIM_HZ));
    d->work[KRABS].phase = d->work[SPONGEBOB].phase = WORK_READY;
    d->moments = (1 << SPONGEBOB) | (1 << PATRICK);
    d->trips[0].members = 1 << SPONGEBOB;
    d->trips[1].members = 1 << PATRICK;
    for (int who = 0; who <= HARRY; ++who) target(ACT_WORK_CLAIM,who);
    target(ACT_MOMENT_CLAIM,PATRICK);
    target(ACT_FISH_CLAIM,PATRICK);
    d->kitchen.coins = INT_MAX;
    CHECK(work_button(HARRY).type == ACT_BLOCK);
    CHECK(work_button(DAVE).type == ACT_WORK_CLAIM);
}

static Action menu_at(float x, float y)
{
    game.pointer = (Vector2){x,y};
    return menus(&game,&art,false);
}

static void extended_view(void)
{
    reset();
    viewport_fit(2560,720);
    game.walkers[SPONGEBOB].position = screen_grid(game.camera,(Vector2){-414,400});
    Rectangle wish = wish_box(&game,SPONGEBOB);
    Action cloud = menu_at(wish.x+43,wish.y+30);
    CHECK(cloud.type == ACT_RESIDENT && cloud.value == SPONGEBOB);
    editor_action(&game,cloud);
    CHECK(game.activity_open && target(ACT_FISH_PANEL,SPONGEBOB).x < 0);
    game.activity_open = false;
    game.day.moments = 1 << SPONGEBOB;
    CHECK(target(ACT_MOMENT_CLAIM,SPONGEBOB).x < 0);
    game.walkers[SPONGEBOB].position = screen_grid(game.camera,(Vector2){1730,400});
    CHECK(target(ACT_MOMENT_CLAIM,SPONGEBOB).x > VIEW_W);

    viewport_fit(1280,960);
    game.walkers[SPONGEBOB].position = screen_grid(game.camera,(Vector2){1110,85});
    CHECK(target(ACT_MOMENT_CLAIM,SPONGEBOB).y < 110);
    game.walkers[SPONGEBOB].position = screen_grid(game.camera,(Vector2){1110,808});
    CHECK(target(ACT_MOMENT_CLAIM,SPONGEBOB).y > 560);
    viewport_fit(VIEW_W,VIEW_H);
}

static void ticki_sign(void)
{
    reset();
    FirstDay *d = &game.day;
    day_init(d);
    d->lots[PINEAPPLE_LOT] = (Cell){13,21};
    d->lots[FIELDS_LOT] = (Cell){20,21};
    game.panel = BUILD_PANEL;
    game.build_page = 1;
    d->kitchen.coins = 299;
    CHECK(menu_at(780,450).type == ACT_BLOCK);
    d->kitchen.coins = 300;
    d->lots[FIELDS_LOT] = (Cell){-1,-1};
    CHECK(menu_at(780,450).type == ACT_BLOCK);
    d->lots[FIELDS_LOT] = (Cell){20,21};
    CHECK(day_town(d,&game.town));
    Action build = menu_at(780,450);
    CHECK(build.type == ACT_LOT && build.value == TICKI_LOT);
    editor_action(&game,build);
    CHECK(game.tool == PLACE && game.preview.kind == TICKI_SIGN);
    CHECK(!catalog_placeable(TICKI_SIGN) && !catalog_rotatable(TICKI_SIGN));
    editor_action(&game,(Action){ACT_FLIP,0});
    CHECK(game.preview_flipped == 1);
    editor_action(&game,(Action){ACT_FLIP,0});
    CHECK(game.preview_flipped == 0);
    editor_action(&game,(Action){ACT_FLIP,0});
    game.preview = (Object){TICKI_SIGN,20,9};
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(day_built(d,TICKI_LOT) && !d->kitchen.coins);
    int index = day_lot_index(d,TICKI_LOT);
    CHECK(index >= 0 && game.town.flipped[index] == 1);
    game.panel = BUILD_PANEL;
    Action find = menu_at(760,450);
    CHECK(find.type == ACT_FIND && find.value == TICKI_SIGN);
    editor_action(&game,find);
    CHECK(game.panel == NO_PANEL && game.find_index == index);
    story_click(&game,index);
    CHECK(game.panel == DESTINATION_PANEL && game.destination.map == TICKI);
    for (int phase = TIKI_ARRIVING; phase <= TIKI_RETURN; ++phase) {
        game.panel = NO_PANEL;
        d->tiki.phase = phase;
        d->tiki.ticks = phase == TIKI_SING ? TIKI_TICKS :
                        phase == TIKI_ARRIVING || phase == TIKI_RETURN ? TIKI_TRAVEL : 0;
        game.destination.mode = DEST_TIKI;
        Vector2 p = target(ACT_TIKI_PANEL,SPONGEBOB);
        editor_action(&game,hit(p));
        CHECK(game.panel == DESTINATION_PANEL && game.destination.map == TICKI &&
              game.destination.mode == DEST_BROWSE && d->tiki.phase == phase);
    }
}

static void workshop(void)
{
    reset();
    FirstDay *d = &game.day;
    d->lots[CHUM_LOT] = (Cell){19,20};
    d->lots[CHUMINATOR_LOT] = (Cell){17,20};
    d->chum_served = d->lab_done = 1;
    d->kitchen.coins = WORKSHOP_PRICE;
    game.panel = BUILD_PANEL;
    game.build_page = 6;
    CHECK(menu_at(513,603).type == ACT_BLOCK);
    d->work_done[PLANKTON] = 1;
    Action build = menu_at(513,603);
    CHECK(build.type == ACT_LOT && build.value == WORKSHOP_LOT);

    // Completion while browsing another panel waits for the next free frame.
    d->lots[WORKSHOP_LOT] = (Cell){17,15};
    d->construction[WORKSHOP_LOT] = 1;
    int index = day_lot_index(d,WORKSHOP_LOT);
    game.town.count = index+1;
    game.town.objects[index] = (Object){WORKSHOP,17,15};
    story_build_step(&game,1);
    CHECK(game.panel == BUILD_PANEL && !game.arrivals && d->workshop_welcome);
    editor_action(&game,(Action){ACT_CLOSE,0});
    story_milestone(&game,story_stage(d));
    CHECK(game.panel == WORKSHOP_PANEL && !game.arrivals && !d->workshop_welcome);
    editor_action(&game,(Action){ACT_CLOSE,0});
    story_milestone(&game,story_stage(d));
    CHECK(game.panel == NO_PANEL);
    story_click(&game,index);
    for (int who = BOT_RED; who <= BOT_BLUE; ++who) {
        game.walkers[who].position = screen_grid(game.camera,(Vector2){640,400});
        CHECK(game.panel == WORKSHOP_PANEL);
        Action job = menu_at(640+298*(who-BOT_GREEN),457);
        CHECK(job.type == ACT_WORK_PANEL && job.value == who);
        editor_action(&game,job);
        CHECK(game.panel == WORK_PANEL && game.worker == who);
        editor_action(&game,menu_at(640,537));
        CHECK(game.panel == WORKSHOP_PANEL && d->work[who].phase == WORK_OUTSIDE);
    }
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(game.panel == NO_PANEL);
    CHECK(work_step(d,BOT_JOB_TICKS));
    for (int who = BOT_RED; who <= BOT_BLUE; ++who) target(ACT_WORK_CLAIM,who);
    editor_action(&game,(Action){ACT_WORK_CLAIM,BOT_GREEN});
    CHECK(work_button(BOT_GREEN).type == ACT_BLOCK);
    CHECK(work_button(BOT_RED).type == ACT_WORK_CLAIM && work_button(BOT_BLUE).type == ACT_WORK_CLAIM);
    game.focus_who = BOT_GREEN;
    game.focus_left = 4;
    pin_activity_popup(&game);
    target(ACT_WORK_PANEL,BOT_GREEN);
    editor_action(&game,hit(target(ACT_WORKSHOP,0)));
    CHECK(game.panel == WORKSHOP_PANEL && menu_at(910,562).type == ACT_BLOCK);
    d->workshop_rent = 0;
    editor_action(&game,(Action){ACT_CLOSE,0});
    bool found = false;
    for (int y = 120; !found && y < 566; y += 24) {
        for (int x = 160; x < VIEW_W; x += 24) {
            Action a = menu_at(x,y);
            if (a.type != ACT_RENT || a.value != WORKSHOP_LOT) continue;
            found = true;
            break;
        }
    }
    CHECK(found);
    story_click(&game,index);
    CHECK(game.panel == WORKSHOP_PANEL && !d->workshop_rent);
    Action rent = menu_at(910,562);
    CHECK(rent.type == ACT_RENT && rent.value == WORKSHOP_LOT);
    editor_action(&game,rent);
    CHECK(d->workshop_rent == WORKSHOP_RENT_TICKS && menu_at(910,562).type == ACT_BLOCK);
}

static void pinned_selection(void)
{
    reset();
    game.day.lots[SANDY_LOT] = (Cell){9,9};
    editor_action(&game,(Action){ACT_RESIDENT,SPONGEBOB});
    CHECK(game.activity_open);
    Vector2 fish = target(ACT_FISH_PANEL,SPONGEBOB);
    Vector2 dance = target(ACT_WORK_PANEL,SPONGEBOB);
    Vector2 karate = target(ACT_SPAR_PANEL,SANDY);
    // Let walkers, their wish clouds and a pickup cross the menu during a
    // press. The original targets must still win when the pointer releases.
    game.pressed = true;
    game.pointer = karate;
    Action pressed = menus(&game,&art,false);
    CHECK(pressed.type == ACT_SPAR_PANEL);
    for (int i = 0; i < 80; ++i) {
        game.walkers[PATRICK].position = screen_grid(game.camera,(Vector2){fish.x-160+4*i,fish.y+30});
        game.walkers[KRABS].position = screen_grid(game.camera,karate);
        game.walkers[SPONGEBOB].position.x += .03f;
        game.day.wishes[SPONGEBOB].wait = i%2;
        game.day.work[KRABS].phase = i < 40 ? WORK_INSIDE : WORK_READY;
        game.day.moments = 1 << PATRICK;
        CHECK(matches(fish,ACT_FISH_PANEL,SPONGEBOB));
        CHECK(matches(dance,ACT_WORK_PANEL,SPONGEBOB));
        game.pointer = karate;
        Action release = menus(&game,&art,false);
        CHECK(release.type == pressed.type && release.value == pressed.value);
    }
    game.pressed = false;
    editor_action(&game,pressed);
    CHECK(game.panel == WORK_PANEL && game.worker == SANDY && game.spar_preview);
    CHECK(!game.activity_open);
}

int main(void)
{
    extended_view();
    pinned_selection();
    choices();
    rewards();
    timers();
    crowded_street();
    crowded_strip();
    karate();
    cooldowns();
    outdoor_jobs();
    ticki_sign();
    workshop();
    return 0;
}
