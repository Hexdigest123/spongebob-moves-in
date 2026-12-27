/* HEX-791: two independent visitors on the winter street.
 * --pictures DIR for review stills; --clip DIR for 30 Hz frames. */
#include "holiday_street.h"
#include "core/elapsed.h"
#include "render/boardwalk.h"
#include "render/elf_worker.h"
#include "render/fran.h"
#include "ui/widgets.h"

#include <rlgl.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); exit(1); } } while (0)

static Game game;
static Art art;
static Fran fran;
static ElfWorkers pair;
static Viewport view;
static Vector2 release;

enum { OFFER = 103, EAT = 133, CHANGE = 180, LEAVE = 292, END = 13*SIM_HZ };

static void stage(void)
{
    CHECK(holiday_street(&game) && !art.workers && !art.fran);
    // Keep the parked residents outside the frame even at 62.5%.
    for (int i = 0; i < RESIDENT_COUNT; ++i) game.walkers[i].position = (Vector2){1,1};
    art.workers = &pair;
    art.fran = &fran;
    // Sample the throw once so it also works when seeking straight to a still.
    fran.left = true;
    fran_pose(&fran,&art,FRAN_NORMAL,FRAN_CHEER,8,1);
    release = fran.hand;
}

// Use a real hidden framebuffer at both sizes. Resizing can take a few frames.
static void resize(int width)
{
    int height = width*9/16, steady = 0;
    for (int i = 0; i < 200 && steady < 5; ++i) {
        bool fits = GetRenderWidth() == width && GetRenderHeight() == height;
        if (!fits) SetWindowSize(width,height);
        steady = fits ? steady+1 : 0;
        BeginDrawing();
        EndDrawing();
        WaitTime(.01);
    }
    CHECK(steady == 5);
    view = viewport_fit(width,height);
}

static void worker(ElfSlot slot, float x, float lane, bool left, ElfMood mood, ElfClip clip, float frame)
{
    ElfWorker *a = &pair.actor[slot];
    a->visible = true;
    a->position = street(x/32,lane);
    a->left = left;
    a->mood = mood;
    elf_worker_pose(&pair,&art,slot,clip,frame);
}

static void cast(float t)
{
    // Let him finish the swallow and straighten up before the change.
    float bite = fminf(12,(t-EAT)/2)+1.5f*fmaxf(0,t-EAT-24);
    float x = fminf(0,t-48)-2.08f*fmaxf(0,fminf(90,t-LEAVE));
    ElfClip clip = ELF_IDLE;
    float frame = t-CHANGE;
    if (t < 48) { clip = ELF_WALK; frame = t; }
    else if (t < 98) { clip = ELF_WISH; frame = t-48; }
    else if (t < EAT) { clip = ELF_DENY; frame = t-98; }
    else if (t < CHANGE) { clip = ELF_EATING; frame = bite; }
    else if (t >= LEAVE+90) frame = t-LEAVE-90;
    else if (t >= LEAVE) { clip = ELF_WALK; frame = t-LEAVE; }
    else if (t >= 236) { clip = ELF_CHEER; frame = t-236; }
    worker(ELF_3046,x,1.85f,t >= LEAVE,t < CHANGE ? ELF_IRRITABLE : ELF_NORMAL,clip,frame);

    // His companion keeps his own gait, phase and temper.
    float back = -98+fminf(0,t-40);
    clip = ELF_IDLE;
    frame = t-40+6;
    if (t < 40) { clip = ELF_WALK; frame = t+23; }
    else if (t >= 115 && t < 150) { clip = ELF_DENY; frame = t-115; }
    else if (t >= 150 && t < 200) frame = t-150;
    else if (t >= 200 && t < 250) { clip = ELF_WISH; frame = t-200; }
    else if (t >= 250 && t < 285) { clip = ELF_DENY; frame = t-250; }
    else if (t >= 285) frame = t-285;
    worker(ELF_3048,back,1.08f,t >= 345,ELF_IRRITABLE,clip,frame);

    fran.position = street((98+.72f*fmaxf(0,43-t))/32,1.52f);
    fran.left = true;
    if (t < 43) fran_pose(&fran,&art,FRAN_NORMAL,FRAN_WALK,t,1-ease(t,38,43));
    else if (t >= OFFER-8 && t < OFFER+52)
        fran_pose(&fran,&art,FRAN_NORMAL,FRAN_CHEER,t-OFFER+8,
                  ease(t,OFFER-8,OFFER-3)*(1-ease(t,OFFER+47,OFFER+52)));
    else if (t >= 240 && t < 289) fran_pose(&fran,&art,FRAN_NORMAL,FRAN_WISH,t-240,1);
    else fran_pose(&fran,&art,FRAN_NORMAL,FRAN_IDLE,t-43,1);
    game.sky_ticks = DAY+(int)((DUSK-DAY)*ease(t,300,END-1));
    // Pan the town camera under the full-screen sky and light passes at dusk.
    game.camera.center.x = -36*ease(t,315,END-1);
}

