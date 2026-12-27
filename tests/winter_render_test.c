/* The winter event's pictures (HEX-305): decorations, Stan, the bottle shooter, snow.
 *
 *   winter_render_test                     silent checks in a hidden window
 *   winter_render_test --pictures FOLDER   review images
 *   winter_render_test --clip FOLDER       frames for a film, 30 a second
 *
 * No audio device and no save files. Without a display only the checks that need
 * no window run, and CTest reports the test as skipped. */
#include "editor.h"
#include "core/city_internal.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/homes.h"
#include "render/lighting.h"
#include "render/winter.c"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };

static Game game;
static Art art;
static Viewport view;

/* ---- checks without a window ------------------------------------------------- */

static int launch_after(Winter *w)
{
    for (int i = 1; i < 300; ++i) {
        winter_step(w);
        if (shooter_launched(w)) return i;
    }
    return 0;
}

static void shooting(void)
{
    Winter w = {0};
    for (int i = 0; i < 100; ++i) winter_step(&w);
    CHECK(!w.stroke && !w.flight);
    shooter_fire(&w);
    CHECK(launch_after(&w) == SHOT_TICKS && !w.firing);
    for (int i = 2; i < FLIGHT_TICKS; ++i) {
        winter_step(&w);
        CHECK(w.flight == i && !shooter_launched(&w));
    }
    CHECK(!w.stroke && !launch_after(&w) && !w.flight);

    // Pumping never fires by itself, and ends with its stroke.
    w.loading = true;
    for (int i = 0; i < 500; ++i) {
        winter_step(&w);
        CHECK(w.stroke > 0 && w.stroke <= LOAD_LOOP && !w.flight);
    }
    w.loading = false;
    for (int i = 0; i < PUMP; ++i) winter_step(&w);
    CHECK(!w.stroke);

    // One bottle for each shot, from any moment of the pump and out of the recoil.
    for (int wait = 0; wait <= LOAD_LOOP; ++wait) {
        w = (Winter){.loading=true};
        for (int i = 0; i < wait; ++i) winter_step(&w);
        shooter_fire(&w);
        w.loading = wait & 1;
        int ticks = launch_after(&w);
        CHECK(ticks >= SHOT_TICKS && ticks < SHOT_TICKS+PUMP);
        CHECK(!launch_after(&w));
    }
    w = (Winter){0};
    shooter_fire(&w);
    CHECK(launch_after(&w));
    shooter_fire(&w);
    CHECK(launch_after(&w) == CLIP_END-LAUNCH+SHOT_TICKS);
}

static void step_stan(Winter *w, float x, float y)
{
    w->position.x += x;
    w->position.y += y;
    winter_step(w);
}

static void steps(void)
{
    Winter w = {.visitor=true,.position={5,5}};
    winter_step(&w);
    CHECK(!w.speed && !w.weight); // Arriving isn't a step.
    for (StanClip clip = STAN_CHEER; clip < STAN_CLIPS; ++clip) {
        stan_act(&w,clip);
        for (int i = 1; i < stan_frames[clip]; ++i) winter_step(&w);
        CHECK(w.act == clip);
        winter_step(&w);
        CHECK(w.act == STAN_IDLE);
    }
    stan_act(&w,STAN_WALK);
    CHECK(w.act == STAN_IDLE);
    stan_act(&w,STAN_WISH);
    for (int i = 1; i <= STAN_STRIDE; ++i) {
        step_stan(&w,1.f/STAN_STRIDE,0);
        CHECK((w.act == STAN_IDLE) == (i >= STAN_FADE) && !w.left);
    }
    stan_act(&w,STAN_WISH);
    CHECK(w.act == STAN_IDLE); // Not while he walks.
    CHECK(w.weight == 1 && fabsf(w.stride-STAN_STRIDE) < .1f && fabsf(w.speed-1) < .01f);
    step_stan(&w,0,.02f);
    CHECK(w.left);
    step_stan(&w,-.02f,0);
    CHECK(w.left);
    step_stan(&w,0,-.02f);
    CHECK(!w.left);
    for (int i = 0; i < 10; ++i) winter_step(&w);
    CHECK(!w.weight && !w.speed);
    step_stan(&w,12,-3);
    CHECK(!w.weight && !w.speed && !w.step.x && !w.step.y);
    shooter_fire(&w);
    CHECK(launch_after(&w) && w.act == STAN_CHEER);

    w = (Winter){.snow=true};
    for (int i = 0; i < FLURRY_TICKS; ++i) {
        CHECK(w.flurry < 1);
        winter_step(&w);
    }
    CHECK(w.flurry == 1);
    w.snow = false;
    for (int i = 0; i < FLURRY_TICKS; ++i) winter_step(&w);
    CHECK(!w.flurry);
}

