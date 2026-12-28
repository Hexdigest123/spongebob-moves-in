/* HEX-791: the fixed Toy Factory. --pictures DIR or --clip DIR. */
#include "toy_factory_street.h"
#include "core/city_route.h"
#include "render/lighting.h"
#include "render/shadows.h"

#include <rlgl.h>

static Game game;
static Art art;
static Fran fran;
static ElfWorkers crew;
static Viewport view;

enum { FRAMES = 210, STILL = 126 };

static void frame(int zoom, float across, float down)
{
    Vector2 p = block_position(across,down);
    game.camera = (TownCamera){project(p.x,p.y),zoom};
}

static void snap(const char *dir, const char *name)
{
    Image img = street_capture(&game,&art,view);
    CHECK(ExportImage(img,TextFormat("%s/%s.png",dir,name)));
    UnloadImage(img);
}

static float distance(Vector2 a, Vector2 b)
{
    return hypotf(a.x-b.x,a.y-b.y);
}

static Vector2 pixel(Rectangle box, float x, float y)
{
    return (Vector2){box.x+box.width*x/548,box.y+box.height*y/588};
}

static Vector2 screen_pixel(Rectangle box, float x, float y)
{
    Vector2 p = pixel(box,x,y);
    return (Vector2){view.x+view.scale*p.x,view.y+view.scale*p.y};
}

static void check_stencil(void)
{
    Image src = art.masks[TOY_FACTORY];
    CHECK(src.width == 548 && src.height == 588);
    Image mask = light_mask(TOY_FACTORY,src);
    CHECK(mask.data && mask.width == src.width && mask.height == src.height);
    static const Cell lights[] = {
        {113,366},{273,433},{331,392},{422,353},{477,322},
        {358,53},{168,247},{245,205},{324,168},{395,132},{72,399},{147,437},{381,490},{471,447}
    };
    static const Cell paint[] = {
        {312,362},{194,358},{240,134},{325,100},{78,189},{480,335},{473,354},
        {379,502},{471,486},{420,500},{405,484},{438,468},{438,484},{510,447}
    };
    for (size_t i = 0; i < sizeof lights/sizeof *lights; ++i)
        CHECK(GetImageColor(mask,lights[i].x,lights[i].y).a > 85);
    for (size_t i = 0; i < sizeof paint/sizeof *paint; ++i)
        CHECK(!GetImageColor(mask,paint[i].x,paint[i].y).a);
    UnloadImage(mask);
}

static Image picture(void)
{
    return street_capture(&game,&art,view);
}

static Image unlit(void)
{
    Texture2D glass = art.glass[TOY_FACTORY];
    art.glass[TOY_FACTORY] = (Texture2D){0};
    Image dark = picture();
    art.glass[TOY_FACTORY] = glass;
    return dark;
}

// Original grid: a house in front blocks both the pane and the click.
static void check_neighbor(void)
{
    game_init(&game);
    game.sky_ticks = NIGHT;
    game.camera = (TownCamera){project(19,19),ZOOM_MAX};
    Object o = {TOY_FACTORY,18,18};
    Rectangle box = object_box(&game,&art,o,0);
    Vector2 pane = pixel(box,422,353);
    for (int front = 0; front < 2; ++front) {
        game.town = (Town){0};
        Object house = front ? (Object){PINEAPPLE,21,19} : (Object){PINEAPPLE,18,16};
        CHECK(town_place(&game.town,footprints,o,-1));
        CHECK(town_place(&game.town,footprints,house,-1));
        CHECK(pick_object(&game,&art,pane) == front);
        Image scene = picture(), dark = unlit();
        int lit = changed(scene,dark,screen_pixel(box,422,353),14*view.scale,12*view.scale);
        CHECK(front ? !lit : lit > 100*view.scale*view.scale);
        UnloadImage(scene);
        UnloadImage(dark);
    }
}