static Vector2 point(Vector2 position, Vector2 offset)
{
    Vector2 p = cell_screen(game.camera,position.x,position.y);
    float z = zoom_scale(game.camera.zoom);
    return (Vector2){p.x+z*offset.x,p.y+z*offset.y};
}

static Vector2 mix(Vector2 from, Vector2 to, float weight)
{
    return (Vector2){from.x+(to.x-from.x)*weight,from.y+(to.y-from.y)*weight};
}

// The note leaves Fran's hand and follows only 3046.
static void handoff(float t)
{
    if (t <= OFFER-11 || t >= EAT+23) return;
    const ElfWorker *a = &pair.actor[ELF_3046];
    float z = zoom_scale(game.camera.zoom);
    Vector2 hand = t > OFFER ? release : fran.hand;
    Vector2 start = point(fran.position,(Vector2){hand.x-7,hand.y-7});
    Vector2 hover = point(a->position,(Vector2){48,-46});
    float flight = ease(t,OFFER,125), take = ease(t,EAT,EAT+12), bite = ease(t,EAT+13,EAT+23);
    Vector2 p = mix(start,hover,flight);
    p.y -= 14*z*sinf(PI*flight);
    // The wrist turns as he raises the note. Carry it on the fingertips
    // and aim just inside the two teeth on the mouth card.
    float turn = ease(t,EAT+12,EAT+18);
    p = mix(p,point(a->position,(Vector2){a->hand.x+10-6*turn,a->hand.y-3-4*turn}),take);
    p = mix(p,point(a->position,(Vector2){a->mouth.x-4,a->mouth.y-3}),bite);
    float h = z*18*ease(t,OFFER-11,OFFER-3)*(1-.3f*take)*(1-bite);
    Texture2D note = fran.cheer;
    float w = h*note.width/note.height;
    DrawTexturePro(note,(Rectangle){0,0,note.width,note.height},
                   (Rectangle){p.x-w/2,p.y-h/2,w,h},(Vector2){0},0,WHITE);
}