static Vector2 skinned(const RigVertex *v, const RigMatrix *pose)
{
    float p[2] = {0};
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 2; ++i)
            for (int k = 0; k < 4; ++k) p[i] += pose[v->joints[j]].m[i][k]*v->local[j][k];
    return (Vector2){p[0],p[1]};
}

// Whenever a gesture is broken off, by another one or by walking, no joint leaps.
// The cheer alone swings a hand by 20 pixels in a tick.
static void gestures(const RigData *stan)
{
    for (StanClip first = STAN_CHEER; first < STAN_CLIPS; ++first)
        for (StanClip second = STAN_IDLE; second < STAN_CLIPS; ++second)
            for (int at = 0; at < stan_frames[first]; at += 3) {
                Winter w = {.visitor=true};
                RigMatrix last[48], pose[48];
                stan_act(&w,first);
                stan_pose(stan,&w,0,last);
                for (int i = 0; i < 2*stan_frames[first]; ++i) {
                    if (i == at) stan_act(&w,second);
                    if (i >= at && second == STAN_WALK) w.position.x += 1.f/STAN_STRIDE;
                    winter_step(&w);
                    stan_pose(stan,&w,0,pose);
                    for (int j = 0; j < stan->bones; ++j)
                        CHECK(STAN_SCALE*hypotf(pose[j].m[0][3]-last[j].m[0][3],pose[j].m[1][3]-last[j].m[1][3]) < 24);
                    memcpy(last,pose,sizeof pose);
                }
            }
}

// Nothing is ever cut off at the rim of a sheet, and no change of clip shows.
static void models(const RigData *stan, const RigData *shooter)
{
    RigMatrix pose[48];
    for (int c = 0; c < STAN_CLIPS; ++c) {
        CHECK(stan->clips[c].count == stan_frames[c]);
        for (int f = 0; f < 2*stan_frames[c]; ++f) {
            rig_sample(stan,c,.5f*f,pose);
            for (int i = 0; i < 3*stan->triangles; ++i) {
                Vector2 p = skinned(&stan->points[stan->indices[i]],pose);
                float x = STAN_SCALE*p.x, y = STAN_SCALE*(p.y-STAN_FLOOR);
                CHECK(fabsf(x) < .5f*STAN_CELL-1 && y < STAN_BASE-1 && y > STAN_BASE-STAN_CELL+1);
                if (c == STAN_IDLE) CHECK(fabsf(x) < .5f*STAN_WIDTH+16 && y < STAN_HEIGHT+1);
            }
        }
    }
    CHECK(shooter->clips[0].count == CLIP_END);
    for (int f = 0; f < CLIP_END; ++f) {
        rig_sample(shooter,0,f,pose);
        for (int i = 0; i < 3*shooter->body_triangles; ++i) {
            Vector2 p = skinned(&shooter->points[shooter->indices[i]],pose);
            float x = shooter_origin.x+SHOOTER_SCALE*p.x, y = shooter_origin.y-SHOOTER_SCALE*p.y;
            CHECK(x > 1 && x < SHOOTER_WIDTH-1 && y > 1 && y < SHOOTER_HEIGHT-1);
        }
    }
    static const int seams[] = {PUMP,LOAD_LOOP,WIND_UP,CLIP_END-1};
    const RigMatrix *rest = shooter->clips[0].frames;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 12*shooter->bones; ++j) {
            const float *a = &rest[j/12].m[j%12/4][j%4], *b = &rest[seams[i]*shooter->bones+j/12].m[j%12/4][j%4];
            if (j/12 != rig_joint(shooter,"BN_BOTTLE") || i < 3) CHECK(fabsf(*a-*b) < .05f);
        }

    // The bottle only ever rises, without a jump where the clip ends, past the
    // top of the widest view.
    Bottle last = bottle_at(shooter,0);
    for (int i = 1; i <= 4*FLIGHT_TICKS; ++i) {
        Bottle b = bottle_at(shooter,.25f*i);
        CHECK(b.y <= last.y+.01f && hypotf(b.x-last.x,b.y-last.y) < 11 && b.size >= last.size-.01f);
        last = b;
    }
    CHECK(bottle_at(shooter,FLIGHT_TICKS-10).y < -VIEW_H/zoom_scale(ZOOM_MIN)-60);
}

