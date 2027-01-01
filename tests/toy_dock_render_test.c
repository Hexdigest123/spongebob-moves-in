/* HEX-791: the two Toy Factory Dock drawings and the completed winter street.
 * --pictures DIR, --clip DIR or --comparisons DIR. Append --hd for 1080p
 * or --small for a 640x360 comparison. --north-pole [DIR] reviews the sign;
 * --poinsettia [DIR] adds the flower in both facings on the same street. */
#include "toy_dock_street.h"
#include "north_pole.h"
#include "poinsettia.h"
#include "render/lighting.h"
#include "render/shadows.h"

#include <rlgl.h>

static Game game;
static Art art;
static Fran fran;
static ElfWorkers crew;
static Viewport view;

enum { FRAMES = 690, TRANSPORT = 168, GREETING = 382, DEPART = 315, LAND = DEPART+7*SIM_HZ };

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
    return (Vector2){box.x+box.width*x/438,box.y+box.height*y/423};
}

static Vector2 screen(Rectangle box, float x, float y)
{
    Vector2 p = pixel(box,x,y);
    return (Vector2){view.x+view.scale*p.x,view.y+view.scale*p.y};
}

static int pick(Rectangle box, float x, float y)
{
    return pick_object(&game,&art,viewport_pointer(view,screen(box,x,y)));
}

static Image unlit(void)
{
    Texture2D *glass = art.dock_occupied ? &art.transport_lights : &art.glass[TOY_FACTORY_DOCK];
    Texture2D saved = *glass;
    *glass = (Texture2D){0};
    Image img = picture();
    *glass = saved;
    return img;
}

static void save_alpha(const char *dir, const char *name, Image src)
{
    Image alpha = ImageFromChannel(src,3);
    CHECK(alpha.data && ExportImage(alpha,TextFormat("%s/%s.png",dir,name)));
    UnloadImage(alpha);
}

static Vector2 beacon(Image src, int x, int y)
{
    Vector2 center = {0};
    int count = 0;
    for (int u = x-16; u <= x+16; ++u) {
        for (int v = y-16; v <= y+16; ++v) {
            Color c = GetImageColor(src,u,v);
            if (c.a < 128 || c.g < 135 || c.b < 165 || c.b-c.r <= 55 || c.b-c.g >= 80) continue;
            center.x += u+.5f;
            center.y += v+.5f;
            ++count;
        }
    }
    CHECK(count > 400);
    return (Vector2){center.x/count,center.y/count};
}

static void check_stencil(const char *dir)
{
    Image pad = light_mask(TOY_FACTORY_DOCK,art.masks[TOY_FACTORY_DOCK]);
    Image bulbs = transport_light_mask(art.transport_mask);
    CHECK(pad.data && bulbs.data);
    const Cell lamps[] = {{40,289},{220,381},{399,289},{220,198}};
    for (int i = 0; i < 4; ++i) {
        int x = lamps[i].x, y = lamps[i].y;
        // Only the left and front lenses are fully exposed in both drawings.
        if (i < 2) CHECK(distance(beacon(art.masks[TOY_FACTORY_DOCK],x,y),
                                  beacon(art.transport_mask,x,y)) < .7f);
        CHECK(GetImageColor(pad,x,y).a > 140);
        CHECK(i == 3 ? !GetImageColor(bulbs,x,y).a : GetImageColor(bulbs,x,y).a > 140);
    }
    // Both antlers and the loops above the cabin glass.
    const Cell string[] = {{204,31},{204,48},{197,69},{204,76},{38,133},{34,149},{50,178},
                           {61,189},{77,175},{89,172},{91,160},{106,168},{182,208},{195,215},
                           {216,229},{224,231},{239,247},{259,243},{271,255},{286,239},{299,255},
                           {306,234},{313,248},{324,185},{325,197},{328,202},{327,218},{328,236}};
    for (size_t i = 0; i < sizeof string/sizeof *string; ++i) {
        int x = string[i].x, y = string[i].y, peak = 0;
        for (int u = x-2; u <= x+2; ++u)
            for (int v = y-2; v <= y+2; ++v) {
                int alpha = GetImageColor(bulbs,u,v).a;
                if (alpha > peak) peak = alpha;
                CHECK(!GetImageColor(pad,u,v).a);
            }
        CHECK(peak > 100);
    }
    const Cell dark[] = {{117,124},{280,184},{260,138},{210,150},{271,265},{403,275},{338,325},{224,355}};
    for (size_t i = 0; i < sizeof dark/sizeof *dark; ++i)
        CHECK(!GetImageColor(bulbs,dark[i].x,dark[i].y).a);
    if (dir) {
        save_alpha(dir,"empty-lights",pad);
        save_alpha(dir,"occupied-lights",bulbs);
        save_alpha(dir,"empty-silhouette",art.masks[TOY_FACTORY_DOCK]);
        save_alpha(dir,"occupied-silhouette",art.transport_mask);
    }
    UnloadImage(pad);
    UnloadImage(bulbs);
}

