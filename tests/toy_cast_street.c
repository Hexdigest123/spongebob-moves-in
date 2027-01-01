/* HEX-791: the reader drives the actual trial. The dock street is a second,
 * disposable City: its factory borrows the Seed Shop index that the real
 * controller must still check on the reader's town. No save or map writes. */
#include "toy_cast_street.h"
#include "toy_dock_street.h"
#include "toy_cast.h"
#include "render/outfit_art.h"
#include "ui/widgets.h"

#include <limits.h>
#include <rlgl.h>

static Game block;
static Art *art;
static Fran fran;
static ElfWorkers crew;
static Impostor mecha;
static const ToyCast cast = {&fran,&crew,&mecha};
static Viewport view;
static RenderTexture2D screen;
static const char *pictures, *clip;
static int pages, portraits, borrowed_pages, fran_pages, frames;

// Left to right, looking down the same paved road as the dock replay.
// The expected slot here is independent of the adapter being checked.
static const struct Mark {
    int unit;
    ElfSlot slot;
    float x, y;
} marks[] = {
    {3047,ELF_3047,-216,97}, {3048,ELF_3048,-108,82}, {3046,ELF_3046,0,97},
    {3050,ELF_3050,108,82}, {TOY_FRAN,ELF_WORKERS,216,97}
};

static const struct Mark *mark(int unit)
{
    for (int i = 0; i <= ELF_WORKERS; ++i)
        if (marks[i].unit == unit) return &marks[i];
    return NULL;
}

void cast_open(Art *a, const char *stills, const char *movie)
{
    art = a;
    pictures = stills;
    clip = movie;
    CHECK(fran_load(&fran,art) && elf_crew_load(&crew,art) && impostor_load(&mecha));
    CHECK(!art->impostor && !art->workers && !art->fran);
    CHECK(fran.portrait[0].texture.id != fran.portrait[1].texture.id);
    for (int i = 0; i < ELF_WORKERS; ++i) {
        CHECK(toy_worker_slot(marks[i].unit) == marks[i].slot);
        for (int j = 0; j < i; ++j) CHECK(crew.actor[i].sheet.id != crew.actor[j].sheet.id);
    }
    CHECK(toy_worker_slot(TOY_DOUBLE) == ELF_WORKERS && toy_worker_slot(TOY_STAN) == ELF_WORKERS);
    CHECK(!toy_cast_pose(&cast,art,NULL,TOY_DOUBLE,ELF_IDLE,0));
    dock_block(&block);
    Cell home = block.neighbors[KRABS];
    const Cell starts[] = {{-3,7},{5,0},{8,-4},{-3,10}};
    const int sites[] = {FACTORY,APARTMENTS,CAFE,DOCK};
    Cell steps[4];
    for (int i = 0; i < 4; ++i)
        steps[i] = street_arrival(&block,sites[i],(Cell){BLOCK+starts[i].x,BLOCK+starts[i].y})->cell;
    dock_street(&block);
    for (int i = 0; i < 4; ++i)
        for (int j = i+1; j < 4; ++j) check_road(&block,steps[i],steps[j]);
    block.neighbors[KRABS] = home;
    walk_reset(&block);
    block.gary.visible = false;
    art->workers = &crew;
    art->fran = &fran;
}

void cast_close(void)
{
    if (clip) fprintf(stderr,"Street reel: %d frames at %d Hz\n",frames,SIM_HZ);
    art->workers = NULL;
    art->fran = NULL;
    art->dock_occupied = false;
    city_free(block.city);
    impostor_free(&mecha);
    elf_workers_free(&crew);
    fran_free(&fran);
    unload_outline();
}

void cast_start(Viewport window, RenderTexture2D target, bool fast)
{
    view = window;
    screen = target;
    block.fast = fast;
    if (!fast) pages = portraits = borrowed_pages = fran_pages = 0;
}

void cast_finish(void)
{
    CHECK(pages == 132 && portraits == 99 && borrowed_pages == 18 && fran_pages == 16);
    fprintf(stderr,"%d street: %d pages, %d portraits (Fran %d, Male Elf 668, Mecha 745)\n",
            view.width,pages,portraits,fran_pages);
}