/* ---- a street to stand them in ------------------------------------------------ */

static int free_lot(const FirstDay *day, int kind)
{
    for (int i = 0; i < LOT_COUNT; ++i)
        if (lot_kinds[i] == kind && !day_placed(day,i)) return i;
    return -1;
}

static int decorate(int kind, int x, int y, int facing)
{
    Object o = {kind,x,y};
    CHECK(town_check_facing(&game.town,footprints,o,-1,facing) == PLACE_OK);
    game.town.flipped[game.town.count] = facing;
    game.town.objects[game.town.count] = o;
    return game.town.count++;
}

// The Sandbox starter streets as a fully bought Story town, with room around the
// junction of the two main streets.
static void stage(void)
{
    if (game.city) city_free(game.city);
    game_init(&game);
    static Town plan, starter;
    plan = game.town;
    FirstDay *day = &game.day;
    day_init(day);
    CHECK(day_town(day,&starter));
    game.mode = STORY;
    game.sky_ticks = MIDDAY;
    game.walk_seed = 1357;
    game.bubbles = false;
    day->sectors = 0xffff;
    int plot = 3;
    for (int i = 0; i < plan.count; ++i) {
        Object o = plan.objects[i];
        Cell at = {o.x,o.y};
        int lot = free_lot(day,o.kind);
        if (o.kind == SIGN || o.kind == BUBBLE_STAND || o.kind == FLOWER_SHOP) continue;
        if (o.kind == KRUSTY_KRAB) day->opening[0] = at;
        else if (o.kind == CONE_HOME) day->opening[1] = at;
        else if (o.kind == SEED_SHOP) day->opening[2] = at;
        else if (o.kind == GARDEN) { if (plot < DAY_OPENING) day->opening[plot++] = at; }
        else if (lot >= 0) day->lots[lot] = at;
    }
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (plan.paths[y][x] != starter.paths[y][x]) {
                int bit = y*TOWN_SIZE+x;
                day->paving[bit/8] ^= (unsigned char)(1u << bit%8);
            }
    CHECK(day_town(day,&game.town));
    // An import checks that every lot was earned. Adopt an empty town with the
    // same land and then lay out the stage.
    static FirstDay staged, empty;
    staged = *day;
    day_init(&empty);
    empty.sectors = 0xffff;
    game.city = city_import(&empty,11);
    CHECK(game.city && city_attach(game.city,day));
    *day = staged;
    story_neighbors(&game);
}

static void put(int who, float x, float y)
{
    game.neighbors[who] = game.walkers[who].cell = (Cell){(int)x,(int)y};
    game.walkers[who].position = (Vector2){x,y};
}

static void put_stan(float x, float y)
{
    game.winter.visitor = true;
    game.winter.position = game.winter.last = (Vector2){x,y};
}

// Nobody within sight.
static void empty_stage(void)
{
    stage();
    for (int i = 0; i < RESIDENT_COUNT; ++i) put(i,-90,120);
    game.gary.visible = false;
}

/* ---- checks in a hidden window ------------------------------------------------ */

static void look(float x, float y, int zoom)
{
    game.camera = (TownCamera){project(x,y),zoom};
}

static void set_clock(double ticks)
{
    game.clock.ticks = (unsigned long long)ticks;
    game.clock.remainder = ticks-(double)game.clock.ticks;
}

static void draw_world(void)
{
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
}