static void check_neighbor(const char *dir)
{
    game_init(&game);
    game.camera = (TownCamera){project(18.5f,17.5f),ZOOM_MAX};
    Object o = {TOY_FACTORY_DOCK,18,18};
    Rectangle box = object_box(&game,&art,o,0);
    for (int front = 0; front < 2; ++front) {
        game.town = (Town){0};
        Object house = front ? (Object){PINEAPPLE,20,20} : (Object){PINEAPPLE,16,16};
        CHECK(town_place(&game.town,footprints,o,-1));
        CHECK(town_place(&game.town,footprints,house,-1));
        for (int occupied = 0; occupied < 2; ++occupied) {
            art.dock_occupied = occupied;
            game.sky_ticks = NIGHT;
            CHECK(pick(box,220,381) == front);
            Image lit = picture(), dark = unlit();
            int n = changed(lit,dark,screen(box,220,381),10*view.scale,10*view.scale);
            CHECK(front ? !n : n > 60*view.scale*view.scale);
            UnloadImage(lit);
            UnloadImage(dark);
            if (front) continue;
            // Same click hits the house through the empty pad or the parcels.
            int index = pick(box,188,103);
            CHECK(index == (occupied ? 0 : 1));
            if (dir) {
                game.sky_ticks = DAY;
                game.selected = index;
                snap(dir,occupied ? "pick-transport" : "pick-through");
                game.selected = -1;
            }
        }
    }
}

static void check_shadow(Vector2 base, Rectangle box)
{
    Shadows plan;
    plan_shadows(&plan,&game,&art);
    int casts = 0;
    for (int i = 0; i < plan.count; ++i) {
        CastShadow s = plan.casts[i];
        if (s.kind != TOY_FACTORY_DOCK) continue;
        CHECK(distance(s.foot,base) < .01f && !s.facing && s.length > 0 && s.opacity > .01f);
        CHECK(fabsf(s.width-.96f*box.width) < .01f && fabsf(s.height-(base.y-box.y)) < .01f);
        ++casts;
    }
    CHECK(casts);
}