static void check_zoom(int zoom)
{
    frame(zoom,-512,-92);
    float z = zoom_scale(zoom), scale = z*view.scale;
    Object o = game.town.objects[FACTORY];
    Rectangle box = object_box(&game,&art,o,0);
    Vector2 base = cell_screen(game.camera,o.x+1,o.y+1);
    Vector2 door = building_door(o,0);
    Vector2 sill = cell_screen(game.camera,door.x,door.y);
    CHECK(fabsf(box.width-196*z) < .01f && fabsf(box.height-588*box.width/548) < .01f);
    CHECK(distance(base,pixel(box,274,448)) < .01f && distance(sill,pixel(box,421,516)) < .01f);
    const Cell hits[] = {{358,53},{240,134},{312,362},{379,502},{471,486},{405,484},{438,468},{291,557}};
    const Cell gaps[] = {{188,68},{453,44},{125,152},{530,489},{420,537}};
    for (size_t i = 0; i < sizeof hits/sizeof *hits; ++i) {
        Vector2 p = screen_pixel(box,hits[i].x,hits[i].y);
        CHECK(pick_object(&game,&art,viewport_pointer(view,p)) == FACTORY);
    }
    for (size_t i = 0; i < sizeof gaps/sizeof *gaps; ++i)
        CHECK(pick_object(&game,&art,pixel(box,gaps[i].x,gaps[i].y)) == -1);
    for (int night = 0; night <= 1; ++night) {
        game.sky_ticks = night ? NIGHT : DAYLIGHT_TICKS-90*SIM_HZ;
        Vector2 source;
        float radius;
        float power = light_source(&game,&art,o,FACTORY,0,&source,&radius);
        if (night) CHECK(power > .4f && radius > 175*z && distance(source,sill) < .01f);
        else CHECK(!power);
        Shadows plan;
        plan_shadows(&plan,&game,&art);
        int casts = 0;
        for (int i = 0; i < plan.count; ++i) {
            CastShadow s = plan.casts[i];
            if (s.kind != TOY_FACTORY) continue;
            CHECK(distance(s.foot,base) < .01f && !s.facing && s.length > 65*z && s.opacity > .01f);
            CHECK(fabsf(s.width-.96f*box.width) < .01f && fabsf(s.height-(base.y-box.y)) < .01f);
            ++casts;
        }
        CHECK(casts);
        Image plain = picture(), dark = unlit();
        if (!night) {
            CHECK(same(plain,dark));
            game.selected = FACTORY;
            Image outline = picture();
            game.selected = -1;
            CHECK(changed(plain,outline,screen_pixel(box,348,6),10*scale,8*scale) > 4*scale*scale);
            CHECK(changed(plain,outline,screen_pixel(box,420,519),12*scale,7*scale) > 4*scale*scale);
            CHECK(!changed(plain,outline,screen_pixel(box,110,48),8*scale,8*scale));
            CHECK(!changed(plain,outline,screen_pixel(box,312,362),4*scale,4*scale));
            UnloadImage(outline);
        } else {
            const Cell panes[] = {{113,366},{273,433},{331,392},{422,353},{477,322},{358,53}};
            for (size_t i = 0; i < sizeof panes/sizeof *panes; ++i) {
                Vector2 p = screen_pixel(box,panes[i].x,panes[i].y);
                CHECK(changed(plain,dark,p,8*scale,8*scale) > 10*scale*scale);
            }
            CHECK(!changed(plain,dark,screen_pixel(box,285,300),10*scale,9*scale));
        }
        UnloadImage(plain);
        UnloadImage(dark);
    }
}

static void check_depth(void)
{
    Object o = game.town.objects[FACTORY];
    frame(ZOOM_MAX,-512,-92);
    art.workers = &crew;
    for (int front = 0; front < 2; ++front) {
        game.sky_ticks = DAY;
        // Stand outside the 3x3 foundation so the ground shadow doesn't
        // overlap the building's base in the isolated comparison.
        passer(&art,&crew,ELF_3046,block_position(-512,-48+(front ? 56 : -56)),false,ELF_IDLE,6);
        Image both = picture();
        crew.actor[ELF_3046].visible = false;
        Image building = picture();
        game.town.objects[FACTORY] = (Object){SEED_SHOP,15,12};
        Image empty = picture();
        crew.actor[ELF_3046].visible = true;
        Image elf = picture();
        CHECK(front_matches(both,front ? elf : building,front ? building : elf,empty,300*view.scale));
        game.town.objects[FACTORY] = o;
        UnloadImage(elf);
        UnloadImage(empty);
        UnloadImage(building);
        UnloadImage(both);
    }
    // At night a passing worker must cut the light out of the lit pane.
    // Compare the same glass on its own and through his silhouette.
    game.sky_ticks = NIGHT;
    Rectangle box = object_box(&game,&art,o,0);
    Vector2 pane = screen_pixel(box,422,353);
    passer(&art,&crew,ELF_3046,block_position(-459,-17),false,ELF_IDLE,6);
    int visible[2];
    for (int i = 0; i < 2; ++i) {
        crew.actor[ELF_3046].visible = i;
        Image scene = picture(), dark = unlit();
        visible[i] = changed(scene,dark,pane,16*view.scale,14*view.scale);
        UnloadImage(scene);
        UnloadImage(dark);
    }
    CHECK(visible[0] > 100*view.scale*view.scale && visible[1] < visible[0]/2);
    art.workers = NULL;
}

