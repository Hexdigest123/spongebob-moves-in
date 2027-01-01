/* What prizes look like in town and in the menus (HEX-285, HEX-324).
 *
 *   prizes_render_test                      silent checks in a hidden window
 *   prizes_render_test --time WIDTH HEIGHT  a big City with no prizes, 64 and all of them
 *   prizes_render_test --pictures FOLDER    review images
 *
 * No audio device and no save files. Without a display CTest reports the test as skipped. */
#include "editor.h"
#include "core/city_clear.h"
#include "core/city_internal.h"
#include "core/prizes.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/homes.h"
#include "render/scenery.h"

#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// This table takes the place of prize_kinds.c: things the Story doesn't sell.
const int prize_kinds[MAX_KINDS] = {
    [BENCH]=BENCH, [MAILBOX]=MAILBOX, [CORAL]=CORAL, [HOSPITAL]=HOSPITAL, [LIGHTHOUSE]=LIGHTHOUSE, [CLAM]=CLAM
};

enum { MIDDAY = 300*SIM_HZ, NIGHT = 750*SIM_HZ };
static Game game;
static Art art;
static FirstDay *const day = &game.day;

/* ---- a town to stand them in ------------------------------------------------- */

static int free_lot(int kind)
{
    for (int i = 0; i < LOT_COUNT; ++i)
        if (lot_kinds[i] == kind && !day_placed(day,i)) return i;
    return -1;
}

static int win(int kind)
{
    CHECK(prize_win(day,kind));
    return prize_count(day,-1)-1;
}

static void place(int slot, int x, int y, int facing)
{
    Object o = {day->prizes[slot].kind,x,y};
    CHECK(city_check_story(game.city,&game.town,o,-1,facing) == PLACE_OK);
    CHECK(prize_place(day,&game.town,slot,o,facing));
}

// Conch Street and the shops of the Sandbox's first town as a Story. What the
// Story doesn't sell there was won: three mailboxes, three benches, two corals
// on the streets, a hospital and a lighthouse further out.
static void stage(void)
{
    city_free(game.city);
    game_init(&game);
    static Town plan, starter;
    plan = game.town;
    day_init(day);
    CHECK(day_town(day,&starter));
    game.mode = STORY;
    game.sky_ticks = MIDDAY;
    game.walk_seed = 1357;
    game.bubbles = false;
    day->sectors = 0xffff;
    day->kitchen.coins = 5000;
    static Object extra[MAX_OBJECTS];
    int plot = 3, lights = 0, extras = 0;
    for (int i = 0; i < plan.count; ++i) {
        Object o = plan.objects[i];
        Cell at = {o.x,o.y};
        int lot = free_lot(o.kind);
        if (o.kind == KRUSTY_KRAB) day->opening[0] = at;
        else if (o.kind == CONE_HOME) day->opening[1] = at;
        else if (o.kind == SEED_SHOP) day->opening[2] = at;
        else if (o.kind == GARDEN) { if (plot < DAY_OPENING) day->opening[plot++] = at; }
        else if (light_type(o.kind) >= 0) day->lights[lights++] = o;
        else if (lot >= 0) day->lots[lot] = at;
        else extra[extras++] = o;
    }
    for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i)
        if (plan.paths[i/TOWN_SIZE][i%TOWN_SIZE] != starter.paths[i/TOWN_SIZE][i%TOWN_SIZE])
            day->paving[i/8] ^= (unsigned char)(1u << i%8);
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
    for (int i = 0; i < extras; ++i) place(win(extra[i].kind),extra[i].x,extra[i].y,0);
    CHECK(extras == 10);
    story_neighbors(&game);
}

static void visitor(int who, float x, float y)
{
    game.neighbors[who] = game.walkers[who].cell = (Cell){(int)x,(int)y};
    game.walkers[who].position = (Vector2){x,y};
}

/* ---- drawing -------------------------------------------------------------------- */

static void look(float x, float y, int zoom) { game.camera = (TownCamera){project(x,y),zoom}; }

static void draw_world(void)
{
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
}