static void check_zoom(int zoom)
{
    frame(zoom,-608.25f,99.5f);
    Object o = game.town.objects[DOCK];
    Rectangle box = object_box(&game,&art,o,0);
    Vector2 base = cell_screen(game.camera,o.x+.5f,o.y+.5f);
    float z = zoom_scale(zoom), scale = z*view.scale;
    CHECK(fabsf(box.width-154.1f*z) < .01f && fabsf(box.height-423*box.width/438) < .01f);
    CHECK(distance(base,pixel(box,219,423*.791f)) < .01f);
    CHECK(city_paved(game.city,screen_cell(game.camera,pixel(box,122,128))));
    for (int occupied = 0; occupied < 2; ++occupied) {
        art.dock_occupied = occupied;
        const Image *mask = object_mask(&game,&art,o,0);
        CHECK(mask->width == 438 && mask->height == 423);
        CHECK(pick(box,40,289) == DOCK && pick(box,220,381) == DOCK);
        CHECK(pick(box,220,320) == DOCK && pick(box,399,289) == DOCK);
        CHECK(pick(box,122,128) == (occupied ? DOCK : -1));
        CHECK(pick(box,280,184) == (occupied ? DOCK : -1));
        CHECK(pick(box,204,31) == (occupied ? DOCK : -1));
        CHECK(pick(box,350,105) == -1 && pick(box,21,378) == -1);
        CHECK(pick(box,66,74) == -1 && pick(box,375,224) == -1);
        CHECK(pick(box,12,264) == -1 && pick(box,356,365) == -1);
        for (int night = 0; night <= 1; ++night) {
            game.sky_ticks = night ? NIGHT : DAY;
            Vector2 light;
            float radius;
            float power = light_source(&game,&art,o,DOCK,0,&light,&radius);
            if (night) CHECK(power > .4f && radius > 155*z && distance(light,base) < .01f);
            else CHECK(!power);
            check_shadow(base,box);
            Image plain = picture(), dark = unlit();
            if (night) {
                CHECK(changed(plain,dark,screen(box,40,289),6*scale,6*scale) > 4*scale*scale);
                CHECK(changed(plain,dark,screen(box,220,381),6*scale,6*scale) > 4*scale*scale);
                CHECK(changed(plain,dark,screen(box,399,289),6*scale,6*scale) > 2*scale*scale);
                CHECK(!changed(plain,dark,screen(box,122,128),6*scale,6*scale));
                CHECK(!changed(plain,dark,screen(box,279,183),8*scale,8*scale));
                int back = changed(plain,dark,screen(box,220,198),6*scale,6*scale);
                int string = changed(plain,dark,screen(box,285,245),16*scale,8*scale);
                CHECK(occupied ? !back && string > 5*scale*scale : back > 4*scale*scale && !string);
            } else {
                CHECK(same(plain,dark));
                game.selected = DOCK;
                Image outline = picture();
                game.selected = -1;
                CHECK(changed(plain,outline,screen(box,220,413),9*scale,7*scale) > 3*scale*scale);
                int tip = changed(plain,outline,screen(box,160,6),10*scale,8*scale);
                CHECK(occupied ? tip > 2*scale*scale : !tip);
                CHECK(!changed(plain,outline,screen(box,350,105),6*scale,6*scale));
                CHECK(!changed(plain,outline,screen(box,384,394),2*scale,2*scale));
                UnloadImage(outline);
            }
            UnloadImage(plain);
            UnloadImage(dark);
        }
    }
}

static void check_depth(void)
{
    frame(ZOOM_MAX,-608,99);
    Object o = game.town.objects[DOCK];
    game.sky_ticks = DAY;
    art.dock_occupied = true;
    art.workers = &crew;
    for (int front = 0; front < 2; ++front) {
        passer(&art,&crew,ELF_3046,block_position(-608,144+(front ? 48 : -48)),false,ELF_IDLE,6);
        Image both = picture();
        crew.actor[ELF_3046].visible = false;
        Image building = picture();
        game.town.objects[DOCK] = (Object){GARDEN,15,12};
        Image empty = picture();
        crew.actor[ELF_3046].visible = true;
        Image elf = picture();
        CHECK(front_matches(both,front ? elf : building,front ? building : elf,empty,300*view.scale));
        game.town.objects[DOCK] = o;
        UnloadImage(elf);
        UnloadImage(empty);
        UnloadImage(building);
        UnloadImage(both);
    }
    // The worker is now standing between the camera and the front beacon.
    game.sky_ticks = NIGHT;
    Rectangle box = object_box(&game,&art,o,0);
    for (int visible = 0; visible < 2; ++visible) {
        crew.actor[ELF_3046].visible = visible;
        Image scene = picture(), dark = unlit();
        int lamp = changed(scene,dark,screen(box,220,381),10*view.scale,10*view.scale);
        CHECK(visible ? lamp < 15*view.scale*view.scale : lamp > 60*view.scale*view.scale);
        UnloadImage(scene);
        UnloadImage(dark);
    }
    art.workers = NULL;
}