static void camera(float x, float y, int zoom)
{
    Vector2 focus = block_position(x,y);
    block.camera = (TownCamera){project(focus.x,focus.y),zoom};
}

static void actors(const ToyKitchen *k, int focus, ElfClip take, int tick, float walk)
{
    for (int i = 0; i <= ELF_WORKERS; ++i) {
        const struct Mark *m = &marks[i];
        bool left = m->x > 0;
        Vector2 feet = block_position(m->x+(left ? walk : -walk),m->y);
        Cell c = {(int)roundf(feet.x),(int)roundf(feet.y)};
        CHECK(city_paved(block.city,c));
        if (m->unit == TOY_FRAN) {
            fran.position = feet;
            fran.left = left;
        } else {
            ElfWorker *w = &crew.actor[m->slot];
            w->position = feet;
            w->visible = true;
            w->left = left;
        }
        bool selected = m->unit == focus;
        ElfClip pose = walk > 0 ? ELF_WALK : selected ? take : ELF_IDLE;
        CHECK(toy_cast_pose(&cast,art,k,m->unit,pose,selected ? tick : tick+9*i));
        if (m->unit != TOY_FRAN)
            CHECK(crew.actor[m->slot].mood == (toy_irritable(k,m->unit) ? ELF_IRRITABLE : ELF_NORMAL));
    }
    check_visitors(&block,&fran,&crew,tick);
    CHECK(stan_ready(&block.winter) && !art->impostor);
    pose_actors(&block,art);
}

void cast_draw(void)
{
    draw_landscape(&block,art);
    draw_boardwalk(&block,boardwalk_state(&block),art);
    draw_scenery(&block,art);
    draw_town(&block,art);
}

static void save(Image image, const char *dir, const char *name)
{
    CHECK(image.data && ExportImage(image,TextFormat("%s/%s.png",dir,name)));
    UnloadImage(image);
}

// For the filmed handoff, follow the joints used by the earlier crew trial.
static void note(int unit, int tick)
{
    const struct Mark *m = mark(unit);
    const ElfWorker *w = unit == TOY_FRAN ? NULL : &crew.actor[m->slot];
    Vector2 feet = w ? w->position : fran.position;
    Vector2 hand = w ? w->hand : fran.hand, mouth = w ? w->mouth : fran.mouth;
    Vector2 p = cell_screen(block.camera,feet.x,feet.y);
    float z = zoom_scale(block.camera.zoom), side = m->x > 0 ? -1 : 1;
    float fly = ease(tick,-20,1), eat = ease(tick,5,12);
    float take = ease(tick,-1,5);
    float x = 38*side+(hand.x-30*side)*take, y = -42+(hand.y+38)*take;
    p.x += z*(x+(mouth.x-x)*eat+(1-fly)*53*side);
    p.y += z*(y+(mouth.y-y)*eat-(1-fly)*50-15*sinf(PI*fly));
    float h = z*24*ease(tick,-20,-14)*(1-.32f*fly)*(1-eat);
    Texture2D texture = fran.cheer;
    float width = h*texture.width/texture.height;
    DrawTexturePro(texture,(Rectangle){0,0,texture.width,texture.height},
                   (Rectangle){p.x-width/2,p.y-h/2,width,h},(Vector2){0},0,WHITE);
}

static void shot(float zoom, int unit, int tick)
{
    float scale = zoom/zoom_scale(block.camera.zoom);
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.offset={VIEW_W*(1-scale)/2,VIEW_H*(1-scale)/2},.zoom=scale});
    cast_draw();
    if (unit && tick >= -20 && tick < 12) note(unit,tick);
    EndMode2D();
}

static void film_frame(const Game *reader, const ToyQuests *q, float zoom)
{
    shot(zoom,0,0);
    if (reader) {
        ToyPortraits guests = toy_cast_portraits(&cast,&q->kitchen);
        toy_dialogue_panel(q,reader,art,&guests,true);
        // Screen readback precedes EndDrawing. Submit the last UI batch too.
        rlDrawRenderBatchActive();
    }
    Image picture = LoadImageFromScreen();
    if (reader) CHECK(difference(GetImageColor(picture,312,361),UI_CREAM) < 4);
    save(picture,clip,TextFormat("%04d",frames++));
    EndDrawing();
    winter_step(&block.winter);
}

