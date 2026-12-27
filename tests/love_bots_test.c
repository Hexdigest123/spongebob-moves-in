/* The Workshop residents in scene 3112. No live event, audio device or disk save. */
#include "pier.h"
#include "core/day_codec.h"
#include "core/season.h"
#include "render/love_bot.inc"
#include "ui/widgets.h"

enum { FEB = 20280201, LAST = 20280229, MARCH = 20280301, UPGRADE_GOAL = 4, LOVE_GOAL = 5 };
static Season upgraded;

static void portraits(bool love)
{
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        Texture2D expected = love && is_bot(i) ? art.love_bots[i-BOT_RED] : art.people[i];
        CHECK(activity_portrait(&game,&art,i).id == expected.id);
    }
}

static Object room(int kind)
{
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            Object o = {kind,x,y};
            if (day_check_facing(&game.day,&game.town,o,-1,0) == PLACE_OK) return o;
        }
    CHECK(false);
    return (Object){0};
}

static void build(int kind)
{
    CHECK(day_build(&game.day,&game.town,room(kind)));
}

static void row(void)
{
    for (int i = BOT_RED; i <= BOT_BLUE; ++i)
        draw_actor(&art,i,resident_box(&game,i),game.walkers[i].left,WHITE);
}

static void same_row(Image expected, bool love)
{
    portraits(love);
    Image actual = shot_on(row,BLACK);
    CHECK(!compare(expected,actual,0).over);
    UnloadImage(actual);
}

static void progress(void)
{
    game_init(&game);
    game.mode = STORY;
    game.local_date = FEB;
    FirstDay *d = &game.day;
    day_init(d);
    d->sectors = 0xffff;
    d->kitchen.coins = d->kitchen.xp = 200000;
    CHECK(day_town(d,&game.town));
    build(PINEAPPLE);
    d->harvests = 63;
    d->kitchen.stock[BURGER] = 1;
    build(DAVE_HOME);
    CHECK(day_deliver(d,DAVE,0,NULL) && day_clear(d,(Cell){26,9},0));
    build(BAKERY);
    build(ROCK_HOME);
    build(MOAI);
    build(NET_STORE);
    build(CHUM_BUCKET);
    build(CHUMINATOR);
    d->chum_made = d->chum_served = d->wishes[PLANKTON].served = 1;
    d->lab_done = d->work_done[PLANKTON] = 1;
    build(WORKSHOP);
    static uint8_t other[DAY_SAVE_BYTES], before[DAY_SAVE_BYTES], after[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    size_t other_size = day_encode(d,other);
    CHECK(other_size);
    CHECK(season_date(d,FEB) == SEASON_STARTED);
    season_told(d);
    CHECK(season_place(d,&game.town,room(FUN_FACTORY)));
    // Stage the Heart total and earlier goals, then play the upgrade.
    d->season.goal = UPGRADE_GOAL;
    season_earn(d,SEASON_TOP);
    CHECK(season_waiting(d));
    portraits(false);
    build(TREEDOME);
    season_told(d);
    CHECK(season_goal(d) && season_task_start(d,season_goal(d)->tasks[0]-1));
    portraits(false);
    CHECK(season_run(d,120*SIM_HZ));
    portraits(false);
    // Keep the street positions and shared actor sheet fixed across loads.
    game.camera = (TownCamera){project(12,12),ZOOM_MAX};
    for (int i = BOT_RED; i <= BOT_BLUE; ++i)
        game.walkers[i].position = (Vector2){12+i-BOT_GREEN,12-i+BOT_GREEN};
    Image ordinary = shot_on(row,BLACK);
    size_t n = day_encode(d,before);
    CHECK(n && season_task_claim(d,PLANKTON,NULL));
    CHECK(d->season.goal == LOVE_GOAL && !d->season.told && day_valid(d));
    portraits(true);
    upgraded = d->season;
    size_t m = day_encode(d,after);
    Image changed = shot_on(row,BLACK);
    CHECK(compare(ordinary,changed,12).over > 500);
    CHECK(m && day_decode(d,other,other_size));
    same_row(ordinary,false);
    CHECK(day_decode(d,after,m));
    same_row(changed,true);
    CHECK(day_decode(d,before,n));
    same_row(ordinary,false);
    CHECK(day_decode(d,after,m));
    same_row(changed,true);
    CHECK(day_encode(d,again) == m && !memcmp(again,after,m));
    d->season.count = 599;
    portraits(false);
    d->season.count = 600;
    portraits(true);
    d->season.placed = 0;
    portraits(false);
    d->season = upgraded;
    d->season.over = 1;
    portraits(false);
    d->season = upgraded;
    d->season.goal = season_def(d)->goal_count+1;
    portraits(false);
    d->season = upgraded;
    season_told(d);
    for (int i = 0; i < 3; ++i) CHECK(season_task_start(d,season_goal(d)->tasks[i]-1));
    portraits(true);
    CHECK(season_run(d,120*SIM_HZ));
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) CHECK(season_task_claim(d,i,NULL));
    for (int i = LOVE_GOAL+1; i <= season_def(d)->goal_count; ++i) {
        d->season.goal = i;
        portraits(true);
    }
    // Even the ungated final aim cannot confer the look on a small town.
    const int lots[] = {SANDY_LOT,SQUIDWARD_LOT,CHUM_LOT,WORKSHOP_LOT,PATRICK_LOT};
    for (size_t i = 0; i < sizeof lots/sizeof *lots; ++i) {
        d->construction[lots[i]] = 1;
        portraits(false);
        d->construction[lots[i]] = 0;
    }
    game.mode = SANDBOX;
    same_row(ordinary,false);
    game.mode = STORY;
    const int outside[] = {0,20280131,20270214,20290214,MARCH};
    for (int i = 0; i < 5; ++i) {
        game.local_date = outside[i];
        portraits(false);
    }
    game.local_date = LAST;
    same_row(changed,true);
    CHECK(season_date(d,MARCH) == SEASON_ENDED);
    same_row(ordinary,false);
    game.local_date = 20281201;
    CHECK(season_date(d,20281201) == SEASON_STARTED && d->season.id == SEASON_WINTER);
    same_row(ordinary,false);
    CHECK(season_date(d,20290107) == SEASON_ENDED);
    game.local_date = 20290201;
    CHECK(season_date(d,20290201) == SEASON_STARTED && d->season.id == SEASON_SWEETHEARTS);
    same_row(ordinary,false);
    // Isolate the ID check even if a different event reaches the same index.
    game.local_date = FEB;
    d->season = upgraded;
    d->season.id = SEASON_SWEETHEARTS;
    portraits(false);
    UnloadImage(ordinary);
    UnloadImage(changed);
}

