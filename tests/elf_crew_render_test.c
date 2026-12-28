/* HEX-791: pass Holiday Cheer down the street. --pictures DIR for review
 * stills, --clip DIR for native 1280x720 frames at the simulation rate. */
#include "holiday_street.h"
#include "core/elapsed.h"
#include "render/boardwalk.h"
#include "render/elf_worker.h"
#include "render/fran.h"

#include <rlgl.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); exit(1); } } while (0)

static Game game;
static Art art;
static Fran fran;
static ElfWorkers crew;
static Viewport view;
static int origin;

enum { SIGNED_CENTER = -13, GROUP = 576, END = 636 };

// Offsets along the street in town pixels at 100%; depth in half tiles.
static Vector2 mark(float along, float depth)
{
    return (Vector2){origin+(depth+along/32)*.5f,origin+(depth-along/32)*.5f};
}

static void signed_street(void)
{
    game_init(&game);
    game.mode = STORY;
    game.bubbles = false;
    game.walk_seed = 1357;
    day_init(&game.day);
    game.day.sectors = 0xffff;
    game.day.kitchen.coins = 200000;
    game.city = city_import(&game.day,11);
    CHECK(game.city && city_attach(game.city,&game.day));
    // Purchase a continuous strip west of the original parcels and pave
    // the diagonal through it. The entire performance is on signed land.
    for (int x = -1; x >= -3; --x) {
        for (int y = 0; y >= -3; --y) {
            CityQuote quote;
            CHECK(city_quote(game.city,(Cell){x,y},&quote) && city_purchase(game.city,quote));
        }
    }
    CHECK(game.day.signed_layout && day_town(&game.day,&game.town));
    for (int x = -3*DAY_EDGE; x < 0; ++x) {
        for (int y = -3*DAY_EDGE; y < 0; ++y) {
            Cell c = {x,y};
            if (city_obstacle(game.city,c)) CHECK(city_clear(game.city,c,0));
            if (abs(x+y-2*origin) <= 3 && abs(x-y) <= 19) CHECK(city_pave(game.city,c,true));
        }
    }
    game.day.outer_cleared = true;
    story_neighbors(&game);
    game.gary.visible = false;
    game.winter = (Winter){.snow=true,.flurry=1};
    static const int pieces[][3] = {
        {GIFT_STACK_3,-4,-10}, {GIFT_STACK_2,4,-10}, {SNOW_GLOBE,0,-10},
        {GARLAND_POLE,-2,-6}, {GARLAND_POLE,2,-6},
        {STREET_LIGHT,-4,-4}, {STREET_LIGHT,4,-4},
        {BOTTLE_SHOOTER,-6,-8}, {GIFT_STACK_2,8,-10},
        {HOLIDAY_TREE,-9,-5}, {HOLIDAY_TREE,9,-5},
        {HOLIDAY_TREE,-3,-7}, {HOLIDAY_TREE,3,-7},
        {LAWN_REINDEER,6,-8},
        {WINTER_PLANT_2,-8,-6}, {WINTER_PLANT_2,8,-6},
        {SUNSET_LIGHT,-8,4}, {SUNSET_LIGHT,8,4},
        {GIFT_STACK_2,-7,7}, {GIFT_STACK_3,7,7},
        {HOLIDAY_TREE,-5,7}, {HOLIDAY_TREE,5,7},
        {GARLAND_POLE,-2,6}, {GARLAND_POLE,2,6},
        {WINTER_PLANT_2,-3,7}, {WINTER_PLANT_2,3,7},
        {WINTER_PLANT_5,-4,8}, {WINTER_PLANT_5,4,8},
        {SNOW_SNORKELER,0,8}
    };
    for (size_t i = 0; i < sizeof pieces/sizeof *pieces; ++i) {
        int k = pieces[i][0];
        Vector2 p = mark(32*pieces[i][1],pieces[i][2]);
        Object o = {k,(int)p.x,(int)p.y};
        int facing = (k == STREET_LIGHT || k == SUNSET_LIGHT) && pieces[i][1] < 0;
        CHECK(city_check_story(game.city,&game.town,o,-1,facing) == PLACE_OK);
        int index = game.town.count++;
        game.town.objects[index] = o;
        game.town.flipped[index] = facing;
        if (k == STREET_LIGHT || k == SUNSET_LIGHT) game.town.light_mode[index] = 1;
        if (k == BOTTLE_SHOOTER) {
            Vector2 post = {p.x-1.1f,p.y+.6f};
            stan_send(&game.winter,post,post,true);
            for (int j = 0; j < SIM_HZ; ++j) winter_step(&game.winter);
        }
    }
    CHECK(city_validate_layout(game.city,&game.town) && stan_ready(&game.winter));
}