static void dialogue_shot(const Game *game, const ToyQuests *q, int focus, float x)
{
    if (!clip || block.fast) return;
    int count = 0;
    switch (q->reading) {
    case 668: count = 108; break;
    case 672: count = 84; break;
    case 673: count = 123; break;
    case 745: count = 90; break;
    case 746: count = 63; break;
    case 749: count = 102; break;
    case 750: count = 111; break;
    case 751: count = 96; break;
    default: return;
    }
    if (q->reading == 668) {
        for (int t = 0; t < 63; ++t) {
            float u = ease(t,10,62);
            camera(-43+(x+43)*u,-14+66*u,ZOOM_HOME-1);
            actors(&q->kitchen,0,ELF_IDLE,t,fmaxf(0,51-t));
            film_frame(NULL,q,.9f+1.55f*u);
        }
    }
    camera(x,149,ZOOM_MAX-1);
    for (int t = 0; t < count; ++t) {
        ElfClip pose = q->reading == 668 ? ELF_DENY : q->reading == 749 ? ELF_WISH : ELF_IDLE;
        actors(&q->kitchen,focus,t < 36 ? pose : ELF_IDLE,t,0);
        film_frame(game,q,1.5f);
    }
    if (q->reading == 751) {
        for (int t = 0; t < 82; ++t) {
            float u = ease(t,6,64);
            camera(x-(x+43)*u,47-61*u,ZOOM_HOME-1);
            actors(&q->kitchen,0,ELF_IDLE,t,0);
            for (int i = 0; i <= ELF_WORKERS; ++i) {
                int jump = t-i*5;
                if (jump >= 0 && jump < 60)
                    CHECK(toy_cast_pose(&cast,art,&q->kitchen,marks[i].unit,ELF_CHEER,jump));
            }
            film_frame(NULL,q,2.4f-1.5f*u);
        }
    }
}

ToyPortraits cast_page(const Game *game, const ToyQuests *q)
{
    int row = q->reading;
    ToyRole role = toy_line(row)->role;
    int focus = role == TOY_FRAN_DIALOGUE ? TOY_FRAN : 3046;
    float x = role == TOY_STAN_DIALOGUE ? -75 : focus == TOY_FRAN ? 75 : 0;
    block.sky_ticks = row >= 692 ? DUSK : DAY;
    art->dock_occupied = row >= 725 && row != 771;
    dialogue_shot(game,q,focus,x);
    camera(x,149,ZOOM_MAX-1);
    actors(&q->kitchen,focus,row == 668 ? ELF_DENY : ELF_IDLE,17,0);
    ToyPortraits guest = toy_cast_portraits(&cast,&q->kitchen);
    ToyPortrait p = toy_portrait(game,art,&guest,role);
    ToyPortrait original = toy_portrait(game,art,NULL,role);
    if (role == TOY_FRAN_DIALOGUE || row == 668 || row == 745) {
        CHECK(original.placeholder && !p.placeholder);
        ++borrowed_pages;
    } else CHECK(original.image.id == p.image.id && original.aspect == p.aspect);
    ++pages;
    if (p.placeholder) {
        CHECK(!p.image.id);
        CHECK(role == TOY_PATCHY_NEUTRAL || role == TOY_PATCHY_EXCITED ||
              role == TOY_POTTY_BORED || role == TOY_POTTY_EXCITED ||
              role == TOY_SANTA_NEUTRAL || role == TOY_SANTA || role == TOY_CITIZEN ||
              role == TOY_KRABS_MONEY || role == TOY_KRABS_STERN || role == TOY_BOB_DETERMINED);
    } else {
        CHECK(p.image.id && p.aspect > 0);
        ++portraits;
    }
    if (role == TOY_FRAN_DIALOGUE) {
        ++fran_pages;
        CHECK(!strcmp(toy_speakers[role].name,"Fran"));
        CHECK(p.image.id == fran.portrait[toy_irritable(&q->kitchen,TOY_FRAN)].texture.id);
    }
    if (row == 668) {
        CHECK(role == TOY_ELF_ANGRY && !strcmp(toy_speakers[role].name,"Male Elf"));
        CHECK(p.image.id == crew.portrait.texture.id);
    }
    if (row == 668 || role == TOY_FRAN_DIALOGUE) CHECK(p.aspect == 332.f/384);
    if (row == 745) {
        CHECK(role == TOY_MECHA && !strcmp(toy_speakers[role].name,"Mecha SpongeBob"));
        CHECK(p.image.id == mecha.portrait.id && p.aspect == 234.f/212);
    } else CHECK(p.image.id != mecha.portrait.id);
    if (row == 672 || row == 732) CHECK(p.image.id == art->expressions[SPONGEBOB][FACE_CURIOUS-1].id);
    if (row == 702 || row == 706 || row == 722 || row == 727)
        CHECK(p.image.id == outfit_picture(art,OUTFIT_SANTA).id);
    return guest;
}