static Image shot_on(void (*draw)(void), Color back)
{
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(back);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    draw();
    EndMode2D();
    Image image = LoadImageFromScreen();
    EndDrawing();
    CHECK(image.width == GetRenderWidth() && image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return image;
}

static Image shot(void) { return shot_on(draw_world,BLACK); }

static int apart(Color a, Color b)
{
    int r = abs(a.r-b.r), g = abs(a.g-b.g), c = abs(a.b-b.b), m = r > g ? r : g;
    return m > c ? m : c;
}

static long compare(Image p, Image q, int allowed)
{
    const Color *a = p.data, *b = q.data;
    long over = 0;
    CHECK(p.width == q.width && p.height == q.height);
    for (int i = 0; i < p.width*p.height; ++i) over += apart(a[i],b[i]) > allowed;
    return over;
}

static int subject;      // The object in question,
static int figure = -1;  // and who stands beside it: a resident, or Stan.

static void draw_subject(void)
{
    Object o = game.town.objects[subject];
    int facing = game.town.flipped[subject];
    bool reverse = facing && art.reverse[o.kind].id;
    Texture2D t = reverse ? art.reverse[o.kind] : art.objects[o.kind];
    DrawTexturePro(t,(Rectangle){0,0,facing && !reverse ? -t.width : t.width,t.height},
                   object_box(&game,&art,o,facing),(Vector2){0},0,WHITE);
}

static void draw_figure(void)
{
    if (figure < 0) draw_stan(&art,stan_box(&game),game.winter.left,WHITE);
    else draw_actor(&art,figure,resident_box(&game,figure),game.walkers[figure].left,WHITE);
}

// What looks the same on black and on white is opaque.
enum { CLEAR, EDGES, OPAQUE };
static Image cover(void (*draw)(void))
{
    Image black = shot_on(draw,BLACK), white = shot_on(draw,WHITE);
    Color *p = black.data;
    const Color *q = white.data;
    for (int i = 0; i < black.width*black.height; ++i) {
        int step = apart(p[i],q[i]);
        p[i].a = !step ? OPAQUE : step == 255 ? CLEAR : EDGES;
    }
    UnloadImage(white);
    return black;
}

static long changed_inside(Image mask, Image p, Image q, long *size)
{
    const Color *m = mask.data, *a = p.data, *b = q.data;
    long over = *size = 0;
    for (int i = 0; i < mask.width*mask.height; ++i) {
        if (m[i].a != OPAQUE) continue;
        ++*size;
        over += apart(a[i],b[i]) > 0;
    }
    return over;
}

// The piece on open sand in the middle of the view.
static Vector2 show_piece(int kind, int facing, int zoom)
{
    subject = decorate(kind,23,23,facing);
    Footprint f = town_footprint(&game.town,footprints,subject);
    Vector2 middle = {23+.5f*(f.w-1),23+.5f*(f.h-1)};
    look(middle.x-1,middle.y-1,zoom);
    return middle;
}

// Whoever stands nearer than the middle of a lot covers the piece. Whoever stands
// farther away shows only through its gaps.
static void in_order(void)
{
    static const int kinds[] = {HOLIDAY_TREE,NUTCRACKER_1,NUTCRACKER_2,CANDY_ARCH,GARLAND_POLE,LAWN_REINDEER,
                                SNOW_GLOBE,GIFT_STACK_2,GIFT_STACK_3,SNOW_SNORKELER,SANTA_TRAP,BOTTLE_SHOOTER,
                                FORT_SQUIDWARD,PINK_CORAL_TREE,SILVER_TREE};
    for (int k = 0; k < (int)(sizeof kinds/sizeof *kinds); ++k)
        for (int facing = 0; facing <= catalog_flippable(kinds[k]); ++facing)
            for (int stan = 0; stan < 2; ++stan)
                for (int front = 0; front < 2; ++front) {
                    empty_stage();
                    Vector2 at = show_piece(kinds[k],facing,ZOOM_HOME);
                    Footprint f = town_footprint(&game.town,footprints,subject);
                    float x = at.x+(front ? .5f : -.5f)*f.w, y = at.y+(front ? .5f : -.5f)*f.h;
                    // The Fort hides the whole figure down its center line.
                    // Straddle the right edge, keeping the same street depth.
                    if (kinds[k] == FORT_SQUIDWARD) { x += .5f; y -= .5f; }
                    figure = stan ? -1 : SPONGEBOB;
                    if (stan) put_stan(x,y);
                    else put(SPONGEBOB,x,y);
                    Image both = shot(), mask = cover(front ? draw_figure : draw_subject);
                    if (front) --game.town.count;
                    else if (stan) game.winter.visitor = false;
                    else put(SPONGEBOB,-90,120);
                    Image alone = shot();
                    long size, changed = changed_inside(mask,both,alone,&size);
                    CHECK(size > 150 && !changed);
                    CHECK(compare(both,alone,20) > 60); // The farther one still peeks out.
                    UnloadImage(both);
                    UnloadImage(alone);
                    UnloadImage(mask);
                }
}

// A click lands on what is painted there, in either facing.
static void clicks(void)
{
    for (int kind = WINTER_PLANT_2; kind <= SILVER_TREE; ++kind)
        for (int facing = 0; facing <= catalog_flippable(kind); ++facing) {
            empty_stage();
            show_piece(kind,facing,ZOOM_MAX);
            Rectangle box = object_box(&game,&art,game.town.objects[subject],facing);
            Image mask = cover(draw_subject);
            const Color *m = mask.data;
            long hits = 0;
            for (int y = 4; y < mask.height-4; y += 3)
                for (int x = 4; x < mask.width-4; x += 3) {
                    // The picking mask is the still. Skip the moving cloud and flakes.
                    if (kind == FORT_SQUIDWARD && y < box.y+.24f*box.height) continue;
                    int around = 0; // Leave the rim to rounding.
                    for (int i = 0; i < 49; ++i) around += m[(y+i/7-3)*mask.width+x+i%7-3].a;
                    if (around && around != 49*OPAQUE) continue;
                    bool hit = pick_object(&game,&art,(Vector2){x+.5f,y+.5f}) == subject;
                    CHECK(hit == (around > 0));
                    hits += hit;
                }
            CHECK(hits > 8);
            UnloadImage(mask);
        }

    // A home behind Stan isn't clicked through him.
    empty_stage();
    City *city = game.city;
    CityHome home = {.id=city->next_id,.fish=city->next_id+1,.at={23,23},.rent=HOUSE_RENT,.random=1,
                     .favorite=BURGER,.phase=HOUSE_INSIDE,.look=city_next_fish_look(city)};
    CHECK(city->homes = malloc(sizeof home));
    city->homes[0] = home;
    city->home_count = city->home_capacity = 1;
    city->next_id = home.fish+1;
    city_house_occupy(city,home.at,home.id);
    CHECK(art_sync_civilians(&art,city,false));
    look(23,23,ZOOM_HOME);
    put_stan(24.6f,24.6f);
    Rectangle stan = stan_box(&game);
    Vector2 chest = {stan.x+.5f*stan.width,stan.y+.4f*stan.height};
    CHECK(!pick_house(&game,&art,chest,NULL));
    game.winter.visitor = false;
    CHECK(pick_house(&game,&art,chest,NULL) == home.id);
}

// Where the glass adds light, from the top (0) to the bottom (1) of a picture.
static Vector2 lit_rows(int kind)
{
    Rectangle b = object_box(&game,&art,game.town.objects[subject],game.town.flipped[subject]);
    Image with = shot();
    Texture2D glass = art.glass[kind];
    art.glass[kind].id = 0;
    Image without = shot();
    art.glass[kind] = glass;
    const Color *p = with.data, *q = without.data;
    Vector2 rows = {1,0};
    for (int i = 0; i < with.width*with.height; ++i) {
        if (apart(p[i],q[i]) < 40) continue;
        float at = (i/with.width-b.y)/b.height;
        CHECK(CheckCollisionPointRec((Vector2){i%with.width+.5f,i/with.width+.5f},b));
        rows = (Vector2){fminf(rows.x,at),fmaxf(rows.y,at)};
    }
    UnloadImage(with);
    UnloadImage(without);
    return rows;
}

static void lights(void)
{
    // The first and the last light of each picture, as a check on all between them.
    static const struct { int kind; float top, bottom; } lit[] = {
        {HOLIDAY_TREE,.12f,.88f}, {GARLAND_POLE,.24f,.72f}, {LAWN_REINDEER,.56f,.66f}, {SNOW_GLOBE,.36f,.6f},
        {FORT_SQUIDWARD,.35f,.37f}, {PINK_CORAL_TREE,.10f,.81f}, {SILVER_TREE,.10f,.79f}
    };
    const int count = sizeof lit/sizeof *lit;
    for (int i = 0; i < count; ++i)
        for (int facing = 0; facing <= catalog_flippable(lit[i].kind); ++facing) {
            empty_stage();
            show_piece(lit[i].kind,facing,ZOOM_MAX);
            CHECK(!lit_rows(lit[i].kind).y); // Not in daylight.
            game.sky_ticks = NIGHT;
            Vector2 rows = lit_rows(lit[i].kind);
            CHECK(rows.x < lit[i].top && rows.y > lit[i].bottom);
        }
    for (int kind = WINTER_PLANT_2; kind <= SILVER_TREE; ++kind) {
        bool lamp = false;
        for (int i = 0; i < count; ++i) lamp |= lit[i].kind == kind;
        CHECK((art.glass[kind].id > 0) == lamp);
    }
}

// The snow by itself: brighter than 0 where a flake is.
static Image flakes(void)
{
    Image with = shot();
    float thick = game.winter.flurry;
    game.winter.flurry = 0;
    Image without = shot();
    game.winter.flurry = thick;
    Color *p = with.data;
    const Color *q = without.data;
    for (int i = 0; i < with.width*with.height; ++i) {
        int step = apart(p[i],q[i]);
        p[i] = (Color){step,step,step,255};
    }
    UnloadImage(without);
    return with;
}

static void snowfall(void)
{
    empty_stage();
    game.winter.flurry = 1;
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom)
        for (int night = 0; night < 2; ++night) {
            game.sky_ticks = night ? NIGHT : MIDDAY;
            look(21,21,zoom);
            set_clock(900.5);
            Image snow = flakes();
            long white = 0, all = snow.width*snow.height;
            for (long i = 0; i < all; ++i) white += ((Color *)snow.data)[i].r > 8;
            CHECK(white > all/4000 && white < all/100); // There, and out of the way.
            UnloadImage(snow);
        }

    // Flakes belong to the town, so they stay behind when the camera moves on.
    enum { DX = 96, DY = 40 };
    game.sky_ticks = MIDDAY;
    game.camera = (TownCamera){{400,900},ZOOM_HOME};
    Image here = flakes();
    game.camera.center = (Vector2){400+DX,900+DY};
    Image there = flakes();
    const Color *p = here.data, *q = there.data;
    long same = 0, lost = 0;
    for (int y = DY; y < here.height; ++y)
        for (int x = DX; x < here.width; ++x) {
            if (p[y*here.width+x].r < 60) continue;
            bool found = q[(y-DY)*here.width+x-DX].r > 25;
            same += found;
            lost += !found;
        }
    CHECK(same > 150 && lost < same/50);
    UnloadImage(there);

    // The clock alone moves them, and only the event brings them.
    Image again = (game.camera.center = (Vector2){400,900}, flakes());
    CHECK(!compare(here,again,0));
    set_clock(903);
    Image later = flakes();
    CHECK(compare(here,later,25) > 150);
    UnloadImage(later);
    UnloadImage(again);
    UnloadImage(here);
    game.winter.flurry = 0;
    Image none = flakes();
    for (int i = 0; i < none.width*none.height; ++i) CHECK(!((Color *)none.data)[i].r);
    UnloadImage(none);
    game.winter.flurry = 1;
    game.mode = SANDBOX;
    Image sandbox = flakes();
    for (int i = 0; i < sandbox.width*sandbox.height; ++i) CHECK(!((Color *)sandbox.data)[i].r);
    UnloadImage(sandbox);
}