static void stage(bool outer)
{
    origin = outer ? SIGNED_CENTER : 22;
    if (outer) signed_street();
    else CHECK(holiday_street(&game));
    for (int i = 0; i < RESIDENT_COUNT; ++i) game.walkers[i].position = (Vector2){1,1};
    game.camera = (TownCamera){project(origin-1,origin-1),ZOOM_MAX};
    game.sky_ticks = DAY;
    art.workers = &crew;
    art.fran = &fran;
}

static void pose(ElfSlot slot, float x, float lane, bool left, ElfMood mood, ElfClip clip, float frame)
{
    ElfWorker *w = &crew.actor[slot];
    w->position = mark(x,lane);
    w->visible = true;
    w->left = left;
    w->mood = mood;
    elf_worker_pose(&crew,&art,slot,clip,frame);
}

// Fran throws to 3047, who passes the next note over Fran's head to
// 3050. After crossing, each of them turns to the worker at her end.
enum { REP = ELF_WORKERS, SWALLOW = 48 };
static const struct Pass {
    int from;
    ElfSlot to;
    int release, eat;
    float arc;
} passes[] = {
    {REP,ELF_3047,90,120,28}, {ELF_3047,ELF_3050,178,211,74},
    {ELF_3047,ELF_3048,424,455,29}, {ELF_3050,ELF_3046,484,510,26}
};

static float progress(float t, int start, int end)
{
    return fmaxf(0,fminf(1,(t-start)/(end-start)));
}

static void newcomer(bool second, float t)
{
    const struct Pass *receive = &passes[second];
    int eat = receive->eat, change = eat+SWALLOW;
    int walk = second ? 319 : 228, stop = second ? 474 : 408;
    int give = passes[second ? 3 : 2].release-10, cheer = GROUP-(second ? 23 : 10);
    float sign = second ? 1 : -1;
    float x = sign*(204-102*progress(t,0,120)-204*progress(t,walk,stop));
    float lane = 1.35f+(second ? 1.4f : -1.3f)*(ease(t,walk,walk+40)-ease(t,stop-40,stop));
    ElfClip clip = ELF_IDLE;
    float frame = t-120;
    if (t < 120) { clip = ELF_WALK; frame = t+(second ? 19 : 0); }
    else if (second && t < 166) { clip = ELF_DENY; frame = fminf(37,t-120); }
    else if (t < eat) { clip = ELF_WISH; frame = t-eat+45; }
    else if (t < change) { clip = ELF_EATING; frame = t-eat; }
    else if (t < walk) { clip = ELF_CHEER; frame = t-change; }
    else if (t < stop) { clip = ELF_WALK; frame = t-walk; }
    else if (t < give) frame = t-stop;
    else if (t < give+60) { clip = ELF_CHEER; frame = t-give; }
    else if (!second && t < 534) { clip = ELF_WISH; frame = t-474; }
    else if (t < cheer) frame = t-534;
    else { clip = ELF_CHEER; frame = fminf(59,t-cheer); }
    pose(receive->to,x,lane,second != (t >= 546),t < change ? ELF_IRRITABLE : ELF_NORMAL,clip,frame);
}

static void flank(bool right, float t)
{
    const struct Pass *receive = &passes[right ? 2 : 3];
    int eat = receive->eat, change = eat+SWALLOW, cheer = GROUP-(right ? 14 : 11);
    float x = (right ? 1 : -1)*(132+fminf(70,t));
    ElfClip clip = ELF_IDLE;
    float frame = t-70+(right ? 24 : 0);
    if (t < 70) { clip = ELF_WALK; frame = t+(right ? 16 : 0); }
    else if (!right && t < 120) { clip = ELF_WISH; frame = t-70; }
    else if (right && t >= 105 && t < 165) { clip = ELF_CHEER; frame = t-105; }
    else if (t >= eat-50 && t < eat) { clip = ELF_WISH; frame = t-eat+50; }
    else if (t >= eat && t < change) { clip = ELF_EATING; frame = t-eat; }
    else if (t >= cheer) { clip = ELF_CHEER; frame = fminf(55,t-cheer); }
    else if (t >= change) frame = t-change;
    else if (t >= (right ? 266 : 208) && t < (right ? 301 : 243)) {
        clip = ELF_DENY;
        frame = t-(right ? 266 : 208);
    }
    pose(receive->to,x,.25f,right == (t >= 70),t < change ? ELF_IRRITABLE : ELF_NORMAL,clip,frame);
}

