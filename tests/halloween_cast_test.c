/* The homes of the Halloween cast and what they and the Fortune Teller ask for
 * (HEX-304): lots, doors, ways to them, night light and the clocks. */
#include "core/city_internal.h"
#include "core/city_route.h"
#include "core/streets.h"
#include "render/lighting.h"
#include "render/shadows.h"
#include "render/signage.h"
#include "render/walk.c"

#include <stdio.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static void lots(void)
{
    // Width and height in the supplied tables, where a cell has 20 units.
    static const struct { int kind, width, height; } rows[] = {
        {JENKINS_HOME,60,40}, {ANGLER_HOME,60,40}, {SLASHER_HOME,60,60}, {FORTUNE_TENT,40,40},
        {FORTUNE_TABLE,20,20}, {CLOCK_TOWER,40,40}, {SCARECROW,20,20}
    };
    for (int i = 0; i < 7; ++i) {
        const int kind = rows[i].kind;
        const Footprint f = footprints[kind];
        CHECK(halloween_cast_kind(kind) && f.w*20 == rows[i].width && f.h*20 == rows[i].height);
        CHECK(catalog_flippable(kind) && catalog_placeable(kind));
        CHECK(catalog_rotatable(kind) == (kind != FORTUNE_TABLE && kind != SCARECROW));
    }
    CHECK(!halloween_cast_kind(JENKINS_HOME-1) && !halloween_cast_kind(SCARECROW+1));
}

// The street cell that a painted door opens to.
static Cell landing(Object house, int facing, Vector2 d)
{
    const Footprint f = oriented(footprints[house.kind],facing);
    const int side = (door_facing(house.kind,facing)+3)%4; // Bottom, left, top, right
    const Cell c = {(int)roundf(fmaxf(house.x,fminf(house.x+f.w-1,d.x))),
                    (int)roundf(fmaxf(house.y,fminf(house.y+f.h-1,d.y)))};
    return side == 0 ? (Cell){c.x,house.y+f.h} : side == 1 ? (Cell){house.x-1,c.y} :
           side == 2 ? (Cell){c.x,house.y-1} : (Cell){house.x+f.w,c.y};
}

static const int doors[] = {JENKINS_HOME,ANGLER_HOME,SLASHER_HOME,FORTUNE_TENT,CLOCK_TOWER};

static void entrances(void)
{
    for (int i = 0; i < 5; ++i)
        for (int facing = 0; facing < 4; ++facing) {
            const Object house = {doors[i],16,16};
            const Footprint f = oriented(footprints[house.kind],facing);
            const Vector2 d = building_door(house,facing);
            // Whoever goes in passes in front of the house, or behind its back.
            const float order = d.x+d.y-(2*house.x+f.w-1)*.5f-(2*house.y+f.h-1)*.5f;
            CHECK(facing < 2 ? order > .05f : order < -.05f);
            // The short entry pose covers less than a step from the street.
            const Cell at = landing(house,facing,d);
            CHECK(street_at_entrance(at,house,facing));
            CHECK(fabsf(at.x-d.x) < 1 && fabsf(at.y-d.y) < 1);
            const Destination target = {house,facing};
            for (int y = 14; y < 21; ++y)
                for (int x = 14; x < 21; ++x)
                    CHECK(at_entrance((Cell){x,y},target) == street_at_entrance((Cell){x,y},house,facing));
        }
}

// From behind, only one of the two far edges leads in. The left doors of
// Jenkins and Slasher use the one that is closed on all other backs.
static void left_doors(void)
{
    static const int homes[] = {JENKINS_HOME,SLASHER_HOME,HAUNTED_HOUSE};
    FirstDay day;
    day_init(&day);
    for (int i = 0; i < 3; ++i)
        for (int facing = 0; facing < 4; ++facing) {
            const Object house = {homes[i],15,16};
            const Cell left = {14,16}, above = {15,15};
            Town town = {0};
            CHECK(town_place_facing(&town,footprints,house,-1,facing));
            CHECK(street_at_entrance(left,house,facing) == (facing != 2));
            CHECK(street_at_entrance(above,house,facing) == (facing != 3));
            const Cell start = facing == 2 ? left : above, end = facing == 2 ? above : left;
            Cell hops[TOWN_SIZE*TOWN_SIZE];
            const int count = facing < 2 ? 0 : 2;
            CHECK(street_route(&day,&town,start,house,hops) == count);
            if (count) CHECK(hops[1].x == end.x && hops[1].y == end.y);

            // Reserve the same cells with an allowed branch, then substitute
            // the test house. Neither home has a Story address yet.
            const int shop = i ? BAKERY : FLOWER_SHOP, turn = i ? facing : facing^1;
            const Footprint a = oriented(footprints[shop],turn), b = oriented(footprints[homes[i]],facing);
            CHECK(a.w == b.w && a.h == b.h);
            FirstDay d;
            day_init(&d);
            d.kitchen.coins = 10000000;
            City *city = city_import(&d,11);
            CityQuote quote;
            CHECK(city && city_quote(city,(Cell){0,1},&quote) && city_purchase(city,quote));
            for (int c = 0; c < DAY_EDGE*DAY_EDGE; ++c)
                CHECK(city_clear(city,(Cell){c%DAY_EDGE,DAY_EDGE+c/DAY_EDGE},0));
            const Cell lot = {3,DAY_EDGE+3}, near = {2,DAY_EDGE+3}, far = {3,DAY_EDGE+2};
            CityId id = city_add(city,(CityRecord){.type=CITY_BUILDING,
                .building={.object={shop,lot.x,lot.y},.placement=CITY_PLACED,.facing=turn}});
            CHECK(id && city->records[city->used-1].id == id);
            city->records[city->used-1].building.object.kind = homes[i];
            city->records[city->used-1].building.facing = facing;
            CityRoute route = city_route(city,facing == 2 ? near : far,id);
            const Cell goal = facing == 2 ? far : near;
            CHECK(route.status == CITY_ROUTE_ENTRANCE && route.count == (size_t)count);
            if (count) CHECK(route.hops[1].x == goal.x && route.hops[1].y == goal.y);
            city_route_free(&route);
            city_free(city);
        }
}