// Recreate the board with the rig owners' own drawing routines. Comparing
// the whole portrait area catches flipped, unresolved and opaque targets.
void cast_compare(const Game *game, const ToyQuests *q)
{
    int row = q->reading;
    bool is_fran = toy_line(row)->role == TOY_FRAN_DIALOGUE;
    bool borrowed = is_fran || row == 668 || row == 745;
    bool keep = pictures && (borrowed || row == 672 || row == 702 || row == 732 || row == 746);
    if (!borrowed && !keep) return;
    Image page = LoadImageFromTexture(screen.texture);
    CHECK(page.data);
    ImageFlipVertical(&page);
    if (borrowed) {
        Ui ui = {.game=game,.art=art,.draw=true};
        BeginTextureMode(screen);
        ClearBackground(UI_SEA);
        BeginMode2D((Camera2D){.zoom=view.scale});
        cast_draw();
        ui_dim(&ui);
        ui_panel(&ui,(Rectangle){20,330,1240,372});
        float w = 238*332.f/384, h = 218*212.f/234;
        Rectangle box = {154-w/2,363,w,238};
        if (is_fran) draw_fran_portrait(art,toy_irritable(&q->kitchen,TOY_FRAN) ? FRAN_IRRITABLE : FRAN_NORMAL,box);
        else if (row == 668) draw_elf_portrait(art,box);
        else DrawTexturePro(mecha.portrait,(Rectangle){0,0,mecha.portrait.width,mecha.portrait.height},
                            (Rectangle){45,482-h/2,218,h},(Vector2){0},0,WHITE);
        EndMode2D();
        EndTextureMode();
        Image reference = LoadImageFromTexture(screen.texture);
        CHECK(reference.data);
        ImageFlipVertical(&reference);
        CHECK(changed(page,reference,(Vector2){154*view.scale,482*view.scale},
                      112*view.scale,124*view.scale) < 10);
        UnloadImage(reference);
    }
    if (keep) save(page,pictures,TextFormat("%d-%d",row,view.width));
    else UnloadImage(page);
}

static Image sheet(int i)
{
    Texture2D t = i == ELF_WORKERS ? fran.sheet.texture : crew.actor[marks[i].slot].sheet.texture;
    Image img = LoadImageFromTexture(t);
    CHECK(img.data);
    return img;
}

static void moods(const ToyKitchen *k)
{
    actors(k,0,ELF_IDLE,6,0);
    ToyPortraits guests = toy_cast_portraits(&cast,k);
    FranMood mood = toy_irritable(k,TOY_FRAN) ? FRAN_IRRITABLE : FRAN_NORMAL;
    CHECK(guests.pose[TOY_FRAN_DIALOGUE].id == fran.portrait[mood].texture.id);
    CHECK(guests.pose[TOY_ELF_ANGRY].id == crew.portrait.texture.id);
}

static Image lineup(int sky)
{
    camera(0,20,ZOOM_MAX);
    block.sky_ticks = sky;
    BeginTextureMode(screen);
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.zoom=view.scale});
    cast_draw();
    EndMode2D();
    EndTextureMode();
    Image image = LoadImageFromTexture(screen.texture);
    CHECK(image.data);
    ImageFlipVertical(&image);
    return image;
}

