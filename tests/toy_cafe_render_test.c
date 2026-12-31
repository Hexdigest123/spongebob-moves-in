/* HEX-791: fixed Milk & Cookie Café. --pictures DIR or --clip DIR; append --hd for 1080p. */
#include "toy_cafe_street.h"
#include "render/lighting.h"
#include "render/shadows.h"

#include <rlgl.h>

static Game game;
static Art art;
static Fran fran;
static ElfWorkers crew;
static Viewport view;

enum { FRAMES = 300, STILL = 262, DEPART = 20, LAND = DEPART+7*SIM_HZ };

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

static Vector2 screen(Rectangle box, Cell point)
{
    Vector2 p = pixel(box,point.x,point.y);
    return (Vector2){view.x+view.scale*p.x,view.y+view.scale*p.y};
}

static void check_stencil(void)
{
    Image src = art.masks[MILK_COOKIE_CAFE];
    CHECK(src.width == 536 && src.height == 468);
    Image mask = light_mask(MILK_COOKIE_CAFE,src);
    CHECK(mask.data && mask.width == src.width && mask.height == src.height);
    // Front, side, door and pendants, including the narrow strip by the star.
    const Cell lights[] = {{322,360},{400,322},{442,289},{55,321},{110,350},{139,356},
                           {217,392},{277,371},{502,263}};
    const Cell paint[] = {{208,98},{337,125},{313,185},{166,246},{329,305},{343,354},
                          {300,348},{390,310},{376,298},{122,350},{125,455},{191,379},
                          {220,377},{277,354},{281,352},{501,248}};
    for (size_t i = 0; i < sizeof lights/sizeof *lights; ++i)
        CHECK(GetImageColor(mask,lights[i].x,lights[i].y).a > 85);
    for (size_t i = 0; i < sizeof paint/sizeof *paint; ++i)
        CHECK(!GetImageColor(mask,paint[i].x,paint[i].y).a);
    CHECK(GetImageColor(mask,434,305).a > GetImageColor(mask,442,289).a+35);
    UnloadImage(mask);
}

// Keep the sky, shadows and spill identical; compare just the lit glass.
static Image unlit(void)
{
    Texture2D glass = art.glass[MILK_COOKIE_CAFE];
    art.glass[MILK_COOKIE_CAFE] = (Texture2D){0};
    Image img = picture();
    art.glass[MILK_COOKIE_CAFE] = glass;
    return img;
}

static void check_neighbor(void)
{
    game_init(&game);
    game.sky_ticks = NIGHT;
    game.camera = (TownCamera){project(19,19),ZOOM_MAX};
    Object o = {MILK_COOKIE_CAFE,18,18};
    Rectangle box = object_box(&game,&art,o,0);
    Vector2 pane = screen(box,(Cell){388,318});
    for (int front = 0; front < 2; ++front) {
        game.town = (Town){0};
        Object house = front ? (Object){PINEAPPLE,21,19} : (Object){PINEAPPLE,18,16};
        CHECK(town_place(&game.town,footprints,o,-1));
        CHECK(town_place(&game.town,footprints,house,-1));
        CHECK(pick_object(&game,&art,viewport_pointer(view,pane)) == front);
        Image scene = picture(), dark = unlit();
        int lit = changed(scene,dark,pane,12*view.scale,10*view.scale);
        CHECK(front ? !lit : lit > 100*view.scale*view.scale);
        UnloadImage(scene);
        UnloadImage(dark);
    }
}