static Image picture(int kind, bool rear)
{
    static const char *const backs[] = {"jenkins-house","angler-house","slasher-house","fortune-tent","","clock-tower",""};
    Image image = LoadImage(rear ? TextFormat("assets/desktop/%s-rear.png",backs[kind-JENKINS_HOME]) :
                                   TextFormat("assets/moves-in/%s",catalog[kind].path));
    CHECK(image.data && image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return image;
}

// Pick across both halves of each actual silhouette. Transparent parts of
// the frame must still let the player click through to the street.
static void silhouettes(void)
{
    static Game g;
    static Art art;
    g.town.count = 1;
    for (int kind = JENKINS_HOME; kind <= SCARECROW; ++kind) {
        Object o = {kind,16,16};
        g.town.objects[0] = o;
        for (int rear = 0; rear <= catalog_rotatable(kind); ++rear) {
            Image image = picture(kind,rear);
            Image shadow = shadow_mask(kind,image);
            CHECK(shadow.data);
            UnloadImage(shadow);
            if (rear) art.rear_masks[kind] = image;
            else {
                art.masks[kind] = image;
                art.objects[kind] = (Texture2D){.id=1,.width=image.width,.height=image.height};
            }
            CHECK(art.objects[kind].width == image.width && art.objects[kind].height == image.height);
            for (int flip = 0; flip < 2; ++flip) {
                int facing = 2*rear+flip;
                g.town.flipped[0] = facing;
                for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
                    g.camera = (TownCamera){project(16,16),zoom};
                    Rectangle b = object_box(&g,&art,o,facing);
                    int hits = 0, misses = 0;
                    for (int y = 4; y < image.height; y += 23)
                        for (int x = 4; x < image.width; x += 23) {
                            int column = flip ? image.width-1-x : x;
                            Vector2 p = {b.x+b.width*(column+.5f)/image.width,b.y+b.height*(y+.5f)/image.height};
                            int hit = pick_object(&g,&art,p);
                            if (GetImageColor(image,x,y).a >= 48) { CHECK(hit == 0); ++hits; }
                            else { CHECK(hit == -1); ++misses; }
                        }
                    CHECK(hits && misses);
                }
            }
            UnloadImage(image);
        }
    }
}