static Image picture(float lens, float x, float y, float t, bool portrait)
{
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground(BLACK);
    Vector2 center = {VIEW_W/2,VIEW_H/2};
    BeginMode2D((Camera2D){.target={center.x+x,center.y+y},
        .offset={view.x+center.x*view.scale,view.y+center.y*view.scale},.zoom=lens*view.scale});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    handoff(t);
    EndMode2D();
    if (portrait) {
        BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
        Ui ui = {.game=&game,.art=&art,.draw=true};
        draw_elf_portrait(&art,(Rectangle){87,459,166,192});
        ui_plank(&ui,(Rectangle){78,639,184,48});
        ui_text(&ui,art.title,"Male Elf",(Vector2){170,662},30,UI_HONEY);
        EndMode2D();
    }
    Image img = LoadImageFromScreen();
    EndDrawing();
    CHECK(img.data && img.width == view.width && img.height == view.height);
    CHECK(img.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return img;
}

static Image performance(void)
{
    float t = (float)game.clock.ticks+(float)game.clock.remainder;
    cast(t);
    float group = ease(t,12,56)-ease(t,285,END-15);
    float close = ease(t,109,153)-ease(t,212,242);
    float pan = ease(t,78,114)-ease(t,123,149);
    float tilt = ease(t,126,141)-ease(t,144,157);
    return picture(1+1.06f*group+3.26f*close,7*close+41*pan,
                   32*group-20*close+13*tilt-16*ease(t,220,245)+16*ease(t,265,300),t,false);
}

static Image street_shot(void) { return picture(1,0,0,0,false); }

static void save(Image img, const char *dir, const char *name)
{
    CHECK(ExportImage(img,TextFormat("%s/%s.png",dir,name)));
    UnloadImage(img);
}

static void advance(void)
{
    CHECK(sim_advance(&game.clock,1./SIM_HZ,false) == 1);
    winter_step(&game.winter);
}

static void review(const char *dir, bool film)
{
    static const struct { int tick; const char *name; } stills[] = {
        {0,"street"},{70,"wish"},{103,"offer"},{124,"note"},{145,"take"},
        {151,"bite"},{178,"before"},{182,"after"},{248,"cheer"},{272,"together"},
        {335,"crossing"},{389,"dusk"}
    };
    for (int t = 0; t < END; ++t) {
        if (film) {
            char name[16];
            snprintf(name,sizeof name,"%04d",t);
            save(performance(),dir,name);
        } else {
            for (size_t i = 0; i < sizeof stills/sizeof *stills; ++i)
                if (t == stills[i].tick) save(performance(),dir,stills[i].name);
            if (t == 145) save(picture(1,0,0,t,false),dir,"handoff");
            if (t == 182) save(street_shot(),dir,"full");
        }
        advance();
    }
    if (film) return;
    cast(272);
    save(picture(1.45f,0,0,0,true),dir,"portrait");
    for (int w = VIEW_W; w >= 640; w /= 2) {
        resize(w);
        for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
            game.camera.zoom = z;
            save(street_shot(),dir,TextFormat("street-%d-%d",w,z));
        }
    }
    resize(VIEW_W);
    game.sky_ticks = NIGHT;
    save(street_shot(),dir,"night");
}

static bool same(Image a, Image b)
{
    CHECK(a.data && b.data && a.width == b.width && a.height == b.height);
    CHECK(a.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 && a.format == b.format);
    return !memcmp(a.data,b.data,(size_t)a.width*a.height*4);
}

static void check_clips(void)
{
    static const int counts[ELF_MOODS][ELF_CLIPS] = {{56,60,56,50,50,5,38},{50,50,60,50,48,10,35}};
    Image face = LoadImageFromTexture(pair.portrait.texture);
    Rectangle box = GetImageAlphaBorder(face,.5f);
    CHECK(box.width > 280 && box.x > 0 && box.x+box.width < face.width && box.y+box.height < face.height);
    for (int m = 0; m < ELF_MOODS; ++m) {
        const RigData *r = &pair.rig[m];
        CHECK(r->bones == 17 && r->vertices == (m ? 477 : 461) && r->triangles == (m ? 445 : 433));
        CHECK(pair.skin[m].width == 128 && pair.skin[m].height == 128);
        for (int c = 0; c < ELF_CLIPS; ++c) {
            int n = counts[m][c], moving = 0;
            CHECK(r->clips[c].count == n);
            Image first = {0};
            float highest = 0;
            for (int i = 0; i < n; ++i) {
                worker(ELF_3046,0,0,false,m,c,i);
                Image img = LoadImageFromTexture(pair.actor[ELF_3046].sheet.texture);
                Rectangle b = GetImageAlphaBorder(img,.5f);
                CHECK(b.width > 235 && b.height > 365 && b.x > 3 && b.x+b.width < img.width-3);
                CHECK(b.y+b.height < img.height-3);
                // Render targets are upside down. Only normal Cheer leaves the road.
                float lift = b.y/6-10;
                CHECK(lift >= -.5f && lift < 18);
                highest = fmaxf(highest,lift);
                if (!i) first = img;
                else {
                    moving += !same(first,img);
                    UnloadImage(img);
                }
            }
            CHECK(moving >= n/2);
            CHECK(m == ELF_NORMAL && c == ELF_CHEER ? highest > 16 : highest < .5f);
            UnloadImage(first);
        }
    }
    Image still = LoadImageFromTexture(pair.portrait.texture);
    CHECK(same(face,still));
    UnloadImage(still);
    UnloadImage(face);
}