// Use the three actual sills. The dock has a loading apron and no doorway.
static Cell visit(int index, int x, int y)
{
    Walker *w = street_arrival(&game,index,(Cell){BLOCK+x,BLOCK+y});
    Cell step = w->cell;
    CHECK(city_paved(game.city,step));
    if (index == DOCK) {
        CHECK(step.x == BLOCK+DOCK_X+2 && step.y == BLOCK+DOCK_Y);
        return step;
    }
    Vector2 start = w->position, door = building_door(game.town.objects[index],0);
    CHECK(distance(start,door) < 1);
    w->phase = ENTER_HOUSE;
    for (int t = 0; t < DOOR_TICKS; ++t) walk_doorway(w,door,0);
    CHECK(distance(w->position,door) < .001f);
    w->phase = EXIT_HOUSE;
    w->doorway = 0;
    for (int t = 0; t < DOOR_TICKS; ++t) walk_doorway(w,door,0);
    CHECK(distance(w->position,start) < .001f);
    return step;
}

static void walk_to_bell(const CityRoute *route, Cell original, int t)
{
    if (t >= DEPART && t < LAND+DOOR_TICKS) {
        Walker *w = &game.walkers[KRABS];
        int hops = (t-DEPART)/SIM_HZ;
        Cell c = hops ? route->hops[hops-1] : game.neighbors[KRABS];
        CHECK(!w->teleport && w->cell.x == c.x && w->cell.y == c.y);
        CHECK(city_paved(game.city,c) && town_at(&game.town,footprints,c) < 0);
        CHECK(distance(w->position,fran.position) > 1);
        for (int i = 0; i < ELF_WORKERS; ++i)
            CHECK(distance(w->position,crew.actor[i].position) > 1);
        if (t < LAND) {
            animate_steps(&game,1);
            return;
        }
        if (t == LAND) {
            CHECK(!w->remaining && !w->elapsed);
            w->phase = ENTER_HOUSE;
            game.gait[KRABS] = (Gait){0};
        }
        Object cafe = game.town.objects[CAFE];
        Vector2 door = building_door(cafe,0);
        float before = distance(w->position,door);
        walk_doorway(w,door,0);
        CHECK(distance(w->position,door) < before);
        Rectangle box = object_box(&game,&art,cafe,0);
        Vector2 feet = cell_screen(game.camera,w->position.x,w->position.y);
        float x = 536*(feet.x-box.x)/box.width;
        CHECK(x > 150 && x < 243);
        if (w->doorway == DOOR_TICKS) {
            CHECK(distance(w->position,door) < .001f);
            game.neighbors[KRABS] = original;
            walk_reset(&game);
            game.gary.visible = false;
        }
    }
    winter_step(&game.winter);
}

static void on_road(Vector2 feet)
{
    Cell c = {(int)roundf(feet.x),(int)roundf(feet.y)};
    CHECK(city_paved(game.city,c));
}

static void visitors(float t)
{
    // Two lanes on the paved street. Fran and 3050 stop on opposite
    // sides, exchange greetings, then continue past each other.
    float moving = fminf(t,334)+fmaxf(t-424,0);
    fran.position = block_position(-474+1.25f*moving,77);
    fran.left = false;
    FranClip clip = t < 334 || t >= 424 ? FRAN_WALK : t < 394 ? FRAN_CHEER : FRAN_IDLE;
    fran_pose(&fran,&art,FRAN_NORMAL,clip,clip == FRAN_WALK ? moving : t-334,1);
    ElfClip greet = t < 334 || t >= 424 ? ELF_WALK : t < 360 || t >= 420 ? ELF_IDLE : ELF_CHEER;
    passer(&art,&crew,ELF_3050,block_position(361-moving,102),true,greet,
           greet == ELF_WALK ? moving : greet == ELF_CHEER ? t-360 : t-334);
    passer(&art,&crew,ELF_3046,block_position(-75-fminf(t,388),102),true,t < 388 ? ELF_WALK : ELF_IDLE,t);
    passer(&art,&crew,ELF_3047,block_position(757-.95f*t,102),true,ELF_WALK,t+9);
    float along = fminf(t,384)+fmaxf(t-515,0);
    passer(&art,&crew,ELF_3048,block_position(-360+1.35f*along,77),false,
           t < 384 || t >= 515 ? ELF_WALK : ELF_IDLE,t+13);
    check_visitors(&game,&fran,&crew,t);
    on_road(fran.position);
    for (int i = 0; i < ELF_WORKERS; ++i) on_road(crew.actor[i].position);
}