// The shooter moves with the clock, its bottle leaves every view, and a shooter
// on the shelf or in a town without a shot draws none.
static void launch(void)
{
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
        empty_stage();
        show_piece(BOTTLE_SHOOTER,0,zoom);
        set_clock(0);
        Image rest = shot();
        shooter_fire(&game.winter);
        long pumped = 0, seen = 0;
        for (int i = 1; i < SHOT_TICKS+FLIGHT_TICKS; ++i) {
            winter_step(&game.winter);
            if (i%6) continue;
            Image now = shot();
            long moved = compare(rest,now,40);
            if (i < SHOT_TICKS) pumped += moved > 20;
            else if (i > SHOT_TICKS+2 && i < SHOT_TICKS+16) seen += moved > 15;
            else if (i > SHOT_TICKS+60) CHECK(!moved);
            UnloadImage(now);
        }
        CHECK(pumped >= 4 && seen >= 2);
        UnloadImage(rest);
    }
}

static int complaints;
static void listen(int level, const char *text, va_list args)
{
    if (level < LOG_WARNING) return;
    complaints += strncmp(text,"GLFW",4) != 0; // Not about the desktop.
    vfprintf(stderr,text,args);
    fputc('\n',stderr);
}

// raylib caps a new window at the monitor's size, but not a later change. The
// window system may answer several frames later.
static bool resize(int width, int height)
{
    int steady = 0;
    for (int i = 0; i < 200 && steady < 5; ++i) {
        bool fits = GetRenderWidth() == width && GetRenderHeight() == height;
        steady = fits ? steady+1 : 0;
        if (!fits) SetWindowSize(width,height);
        BeginDrawing();
        EndDrawing();
        WaitTime(.01);
    }
    view = viewport_fit(width,height);
    return steady == 5;
}