// Windows and other lights, then a spot beside them that has to stay dark.
static void night_light(void)
{
    static const struct { int kind; bool rear; float area; Vector2 lit[12], dark[4]; } rows[] = {
        {JENKINS_HOME,false,.026f,{{291,200},{220,213},{130,265},{175,288},{319,291},{267,314},{164,372},{297,395},{198,411},{232,406}},
            {{118,120},{150,300},{310,455},{40,345}}},
        {JENKINS_HOME,true,.026f,{{291,200},{220,213},{130,265},{175,288},{319,291},{267,314},{164,372},{297,395},{198,411},{232,406},{98,339}},
            {{118,120},{150,300},{310,455},{40,345}}},
        {ANGLER_HOME,false,.013f,{{238,297},{385,329},{330,385},{254,424},{300,447}},{{350,300},{170,120},{400,470},{230,350}}},
        {ANGLER_HOME,true,.011f,{{238,297},{189,310},{330,385},{254,424},{300,447}},{{350,300},{170,120},{305,300},{230,350}}},
        {SLASHER_HOME,false,.010f,{{390,214},{329,246},{266,270},{77,344}},{{72,320},{150,195},{300,340},{150,300}}},
        {SLASHER_HOME,true,.005f,{{390,214},{329,246},{266,270}},{{77,344},{150,195},{300,340},{150,300}}},
        {FORTUNE_TENT,false,.013f,{{244,305}},{{150,90},{270,210},{235,345},{40,60}}},
        {FORTUNE_TENT,true,.0023f,{{74,242}},{{150,90},{270,210},{260,330},{40,60}}},
        {FORTUNE_TABLE,false,.13f,{{65,78},{40,76},{79,90}},{{62,150},{30,25},{100,25},{5,5}}},
        {CLOCK_TOWER,false,.0022f,{{201,303},{107,305},{184,310},{123,311}},{{100,460},{211,460},{227,650},{150,250}}},
        {CLOCK_TOWER,true,.0022f,{{201,303},{107,305},{184,310},{123,311}},{{100,460},{211,460},{227,650},{150,250}}}
    };
    for (size_t i = 0; i < sizeof rows/sizeof *rows; ++i) {
        Image image = picture(rows[i].kind,rows[i].rear);
        Image mask = rows[i].rear ? rear_light_mask(rows[i].kind,image) : light_mask(rows[i].kind,image);
        CHECK(mask.data && mask.width == image.width && mask.height == image.height);
        for (int j = 0; j < 12 && rows[i].lit[j].x; ++j)
            CHECK(GetImageColor(mask,rows[i].lit[j].x,rows[i].lit[j].y).a > 100);
        for (int j = 0; j < 4; ++j) CHECK(!GetImageColor(mask,rows[i].dark[j].x,rows[i].dark[j].y).a);
        // The back has cloth where the entrance would be: a faint glow.
        if (rows[i].kind == FORTUNE_TENT && rows[i].rear) {
            int alpha = GetImageColor(mask,244,305).a;
            CHECK(alpha > 0 && alpha < 70);
        }
        int lit = 0;
        for (int y = 0; y < mask.height; ++y)
            for (int x = 0; x < mask.width; ++x) {
                const int a = GetImageColor(mask,x,y).a;
                CHECK(!a || GetImageColor(image,x,y).a);
                lit += a > 60;
            }
        CHECK(lit > .8f*rows[i].area*mask.width*mask.height && lit < 1.2f*rows[i].area*mask.width*mask.height);
        UnloadImage(mask);
        UnloadImage(image);
    }
    Image crow = LoadImage(TextFormat("assets/moves-in/%s",catalog[SCARECROW].path));
    Image none = light_mask(SCARECROW,crow);
    CHECK(crow.data && !none.data);
    UnloadImage(crow);
}

// Mirrored too, both clocks on either side stand at three.
static void clocks(void)
{
    for (int rear = 0; rear < 2; ++rear) {
        Image image = picture(CLOCK_TOWER,rear), other = facing_image(CLOCK_TOWER,image);
        CHECK(other.data && other.width == image.width);
        const Vector2 hands[] = {{111,472},{221,464}}, blank[] = {{89,461},{199,473}};
        for (int i = 0; i < 2; ++i) {
            CHECK(GetImageColor(image,hands[i].x,hands[i].y).r < 40 && GetImageColor(image,blank[i].x,blank[i].y).r > 180);
            // In the mirrored picture the right end of a dial is its former left one.
            CHECK(GetImageColor(other,image.width-1-blank[i].x,blank[i].y).r < 40);
            CHECK(GetImageColor(other,image.width-1-hands[i].x,hands[i].y).r > 180);
        }
        for (int y = 0; y < image.height; ++y)
            for (int x = 0; x < image.width; ++x) {
                const Color a = GetImageColor(image,x,y), b = GetImageColor(other,image.width-1-x,y);
                const bool dial = y > 440 && y < 500 && ((x > 77 && x < 121) || (x > 189 && x < 233));
                CHECK(a.a == b.a && (dial || ColorIsEqual(a,b)));
            }
        UnloadImage(other);
        UnloadImage(image);
    }
}

// The walls of Jenkins' back stand half a cell closer than those of the front.
static void deck_side(void)
{
    static Game g;
    static Art art;
    const Object house = {JENKINS_HOME,16,16};
    art.objects[JENKINS_HOME] = (Texture2D){.id=1,.width=375,.height=508};
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
        g.camera = (TownCamera){project(16,16),zoom};
        const float z = zoom_scale(zoom);
        for (int turn = 0; turn < 2; ++turn) {
            const Rectangle front = object_box(&g,&art,house,turn), back = object_box(&g,&art,house,2+turn);
            CHECK(front.width == back.width && front.height == back.height);
            CHECK(fabsf(back.x-front.x-(turn ? 16 : -16)*z) < .01f && fabsf(back.y-front.y-8*z) < .01f);
        }
    }
}

int main(void)
{
    lots();
    entrances();
    left_doors();
    silhouettes();
    night_light();
    clocks();
    deck_side();
    return 0;
}