static Image taken(void)
{
    rlDrawRenderBatchActive();
    Image image = LoadImageFromScreen();
    CHECK(image.width == GetRenderWidth() && image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    EndDrawing();
    return image;
}

static Image shot(bool panels)
{
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    draw_world();
    if (panels) menus(&game,&art,true);
    return taken();
}

/* ---- checks ----------------------------------------------------------------------- */

static int changed(Image p, Image q)
{
    int n = 0;
    for (int i = 0; i < VIEW_W*VIEW_H; ++i) n += memcmp((Color *)p.data+i,(Color *)q.data+i,sizeof(Color)) != 0;
    return n;
}

// Any kind that can be won is drawn in full, even one that otherwise only
// grows wild. Those are paler, and no outline follows the pointer around them.
static void in_full(int kind)
{
    stage();
    const Cell c = {12,33}; // Nothing stands in front of it.
    int slot = win(kind);
    look(c.x,c.y,ZOOM_HOME);
    day_clear(day,c,0);
    Image empty = shot(false);
    place(slot,c.x,c.y,0);
    int index = prize_index(day,&game.town,slot);
    Image prize = shot(false);
    game.hovered = index;
    Image hovered = shot(false);
    CHECK(changed(empty,prize) > 150 && changed(prize,hovered) > 60);

    // At midday every pixel has the color of the picture itself.
    Rectangle box = object_box(&game,&art,game.town.objects[index],0);
    BeginDrawing();
    ClearBackground(BLACK);
    Texture2D tex = art.objects[kind];
    DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},box,(Vector2){0},0,WHITE);
    Image sprite = taken();
    double apart = 0;
    int solid = 0;
    for (int y = (int)box.y+2; y < box.y+box.height-2; ++y)
        for (int x = (int)box.x+2; x < box.x+box.width-2; ++x) {
            bool inside = true;
            for (int i = 0; i < 9; ++i) {
                Vector2 uv = {(x+i%3-.5f-box.x)/box.width,(y+i/3-.5f-box.y)/box.height};
                Image mask = art.masks[kind];
                int u = (int)(uv.x*mask.width), v = (int)(uv.y*mask.height);
                inside &= u >= 0 && v >= 0 && u < mask.width && v < mask.height && GetImageColor(mask,u,v).a > 250;
            }
            if (!inside) continue;
            Color a = ((Color *)prize.data)[y*VIEW_W+x], b = ((Color *)sprite.data)[y*VIEW_W+x];
            apart += abs(a.r-b.r)+abs(a.g-b.g)+abs(a.b-b.b);
            ++solid;
        }
    CHECK(solid > 200 && apart/(3*solid) < 2);
    UnloadImage(empty);
    UnloadImage(prize);
    UnloadImage(hovered);
    UnloadImage(sprite);
}

/* ---- pictures and timings -------------------------------------------------------------- */

static void keep(Image image, const char *folder, const char *name)
{
    CHECK(ExportImage(image,TextFormat("%s/%s.png",folder,name)));
    UnloadImage(image);
}

static void street(void)
{
    stage();
    visitor(SPONGEBOB,16.5f,21);
    visitor(PATRICK,10,20);
    visitor(SQUIDWARD,14,20);
}

// A section of the boardwalk with prizes on it, and a lighthouse and two
// benches where the sand ends.
static void shore(void)
{
    stage();
    CityQuote q;
    day->kitchen.coins = 1000000;
    CHECK(city_quote(game.city,(Cell){BOARDWALK_COLUMN,1},&q) && city_purchase(game.city,q));
    const int c = boardwalk_state(&game).left;
    for (int i = 0; i < 90; ++i) {
        Cell at = {c-1+i%10,9+i/10};
        if (city_obstacle(game.city,at)) CHECK(city_clear(game.city,at,0));
    }
    day->outer_cleared = true;
    CHECK(city_sync_story(game.city,&game.town));
    static const struct { int kind, x, y, facing; } set[] = {
        {LIGHTHOUSE,-1,11,0}, {BENCH,-1,14,0}, {BENCH,0,14,1}, {MAILBOX,2,12,0},
        {CORAL,3,15,0}, {BENCH,5,13,0}, {HOSPITAL,5,9,1}, {CLAM,4,11,0}
    };
    for (int i = 0; i < 8; ++i) place(win(set[i].kind),c+set[i].x,set[i].y,set[i].facing);
    CHECK(city_sync_story(game.city,&game.town));
    look(c+2,13,ZOOM_HOME);
}