// All fourteen around the junction, with visitors.
static void furnish(void)
{
    static const struct { int kind, x, y, facing; } pieces[] = {
        {NUTCRACKER_1,22,20,0}, {NUTCRACKER_PLANKTON,23,20,0}, {NUTCRACKER_2,24,20,0},
        {CANDY_ARCH,16,19,0}, {WINTER_PLANT_5,19,20,0}, {GIFT_STACK_2,22,17,0},
        {WINTER_PLANT_2,13,22,0}, {SANTA_TRAP,15,22,0}, {LAWN_REINDEER,17,22,0}, {SNOW_SNORKELER,19,22,0},
        {HOLIDAY_TREE,22,23,0}, {GIFT_STACK_3,23,24,0}, {GARLAND_POLE,23,22,0}, {SNOW_GLOBE,25,23,0},
        {BOTTLE_SHOOTER,21,25,0}
    };
    static const struct { int who; float x, y; } people[] = {
        {SPONGEBOB,26.5f,21}, {PATRICK,13.6f,21}, {SQUIDWARD,20,16}, {KRABS,20,13.4f}
    };
    stage();
    for (size_t i = 0; i < sizeof pieces/sizeof *pieces; ++i)
        decorate(pieces[i].kind,pieces[i].x,pieces[i].y,pieces[i].facing);
    for (size_t i = 0; i < sizeof people/sizeof *people; ++i) put(people[i].who,people[i].x,people[i].y);
    game.winter = (Winter){.snow=true,.flurry=1};
    put_stan(20.3f,26.2f);
}

