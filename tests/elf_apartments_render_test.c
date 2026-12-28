/* HEX-791: the first building on the factory street. --pictures DIR or --clip DIR. */
#include "toy_street.h"
#include "core/city_route.h"
#include "render/lighting.h"
#include "render/shadows.h"

#include <rlgl.h>

static Game game;
static Art art;
static Fran fran;
static ElfWorkers crew;

static void snap(const char *dir, const char *name)
{
    Image img = street_picture(&game,&art);
    CHECK(ExportImage(img,TextFormat("%s/%s.png",dir,name)));
    UnloadImage(img);
}

static void check_clear(int x, int y, int size)
{
    for (int u = 0; u < size; ++u) {
        for (int v = 0; v < size; ++v) {
            Cell c = {BLOCK+x+u,BLOCK+y+v};
            CHECK(city_owned(game.city,c) && !city_obstacle(game.city,c) && !city_paved(game.city,c));
            CHECK(town_at(&game.town,footprints,c) < 0);
        }
    }
}

static void pictures(const char *dir)
{
    game.sky_ticks = DUSK;
    snap(dir,"homecoming");
    static const int zooms[] = {ZOOM_MAX,ZOOM_HOME,ZOOM_MIN};
    static const char *const names[] = {"200","100","0625"};
    for (int i = 0; i < 3; ++i) {
        game.camera.zoom = zooms[i];
        for (int f = 0; f < 4; ++f) {
            game.town.flipped[APARTMENTS] = f;
            game.sky_ticks = DAYLIGHT_TICKS-90*SIM_HZ;
            snap(dir,TextFormat("day-%s-%d",names[i],f));
            if (zooms[i] == ZOOM_MAX) {
                game.selected = APARTMENTS;
                snap(dir,TextFormat("outline-%d",f));
                game.selected = -1;
            }
            game.sky_ticks = NIGHT;
            snap(dir,TextFormat("night-%s-%d",names[i],f));
        }
    }
}

static Vector2 pixel(Rectangle box, int face, float x, float y)
{
    return (Vector2){box.x+box.width*((face&1) ? 291-x : x)/291,box.y+box.height*y/504};
}

static float distance(Vector2 a, Vector2 b)
{
    return hypotf(a.x-b.x,a.y-b.y);
}

// On the original grid, a neighboring house should hide both the click target
// and its light only when it stands in front of the apartment window.
static void check_neighbor(void)
{
    game_init(&game);
    game.sky_ticks = NIGHT;
    game.camera = (TownCamera){project(18.5f,18.5f),ZOOM_MAX};
    Object a = {ELF_APARTMENTS,18,18};
    for (int face = 0; face < 4; ++face) {
        Rectangle box = object_box(&game,&art,a,face);
        Vector2 pane = pixel(box,face,230,379);
        for (int front = 0; front < 2; ++front) {
            int x = front ? 20 : 17, y = front ? 19 : 16;
            Object neighbor = face & 1 ? (Object){PINEAPPLE,y,x} : (Object){PINEAPPLE,x,y};
            game.town = (Town){0};
            CHECK(town_place_facing(&game.town,footprints,a,-1,face));
            CHECK(town_place(&game.town,footprints,neighbor,-1));
            CHECK(pick_object(&game,&art,pane) == front);
            Texture2D *glass = face & 2 ? &art.rear_glass[a.kind] : &art.glass[a.kind];
            Texture2D lit = *glass;
            Image scene = street_picture(&game,&art);
            *glass = (Texture2D){0};
            Image dark = street_picture(&game,&art);
            *glass = lit;
            int n = changed(scene,dark,pane,14,18);
            CHECK(front ? !n : n > 100);
            UnloadImage(scene);
            UnloadImage(dark);
        }
    }
}