static void check_zoom(int zoom)
{
    frame(zoom,512.25f,-81.5f);
    float z = zoom_scale(zoom), scale = z*view.scale;
    Object o = game.town.objects[CAFE];
    Rectangle box = object_box(&game,&art,o,0);
    Vector2 base = cell_screen(game.camera,o.x+1,o.y+1);
    Vector2 door = building_door(o,0);
    Vector2 sill = cell_screen(game.camera,door.x,door.y);
    CHECK(fabsf(box.width-192*z) < .01f && fabsf(box.height-468*box.width/536) < .01f);
    CHECK(distance(base,pixel(box,268,342)) < .01f && distance(sill,pixel(box,220,454)) < .01f);
    const Cell hits[] = {{208,98},{337,125},{313,185},{166,246},{122,350},{123,456},
                         {220,377},{217,392},{277,371},{502,263}};
    const Cell gaps[] = {{26,16},{457,41},{500,330},{220,462},{88,459}};
    for (size_t i = 0; i < sizeof hits/sizeof *hits; ++i)
        CHECK(pick_object(&game,&art,viewport_pointer(view,screen(box,hits[i]))) == CAFE);
    for (size_t i = 0; i < sizeof gaps/sizeof *gaps; ++i)
        CHECK(pick_object(&game,&art,viewport_pointer(view,screen(box,gaps[i]))) == -1);

    for (int night = 0; night <= 1; ++night) {
        game.sky_ticks = night ? NIGHT : DAYLIGHT_TICKS-90*SIM_HZ;
        Vector2 source;
        float radius;
        float power = light_source(&game,&art,o,CAFE,0,&source,&radius);
        if (night) CHECK(power > .4f && radius > 175*z && distance(source,sill) < .01f);
        else CHECK(!power);
        Shadows plan;
        plan_shadows(&plan,&game,&art);
        int casts = 0;
        for (int i = 0; i < plan.count; ++i) {
            CastShadow s = plan.casts[i];
            if (s.kind != MILK_COOKIE_CAFE) continue;
            CHECK(distance(s.foot,base) < .01f && !s.facing && s.length > 65*z && s.opacity > .01f);
            CHECK(fabsf(s.width-.96f*box.width) < .01f && fabsf(s.height-(base.y-box.y)) < .01f);
            ++casts;
        }
        CHECK(casts);
        Image plain = picture(), dark = unlit();
        if (!night) {
            CHECK(same(plain,dark));
            game.selected = CAFE;
            Image outline = picture();
            game.selected = -1;
            CHECK(changed(plain,outline,screen(box,(Cell){236,14}),10*scale,8*scale) > 4*scale*scale);
            CHECK(changed(plain,outline,screen(box,(Cell){220,456}),12*scale,7*scale) > 4*scale*scale);
            CHECK(!changed(plain,outline,screen(box,(Cell){457,41}),8*scale,8*scale));
            CHECK(!changed(plain,outline,screen(box,(Cell){208,98}),4*scale,4*scale));
            UnloadImage(outline);
        } else {
            const Cell panes[] = {{314,352},{388,318},{445,283},{50,321},{110,350},
                                  {220,414},{277,371},{502,263}};
            for (size_t i = 0; i < sizeof panes/sizeof *panes; ++i)
                CHECK(changed(plain,dark,screen(box,panes[i]),7*scale,7*scale) > 6*scale*scale);
            CHECK(!changed(plain,dark,screen(box,(Cell){313,185}),12*scale,10*scale));
            CHECK(!changed(plain,dark,screen(box,(Cell){208,98}),12*scale,10*scale));
        }
        UnloadImage(plain);
        UnloadImage(dark);
    }
}