static void window_sizes(void)
{
    static const struct { int width, height; } sizes[] = {{640,360}, {1024,768}, {2560,1080}, {720,1280}, {1280,720}};
    for (int i = 0; i < 5; ++i) {
        if (!resize(sizes[i].width,sizes[i].height)) {
            fprintf(stderr,"This desktop allows no window of %dx%d: skipped\n",sizes[i].width,sizes[i].height);
            continue;
        }
        furnish();
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom)
            for (int night = 0; night < 2; ++night) {
                look(22,23,zoom);
                game.sky_ticks = night ? NIGHT : MIDDAY;
                UnloadImage(shot());
            }
        rlCheckErrors();
        CHECK(!complaints);
    }
    CHECK(resize(VIEW_W,VIEW_H));
}

/* ---- pictures and film ---------------------------------------------------------- */

static void keep(Image image, const char *folder, const char *name)
{
    char path[1024];
    snprintf(path,sizeof path,"%s/%s.png",folder,name);
    CHECK(ExportImage(image,path));
    UnloadImage(image);
}

// One piece at 200% (62.5% for the tall Fort). No kind is Stan.
enum { CUT_W = 200, CUT_H = 224, CUT_FOOT = 48 };
static void cut_out(Image *sheet, int kind, int sky, float x, float y)
{
    empty_stage();
    Vector2 at = {23,23};
    int zoom = kind == FORT_SQUIDWARD ? ZOOM_MIN : ZOOM_MAX;
    if (kind >= 0) at = show_piece(kind,0,zoom);
    else put_stan(at.x,at.y);
    game.sky_ticks = sky;
    look(at.x,at.y,zoom);
    Image image = shot();
    ImageDrawImageRec(sheet,image,(Rectangle){.5f*(VIEW_W-CUT_W),.5f*VIEW_H+CUT_FOOT-CUT_H,CUT_W,CUT_H},
                      (Vector2){x,y},WHITE);
    UnloadImage(image);
}

static void details(const char *folder)
{
    enum { COLS = 4, GAP = 4 };
    const int count = season_pages[0].count+2, rows = (count+COLS-1)/COLS;
    Image sheet = GenImageColor(COLS*(2*CUT_W+GAP)-GAP,rows*(CUT_H+GAP)-GAP,(Color){10,52,72,255});
    for (int i = 0; i < count; ++i) {
        int kind = i < count-2 ? season_pages[0].kinds[i] : i < count-1 ? BOTTLE_SHOOTER : -1;
        for (int night = 0; night < 2; ++night)
            cut_out(&sheet,kind,night ? NIGHT : MIDDAY,i%COLS*(2*CUT_W+GAP)+night*CUT_W,i/COLS*(CUT_H+GAP));
    }
    keep(sheet,folder,"3-details");
}