static void street_scene(const char *dir, bool film)
{
    toy_street(&game);
    check_clear(-10,6,3);
    check_clear(6,-10,3);
    check_clear(-5,14,2);
    art.workers = &crew;
    art.fran = &fran;
    for (int t = 0; t < 150; ++t) {
        toy_visitors(&art,&fran,&crew,t);
        Vector2 feet[ELF_WORKERS+2] = {game.winter.position,fran.position};
        for (int i = 0; i < ELF_WORKERS; ++i) {
            CHECK(crew.actor[i].visible);
            feet[i+2] = crew.actor[i].position;
        }
        for (int i = 0; i < ELF_WORKERS+2; ++i) {
            Cell c = {(int)roundf(feet[i].x),(int)roundf(feet[i].y)};
            CHECK(c.x < 0 && c.y < 0 && city_owned(game.city,c) && !city_obstacle(game.city,c));
            CHECK(town_at(&game.town,footprints,c) < 0);
            for (int j = 0; j < i; ++j) CHECK(distance(feet[i],feet[j]) > 1);
        }
        if (film) {
            game.sky_ticks = DAYLIGHT_TICKS+(int)(SIM_HZ*(-35+70*ease(t,10,140)));
            snap(dir,TextFormat("%04d",t));
        } else if (t == 84) {
            if (dir) {
                pictures(dir);
                break;
            }
            game.sky_ticks = NIGHT;
            Image still = street_picture(&game,&art);
            Image paused = street_picture(&game,&art);
            CHECK(same(still,paused));
            UnloadImage(still);
            UnloadImage(paused);
        }
        CHECK(sim_advance(&game.clock,1./SIM_HZ,false) == 1);
        winter_step(&game.winter);
    }
}

static void check_door(int face, const char *dir)
{
    // The test borrows a real walker for the route, without assigning a new resident.
    static const Cell from[] = {{5,0},{0,5},{-4,1},{1,-4}};
    Object a = game.town.objects[APARTMENTS];
    game.town.flipped[APARTMENTS] = face;
    CHECK(city_sync_story(game.city,&game.town));
    CityId id = city_at(game.city,(Cell){a.x,a.y});
    Cell start = {a.x+from[face].x,a.y+from[face].y};
    CityRoute route = city_route(game.city,start,id);
    CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count && route.count < 10);
    game.neighbors[KRABS] = start;
    walk_reset(&game);
    Walker *w = &game.walkers[KRABS];
    w->duration = SIM_HZ;
    w->rest = 0;
    for (size_t i = route.count; i; --i) w->route[w->remaining++] = route.hops[i-1];
    for (size_t i = 0; i < route.count; ++i) {
        walk_step(&game,SIM_HZ);
        CHECK(!w->teleport && !city_at(game.city,w->cell));
        CHECK(w->cell.x == route.hops[i].x && w->cell.y == route.hops[i].y);
    }
    city_route_free(&route);
    Vector2 step = w->position, door = building_door(a,face);
    CHECK(distance(step,door) < 1);
    w->phase = ENTER_HOUSE;
    for (int t = 0; t < DOOR_TICKS; ++t) {
        float before = distance(w->position,door);
        walk_doorway(w,door,face);
        CHECK(distance(w->position,door) < before);
        if (dir && t == 5) snap(dir,TextFormat("threshold-%d",face));
    }
    CHECK(distance(w->position,door) < .001f);
    w->phase = EXIT_HOUSE;
    w->doorway = 0;
    for (int t = 0; t < DOOR_TICKS; ++t) walk_doorway(w,door,face);
    CHECK(distance(w->position,step) < .001f);
    game.neighbors[KRABS] = (Cell){20,20};
    walk_reset(&game);
    game.gary.visible = false;
}