static void ensemble(float t)
{
    for (int i = 0; i < 2; ++i) {
        newcomer(i,t);
        flank(i,t);
    }
    float back = ease(t,205,266)-ease(t,465,526);
    fran.position = mark(0,-.55f-1.85f*back);
    fran.left = t < 198 || (t >= 327 && t < 407) || t >= 465;
    if (t >= 82 && t < 142) fran_pose(&fran,&art,FRAN_NORMAL,FRAN_CHEER,t-82,1);
    else if (t >= 205 && t < 266) fran_pose(&fran,&art,FRAN_NORMAL,FRAN_WALK,t-205,1);
    else if (t >= 270 && t < 319) fran_pose(&fran,&art,FRAN_NORMAL,FRAN_WISH,t-270,1);
    else if (t >= 465 && t < 526) fran_pose(&fran,&art,FRAN_NORMAL,FRAN_WALK,t-465,1);
    else if (t >= GROUP-34 && t < GROUP+26) fran_pose(&fran,&art,FRAN_NORMAL,FRAN_CHEER,t-GROUP+34,1);
    else fran_pose(&fran,&art,FRAN_NORMAL,FRAN_IDLE,t,1);
    // The full game viewport tracks the passes, then settles on the group.
    float pan = -25*ease(t,45,103)+50*ease(t,169,224)-25*ease(t,255,360);
    pan += 21*ease(t,380,425)-42*ease(t,441,495)+21*ease(t,510,555);
    game.camera.center = project(origin-1,origin-1);
    game.camera.center.x += pan;
    game.camera.center.y += 3*(ease(t,285,354)-ease(t,398,474))-3;
    game.sky_ticks = DAYLIGHT_TICKS+(int)(SIM_HZ*(-36+42*ease(t,278,570)+14*ease(t,570,END-1)));
}

static Vector2 anchor(Vector2 feet, Vector2 delta)
{
    Vector2 p = cell_screen(game.camera,feet.x,feet.y);
    float z = zoom_scale(game.camera.zoom);
    return (Vector2){p.x+z*delta.x,p.y+z*delta.y};
}

static Vector2 toward(Vector2 a, Vector2 b, float u)
{
    return (Vector2){a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u};
}

static Vector2 release[ELF_WORKERS];

static void throws(void)
{
    // Sample at release so a direct seek and a continuous replay agree.
    for (int i = 0; i < ELF_WORKERS; ++i) {
        ensemble(passes[i].release);
        release[i] = passes[i].from == REP ? fran.hand : crew.actor[passes[i].from].hand;
    }
}

static void notes(float t)
{
    for (int i = 0; i < ELF_WORKERS; ++i) {
        const struct Pass *pass = &passes[i];
        float start = t-pass->release, bite = t-pass->eat;
        if (start <= -8 || bite >= 11) continue;
        const ElfWorker *to = &crew.actor[pass->to];
        const ElfWorker *from = pass->from == REP ? NULL : &crew.actor[pass->from];
        Vector2 hand = from ? from->hand : fran.hand;
        if (start >= 0) hand = release[i];
        float side = to->left ? -1 : 1, z = zoom_scale(game.camera.zoom);
        Vector2 a = anchor(from ? from->position : fran.position,(Vector2){hand.x-6*side,hand.y-6});
        Vector2 b = anchor(to->position,(Vector2){38*side,-42});
        float u = ease(t,pass->release,pass->eat);
        Vector2 p = toward(a,b,u);
        p.y -= z*pass->arc*sinf(PI*u);
        float take = ease(bite,-1,5), swallow = ease(bite,5,11);
        p = toward(p,anchor(to->position,(Vector2){to->hand.x+8*side,to->hand.y-4}),take);
        p = toward(p,anchor(to->position,to->mouth),swallow);
        float h = z*21*ease(start,-8,-2)*(1-.32f*take)*(1-swallow);
        Texture2D note = fran.cheer;
        float w = h*note.width/note.height;
        DrawTexturePro(note,(Rectangle){0,0,note.width,note.height},
                       (Rectangle){p.x-w/2,p.y-h/2,w,h},(Vector2){0},0,WHITE);
    }
}

