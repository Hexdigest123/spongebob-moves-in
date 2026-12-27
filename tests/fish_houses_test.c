/* HEX-299: houses for John, Susie, Tyler, Sophie, Lenny and Bob. Checks the real
 * fronts and rears, the lit windows and the doors in all four orientations, and
 * that no two fish houses in the game look alike. Needs no window. */
#include "editor.h"
#include "render/lighting.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static const struct {
    int kind, twin; // The twin is an older house of the same shape.
    const char *owner;
} homes[] = {
    {JOHN_HOME,CIVILIAN_HOME,"john"}, {SUSIE_HOME,CIVILIAN_HOME,"susie"},
    {TYLER_HOME,HARRY_HOME,"tyler"}, {SOPHIE_HOME,FRANK_HOME,"sophie"},
    {LENNY_HOME,CIVILIAN_HOME,"lenny"}, {BOB_HOME,TOMMY_HOME,"bob"}
};

static Image front_of(int kind)
{
    const char *path = catalog[kind].path;
    Image image = LoadImage(TextFormat("%s/%s",strncmp(path,"desktop/",8) ? "assets/moves-in" : "assets",path));
    CHECK(IsImageValid(image));
    return image;
}

static bool glass(Color c)
{
    return c.a > 250 && ((c.r < 60 && c.g > 225 && c.b > 190 && c.b < 245) ||
                         (c.r > 135 && c.r < 225 && c.g > 240 && c.b > 240));
}

// At night the glass glows. The walls stay dark, even those in light blue.
static void check_windows(int kind, Image image, bool rear)
{
    Image light = rear ? rear_light_mask(kind,image) : light_mask(kind,image);
    CHECK(IsImageValid(light) && light.width == image.width && light.height == image.height);
    int panes = 0, lit = 0;
    for (int y = 0; y < image.height; ++y)
        for (int x = 0; x < image.width; ++x) {
            Color c = GetImageColor(image,x,y);
            int glow = GetImageColor(light,x,y).a;
            if (glow >= 64) CHECK(c.a >= 64);
            if (glass(c)) {
                ++panes;
                lit += glow >= 64;
            } else if (c.r == 0x99 && c.g == 0xcc && c.b == 0xdd) CHECK(!glow);
        }
    CHECK(panes > image.width*image.height/200 && lit > panes*3/4);
    UnloadImage(light);
}

static void check_doors(int kind, int twin)
{
    Object o = {kind,10,10};
    CHECK(catalog_rotatable(kind) && catalog_flippable(kind));
    CHECK(!catalog_placeable(kind)); // Not for sale in Sandbox, like Frank's.
    CHECK(footprints[kind].w == 2 && footprints[kind].h == 2);
    Vector2 door = building_door(o,0), known = building_door((Object){twin,10,10},0);
    CHECK(hypotf(door.x-known.x,door.y-known.y) < .05f);
    float u = door.x-10.5f, v = door.y-10.5f;
    CHECK(u+v > 0);

    game.town = (Town){.count=1,.objects={o}};
    game.camera = (TownCamera){project(10.5f,10.5f),ZOOM_HOME};
    for (int facing = 0; facing < 4; ++facing) {
        game.town.flipped[0] = (unsigned char)facing;
        int side = facing < 2 ? 1 : -1;
        door = building_door(o,facing);
        CHECK(fabsf(door.x-10.5f-side*(facing & 1 ? v : u)) < .001f);
        CHECK(fabsf(door.y-10.5f-side*(facing & 1 ? u : v)) < .001f);

        Rectangle box = object_box(&game,&art,o,facing);
        Vector2 foot;
        float range;
        CHECK(light_source(&game,&art,o,0,facing,&foot,&range) > 0 && range > 0);
        CHECK(foot.x > box.x && foot.x < box.x+box.width);
        if (facing < 2) {
            Vector2 sill = cell_screen(game.camera,door.x,door.y);
            CHECK(CheckCollisionPointRec(sill,box) && hypotf(foot.x-sill.x,foot.y-sill.y) < 1);
        }
    }
}

// Mean color difference of two fronts from 0 to 255. Other shapes never match.
static float difference(Image a, Image b)
{
    int both = 0, either = 0, sum = 0;
    for (int y = 0; y < a.height; ++y)
        for (int x = 0; x < a.width; ++x) {
            Color c = GetImageColor(a,x,y), d = GetImageColor(b,x,y);
            if (c.a < 128 && d.a < 128) continue;
            ++either;
            if (c.a < 128 || d.a < 128) continue;
            ++both;
            sum += abs(c.r-d.r)+abs(c.g-d.g)+abs(c.b-d.b);
        }
    return both < either*.9f ? 255 : sum/(3.f*both);
}

// Later houses join by themselves as long as they use a supplied front. The
// closest pair scores 25. Rust beside red has 21, and at night they look the same.
static void all_different(void)
{
    int kinds[KIND_COUNT], count = 0;
    Image small[KIND_COUNT];
    for (int k = 0; k < KIND_COUNT; ++k) {
        if (k != DAVE_HOME && !strstr(catalog[k].path,"/FishHouse")) continue;
        kinds[count] = k;
        small[count] = front_of(k);
        ImageResize(&small[count],80,150);
        CHECK(IsImageValid(small[count]));
        for (int i = 0; i < count; ++i)
            if (difference(small[count],small[i]) < 24) {
                fprintf(stderr,"%s and %s look alike\n",catalog[k].name,catalog[kinds[i]].name);
                exit(EXIT_FAILURE);
            }
        ++count;
    }
    CHECK(count >= 17);
    for (int i = 0; i < count; ++i) UnloadImage(small[i]);
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    viewport_fit(VIEW_W,VIEW_H);
    game_init(&game);
    game.mode = SANDBOX;
    game.moving = -1;
    game.sky_ticks = 750*SIM_HZ;
    for (size_t i = 0; i < sizeof homes/sizeof *homes; ++i) {
        int k = homes[i].kind;
        Image front = front_of(k);
        Image rear = LoadImage(TextFormat("assets/desktop/%s-house-rear.png",homes[i].owner));
        CHECK(IsImageValid(rear) && rear.width == 2*front.width && rear.height == 2*front.height);
        check_windows(k,front,false);
        check_windows(k,rear,true);
        art.objects[k] = (Texture2D){.id=1,.width=front.width,.height=front.height};
        art.rear[k] = (Texture2D){.id=2,.width=rear.width,.height=rear.height};
        check_doors(k,homes[i].twin);
        UnloadImage(front);
        UnloadImage(rear);
    }
    all_different();
    return 0;
}