// Hold the camera, lighting and idle frames still across the transaction.
// Check the visible cast as well as the five separate pose targets.
static void check_lineup(Image before, int sky, int unit, int order)
{
    Image after = lineup(sky);
    for (int i = 0; i <= ELF_WORKERS; ++i) {
        const struct Mark *m = &marks[i];
        Vector2 p = block_position(m->x,m->y);
        p = cell_screen(block.camera,p.x,p.y);
        Vector2 body = {p.x*view.scale,(p.y-76)*view.scale};
        int n = changed(before,after,body,72*view.scale,80*view.scale);
        CHECK(m->unit == unit ? n > 300*view.scale*view.scale : !n);
    }
    if (pictures && view.width == VIEW_W && order) {
        const char *sky_name = sky == DAY ? "day" : "dusk";
        int speed = block.fast ? 20 : 1;
        if (order == 1) CHECK(ExportImage(before,TextFormat("%s/%s-%dx-0.png",pictures,sky_name,speed)));
        CHECK(ExportImage(after,TextFormat("%s/%s-%dx-%d.png",pictures,sky_name,speed,order)));
    }
    UnloadImage(before);
    UnloadImage(after);
}

static void reaction(const ToyKitchen *before, const ToyKitchen *after, ToyAction action,
                     ToyResult result, int order)
{
    bool paid = result.status == TOY_DONE;
    const struct Mark *m = mark(action.unit);
    CHECK(m);
    int last = paid ? 108 : 36;
    CHECK(!toy_cast_reaction(&cast,art,after,action,result,last));
    for (int t = paid ? -27 : 0; t < last; ++t) {
        bool film = clip && !block.fast && (order == 0 || order == 5 || t < 88);
        bool sample = t == -11 || t == 4 || t == 19 || t == 61 || t == last-1;
        if (!sample && !film) continue;
        float progress = paid ? ease(t,-27,87) : 1;
        block.sky_ticks = order ? (int)((589+5*(order-1+progress))*SIM_HZ) : DAY;
        float x = m->x;
        if (film && order > 1) x -= 108*(1-ease(t,-27,-3));
        camera(x,33,ZOOM_HOME);
        actors(t < 0 ? before : after,action.unit,t < 0 ? ELF_WISH : ELF_IDLE,t+27,0);
        if (t >= 0) CHECK(toy_cast_reaction(&cast,art,after,action,result,t));
        if (!film && !(pictures && sample && view.width == VIEW_W)) continue;
        shot(order ? 3.55f : 2.55f,paid ? action.unit : 0,t);
        if (film) save(LoadImageFromScreen(),clip,TextFormat("%04d",frames++));
        else save(LoadImageFromScreen(),pictures,TextFormat("%s-%d-%d-%d-%d",
                  paid ? "serve" : "deny",block.fast ? 20 : 1,order,action.unit,t));
        EndDrawing();
        if (film) winter_step(&block.winter);
    }
}

static ToyResult act(ToyQuests *q, ToyWorld *w, ToyVerb verb, int unit)
{
    ToyAction a = {verb,verb == TOY_HANDOFF ? 0 : TOY_CHEER,unit,q->kitchen.serial};
    return toy_cook(q,w,toy_press(q,w),a);
}

static void refused(ToyQuests *q, ToyWorld *w, int unit, int order)
{
    ToyQuests old = *q;
    FirstDay day = *w->day;
    ToyAction a = {TOY_SERVE,TOY_CHEER,unit,q->kitchen.serial};
    ToyResult result = toy_cook(q,w,toy_press(q,w),a);
    CHECK(result.status == TOY_REFUSED && !result.count && !toy_orders(q,w,unit).wish);
    CHECK(!memcmp(q,&old,sizeof old) && !memcmp(w->day,&day,sizeof day));
    if (unit != TOY_DOUBLE) reaction(&old.kitchen,&q->kitchen,a,result,order);
    else CHECK(!toy_cast_reaction(&cast,art,&q->kitchen,a,result,0));
}