static Image picture(float t)
{
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    notes(t);
    EndMode2D();
    Image img = LoadImageFromScreen();
    EndDrawing();
    CHECK(img.data && img.width == view.width && img.height == view.height);
    CHECK(img.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return img;
}

static Image performance(void)
{
    float t = (float)game.clock.ticks+(float)game.clock.remainder;
    ensemble(t);
    return picture(t);
}

static void save(Image image, const char *dir, const char *name)
{
    CHECK(ExportImage(image,TextFormat("%s/%s.png",dir,name)));
    UnloadImage(image);
}

static void review(const char *dir, bool film)
{
    static const struct { int tick; const char *name; } moments[] = {
        {0,"arrival"},{37,"passing"},{104,"fran"},{125,"first"},{168,"change"},
        {194,"relay"},{216,"second"},{277,"leap"},{354,"overlap"},{371,"crossing"},
        {439,"right"},{499,"left"},{GROUP,"group"},{END-1,"dusk"}
    };
    for (int t = 0; t < END; ++t) {
        if (film) {
            Image image = performance();
            save(image,dir,TextFormat("%04d",t));
        }
        else {
            for (size_t i = 0; i < sizeof moments/sizeof *moments; ++i)
                if (moments[i].tick == t) save(performance(),dir,moments[i].name);
            if (t == GROUP || t == 194) {
                game.sky_ticks = DAY;
                save(picture(t),dir,t == GROUP ? "day" : "relay-day");
                game.sky_ticks = NIGHT;
                save(picture(t),dir,t == GROUP ? "night" : "relay-night");
            }
        }
        CHECK(sim_advance(&game.clock,1./SIM_HZ,false) == 1);
        winter_step(&game.winter);
    }
}

static void check_clips(void)
{
    static const char *const skins[] = {
        "characters/elf-worker-female/obb/parts/ChristmasFemaleElf_Origin.png",
        "characters/elf-worker-female/obb/parts/ChristmasFemaleElfJerk_Origin.png"
    };
    static const int counts[ELF_MOODS][ELF_CLIPS] = {{38,30,60,60,60,10,38},{38,50,60,45,48,8,38}};
    for (int m = 0; m < ELF_MOODS; ++m) {
        const RigData *r = &crew.female.rig[m];
        CHECK(r->bones == 16 && r->vertices == (m ? 517 : 500) && r->triangles == (m ? 497 : 484));
        Image src = art_read(skins[m]), skin = LoadImageFromTexture(crew.female.skin[m]);
        CHECK(skin.width == 128 && skin.height == 128 && same(src,skin));
        UnloadImage(src);
        UnloadImage(skin);
        for (int c = 0; c < ELF_CLIPS; ++c) {
            int n = counts[m][c], moving = 0;
            CHECK(r->clips[c].count == n);
            Image first = {0};
            float highest = 0;
            for (int i = 0; i < n; ++i) {
                pose(ELF_3047,0,0,false,m,c,i);
                Image img = LoadImageFromTexture(crew.actor[ELF_3047].sheet.texture);
                CHECK(img.data && img.width == 672 && img.height == 672);
                Rectangle b = GetImageAlphaBorder(img,.5f);
                CHECK(b.width > 180 && b.height > 290 && b.x > 3 && b.x+b.width < img.width-3);
                CHECK(b.y+b.height < img.height-3);
                // Render targets are upside down. Only normal Cheer leaves the road.
                float lift = b.y/6-10;
                CHECK(lift >= -.5f && lift < 20);
                highest = fmaxf(highest,lift);
                if (!i) first = img;
                else {
                    moving += !same(first,img);
                    UnloadImage(img);
                }
            }
            CHECK(moving >= n/2);
            CHECK(m == ELF_NORMAL && c == ELF_CHEER ? highest > 19 : highest < .5f);
            UnloadImage(first);
        }
    }
}

static void check_ownership(void)
{
    CHECK(elf_appearance(&crew,ELF_3047) == elf_appearance(&crew,ELF_3050));
    CHECK(elf_appearance(&crew,ELF_3046) != elf_appearance(&crew,ELF_3047));
    for (int i = 0; i < ELF_WORKERS; ++i) {
        unsigned id = crew.actor[i].sheet.id;
        CHECK(id && id != fran.sheet.id && id != crew.portrait.id);
        for (int j = 0; j < i; ++j) CHECK(id != crew.actor[j].sheet.id);
    }
    for (int m = 0; m < ELF_MOODS; ++m) {
        ElfSlot a = m ? ELF_3047 : ELF_3050, b = m ? ELF_3050 : ELF_3047;
        pose(a,-72,1,false,m,ELF_EATING,m ? 8 : 18);
        const ElfWorker *w = &crew.actor[a];
        Vector2 hand = w->hand, mouth = w->mouth;
        CHECK(hand.x > 8 && fabsf(hand.x-mouth.x) < 2 && fabsf(hand.y-mouth.y) < 4);
        Image held = LoadImageFromTexture(w->sheet.texture);
        pose(b,72,0,true,m,ELF_EATING,m ? 8 : 18);
        const ElfWorker *other = &crew.actor[b];
        CHECK(other->hand.x == -hand.x && other->hand.y == hand.y);
        CHECK(other->mouth.x == -mouth.x && other->mouth.y == mouth.y);
        Image twin = LoadImageFromTexture(other->sheet.texture);
        CHECK(same(held,twin));
        UnloadImage(twin);
        pose(b,72,0,true,m,ELF_DENY,13.5f);
        Image moved = LoadImageFromTexture(other->sheet.texture);
        CHECK(!same(held,moved));
        UnloadImage(moved);
        pose(b,72,0,false,1-m,ELF_CHEER,20);
        Image still = LoadImageFromTexture(w->sheet.texture);
        CHECK(same(held,still) && w->mood == (ElfMood)m && !w->left && w->hand.x == hand.x);
        UnloadImage(still);
        UnloadImage(held);
    }
}

static Image at_tick(int t, bool fast)
{
    game.fast = fast;
    game.clock = (SimClock){.ticks=t-1};
    int step = sim_advance(&game.clock,1./SIM_HZ,false);
    CHECK(step == 1 && production_ticks(step,fast) == (fast ? 20 : 1));
    Image img = performance();
    for (int i = 0; i < ELF_WORKERS; ++i) {
        const ElfWorker *w = &crew.actor[passes[i].to];
        CHECK(w->visible && w->mood == (t < passes[i].eat+SWALLOW ? ELF_IRRITABLE : ELF_NORMAL));
    }
    CHECK(!sim_advance(&game.clock,1,true));
    Image paused = performance();
    CHECK(same(img,paused));
    UnloadImage(paused);
    return img;
}

static void check_passes(void)
{
    CHECK(fran.cheer.width == 92 && fran.cheer.height == 112);
    for (int i = 0; i < ELF_WORKERS; ++i) {
        const struct Pass *p = &passes[i];
        int ticks[] = {p->eat+5,p->eat+SWALLOW-1,p->eat+SWALLOW};
        for (int j = 0; j < 3; ++j) {
            Image regular = at_tick(ticks[j],false), fast = at_tick(ticks[j],true);
            CHECK(same(regular,fast));
            UnloadImage(fast);
            // The note belongs to just the receiving hand, then disappears.
            const ElfWorker *to = &crew.actor[p->to];
            Image bare = picture(0);
            if (!j) CHECK(changed(regular,bare,anchor(to->position,to->hand),36,30) > 160);
            else CHECK(!changed(regular,bare,anchor(to->position,to->mouth),95,90));
            UnloadImage(bare);
            UnloadImage(regular);
        }
    }
    game.fast = false;
}

static void check_street(void)
{
    game.winter.flurry = 0;
    ensemble(194);
    for (int w = 640; w <= VIEW_W; w *= 2) {
        view = street_view(w);
        CHECK(view.width == w);
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
            game.camera.zoom = zoom;
            game.sky_ticks = zoom % 2 ? NIGHT : DAY;
            float z = view.scale*zoom_scale(zoom);
            Image both = picture(0);
            for (int i = ELF_3047; i <= ELF_3050; ++i) {
                ElfWorker *a = &crew.actor[i];
                a->visible = false;
                Image hidden = picture(0);
                a->visible = true;
                Vector2 p = anchor(a->position,(Vector2){0});
                p.x *= view.scale;
                p.y *= view.scale;
                CHECK(changed(both,hidden,(Vector2){p.x,p.y-48*z},15*z,11*z) > 120*z*z);
                CHECK(changed(both,hidden,(Vector2){p.x,p.y+3*z},8*z,2*z) > 8*z*z);
                CHECK(!changed(both,hidden,(Vector2){p.x+95*z,p.y-36*z},25*z,26*z));
                UnloadImage(hidden);
            }
            UnloadImage(both);
        }
    }
}

