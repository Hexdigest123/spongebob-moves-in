/* HEX-791: fixed Milk & Cookie Café. --pictures DIR or --clip DIR. */
#include "toy_cafe_street.h"
#include "render/lighting.h"
#include "render/shadows.h"

#include <rlgl.h>

static Game game;
static Art art;
static Fran fran;
static ElfWorkers crew;
static Viewport view;

enum { FRAMES = 240, STILL = 197 };

static void frame(int zoom, float across, float down)
{
    Vector2 p = block_position(across,down);
    game.camera = (TownCamera){project(p.x,p.y),zoom};
}

static Image picture(void)
{
    return street_capture(&game,&art,view);
}

static void snap(const char *dir, const char *name)
{
    Image img = picture();
    CHECK(ExportImage(img,TextFormat("%s/%s.png",dir,name)));
    UnloadImage(img);
}

static float distance(Vector2 a, Vector2 b)
{
    return hypotf(a.x-b.x,a.y-b.y);
}

static Vector2 pixel(Rectangle box, float x, float y)
{
    return (Vector2){box.x+box.width*x/536,box.y+box.height*y/468};
}

static Cell visit(int index, Cell start, const char *dir)
{
    Object o = game.town.objects[index];
    Walker *w = street_arrival(&game,index,start);
    Cell landing = w->cell;
    Vector2 step = w->position, door = building_door(o,0);
    CHECK(city_paved(game.city,landing) && distance(step,door) < 1);
    Rectangle box = object_box(&game,&art,o,0);
    if (index == CAFE) {
        CHECK(landing.x == o.x+2 && landing.y == o.y+3);
        if (dir) snap(dir,"cafe-step");
    }
    // The fixture starts the production entry and exit without assigning a home.
    w->phase = ENTER_HOUSE;
    for (int t = 0; t < DOOR_TICKS; ++t) {
        float before = distance(w->position,door);
        walk_doorway(w,door,0);
        CHECK(distance(w->position,door) < before);
        if (index == CAFE) {
            Vector2 foot = cell_screen(game.camera,w->position.x,w->position.y);
            CHECK(foot.x > pixel(box,150,0).x && foot.x < pixel(box,243,0).x);
            if (dir && t == 6) snap(dir,"cafe-entry");
        }
    }
    CHECK(distance(w->position,door) < .001f);
    w->phase = EXIT_HOUSE;
    w->doorway = 0;
    for (int t = 0; t < DOOR_TICKS; ++t) walk_doorway(w,door,0);
    CHECK(distance(w->position,step) < .001f);
    game.neighbors[KRABS] = (Cell){20,20};
    walk_reset(&game);
    game.gary.visible = false;
    return landing;
}

static void visitors(float t)
{
    passer(&art,&crew,ELF_3046,block_position(-470+t,89),false,ELF_WALK,t+6);
    passer(&art,&crew,ELF_3047,block_position(-207+fminf(t,95),96),false,t < 95 ? ELF_WALK : ELF_IDLE,t+9);
    passer(&art,&crew,ELF_3048,block_position(6+t*.9f,106),false,ELF_WALK,t+13);
    passer(&art,&crew,ELF_3050,block_position(586-fminf(t,120),103),true,t < 120 ? ELF_WALK : ELF_IDLE,t+4);
    fran.position = block_position(183+fminf(t,208),89);
    fran.left = false;
    fran_pose(&fran,&art,FRAN_NORMAL,t < 208 ? FRAN_WALK : FRAN_CHEER,t-208,1);
}

static void pictures(const char *dir)
{
    static const int zooms[] = {ZOOM_MIN,ZOOM_HOME,ZOOM_MAX-1,ZOOM_MAX};
    static const char *const names[] = {"0625","100","150","200"};
    for (int i = 0; i < 4; ++i) {
        frame(zooms[i],i == 3 ? 430 : i == 2 ? 300 : 0,-24);
        game.sky_ticks = DAYLIGHT_TICKS-90*SIM_HZ;
        snap(dir,TextFormat("day-%s",names[i]));
        game.selected = CAFE;
        snap(dir,TextFormat("outline-%s",names[i]));
        game.selected = -1;
        game.sky_ticks = DUSK;
        snap(dir,TextFormat("dusk-%s",names[i]));
        game.sky_ticks = NIGHT;
        snap(dir,TextFormat("night-%s",names[i]));
    }
    frame(ZOOM_HOME,360,-24);
    game.sky_ticks = DUSK;
    snap(dir,"cafe-dusk-100");
}

static void scene(const char *dir, bool film)
{
    cafe_block(&game);
    Cell factory = visit(FACTORY,(Cell){BLOCK-3,BLOCK+7},NULL);
    Cell apartments = visit(APARTMENTS,(Cell){BLOCK+5,BLOCK},NULL);
    cafe_street(&game);
    check_clear(&game,-5,14,2);
    frame(ZOOM_MAX,465,-42);
    game.sky_ticks = DUSK;
    Cell cafe = visit(CAFE,(Cell){BLOCK+8,BLOCK-4},film ? NULL : dir);
    check_road(&game,factory,apartments);
    check_road(&game,apartments,cafe);
    check_road(&game,factory,cafe);
    art.workers = &crew;
    art.fran = &fran;
    for (int t = 0; t < FRAMES; ++t) {
        visitors(t);
        check_visitors(&game,&fran,&crew,t);
        frame(ZOOM_MAX-1,-230+530*ease(t,12,166),-24);
        game.sky_ticks = DAYLIGHT_TICKS+(int)(SIM_HZ*(-35+70*ease(t,88,232)));
        if (film) snap(dir,TextFormat("%04d",t));
        else if (t == STILL) {
            if (dir) pictures(dir);
            else {
                Image a = picture(), b = picture();
                CHECK(same(a,b));
                UnloadImage(a);
                UnloadImage(b);
            }
        }
        CHECK(sim_advance(&game.clock,1./SIM_HZ,false) == 1);
        winter_step(&game.winter);
    }
    art.workers = NULL;
    art.fran = NULL;
    city_free(game.city);
}

int main(int argc, char **argv)
{
    bool film = argc == 3 && !strcmp(argv[1],"--clip");
    bool stills = argc == 3 && !strcmp(argv[1],"--pictures");
    CHECK(argc == 1 || film || stills);
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN|FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Milk & Cookie Café");
    if (!IsWindowReady()) return 77;
    view = street_view(VIEW_W);
    CHECK(view.width == VIEW_W);
    CHECK(art_load(&art) && fran_load(&fran,&art) && elf_crew_load(&crew,&art));
    CHECK(footprints[MILK_COOKIE_CAFE].w == 3 && footprints[MILK_COOKIE_CAFE].h == 3);
    CHECK(!catalog_flippable(MILK_COOKIE_CAFE) && !catalog_rotatable(MILK_COOKIE_CAFE));
    CHECK(!catalog_placeable(MILK_COOKIE_CAFE) && !art.rear[MILK_COOKIE_CAFE].id);
    CHECK(art.glass[MILK_COOKIE_CAFE].id && art.shadow[MILK_COOKIE_CAFE].id);
    scene(argc == 3 ? argv[2] : NULL,film);
    rlCheckErrors();
    elf_workers_free(&crew);
    fran_free(&fran);
    unload_outline();
    art_unload(&art);
    CloseWindow();
    return 0;
}