static void check_frame(int face, int zoom)
{
    Object a = game.town.objects[APARTMENTS];
    game.camera.zoom = zoom;
    game.town.flipped[APARTMENTS] = face;
    float z = zoom_scale(zoom);
    Rectangle box = object_box(&game,&art,a,face);
    Vector2 base = cell_screen(game.camera,a.x+.5f,a.y+.5f);
    CHECK(distance(base,pixel(box,face,145.5f,441)) < .01f);
    Vector2 sill = building_door(a,face);
    Vector2 feet = cell_screen(game.camera,sill.x,sill.y);
    Vector2 target = pixel(box,face,238,478);
    if (face & 2) target = (Vector2){2*base.x-target.x,2*base.y-target.y};
    CHECK(distance(feet,target) < .01f);
    const Image *mask = object_mask(&game,&art,a,face);
    CHECK(mask->width == 291 && mask->height == 504);
    CHECK(pick_object(&game,&art,pixel(box,face,79,34)) == APARTMENTS);
    CHECK(pick_object(&game,&art,pixel(box,face,206,155)) == APARTMENTS);
    CHECK(pick_object(&game,&art,pixel(box,face,227,444)) == APARTMENTS);
    CHECK(pick_object(&game,&art,pixel(box,face,162,200)) < 0);
    CHECK(pick_object(&game,&art,pixel(box,face,258,58)) < 0);
    CHECK(pick_object(&game,&art,pixel(box,face,218,480)) == (face < 2 ? APARTMENTS : -1));
    for (int night = 0; night < 2; ++night) {
        game.sky_ticks = night ? NIGHT : DAY;
        Vector2 light;
        float radius;
        float power = light_source(&game,&art,a,APARTMENTS,face,&light,&radius);
        CHECK(night ? power > .4f && radius > 130*z : power == 0);
        if (night && face < 2) CHECK(distance(light,feet) < .1f);
        Shadows shadows;
        plan_shadows(&shadows,&game,&art);
        int casts = 0;
        for (int i = 0; i < shadows.count; ++i) {
            CastShadow s = shadows.casts[i];
            if (s.kind != ELF_APARTMENTS) continue;
            CHECK(distance(s.foot,base) < .01f && s.facing == face && s.length > 40*z);
            ++casts;
        }
        CHECK(casts > 0);
        Texture2D *glass = face & 2 ? &art.rear_glass[ELF_APARTMENTS] : &art.glass[ELF_APARTMENTS];
        Texture2D lit = *glass;
        CHECK(lit.id);
        Image scene = street_picture(&game,&art);
        *glass = (Texture2D){0};
        Image dark = street_picture(&game,&art);
        *glass = lit;
        if (!night) {
            CHECK(same(scene,dark));
            game.selected = APARTMENTS;
            Image outlined = street_picture(&game,&art);
            game.selected = -1;
            CHECK(changed(scene,outlined,pixel(box,face,79,10),10*z,7*z) > 5*z*z);
            CHECK(changed(scene,outlined,pixel(box,face,258,58),6*z,6*z) == 0);
            CHECK(changed(scene,outlined,pixel(box,face,40,385),4*z,4*z) == 0);
            UnloadImage(outlined);
        } else {
            static const Cell centers[] = {{41,256},{40,385},{230,379},{217,440},{79,34},{209,156}};
            for (int i = 0; i < 6; ++i) {
                Vector2 c = pixel(box,face,centers[i].x,centers[i].y);
                int n = changed(scene,dark,c,7*z,9*z);
                CHECK(i == 3 && face < 2 ? !n : n > 6*z*z);
            }
        }
        UnloadImage(scene);
        UnloadImage(dark);
    }
}

static void check_depth(int face)
{
    game.camera.zoom = ZOOM_MAX;
    game.sky_ticks = DAY;
    art.workers = &crew;
    Object a = game.town.objects[APARTMENTS];
    game.town.flipped[APARTMENTS] = face;
    for (int front = 0; front < 2; ++front) {
        passer(&art,&crew,ELF_3047,block_position(face & 1 ? -19 : 19,front ? 28 : -28),false,ELF_IDLE,6);
        Image both = street_picture(&game,&art);
        crew.actor[ELF_3047].visible = false;
        Image building = street_picture(&game,&art);
        game.town.objects[APARTMENTS] = (Object){CONE_HOME,14,10};
        Image empty = street_picture(&game,&art);
        crew.actor[ELF_3047].visible = true;
        Image elf = street_picture(&game,&art);
        CHECK(front_matches(both,front ? elf : building,front ? building : elf,empty,500));
        UnloadImage(elf);
        UnloadImage(empty);
        UnloadImage(building);
        UnloadImage(both);
        game.town.objects[APARTMENTS] = a;
    }
    art.workers = NULL;
}

int main(int argc, char **argv)
{
    bool film = argc == 3 && !strcmp(argv[1],"--clip");
    bool stills = argc == 3 && !strcmp(argv[1],"--pictures");
    CHECK(argc == 1 || film || stills);
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN|FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Elf Apartments");
    if (!IsWindowReady()) return 77;
    CHECK(street_view(VIEW_W).width == VIEW_W);
    CHECK(art_load(&art) && fran_load(&fran,&art) && elf_crew_load(&crew,&art));
    if (!film && !stills) check_neighbor();
    toy_block(&game);
    CHECK(footprints[ELF_APARTMENTS].w == 2 && footprints[ELF_APARTMENTS].h == 2);
    CHECK(catalog_rotatable(ELF_APARTMENTS) && !catalog_placeable(ELF_APARTMENTS));
    CHECK(art.shadow[ELF_APARTMENTS].id && art.rear_shadow[ELF_APARTMENTS].id);
    for (int f = 0; f < 4; ++f) check_door(f,stills ? argv[2] : NULL);
    game.town.flipped[APARTMENTS] = 0;
    CHECK(city_sync_story(game.city,&game.town));
    if (!film && !stills) {
        street_piece(&game,STREET_LIGHT,-2,0,1);
        for (int f = 0; f < 4; ++f) {
            for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) check_frame(f,z);
            check_depth(f);
        }
        --game.town.count;
    }
    game.town.flipped[APARTMENTS] = 0;
    street_scene(argc == 3 ? argv[2] : NULL,film);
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