static void serve(ToyQuests *q, ToyWorld *w, int unit, int order)
{
    ToyKitchen before = q->kitchen;
    CHECK(toy_stock(&before,TOY_CHEER) == 1 && toy_irritable(&before,unit));
    ToyAccess request = toy_orders(q,w,unit);
    CHECK(request.unit == unit && request.wish == TOY_CHEER);
    moods(&before);
    Image daytime = lineup(DAY), evening = lineup(DUSK);
    Image previous[ELF_WORKERS+1];
    for (int i = 0; i <= ELF_WORKERS; ++i) previous[i] = sheet(i);
    ToyAction a = {TOY_SERVE,TOY_CHEER,unit,before.serial};
    uint32_t draw = 0;
    if (order == 1 && block.fast) {
        // A full wallet must leave this visitor waiting with the same portion.
        int xp = w->day->kitchen.xp, jelly = w->day->jelly;
        w->day->kitchen.xp = w->day->jelly = INT_MAX;
        ToyResult owed = toy_cook(q,w,toy_press(q,w),a);
        CHECK(owed.status == TOY_OWED && q->kitchen.owed_unit == unit);
        CHECK(q->kitchen.irritable == before.irritable && toy_stock(&q->kitchen,TOY_CHEER) == 1);
        CHECK(!toy_cast_reaction(&cast,art,&q->kitchen,a,owed,5));
        draw = q->kitchen.random;
        w->day->kitchen.xp = xp;
        w->day->jelly = jelly;
    }
    ToyPress press = toy_press(q,w);
    ToyResult result = toy_cook(q,w,press,a);
    CHECK(result.status == TOY_DONE && result.count == 1 && !result.learned);
    CHECK(!draw || q->kitchen.random == draw);
    CHECK(toy_quests_valid(q) && !toy_stock(&q->kitchen,TOY_CHEER) && !q->kitchen.owed_unit);
    CHECK(q->kitchen.serial == before.serial+1 && !toy_irritable(&q->kitchen,unit));
    ToyQuests paid = *q;
    FirstDay wallet = *w->day;
    CHECK(toy_cook(q,w,press,a).status == TOY_REFUSED);
    moods(&q->kitchen);
    check_lineup(daytime,DAY,unit,order);
    check_lineup(evening,DUSK,unit,order);
    for (int i = 0; i <= ELF_WORKERS; ++i) {
        Image now = sheet(i);
        CHECK(same(previous[i],now) == (marks[i].unit != unit));
        UnloadImage(previous[i]);
        UnloadImage(now);
    }
    reaction(&before,&q->kitchen,a,result,order);
    CHECK(!memcmp(&paid,q,sizeof paid) && !memcmp(&wallet,w->day,sizeof wallet));
    fprintf(stderr,"%d %dx order=%d did=%d slot=%d mask=%02x->%02x portion=1->0\n",
            view.width,block.fast ? 20 : 1,order,unit,mark(unit)->slot,before.irritable,q->kitchen.irritable);
}

void cast_orders(ToyQuests *q, ToyWorld *world)
{
    const int normal[] = {3047,3048,3046,3050,TOY_FRAN};
    const int reverse[] = {3048,3047,TOY_FRAN,3046,3050};
    const int *order = block.fast ? reverse : normal;
    bool single = q->goal == 2084;
    CHECK(single || q->goal == 2086);
    int first = view.width == VIEW_W ? 3046 : order[0];
    CHECK(act(q,world,TOY_HANDOFF,single ? first : 0).status == TOY_DONE);
    for (int i = 0; i <= ELF_WORKERS; ++i)
        CHECK(toy_irritable(&q->kitchen,marks[i].unit) == (!single || first == marks[i].unit));
    CHECK(!toy_irritable(&q->kitchen,TOY_DOUBLE));
    for (int i = 0; i < (single ? 1 : 5); ++i) {
        CHECK(act(q,world,TOY_START,0).status == TOY_DONE);
        toy_quest_step(q,world,899,true);
        CHECK(q->kitchen.batch[TOY_APARTMENTS].ticks == 1);
        toy_quest_step(q,world,1,true);
        CHECK(act(q,world,TOY_COLLECT,0).count == 1);
        if (!i) refused(q,world,TOY_DOUBLE,0);
        if (i == 1) refused(q,world,order[0],1);
        serve(q,world,single ? first : order[i],single ? 0 : i+1);
    }
    CHECK(!q->kitchen.irritable && q->goal == (single ? 2086 : 2088));
}