// Each address gets an independent trip. Story assignments stay untouched.
static Cell approach(int index, Cell start, const char *dir)
{
    Object o = game.town.objects[index];
    CityId id = city_at(game.city,(Cell){o.x,o.y});
    CityRoute route = city_route(game.city,start,id);
    CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count);
    game.neighbors[KRABS] = start;
    walk_reset(&game);
    Walker *w = &game.walkers[KRABS];
    CHECK(!w->remaining && route.count <= sizeof w->route/sizeof *w->route);
    w->duration = SIM_HZ;
    w->rest = 0;
    for (size_t i = route.count; i; --i) w->route[w->remaining++] = route.hops[i-1];
    for (size_t i = 0; i < route.count; ++i) {
        walk_step(&game,SIM_HZ);
        CHECK(!w->teleport && !city_at(game.city,w->cell));
        CHECK(w->cell.x == route.hops[i].x && w->cell.y == route.hops[i].y);
    }
    city_route_free(&route);
    Cell landing = w->cell;
    Vector2 step = w->position, door = building_door(o,0);
    CHECK(distance(step,door) < 1);
    bool factory = index == FACTORY;
    if (factory) {
        CHECK(w->cell.x == o.x+3 && w->cell.y == o.y+1);
        frame(ZOOM_MAX,-480,-60);
    } else frame(ZOOM_MAX,0,-16);
    Rectangle box = object_box(&game,&art,o,0);
    if (dir && factory) snap(dir,"front-step");
    w->phase = ENTER_HOUSE;
    for (int t = 0; t < DOOR_TICKS; ++t) {
        float before = distance(w->position,door);
        walk_doorway(w,door,0);
        CHECK(distance(w->position,door) < before);
        if (factory) {
            Vector2 foot = cell_screen(game.camera,w->position.x,w->position.y);
            CHECK(foot.x > pixel(box,391,0).x && foot.x < pixel(box,460,0).x);
        }
        if (dir && t == 6) snap(dir,factory ? "factory-entry" : "apartments-entry");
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

// Only the two addresses are indexed by City here. Check every hop against
// the additional decorations in the furnished Town as well.
static void check_road(Cell start, Cell end)
{
    CityRoute road = city_route_cell(game.city,start,end);
    CHECK(road.status == CITY_ROUTE_ENTRANCE && road.count);
    for (size_t i = 0; i <= road.count; ++i) {
        Cell c = i ? road.hops[i-1] : start;
        CHECK(city_paved(game.city,c) && town_at(&game.town,footprints,c) < 0);
    }
    city_route_free(&road);
}

static void visitors(float t)
{
    // Two meet on the left. The other pair comes down the street from
    // the apartments while Fran walks out along the factory pavement.
    passer(&art,&crew,ELF_3046,block_position(-615+fminf(t,69),82),false,t < 69 ? ELF_WALK : ELF_IDLE,t+6);
    passer(&art,&crew,ELF_3047,block_position(-349-fminf(t,126),99),true,t < 126 ? ELF_WALK : ELF_CHEER,t-126);
    passer(&art,&crew,ELF_3048,block_position(-84-t*.84f,101),true,ELF_WALK,t+13);
    passer(&art,&crew,ELF_3050,block_position(-208-fminf(t,134)*.9f,65),true,t < 134 ? ELF_WALK : ELF_IDLE,t+4);
    float stop = fminf(t,82);
    fran.position = block_position(-447+stop,-15+stop*.5f);
    fran.left = false;
    fran_pose(&fran,&art,FRAN_NORMAL,t < 82 ? FRAN_WALK : FRAN_CHEER,t-82,1);
}

static void check_clear(int x, int y, int side)
{
    for (int u = 0; u < side; ++u) {
        for (int v = 0; v < side; ++v) {
            Cell c = {BLOCK+x+u,BLOCK+y+v};
            CHECK(city_owned(game.city,c) && !city_obstacle(game.city,c) && !city_paved(game.city,c));
            CHECK(town_at(&game.town,footprints,c) < 0);
        }
    }
}

static void pictures(const char *dir)
{
    static const int zooms[] = {ZOOM_MIN,ZOOM_HOME,ZOOM_MAX-1,ZOOM_MAX};
    static const char *const names[] = {"0625","100","150","200"};
    for (int i = 0; i < 4; ++i) {
        if (zooms[i] == ZOOM_MAX) frame(zooms[i],-382,-47);
        else frame(zooms[i],-272,-32);
        game.sky_ticks = DAYLIGHT_TICKS-90*SIM_HZ;
        snap(dir,TextFormat("day-%s",names[i]));
        game.selected = FACTORY;
        snap(dir,TextFormat("outline-%s",names[i]));
        game.selected = -1;
        game.sky_ticks = DUSK;
        snap(dir,TextFormat("dusk-%s",names[i]));
        game.sky_ticks = NIGHT;
        snap(dir,TextFormat("night-%s",names[i]));
    }
}

static void scene(const char *dir, bool film)
{
    check_clear(6,-10,3);
    check_clear(-5,14,2);
    art.workers = &crew;
    art.fran = &fran;
    for (int t = 0; t < FRAMES; ++t) {
        visitors(t);
        Vector2 feet[ELF_WORKERS+2] = {game.winter.position,fran.position};
        for (int i = 0; i < ELF_WORKERS; ++i) feet[i+2] = crew.actor[i].position;
        for (int i = 0; i < ELF_WORKERS+2; ++i) {
            Cell c = {(int)roundf(feet[i].x),(int)roundf(feet[i].y)};
            CHECK(city_owned(game.city,c) && !city_obstacle(game.city,c));
            if (town_at(&game.town,footprints,c) >= 0)
                fprintf(stderr,"tick %d, visitor %d, occupied %d,%d\n",t,i,c.x-BLOCK,c.y-BLOCK);
            CHECK(town_at(&game.town,footprints,c) < 0);
            for (int j = 0; j < i; ++j) CHECK(distance(feet[i],feet[j]) > 1);
        }
        float pan = ease(t,8,122);
        frame(ZOOM_MAX,-72-310*pan,-27-20*pan);
        game.sky_ticks = DAYLIGHT_TICKS+(int)(SIM_HZ*(-35+70*ease(t,43,196)));
        if (film) snap(dir,TextFormat("%04d",t));
        else if (t == STILL) {
            if (dir) pictures(dir);
            else {
                Image a = street_picture(&game,&art);
                Image b = street_picture(&game,&art);
                CHECK(same(a,b));
                UnloadImage(a);
                UnloadImage(b);
            }
        }
        CHECK(sim_advance(&game.clock,1./SIM_HZ,false) == 1);
        winter_step(&game.winter);
    }
}

int main(int argc, char **argv)
{
    bool film = argc == 3 && !strcmp(argv[1],"--clip");
    bool stills = argc == 3 && !strcmp(argv[1],"--pictures");
    CHECK(argc == 1 || film || stills);
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN|FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Toy Factory");
    if (!IsWindowReady()) return 77;
    view = street_view(VIEW_W);
    CHECK(view.width == VIEW_W);
    CHECK(art_load(&art) && fran_load(&fran,&art) && elf_crew_load(&crew,&art));
    CHECK(footprints[TOY_FACTORY].w == 3 && footprints[TOY_FACTORY].h == 3);
    CHECK(!catalog_flippable(TOY_FACTORY) && !catalog_rotatable(TOY_FACTORY) && !catalog_placeable(TOY_FACTORY));
    CHECK(art.shadow[TOY_FACTORY].id && art.glass[TOY_FACTORY].id && !art.rear[TOY_FACTORY].id);
    check_stencil();
    if (!film && !stills) {
        for (int width = VIEW_W/2; width <= VIEW_W; width *= 2) {
            view = street_view(width);
            CHECK(view.width == width);
            check_neighbor();
            factory_block(&game);
            street_piece(&game,STREET_LIGHT,-11,8,1);
            for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) check_zoom(z);
            check_depth();
            city_free(game.city);
        }
    }
    factory_block(&game);
    Cell apartments = approach(APARTMENTS,(Cell){BLOCK+5,BLOCK},stills ? argv[2] : NULL);
    Cell factory = approach(FACTORY,(Cell){BLOCK-3,BLOCK+7},stills ? argv[2] : NULL);
    factory_street(&game);
    check_road(factory,apartments);
    scene(argc == 3 ? argv[2] : NULL,film);
    rlCheckErrors();
    art.workers = NULL;
    art.fran = NULL;
    elf_workers_free(&crew);
    fran_free(&fran);
    unload_outline();
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return 0;
}