static void pictures(const char *folder)
{
    // The three mailboxes, the bench across the street, the one by the garden,
    // the one at the shops and both corals.
    street();
    look(19,20.5f,ZOOM_HOME);
    keep(shot(false),folder,"1-street-day");
    game.sky_ticks = NIGHT;
    keep(shot(false),folder,"2-street-night");
    look(15,19.5f,ZOOM_MAX);
    keep(shot(false),folder,"3-street-night-200");
    game.sky_ticks = MIDDAY;
    keep(shot(false),folder,"4-street-day-200");
    look(18,19,ZOOM_MIN);
    keep(shot(false),folder,"5-street-day-62");

    // The shelf with more than one page: two Story decorations and six kinds of prizes.
    look(19,20.5f,ZOOM_HOME);
    const int won[] = {BENCH,CLAM,MAILBOX,CORAL,HOSPITAL,LIGHTHOUSE,BENCH,BENCH,MAILBOX};
    for (int i = 0; i < 9; ++i) win(won[i]);
    CHECK(day_store_decor(day,&game.town,HAMMOCK_LOT) && day_store_decor(day,&game.town,STAND_LOT));
    CHECK(city_sync_story(game.city,&game.town));
    game.panel = BUILD_PANEL;
    game.build_page = STORAGE_PAGE;
    keep(shot(true),folder,"6-storage");
    game.storage_page = 1;
    keep(shot(true),folder,"7-storage-page-2");
    game.panel = NO_PANEL;

    // Placing the clam, then its own panel.
    int clam = prizes_placed(day)+1;
    CHECK(day->prizes[clam].kind == CLAM);
    game.panel = BUILD_PANEL;
    editor_action(&game,(Action){ACT_RESTORE_DECOR,PRIZE_OFFER+clam});
    CHECK(game.tool == PLACE);
    game.preview.x = 18;
    game.preview.y = 22;
    game.pinned = game.over_world = true;
    game.pointer = cell_screen(game.camera,18,22);
    keep(shot(true),folder,"8-placing");
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.tool == BROWSE);
    game.message_time = 0;
    story_click(&game,prize_index(day,&game.town,clam));
    CHECK(game.panel == DECOR_PANEL);
    keep(shot(true),folder,"9-panel-clam");
    game.panel = NO_PANEL;
    story_click(&game,prize_index(day,&game.town,3));
    CHECK(game.panel == DECOR_PANEL);
    keep(shot(true),folder,"10-panel-bench");
    game.panel = NO_PANEL;

    shore();
    keep(shot(false),folder,"11-boardwalk-day");
    game.sky_ticks = NIGHT;
    keep(shot(false),folder,"12-boardwalk-night");
}

static int compare_times(const void *p, const void *q)
{
    double x = *(const double *)p, y = *(const double *)q;
    return (x > y)-(x < y);
}

static void own(int x, int y)
{
    CHECK(city_extend(game.city,(Cell){x,y}));
    ++day->outer_parcels;
    day->signed_layout = game.city->expanded_save = true;
}

// Eight rings of parcels full of houses around the first town.
static void big_city(void)
{
    enum { RINGS = 8 };
    stage();
    City *city = game.city;
    for (int r = 1; r <= RINGS; ++r) {
        const int lo = -r, hi = MAP_SIDE-1+r;
        for (int k = lo+1; k < hi; ++k) { own(lo,k); own(hi,k); own(k,lo); own(k,hi); }
        own(lo,lo); own(hi,lo); own(lo,hi); own(hi,hi);
    }
    const Footprint size = footprints[CIVILIAN_HOME];
    for (int y = -RINGS*DAY_EDGE; y < TOWN_SIZE+RINGS*DAY_EDGE; y += 3)
        for (int x = -RINGS*DAY_EDGE; x < TOWN_SIZE+RINGS*DAY_EDGE; x += 3) {
            Cell at = {x+1,y+1};
            if (city_dynamic_site(city,&game.town,at,size,0,false) != PLACE_OK || (x/3+y/3)%4 == 0) continue;
            size_t n = city->home_count;
            CityHome h = {.id=city->next_id,.fish=city->next_id+1,.at=at,.rent=HOUSE_RENT,
                          .appearance=27+31*(uint32_t)n,.random=1,.name=(int)(n%64),.favorite=BURGER,
                          .look=(uint8_t)(n%CIVILIAN_LOOKS),.phase=HOUSE_INSIDE,.cell=at,.next=at};
            CHECK(city->homes = realloc(city->homes,(n+1)*sizeof h));
            city->homes[n] = h;
            city->home_count = city->home_capacity = n+1;
            city->next_id = h.fish+1;
            city_house_occupy(city,h.at,h.id);
        }
    CHECK(city->home_count > 1000 && art_sync_civilians(&art,city,false));
}

// The same City with no prizes, 64 and the full list, all in view around the middle of town.
enum { CROWDS = 3 };
static const int crowds[CROWDS] = {0,64,PRIZE_LIMIT};
static Town towns[CROWDS];
static Prize lists[CROWDS][PRIZE_LIMIT];