static void joints(void)
{
    const RigData *r = art.cast->models+BOT_RED;
    CHECK(love_sockets(r) && r->vertices == 107 && r->body_triangles == 43 && r->triangles == 63);
    CHECK(sizeof love_points/sizeof *love_points == 18 && sizeof love_indices/sizeof *love_indices == 30);
    int total = 0;
    for (int id = 0; id < 7; ++id) {
        CHECK(r->clips[id].count);
        for (int f = 0; f < r->clips[id].count; ++f) {
            RigMatrix pose[48];
            rig_sample(r,id,f,pose);
            for (int i = 0; i < 30; ++i) {
                CHECK(love_indices[i] < 18);
                const RigVertex *v = love_points+love_indices[i];
                const char *parent = i < 6 ? "BN_L_ANTENNA" : i < 12 ? "BN_R_ANTENNA" : "BN_BODY";
                CHECK(!strcmp(r->names[v->joints[0]],parent) && v->local[0][3] == 1);
                float p[3] = {0};
                for (int j = 0; j < 3; ++j)
                    for (int k = 0; k < 4; ++k)
                        p[j] += pose[v->joints[0]].m[j][k]*v->local[0][k];
                CHECK(fabsf(p[0])*6.15f < 72 && (p[1]+.55f)*6.15f > -24 && (p[1]+.55f)*6.15f < 120);
                CHECK(isfinite(p[2]) && v->uv[0] >= 0 && v->uv[0] <= 1 && v->uv[1] >= 0 && v->uv[1] <= 1);
            }
            ++total;
        }
    }
    CHECK(total == 330);
}

// Place the three residents on a clear section of the picture test's pier.
static void lineup(void)
{
    stage();
    game.panel = NO_PANEL;
    game.local_date = FEB;
    game.day.season = upgraded;
    game.day.lots[WORKSHOP_LOT] = (Cell){17,15};
    game.day.lots[PATRICK_LOT] = (Cell){15,21};
    game.day.lots[CHUM_LOT] = (Cell){19,20};
    game.day.lots[SANDY_LOT] = (Cell){10,20};
    game.day.lots[SQUIDWARD_LOT] = (Cell){13,5};
    look(27,5,ZOOM_MAX);
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
        int k = i-BOT_GREEN;
        visitor(i,26-2*k,5+2*k);
        game.walkers[i].phase = STROLL;
        game.day.visits[i] = 0;
        CHECK(resident_available(&game,i));
    }
    portraits(true);
}