// SpongeBob behind and Squidward in front, each half hidden or hiding.
static void behind(const char *folder)
{
    enum { COLS = 5, W = 252, H = 270 };
    static const int kinds[] = {HOLIDAY_TREE,NUTCRACKER_1,CANDY_ARCH,GARLAND_POLE,SNOW_GLOBE,
                                GIFT_STACK_3,GIFT_STACK_2,SANTA_TRAP,SNOW_SNORKELER,BOTTLE_SHOOTER};
    Image sheet = GenImageColor(COLS*(W+4)-4,2*(H+4)-4,(Color){10,52,72,255});
    for (int i = 0; i < 10; ++i) {
        empty_stage();
        Vector2 at = show_piece(kinds[i],0,ZOOM_MAX);
        Footprint f = town_footprint(&game.town,footprints,subject);
        put(SPONGEBOB,at.x-.5f*f.w-.4f,at.y-.5f*f.h+.1f);
        put(SQUIDWARD,at.x+.5f*f.w+.4f,at.y+.5f*f.h-.1f);
        look(at.x,at.y,ZOOM_MAX);
        Image image = shot();
        ImageDrawImageRec(&sheet,image,(Rectangle){.5f*(VIEW_W-W),.5f*VIEW_H+76-H,W,H},
                          (Vector2){(W+4)*(i%COLS),(H+4)*(i/COLS)},WHITE);
        UnloadImage(image);
    }
    keep(sheet,folder,"4-behind");
}

static void pictures(const char *folder)
{
    furnish();
    set_clock(400);
    look(21.5f,22,ZOOM_HOME);
    game.sky_ticks = NIGHT;
    keep(shot(),folder,"2-winter-night");
    game.sky_ticks = MIDDAY;
    shooter_fire(&game.winter);
    launch_after(&game.winter);
    for (int i = 0; i < 9; ++i) winter_step(&game.winter);
    keep(shot(),folder,"1-winter-day");
    details(folder);
    behind(folder);
}

// Fifteen seconds of the street: Stan walks up, winds the shooter, and a bottle flies.
static void film(const char *folder)
{
    enum { FRAMES = 15*SIM_HZ, ARRIVE = 194, FIRE = 262 };
    const Vector2 from = {20,21.2f}, to = {19.9f,25.6f};
    furnish();
    look(20.4f,22.8f,ZOOM_HOME+2);
    put_stan(from.x,from.y);
    put(SQUIDWARD,28,16); // Out of the way of the bottle.
    for (int i = 0; i < FRAMES; ++i) {
        Winter *w = &game.winter;
        float t = fminf(1,i/(float)ARRIVE);
        w->position = (Vector2){from.x+(to.x-from.x)*t,from.y+(to.y-from.y)*t};
        if (i == ARRIVE+8) w->left = false; // He turns to the crank.
        w->loading = i > ARRIVE+12 && i < FIRE;
        if (i == FIRE) shooter_fire(w);
        animate_steps(&game,1);
        ++game.clock.ticks;
        char name[16];
        snprintf(name,sizeof name,"%04d",i);
        keep(shot(),folder,name);
    }
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    const bool review = argc == 3 && !strcmp(argv[1],"--pictures"), clip = argc == 3 && !strcmp(argv[1],"--clip");
    CHECK(argc == 1 || review || clip);
    if (argc == 1) {
        RigData stan, shooter;
        CHECK(rig_load(&stan,"assets/desktop/rigs/stan.rig"));
        CHECK(rig_load(&shooter,"assets/desktop/rigs/bottle-shooter.rig"));
        shooting();
        steps();
        gestures(&stan);
        models(&stan,&shooter);
        rig_free(&stan);
        rig_free(&shooter);
    }
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Winter");
    if (!IsWindowReady()) {
        fprintf(stderr,"No display: skipped the checks that look at pictures\n");
        return 77;
    }
    view = viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    if (review) pictures(argv[2]);
    else if (clip) film(argv[2]);
    else {
        SetTraceLogCallback(listen);
        in_order();
        clicks();
        lights();
        snowfall();
        launch();
        window_sizes();
    }
    art_sync_civilians(&art,NULL,false);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