static void fill_towns(void)
{
    big_city();
    while (prizes_placed(day)) CHECK(prize_store(day,&game.town,prizes_placed(day)-1));
    memset(day->prizes,0,sizeof day->prizes);
    int next = 0;
    for (int n = 0; n < CROWDS; ++n) {
        // Loosely for the first 64, then as densely as the streets and houses allow.
        for (int i = 0; next < crowds[n]; ++i) {
            const int x = 7+i%26, y = (n == 1 ? 9 : 3)+i/26;
            const int kind = next%3 == 0 ? BENCH : next%3 == 1 ? MAILBOX : CORAL;
            CHECK(y < TOWN_SIZE);
            if ((n == 1 && (x+2*y)%5) ||
                city_check_story(game.city,&game.town,(Object){kind,x,y},-1,0) != PLACE_OK) continue;
            place(win(kind),x,y,next%2);
            ++next;
        }
        CHECK(city_sync_story(game.city,&game.town));
        towns[n] = game.town;
        memcpy(lists[n],day->prizes,sizeof lists[n]);
        CHECK(towns[n].count == towns[0].count+crowds[n]);
    }
    printf("%zu homes, %d Story objects and up to %d prizes\n",city_home_count(game.city),towns[0].count,PRIZE_LIMIT);
}

static void crowd(int n)
{
    game.town = towns[n];
    memcpy(day->prizes,lists[n],sizeof lists[n]);
    CHECK(city_sync_story(game.city,&game.town));
}

static void report(const char *what, double *ms[CROWDS], int count)
{
    for (int n = 0; n < CROWDS; ++n) qsort(ms[n],(size_t)count,sizeof *ms[n],compare_times);
    printf("%-24s",what);
    for (int n = 0; n < CROWDS; ++n)
        printf("  %3d: %6.3f ms (95%% below %6.3f)",crowds[n],ms[n][count/2],ms[n][count*95/100]);
    printf("  extra %+.3f and %+.3f\n",ms[1][count/2]-ms[0][count/2],ms[2][count/2]-ms[0][count/2]);
}

// Reading one pixel back waits for the GPU, so this is the cost of the whole frame.
static void timings(int width, int height)
{
    enum { WARM = 20, FRAMES = 600, EDITS = 60 }; // Of each, taken in turns.
    static double samples[CROWDS][FRAMES];
    double *ms[CROWDS] = {samples[0],samples[1],samples[2]};
    static const struct { const char *name; int zoom, ticks; } views[] = {
        {"62.5%, day",ZOOM_MIN,MIDDAY}, {"62.5%, night",ZOOM_MIN,NIGHT},
        {"100%, day",ZOOM_HOME,MIDDAY}, {"100%, night",ZOOM_HOME,NIGHT}
    };
    fill_towns();
    const Viewport view = viewport_fit(width,height);
    for (int v = 0; v < 4; ++v) {
        look(20,20.5f,views[v].zoom);
        game.sky_ticks = views[v].ticks;
        for (int i = 0; i < CROWDS*(WARM+FRAMES); ++i) {
            crowd(i%CROWDS);
            ++game.clock.ticks;
            pose_actors(&game,&art);
            double from = GetTime();
            BeginDrawing();
            ClearBackground(BLACK);
            BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
            draw_world();
            EndMode2D();
            rlDrawRenderBatchActive();
            free(rlReadScreenPixels(1,1));
            if (i >= CROWDS*WARM) ms[i%CROWDS][i/CROWDS-WARM] = 1000*(GetTime()-from);
            EndDrawing();
        }
        report(TextFormat("%dx%d  %s",width,height,views[v].name),ms,FRAMES);
    }
    // Every cell of a road stroke and every confirmed spot asks for this.
    for (int i = 0; i < CROWDS*EDITS; ++i) {
        crowd(i%CROWDS);
        double from = GetTime();
        CHECK(story_layout_changed(&game,BENCH));
        ms[i%CROWDS][i/CROWDS] = 1000*(GetTime()-from);
    }
    report("one change of the layout",ms,EDITS);
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    const char *mode = argc > 1 ? argv[1] : "";
    const bool time = argc == 4 && !strcmp(mode,"--time"), review = argc == 3 && !strcmp(mode,"--pictures");
    CHECK(argc == 1 || time || review);
    const int width = time ? atoi(argv[2]) : VIEW_W, height = time ? atoi(argv[3]) : VIEW_H;
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Prizes");
    if (!IsWindowReady()) {
        fprintf(stderr,"No display: skipped the checks that look at pictures\n");
        return 77;
    }
    // raylib caps a new window at the monitor's size, but not a later change. The
    // window system may answer several frames later.
    for (int i = 0, steady = 0; time && i < 200 && steady < 5; ++i) {
        bool fits = GetRenderWidth() == width && GetRenderHeight() == height;
        steady = fits ? steady+1 : 0;
        if (!fits) SetWindowSize(width,height);
        BeginDrawing();
        EndDrawing();
        WaitTime(.01);
    }
    CHECK(GetRenderWidth() == width && GetRenderHeight() == height && art_load(&art));
    viewport_fit(VIEW_W,VIEW_H);
    if (review) pictures(argv[2]);
    else if (time) timings(width,height);
    else {
        in_full(BENCH);
        in_full(MAILBOX);
        in_full(CLAM);
    }
    art_sync_civilians(&art,NULL,false);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