static void differences(Image a, Image b)
{
    int count[3] = {0};
    for (int y = 0; y < a.height; ++y)
        for (int x = 0; x < a.width; ++x) {
            int n = y*a.width+x;
            if (apart(((Color *)a.data)[n],((Color *)b.data)[n]) < 12) continue;
            int nearest = 0;
            float dist = INFINITY;
            for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
                Rectangle r = resident_box(&game,i);
                float dx = fabsf(x-r.x-r.width/2);
                if (dx < dist) nearest = i-BOT_RED, dist = dx;
            }
            ++count[nearest];
        }
    for (int i = 0; i < 3; ++i) CHECK(count[i] > 12);
}

static void pair(void (*draw)(void))
{
    game.local_date = MARCH;
    Image plain = shot_on(draw,BLACK);
    Rectangle bounds[3];
    Vector2 anchors[3];
    memcpy(bounds,art.cast->bot_bounds,sizeof bounds);
    memcpy(anchors,art.cast->anchor+BOT_RED,sizeof anchors);
    game.local_date = LAST;
    Image love = shot_on(draw,BLACK);
    CHECK(!memcmp(bounds,art.cast->bot_bounds,sizeof bounds));
    CHECK(!memcmp(anchors,art.cast->anchor+BOT_RED,sizeof anchors));
    differences(plain,love);
    UnloadImage(plain);
    UnloadImage(love);
}

static void clicks(void)
{
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
        Rectangle b = resident_box(&game,i);
        if (bot_performance_frame(&game,i) >= 0) {
            Rectangle hit = art.cast->bot_bounds[i-BOT_RED];
            float x = game.walkers[i].left ? -hit.x-hit.width : hit.x;
            b = (Rectangle){b.x+b.width*.5f+x*b.height,b.y+b.height*(1+hit.y),
                            hit.width*b.height,hit.height*b.height};
        }
        game.pointer = (Vector2){b.x+b.width*.5f,b.y+b.height*.5f};
        Ui ui = {.game=&game,.art=&art,.live=true};
        wish_markers(&ui);
        CHECK(ui.act.type == ACT_RESIDENT && ui.act.value == i);
        game.pointer.x = b.x-2;
        ui.act = (Action){0};
        wish_markers(&ui);
        CHECK(ui.act.type != ACT_RESIDENT || ui.act.value != i);
    }
    game.pointer = (Vector2){0};
}

static void preview(void)
{
    draw_actor(&art,PREVIEW_JOB,(Rectangle){510,220,220,220},false,WHITE);
}

static void draw_factory(void)
{
    int last = game.town.count-1;
    int face = game.town.flipped[last];
    Rectangle box = object_box(&game,&art,game.town.objects[last],face);
    Texture2D t = art.objects[FUN_FACTORY];
    DrawTexturePro(t,(Rectangle){0,0,face ? -t.width : t.width,t.height},box,(Vector2){0},0,WHITE);
}

static void doorway(void)
{
    lineup();
    Cell site = deck(25,4);
    decorate(FUN_FACTORY,site);
    Object factory = game.town.objects[game.town.count-1];
    for (int face = 0; face < 2; ++face) {
        game.town.flipped[game.town.count-1] = face;
        game.walkers[BOT_GREEN].position = building_door(factory,face);
        Image front = shot();
        visitor(BOT_GREEN,24,3);
        Image back = shot();
        game.day.visits[BOT_GREEN] = 1;
        Image alone = shot();
        game.day.visits[BOT_GREEN] = 0;
        Image opaque = cover(draw_factory);
        long area;
        CHECK(inside(opaque,front,alone,&area).over > 1000);
        CHECK(!inside(opaque,back,alone,&area).over);
        UnloadImage(opaque);
        UnloadImage(front);
        UnloadImage(back);
        UnloadImage(alone);
    }
}

static void workshop(void)
{
    Ui ui = {.game=&game,.art=&art,.draw=true};
    workshop_panel(&ui);
}

static void activities(void)
{
    Ui ui = {.game=&game,.art=&art,.draw=true};
    // A pickup covering the street sends rewards to the HUD, where they
    // show the worker's portrait. Timers show it on the street as well.
    Rectangle busy = view_bounds();
    activity_hud_avoiding(&ui,&busy,game.day.work[game.focus_who].phase == WORK_READY);
}

static long changed_pixels(void (*draw)(void))
{
    game.local_date = MARCH;
    Image normal = shot_on(draw,BLACK);
    game.local_date = FEB;
    Image love = shot_on(draw,BLACK);
    long count = compare(normal,love,0).over;
    UnloadImage(normal);
    UnloadImage(love);
    return count;
}