static void check_depth(void)
{
    Object o = game.town.objects[CAFE];
    frame(ZOOM_MAX,512,-81);
    game.sky_ticks = DAY;
    art.workers = &crew;
    for (int front = 0; front < 2; ++front) {
        passer(&art,&crew,ELF_3046,block_position(512,-48+(front ? 56 : -56)),false,ELF_IDLE,6);
        Image both = picture();
        crew.actor[ELF_3046].visible = false;
        Image building = picture();
        game.town.objects[CAFE] = (Object){GARDEN,15,12};
        Image empty = picture();
        crew.actor[ELF_3046].visible = true;
        Image elf = picture();
        CHECK(front_matches(both,front ? elf : building,front ? building : elf,empty,300*view.scale));
        game.town.objects[CAFE] = o;
        UnloadImage(elf);
        UnloadImage(empty);
        UnloadImage(building);
        UnloadImage(both);
    }
    // In front of a lit pane the walker's silhouette must stay dark.
    game.sky_ticks = NIGHT;
    Rectangle box = object_box(&game,&art,o,0);
    Vector2 pane = screen(box,(Cell){388,318});
    passer(&art,&crew,ELF_3046,block_position(555,-18),false,ELF_IDLE,6);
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

static Cell visit(int index, Cell start)
{
    Object o = game.town.objects[index];
    Walker *w = street_arrival(&game,index,start);
    Cell landing = w->cell;
    Vector2 step = w->position, door = building_door(o,0);
    CHECK(city_paved(game.city,landing) && distance(step,door) < 1);
    // The fixture starts the production entry and exit without assigning a home.
    w->phase = ENTER_HOUSE;
    for (int t = 0; t < DOOR_TICKS; ++t) {
        float before = distance(w->position,door);
        walk_doorway(w,door,0);
        CHECK(distance(w->position,door) < before);
    }
    CHECK(distance(w->position,door) < .001f);
    w->phase = EXIT_HOUSE;
    w->doorway = 0;
    for (int t = 0; t < DOOR_TICKS; ++t) walk_doorway(w,door,0);
    CHECK(distance(w->position,step) < .001f);
    return landing;
}

static void cafe_walk(const CityRoute *route, int t, Cell original)
{
    Walker *w = &game.walkers[KRABS];
    if (t <= LAND) {
        int hops = (t-DEPART)/SIM_HZ;
        Cell c = hops > 0 ? route->hops[hops-1] : game.neighbors[KRABS];
        CHECK(!w->teleport && w->cell.x == c.x && w->cell.y == c.y);
        CHECK(city_paved(game.city,c) && town_at(&game.town,footprints,c) < 0);
        CHECK(distance(w->position,fran.position) > 1);
        for (int i = 0; i < ELF_WORKERS; ++i)
            CHECK(distance(w->position,crew.actor[i].position) > 1);
        if (t < LAND) {
            animate_steps(&game,1); // Includes the winter clock and the walk cycle.
            return;
        }
        CHECK(!w->remaining && !w->elapsed);
        w->phase = ENTER_HOUSE;
        game.gait[KRABS] = (Gait){0};
    }
    if (t < LAND+DOOR_TICKS) {
        Object o = game.town.objects[CAFE];
        Vector2 door = building_door(o,0);
        float before = distance(w->position,door);
        walk_doorway(w,door,0);
        CHECK(distance(w->position,door) < before);
        // The last tile projects just to the right of the painted presents.
        Rectangle box = object_box(&game,&art,o,0);
        Vector2 foot = cell_screen(game.camera,w->position.x,w->position.y);
        CHECK(foot.x > pixel(box,150,0).x && foot.x < pixel(box,243,0).x);
        if (w->doorway == DOOR_TICKS) {
            CHECK(distance(w->position,door) < .001f);
            // Return the borrowed walker after the fade. A fully transparent
            // walker left at the sill would still block the door light.
            game.neighbors[KRABS] = original;
            walk_reset(&game);
            game.gary.visible = false;
        }
    }
    winter_step(&game.winter);
}

static void visitors(float t)
{
    passer(&art,&crew,ELF_3046,block_position(-470+t,89),false,ELF_WALK,t+6);
    passer(&art,&crew,ELF_3047,block_position(-207+fminf(t,95),96),false,t < 95 ? ELF_WALK : ELF_IDLE,t+9);
    passer(&art,&crew,ELF_3048,block_position(28+t*.86f,96),false,ELF_WALK,t+13);
    ElfClip greet = t < 120 ? ELF_WALK : t < 243 ? ELF_IDLE : ELF_CHEER;
    passer(&art,&crew,ELF_3050,block_position(586-fminf(t,120),103),true,greet,t < 243 ? t+4 : t-243);
    fran.position = block_position(183+fminf(t,208),89);
    fran.left = false;
    FranClip clip = t < 208 ? FRAN_WALK : t < 268 ? FRAN_CHEER : FRAN_IDLE;
    fran_pose(&fran,&art,FRAN_NORMAL,clip,t < 208 ? t : t-208,1);
}

static void pictures(const char *dir)
{
    static const int zooms[] = {ZOOM_MIN,ZOOM_HOME,ZOOM_MAX-1,ZOOM_MAX};
    static const char *const names[] = {"0625","100","150","200"};
    for (int i = 0; i < 4; ++i) {
        frame(zooms[i],i == 3 ? 462 : i == 2 ? 276 : 0,-28);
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
    frame(ZOOM_HOME,292,-24);
    game.sky_ticks = DUSK;
    snap(dir,"cafe-dusk-100");
}

static void scene(const char *dir, bool film)
{
    cafe_block(&game);
    Cell original = game.neighbors[KRABS];
    Cell factory = visit(FACTORY,(Cell){BLOCK-3,BLOCK+7});
    Cell apartments = visit(APARTMENTS,(Cell){BLOCK+5,BLOCK});
    Cell cafe = visit(CAFE,(Cell){BLOCK+8,BLOCK-4});
    CHECK(cafe.x == BLOCK+CAFE_X+2 && cafe.y == BLOCK+CAFE_Y+3);
    cafe_street(&game);
    check_clear(&game,-5,14,2);
    check_road(&game,factory,apartments);
    check_road(&game,apartments,cafe);
    check_road(&game,factory,cafe);
    CityRoute route = street_route(&game,CAFE,(Cell){BLOCK+8,BLOCK});
    CHECK(route.count == 7 && route.hops[6].x == cafe.x && route.hops[6].y == cafe.y);
    game.walkers[KRABS].rest = DEPART;
    game.gary.visible = false;
    art.workers = &crew;
    art.fran = &fran;
    for (int t = 0; t < FRAMES; ++t) {
        visitors(t);
        check_visitors(&game,&fran,&crew,t);
        if (t < 172) frame(ZOOM_MAX-1,-204+541*ease(t,12,158),-28);
        else frame(ZOOM_MAX,444,-28);
        game.sky_ticks = DAYLIGHT_TICKS+(int)(SIM_HZ*(-35+70*ease(t,103,299)));
        if (film) snap(dir,TextFormat("%04d",t));
        else if (dir && t == 176) snap(dir,"cafe-approach");
        else if (dir && t == LAND) snap(dir,"cafe-step");
        else if (dir && t == LAND+7) snap(dir,"cafe-entry");
        else if (t == STILL) {
            if (dir) pictures(dir);
            else {
                Image a = picture();
                CHECK(!sim_advance(&game.clock,1./SIM_HZ,true));
                Image b = picture(), dark = unlit();
                CHECK(same(a,b));
                Rectangle box = object_box(&game,&art,game.town.objects[CAFE],0);
                CHECK(changed(a,dark,screen(box,(Cell){220,414}),6,8) > 80);
                UnloadImage(a);
                UnloadImage(b);
                UnloadImage(dark);
            }
        }
        CHECK(sim_advance(&game.clock,1./SIM_HZ,false) == 1);
        cafe_walk(&route,t,original);
    }
    city_route_free(&route);
    art.workers = NULL;
    art.fran = NULL;
    city_free(game.city);
}

int main(int argc, char **argv)
{
    bool hd = argc == 4 && !strcmp(argv[3],"--hd");
    bool film = (argc == 3 || hd) && !strcmp(argv[1],"--clip");
    bool stills = (argc == 3 || hd) && !strcmp(argv[1],"--pictures");
    CHECK(argc == 1 || film || stills);
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN|FLAG_MSAA_4X_HINT);
    int initial = hd ? 1920 : VIEW_W;
    InitWindow(initial,initial*9/16,"Milk & Cookie Café");
    if (!IsWindowReady()) return 77;
    view = street_view(initial);
    CHECK(view.width == initial);
    CHECK(art_load(&art) && fran_load(&fran,&art) && elf_crew_load(&crew,&art));
    CHECK(!strcmp(catalog[MILK_COOKIE_CAFE].name,"Milk & Cookie Café"));
    CHECK(footprints[MILK_COOKIE_CAFE].w == 3 && footprints[MILK_COOKIE_CAFE].h == 3);
    CHECK(!catalog_flippable(MILK_COOKIE_CAFE) && !catalog_rotatable(MILK_COOKIE_CAFE));
    CHECK(!catalog_placeable(MILK_COOKIE_CAFE) && !art.rear[MILK_COOKIE_CAFE].id);
    CHECK(art.glass[MILK_COOKIE_CAFE].id && art.shadow[MILK_COOKIE_CAFE].id);
    check_stencil();
    if (!film && !stills) {
        for (int width = VIEW_W/2; width <= VIEW_W; width *= 2) {
            view = street_view(width);
            CHECK(view.width == width);
            check_neighbor();
            cafe_block(&game);
            street_piece(&game,STREET_LIGHT,5,-9,1);
            for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) check_zoom(z);
            check_depth();
            city_free(game.city);
        }
    }
    scene(stills || film ? argv[2] : NULL,film);
    rlCheckErrors();
    elf_workers_free(&crew);
    fran_free(&fran);
    unload_outline();
    art_unload(&art);
    CloseWindow();
    return 0;
}