// Keep one actor in the same frame while the other moves, turns and changes
// mood. Test both directions of ownership, including two copies of one rig.
static void check_pair(void)
{
    CHECK(pair.actor[0].sheet.id != pair.actor[1].sheet.id);
    for (int i = 0; i < ELF_WORKERS; ++i) {
        worker(i,-80,1,true,i,ELF_WISH,14);
        ElfWorker *a = &pair.actor[i];
        Vector2 hand = a->hand;
        Image held = LoadImageFromTexture(a->sheet.texture);
        worker(1-i,0,1,false,i,ELF_WISH,14);
        Image twin = LoadImageFromTexture(pair.actor[1-i].sheet.texture);
        CHECK(same(held,twin));
        UnloadImage(twin);
        worker(1-i,0,1,false,i,ELF_WISH,31);
        Image moved = LoadImageFromTexture(pair.actor[1-i].sheet.texture);
        CHECK(!same(held,moved));
        UnloadImage(moved);
        worker(1-i,0,1,true,1-i,ELF_CHEER,12);
        Image again = LoadImageFromTexture(a->sheet.texture);
        CHECK(same(held,again) && a->mood == (ElfMood)i && a->left && a->hand.x == hand.x && a->hand.y == hand.y);
        UnloadImage(again);
        UnloadImage(held);
    }
}

static void check_handoff(void)
{
    CHECK(fran.cheer.width == 92 && fran.cheer.height == 112);
    const int ticks[] = {145,CHANGE-1,CHANGE+2};
    Image normal[3];
    for (int fast = 0; fast <= 1; ++fast) {
        game.fast = fast;
        for (int i = 0; i < 3; ++i) {
            game.clock = (SimClock){.ticks=ticks[i]-1};
            int active = sim_advance(&game.clock,1./SIM_HZ,false);
            CHECK(active == 1 && production_ticks(active,game.fast) == (fast ? 20 : 1));
            Image now = performance();
            CHECK(pair.actor[ELF_3046].mood == (ticks[i] < CHANGE ? ELF_IRRITABLE : ELF_NORMAL));
            CHECK(pair.actor[ELF_3048].mood == ELF_IRRITABLE);
            CHECK(!sim_advance(&game.clock,1,true));
            Image paused = performance();
            CHECK(same(now,paused));
            UnloadImage(paused);
            if (!fast) normal[i] = now;
            else {
                CHECK(same(now,normal[i]));
                UnloadImage(now);
            }
        }
    }
    // See the red note leave the frame, the black brows lift and the gold
    // of the normal face replace the irritable worker's grey complexion.
    int note = 0, gone = 0, brows = 0, gold = 0;
    for (int i = 0; i < VIEW_W*VIEW_H; ++i) {
        Color a = ((Color *)normal[0].data)[i], b = ((Color *)normal[1].data)[i], c = ((Color *)normal[2].data)[i];
        note += a.r > 210 && a.g < 30 && a.b < 30;
        gone += b.r > 210 && b.g < 30 && b.b < 30;
        brows += b.r < 20 && b.g < 20 && b.b < 20 && c.r > 60;
        gold += c.r > 210 && c.g > 120 && c.b < 110 && c.r > b.r+50;
    }
    CHECK(note > 1500 && !gone && brows > 1500 && gold > 3000);
    for (int i = 0; i < 3; ++i) UnloadImage(normal[i]);
}