// Draw straight into the final framebuffer. Interpolate the framing with
// the viewport transform so there is no discrete zoom step during the pan.
static void camera(Viewport window, float across, float down, float zoom)
{
    frame(ZOOM_HOME-1,across,down);
    float scale = window.scale*zoom/zoom_scale(game.camera.zoom);
    view = (Viewport){(window.width-VIEW_W*scale)/2,(window.height-VIEW_H*scale)/2,
                      scale,window.width,window.height};
}

static void tour(Viewport window, int t)
{
    // Interpolate projected positions so that the subject never backs
    // out of the picture as the camera moves in to meet it.
    static const struct { int arrive, leave; float x, y, zoom; } shots[] = {
        {0,46,-43,-14,.90f}, {128,208,-607,97,2.50f},
        {273,273,-349,-29,1.50f}, {341,389,0,-12,1.72f},
        {501,552,452,-24,2}, {650,FRAMES,-43,-14,.90f}
    };
    int i = 0;
    while (t > shots[i].leave) ++i;
    if (t >= shots[i].arrive) camera(window,shots[i].x,shots[i].y,shots[i].zoom);
    else {
        float u = ease(t,shots[i-1].leave,shots[i].arrive);
        float a = (1-u)*shots[i-1].zoom, b = u*shots[i].zoom;
        camera(window,(a*shots[i-1].x+b*shots[i].x)/(a+b),
                      (a*shots[i-1].y+b*shots[i].y)/(a+b),a+b);
    }
    game.sky_ticks = DAYLIGHT_TICKS+(int)(SIM_HZ*(-9+15*ease(t,0,57)+4*ease(t,57,127)+
                                                 5*ease(t,212,470)+5*ease(t,490,677)));
    art.dock_occupied = t >= TRANSPORT;
}

static void wide_views(const char *dir, Viewport window, const char *prefix)
{
    camera(window,-43,-14,.90f);
    game.sky_ticks = DUSK;
    snap(dir,TextFormat("%sstreet-dusk",prefix));
    game.sky_ticks = DAY;
    snap(dir,TextFormat("%sstreet-day",prefix));
    game.sky_ticks = NIGHT;
    snap(dir,TextFormat("%sstreet-night",prefix));
}

static void pictures(const char *dir, Viewport window, bool compare)
{
    if (!compare) wide_views(dir,window,"");
    view = window;
    // Same visitor poses, snow, lamps and camera in every alignment pair.
    static const int zoom[] = {ZOOM_MIN,ZOOM_HOME,ZOOM_MAX};
    static const char *const label[] = {"0625","100","200"};
    for (int occupied = 0; occupied < 2; ++occupied) {
        art.dock_occupied = occupied;
        const char *state = occupied ? "occupied" : "empty";
        for (int i = compare ? 0 : 2; i < 3; ++i) {
            frame(zoom[i],i == 2 ? -601 : i ? -305 : 0,i == 2 ? 91 : -14);
            char name[32];
            snprintf(name,sizeof name,"%s%s%s",state,compare ? "-" : "",compare ? label[i] : "");
            game.sky_ticks = DAY;
            snap(dir,TextFormat("%s-day",name));
            if (compare) {
                game.selected = DOCK;
                snap(dir,TextFormat("%s-outline",name));
                game.selected = -1;
            } else {
                game.sky_ticks = DUSK;
                snap(dir,TextFormat("%s-dusk",name));
            }
            game.sky_ticks = NIGHT;
            snap(dir,TextFormat("%s-night",name));
        }
    }
}