static void activity_pictures(void)
{
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
        game.focus_who = i;
        game.focus_left = 4;
        pin_activity_popup(&game);
        CHECK(game.activity_open);
        CHECK(changed_pixels(activities) > 20);
        game.activity_open = false;
        game.focus_left = 0;
        game.day.work[i] = (IndoorJob){WORK_OUTSIDE,BOT_JOB_TICKS};
        CHECK(changed_pixels(activities) > 20);
        game.day.work[i] = (IndoorJob){WORK_READY,0};
        CHECK(changed_pixels(activities) > 20);
        game.day.work[i] = (IndoorJob){0};
    }
}

static void pictures(void)
{
    doorway();
    lineup();
    game.panel = WORKSHOP_PANEL;
    pair(workshop);
    game.panel = NO_PANEL;
    activity_pictures();
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z)
        for (int night = 0; night < 2; ++night) {
            game.camera.zoom = z;
            for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
                game.walkers[i].left = (z+night)%2;
                game.walkers[i].uphill = night;
                game.gait[i].weight = (z+night+i)%2;
                game.gait[i].distance = z*3.5f;
            }
            game.sky_ticks = night ? NIGHT : MIDDAY;
            pair(draw_world);
            clicks();
        }
    Image mask = cover(row);
    int solid = 0, edges = 0;
    for (int i = 0; i < mask.width*mask.height; ++i) {
        int a = ((Color *)mask.data)[i].a;
        solid += a == OPAQUE;
        edges += a == EDGES;
    }
    CHECK(solid > 2000 && solid < 40000 && edges > 100);
    UnloadImage(mask);
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
        game.gait[i] = (Gait){0};
        game.moods[i].face = FACE_HAPPY;
    }
    pair(row);
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
        game.moods[i].face = FACE_NORMAL;
        game.day.work[i] = (IndoorJob){WORK_OUTSIDE,BOT_JOB_TICKS};
    }
    const int beats[] = {0,6,14,23,29,46,74};
    int effects[3] = {0};
    for (size_t t = 0; t < sizeof beats/sizeof *beats; ++t) {
        for (int i = BOT_RED; i <= BOT_BLUE; ++i) game.walkers[i].left = t%2;
        set_clock(3*SIM_HZ+beats[t]+.5);
        pair(row);
        clicks();
        // Suppress only the effects' triangles in this second exposure.
        // Keep the posed body and love parts in exactly the same place.
        RigData *r = art.cast->models+BOT_RED;
        uint16_t *indices = r->indices+3*r->body_triangles, saved[60];
        Image both = shot_on(row,BLACK);
        memcpy(saved,indices,sizeof saved);
        memset(indices,0,sizeof saved);
        Image without = shot_on(row,BLACK);
        memcpy(indices,saved,sizeof saved);
        for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
            Rectangle b = resident_box(&game,i);
            int x = (int)(b.x+b.width/2);
            for (int y = 0; y < VIEW_H; ++y)
                for (int u = x-110; u < x+110; ++u)
                    effects[i-BOT_RED] += apart(GetImageColor(both,u,y),GetImageColor(without,u,y)) > 12;
        }
        UnloadImage(both);
        UnloadImage(without);
    }
    for (int i = 0; i < 3; ++i) CHECK(effects[i] > 100);
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) game.day.work[i] = (IndoorJob){0};
    for (int drink = 0; drink <= 1; ++drink) {
        for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
            game.walkers[i].left = drink;
            game.meals[i] = (Meal){.food=drink ? KELP_SHAKE : TOAST,.left=MEAL_TICKS-SIP_TICK};
        }
        pair(draw_world);
    }
    for (int i = BOT_RED; i <= BOT_BLUE; ++i) {
        game.panel = WORK_PANEL;
        game.worker = i;
        CHECK(changed_pixels(preview) > 50);
    }
    game.panel = LAB_PANEL;
    set_clock(12);
    for (int t = -1; t <= 1; ++t) {
        game.day.lab_ticks = t;
        CHECK(!changed_pixels(preview));
    }
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Love Bots");
    if (!IsWindowReady()) return 77;
    CHECK(resize(VIEW_W,VIEW_H));
    CHECK(art_load(&art));
    SetTraceLogCallback(listen);
    for (int i = 0; i < 3; ++i) {
        Texture2D t = art.love_bots[i];
        CHECK(t.id && t.id != art.people[BOT_RED+i].id && t.width == 256 && t.height == 256);
    }
    progress();
    joints();
    pictures();
    art_sync_civilians(&art,NULL,false);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    CHECK(!complaints);
    return 0;
}