static void check_street(void)
{
    game.winter.flurry = 0;
    for (int w = 640; w <= VIEW_W; w *= 2) {
        resize(w);
        for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
            game.camera.zoom = zoom;
            float z = zoom_scale(zoom)*view.scale;
            // Reverse both visitors, then hide them without detaching Fran.
            Vector2 hand[ELF_WORKERS], mouth[ELF_WORKERS];
            for (int i = 0; i < ELF_WORKERS; ++i) {
                worker(i,i ? -98 : 0,1,false,i,ELF_EATING,8);
                hand[i] = pair.actor[i].hand;
                mouth[i] = pair.actor[i].mouth;
                CHECK(hand[i].x > 6 && fabsf(hand[i].x-mouth[i].x) < 2 && fabsf(hand[i].y-mouth[i].y) < 1);
            }
            game.sky_ticks = zoom % 2 ? DUSK : DAY;
            Image right = street_shot();
            for (int i = 0; i < ELF_WORKERS; ++i) {
                ElfWorker *a = &pair.actor[i];
                a->left = true;
                elf_worker_pose(&pair,&art,i,ELF_EATING,8);
                CHECK(a->hand.x == -hand[i].x && a->hand.y == hand[i].y);
                CHECK(a->mouth.x == -mouth[i].x && a->mouth.y == mouth[i].y);
            }
            Image left = street_shot();
            for (int i = 0; i < ELF_WORKERS; ++i) pair.actor[i].visible = false;
            Image road = street_shot();
            for (int i = 0; i < ELF_WORKERS; ++i) {
                Vector2 p = point(pair.actor[i].position,(Vector2){0});
                p.x *= view.scale;
                p.y *= view.scale;
                CHECK(changed(right,left,(Vector2){p.x,p.y-52*z},17*z,13*z) > 160*z*z);
                CHECK(changed(right,road,(Vector2){p.x,p.y+3*z},8*z,2*z) > 10*z*z);
            }
            UnloadImage(right);
            UnloadImage(left);
            UnloadImage(road);
        }
    }
}

// Compare the overlap with each isolated silhouette, reversing their order.
static void check_depth(bool with_fran)
{
    game.sky_ticks = DAY;
    for (int front = 0; front <= 1; ++front) {
        worker(ELF_3046,0,front ? .5f : -.5f,false,ELF_NORMAL,ELF_IDLE,0);
        worker(ELF_3048,0,0,true,ELF_IRRITABLE,ELF_IDLE,0);
        pair.actor[ELF_3048].visible = !with_fran;
        fran.position = street(0,0);
        art.fran = with_fran ? &fran : NULL;
        Image both = street_shot();
        pair.actor[ELF_3046].visible = false;
        Image other = street_shot();
        art.fran = NULL;
        pair.actor[ELF_3048].visible = false;
        Image road = street_shot();
        pair.actor[ELF_3046].visible = true;
        Image alone = street_shot();
        CHECK(front_matches(both,front ? alone : other,front ? other : alone,road,1800));
        UnloadImage(both);
        UnloadImage(other);
        UnloadImage(road);
        UnloadImage(alone);
    }
}

static void check_lamps(void)
{
    game.sky_ticks = NIGHT;
    game.town.objects[game.town.count++] = (Object){HOLIDAY_TREE,22,22};
    Texture2D bulbs = art.glass[HOLIDAY_TREE];
    for (int i = 0; i < ELF_WORKERS; ++i) {
        int lights[2];
        worker(1-i,98,1,false,i,ELF_WALK,8);
        for (int front = 0; front < 2; ++front) {
            worker(i,0,front ? .65f : -.65f,i,i,ELF_IDLE,0);
            Image lit = street_shot();
            art.glass[HOLIDAY_TREE] = (Texture2D){0};
            Image dark = street_shot();
            art.glass[HOLIDAY_TREE] = bulbs;
            Vector2 p = cell_screen(game.camera,22,22);
            lights[front] = changed(lit,dark,(Vector2){p.x,p.y-75},55,90);
            UnloadImage(lit);
            UnloadImage(dark);
        }
        CHECK(lights[0] > 300 && lights[1] > 10 && lights[1] < lights[0]/3);
    }
    --game.town.count;
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN|FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Holiday Cheer");
    if (!IsWindowReady()) return 77;
    resize(VIEW_W);
    CHECK(art_load(&art) && fran_load(&fran,&art) && elf_workers_load(&pair,&art));
    stage();
    if (argc == 3 && !strcmp(argv[1],"--clip")) review(argv[2],true);
    else if (argc == 3 && !strcmp(argv[1],"--pictures")) review(argv[2],false);
    else {
        CHECK(argc == 1);
        check_clips();
        check_pair();
        check_handoff();
        check_street();
        check_depth(false);
        check_depth(true);
        check_lamps();
        rlCheckErrors();
    }
    art.workers = NULL;
    art.fran = NULL;
    elf_workers_free(&pair);
    fran_free(&fran);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return 0;
}