// Compare the combined street with both isolated silhouettes at the same instant.
static void check_depth(int other)
{
    for (int i = 0; i < ELF_WORKERS; ++i) crew.actor[i].visible = false;
    game.sky_ticks = DAY;
    for (int front = 0; front < 2; ++front) {
        art.fran = other == REP ? &fran : NULL;
        if (art.fran) fran.position = mark(0,0);
        else pose(other,0,0,true,ELF_IRRITABLE,ELF_IDLE,0);
        pose(ELF_3047,0,front ? .5f : -.5f,false,ELF_NORMAL,ELF_IDLE,0);
        Image both = picture(0);
        crew.actor[ELF_3047].visible = false;
        Image back = picture(0);
        if (art.fran) art.fran = NULL;
        else crew.actor[other].visible = false;
        Image empty = picture(0);
        crew.actor[ELF_3047].visible = true;
        Image one = picture(0);
        CHECK(front_matches(both,front ? one : back,front ? back : one,empty,1100));
        UnloadImage(both);
        UnloadImage(back);
        UnloadImage(empty);
        UnloadImage(one);
    }
    art.fran = &fran;
}

// Five independent bits: alternate the side of each tree, then swap sides.
static void check_lights(void)
{
    game.sky_ticks = NIGHT;
    int start = game.town.count;
    for (int i = -4; i <= 4; i += 2)
        game.town.objects[game.town.count++] = (Object){HOLIDAY_TREE,origin+i,origin-i};
    Texture2D glass = art.glass[HOLIDAY_TREE];
    int lights[ELF_WORKERS+1][2];
    for (int reverse = 0; reverse < 2; ++reverse) {
        for (int i = 0; i <= REP; ++i) {
            float x = 128*(i-2), depth = (i+reverse)%2 ? .65f : -.65f;
            if (i == REP) fran.position = mark(x,depth);
            else pose(i,x,depth,i%2,i%2,ELF_IDLE,0);
        }
        Image lit = picture(0);
        art.glass[HOLIDAY_TREE] = (Texture2D){0};
        Image dark = picture(0);
        art.glass[HOLIDAY_TREE] = glass;
        for (int i = 0; i <= REP; ++i) {
            Vector2 p = anchor(mark(128*(i-2),0),(Vector2){0,-38});
            lights[i][(i+reverse)%2] = changed(lit,dark,p,55,80);
        }
        UnloadImage(lit);
        UnloadImage(dark);
    }
    for (int i = 0; i <= REP; ++i) {
        CHECK(lights[i][0] > 300);
        CHECK(lights[i][1] > 0 && lights[i][1] < lights[i][0]*.7f);
    }
    game.town.count = start;
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN|FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Holiday workers");
    if (!IsWindowReady()) return 77;
    view = viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art) && fran_load(&fran,&art) && elf_crew_load(&crew,&art));
    stage(true);
    throws();
    if (argc == 3 && !strcmp(argv[1],"--pictures")) review(argv[2],false);
    else if (argc == 3 && !strcmp(argv[1],"--clip")) review(argv[2],true);
    else {
        CHECK(argc == 1);
        check_clips();
        check_ownership();
        check_passes();
        for (int outer = 1; outer >= 0; --outer) {
            if (!outer) {
                city_free(game.city);
                stage(false);
            }
            check_street();
            check_depth(ELF_3050);
            check_depth(ELF_3046);
            check_depth(REP);
            check_lights();
        }
        rlCheckErrors();
    }
    art.workers = NULL;
    art.fran = NULL;
    elf_workers_free(&crew);
    fran_free(&fran);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return 0;
}