static void decoration_views(const char *dir, Viewport window, int index)
{
    CHECK(art.dock_occupied);
    const char *prefix = game.town.flipped[index] ? "flipped-" : "";
    if (dir) wide_views(dir,window,prefix);
    view = window;
    static const char *const labels[ZOOM_MAX+1] = {[ZOOM_MIN]="0625",[ZOOM_HOME]="100",[ZOOM_MAX]="200"};
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        const char *label = labels[z];
        if (z == ZOOM_MAX) frame(z,-406,-49);
        else frame(z,-43,-14);
        if (game.town.objects[index].kind == POINSETTIA) flower_zoom(&game,&art,view,index);
        else pole_zoom(&game,&art,view,index);
        if (!dir || !label || (window.width > VIEW_W && z != ZOOM_MAX)) continue;
        game.sky_ticks = DAY;
        snap(dir,TextFormat("%s%s-day",prefix,label));
        if (window.width <= VIEW_W) {
            game.selected = index;
            snap(dir,TextFormat("%s%s-outline",prefix,label));
            game.selected = -1;
        }
        game.sky_ticks = DUSK;
        snap(dir,TextFormat("%s%s-dusk",prefix,label));
        if (z == ZOOM_MAX && !game.town.flipped[index]) {
            // Same tick and camera, with only the final decoration removed.
            CHECK(index == game.town.count-1);
            --game.town.count;
            snap(dir,"before");
            ++game.town.count;
        }
        game.sky_ticks = NIGHT;
        snap(dir,TextFormat("%s%s-night",prefix,label));
    }
}

typedef enum { DOCK_REVIEW, DOCK_FILM, DOCK_COMPARISON, POLE_REVIEW, FLOWER_REVIEW, FLOWER_FLIPPED } Review;

static void scene(const char *dir, Review review)
{
    Viewport window = view;
    dock_block(&game);
    Cell original = game.neighbors[KRABS];
    // Exercise every entrance and the loading apron on the furnished street.
    dock_street(&game);
    int decoration = -1;
    if (review == POLE_REVIEW) decoration = north_pole(&game);
    if (review == FLOWER_REVIEW || review == FLOWER_FLIPPED)
        decoration = poinsettia(&game,review == FLOWER_FLIPPED);
    Cell steps[] = {visit(FACTORY,-3,7),visit(APARTMENTS,5,0),visit(CAFE,8,-4),visit(DOCK,-3,10)};
    for (int i = 0; i < 4; ++i)
        for (int j = i+1; j < 4; ++j) check_road(&game,steps[i],steps[j]);
    game.neighbors[KRABS] = original;
    walk_reset(&game);
    game.gary.visible = false;
    CityRoute route = {0};
    art.workers = &crew;
    art.fran = &fran;
    for (int t = 0; t < FRAMES; ++t) {
        // Put him at the far end of the street while still off camera.
        if (t == DEPART-SIM_HZ) {
            route = street_route(&game,CAFE,(Cell){BLOCK+8,BLOCK});
            CHECK(route.count == 7 && route.hops[6].x == steps[2].x && route.hops[6].y == steps[2].y);
            game.gary.visible = false;
        }
        visitors(t);
        tour(window,t);
        if (review == DOCK_FILM) snap(dir,TextFormat("%04d",t));
        else if (review == DOCK_COMPARISON) {
            if (t == GREETING) pictures(dir,window,true);
        } else if (review == DOCK_REVIEW && dir) {
            if (t == 0) snap(dir,"opening");
            if (t == 46) snap(dir,"lights");
            if (t == TRANSPORT-1) snap(dir,"before");
            if (t == TRANSPORT) snap(dir,"after");
            if (t == 273) snap(dir,"factory");
            if (t == GREETING) {
                snap(dir,"greeting");
                pictures(dir,window,false);
            }
            if (t == 490) snap(dir,"bell");
            if (t == LAND) snap(dir,"landing");
            if (t == LAND+7) snap(dir,"entry");
            if (t == 670) snap(dir,"evening");
        } else if (t == TRANSPORT || t == GREETING || t == LAND+7 || t == 670) {
            Image a = picture();
            CHECK(!sim_advance(&game.clock,1./SIM_HZ,true));
            Image b = picture();
            CHECK(same(a,b));
            UnloadImage(a);
            UnloadImage(b);
        }
        if (decoration >= 0 && t == GREETING) decoration_views(dir,window,decoration);
        if (t == GREETING && review != DOCK_FILM) tour(window,t);
        CHECK(sim_advance(&game.clock,1./SIM_HZ,false) == 1);
        walk_to_bell(&route,original,t);
    }
    city_route_free(&route);
    art.workers = NULL;
    art.fran = NULL;
    city_free(game.city);
    view = window;
}

int main(int argc, char **argv)
{
    bool hd = argc == 4 && !strcmp(argv[3],"--hd");
    bool film = (argc == 3 || hd) && !strcmp(argv[1],"--clip");
    bool stills = (argc == 3 || hd) && !strcmp(argv[1],"--pictures");
    bool small = argc == 4 && !strcmp(argv[3],"--small");
    bool compare = (argc == 3 || hd || small) && !strcmp(argv[1],"--comparisons");
    bool decoration = argc == 2 || argc == 3 || hd || small;
    bool pole = decoration && !strcmp(argv[1],"--north-pole");
    bool flower = decoration && !strcmp(argv[1],"--poinsettia");
    CHECK(argc == 1 || film || stills || compare || pole || flower);
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN|FLAG_MSAA_4X_HINT);
    int initial = hd ? 1920 : small ? VIEW_W/2 : VIEW_W;
    InitWindow(initial,initial*9/16,"Toy Factory Dock");
    if (!IsWindowReady()) return 77;
    view = street_view(initial);
    CHECK(view.width == initial);
    CHECK(art_load(&art) && fran_load(&fran,&art) && elf_crew_load(&crew,&art));
    CHECK(!strcmp(catalog[TOY_FACTORY_DOCK].name,"Toy Factory Dock"));
    CHECK(footprints[TOY_FACTORY_DOCK].w == 2 && footprints[TOY_FACTORY_DOCK].h == 2);
    CHECK(!catalog_flippable(TOY_FACTORY_DOCK) && !catalog_rotatable(TOY_FACTORY_DOCK));
    CHECK(!catalog_placeable(TOY_FACTORY_DOCK) && !art.rear[TOY_FACTORY_DOCK].id);
    CHECK(art.glass[TOY_FACTORY_DOCK].id && art.shadow[TOY_FACTORY_DOCK].id);
    CHECK(art.transport_lights.id && art.transport_cutout.id && art.transport.id && !art.dock_occupied);
    check_stencil(compare ? argv[2] : NULL);
    if (compare) check_neighbor(argv[2]);
    if (pole || flower) {
        const char *dir = argc > 2 ? argv[2] : NULL;
        const char *masks = initial <= VIEW_W ? dir : NULL;
        if (flower) flower_art(&art,masks);
        else pole_art(&art,masks);
        for (int width = dir ? initial : VIEW_W/2; width <= (dir ? initial : VIEW_W); width *= 2) {
            view = street_view(width);
            CHECK(view.width == width);
            if (flower) {
                flower_depth(&game,&art,&crew,view);
                scene(dir,FLOWER_REVIEW);
                scene(dir,FLOWER_FLIPPED);
            } else {
                pole_depth(&game,&art,&crew,view);
                scene(dir,POLE_REVIEW);
            }
        }
    } else if (argc == 1) {
        for (int width = VIEW_W/2; width <= VIEW_W; width *= 2) {
            view = street_view(width);
            CHECK(view.width == width);
            check_neighbor(NULL);
            dock_block(&game);
            street_piece(&game,STREET_LIGHT,-6,16,1);
            for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) check_zoom(z);
            check_depth();
            city_free(game.city);
        }
    }
    if (!pole && !flower) scene(argc == 1 ? NULL : argv[2],film ? DOCK_FILM : compare ? DOCK_COMPARISON : DOCK_REVIEW);
    rlCheckErrors();
    elf_workers_free(&crew);
    fran_free(&fran);
    unload_outline();
    art_unload(&art);
    CloseWindow();
    return 0;
}
