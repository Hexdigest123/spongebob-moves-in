#include "render/lighting.h"
#include "render/shadows.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static void side_light(void)
{
    static Game g;
    static Art art;
    Shadows field;
    g.sky_ticks = 750*SIM_HZ;
    g.moving = -1;
    camera_home(&g.camera);
    g.town.count = 2;
    g.town.objects[0] = (Object){PINEAPPLE,17,17};
    g.town.objects[1] = (Object){TWIN_LIGHT,16,19};
    art.objects[PINEAPPLE] = (Texture2D){.id=1,.width=268,.height=474};
    art.objects[TWIN_LIGHT] = (Texture2D){.id=2,.width=180,.height=222};
    plan_shadows(&field,&g,&art);
    CHECK(field.count == 1 && field.casts[0].direction.x > .95f);
    CastShadow first = field.casts[0];
    Vector2 p = {first.foot.x+first.length*.4f,first.foot.y};
    CHECK(shade_at(&field,p,30) < .95f && shade_at(&field,p,first.height) == 1);
    g.town.light_mode[1] = 6;
    plan_shadows(&field,&g,&art);
    CHECK(field.count == 1 && fabsf(field.casts[0].opacity*2-first.opacity) < .001f);
    g.town.objects[1] = (Object){TWIN_LIGHT,19,16};
    plan_shadows(&field,&g,&art);
    CHECK(field.count == 1 && field.casts[0].direction.x < -.95f);
    CHECK(shade_at(&field,p,30) == 1);
    g.town.light_mode[1] = 5;
    plan_shadows(&field,&g,&art);
    CHECK(!field.count);
    g.sky_ticks = 90*SIM_HZ;
    plan_shadows(&field,&g,&art);
    CHECK(field.count == 1 && field.casts[0].direction.x < 0);
    g.sky_ticks = 510*SIM_HZ;
    plan_shadows(&field,&g,&art);
    CHECK(field.count == 1 && field.casts[0].direction.x > 0);
}

static void rotated_buildings(void)
{
    static Game g;
    static Art art;
    Shadows field;
    camera_home(&g.camera);
    g.moving = -1;
    g.sky_ticks = 750*SIM_HZ;
    Object house = {PINEAPPLE,17,17};
    art.objects[PINEAPPLE] = (Texture2D){.id=1,.width=268,.height=474};
    Image blue = GenImageColor(220,220,(Color){20,200,255,255});
    Image mask = rear_light_mask(PINEAPPLE,blue);
    CHECK(mask.data && GetImageColor(mask,91,134).a > 180);
    CHECK(GetImageColor(mask,61,176).a > 180);
    CHECK(!GetImageColor(mask,163,213).a);
    UnloadImage(mask);
    UnloadImage(blue);
    for (int facing = 2; facing < 4; ++facing) {
        Vector2 foot;
        float range;
        CHECK(light_source(&g,&art,house,-1,facing,&foot,&range) > 0);
        Rectangle box = object_box(&g,&art,house,facing);
        // The two rear windows share one ground spill, mirrored as a pair.
        CHECK(fabsf(foot.x-box.x-box.width*(facing == 2 ? 76 : 144)/220) < .001f);
        CHECK(fabsf(foot.y-box.y-box.height*catalog[PINEAPPLE].anchor) < .001f);
    }

    g.mode = STORY;
    g.sky_ticks = 300*SIM_HZ;
    g.town.count = 1;
    Object school = {BOATING_SCHOOL,15,15};
    g.town.objects[0] = school;
    art.objects[BOATING_SCHOOL] = (Texture2D){.id=2,.width=220,.height=220};
    for (int facing = 0; facing < 4; ++facing) {
        g.town.flipped[0] = (unsigned char)facing;
        plan_shadows(&field,&g,&art);
        CHECK(field.count == 1 && field.casts[0].facing == facing);
        Vector2 base = school_base(&g,school,campus_size(&g,school,facing),facing);
        CHECK(fabsf(field.casts[0].foot.x-base.x) < .001f);
        CHECK(fabsf(field.casts[0].foot.y-base.y) < .001f);
    }
}

static void treedome(void)
{
    Image frame = GenImageColor(220,220,BLANK);
    ImageDrawPixel(&frame,108,52,(Color){119,204,119,255}); // canopy
    ImageDrawPixel(&frame,108,134,(Color){119,221,85,255}); // lawn
    ImageDrawPixel(&frame,108,135,(Color){102,187,85,255}); // painted shadow
    ImageDrawPixel(&frame,108,136,(Color){17,85,68,255}); // outline
    ImageDrawPixel(&frame,44,114,(Color){136,119,85,255}); // bench
    ImageDrawPixel(&frame,31,64,(Color){102,204,238,85}); // glass
    ImageDrawPixel(&frame,171,180,(Color){136,204,238,255});
    ImageDrawPixel(&frame,172,180,(Color){17,85,119,255});
    for (int rear = 0; rear < 2; ++rear) {
        Image mask = rear ? rear_light_mask(TREEDOME,frame) : light_mask(TREEDOME,frame);
        CHECK(mask.data && !GetImageColor(mask,0,0).a);
        Color lawn = GetImageColor(mask,108,134), shadow = GetImageColor(mask,108,135);
        Color glass = GetImageColor(mask,31,64);
        CHECK(lawn.a > 200 && lawn.r > 170 && lawn.g > lawn.b);
        CHECK(lawn.g > shadow.g && shadow.g > GetImageColor(mask,108,136).g);
        CHECK(GetImageColor(mask,108,52).a > 150 && GetImageColor(mask,44,114).a > 150);
        CHECK(glass.a > 0 && glass.a < 85);
        if (!rear) {
            CHECK(GetImageColor(mask,171,180).a > 180);
            CHECK(!GetImageColor(mask,172,180).a);
        }
        UnloadImage(mask);
    }
    UnloadImage(frame);

    static Game g;
    static Art art;
    camera_home(&g.camera);
    art.objects[TREEDOME] = (Texture2D){.id=1,.width=592,.height=494};
    Object dome = {TREEDOME,17,17};
    Vector2 foot;
    float range;
    for (int facing = 0; facing < 4; ++facing) {
        g.mode = SANDBOX;
        g.sky_ticks = 750*SIM_HZ;
        CHECK(light_source(&g,&art,dome,-1,facing,&foot,&range) > 0);
        Rectangle box = object_box(&g,&art,dome,facing);
        // The entire lawn emits light, not just the door. Even the far
        // sidewalk must be inside the pool after rotating the airlock.
        CHECK(fabsf(foot.x-box.x-.5f*box.width) < .05f*box.width);
        CHECK(foot.y > box.y+box.height*.55f && foot.y < box.y+box.height*.75f);
        CHECK(range > box.width*.5f+2*32);
        g.mode = STORY;
        g.day.construction[SANDY_LOT] = 1;
        CHECK(!light_source(&g,&art,dome,0,facing,&foot,&range));
        g.day.construction[SANDY_LOT] = 0;
        CHECK(light_source(&g,&art,dome,0,facing,&foot,&range) > 0);
        g.sky_ticks = 300*SIM_HZ;
        CHECK(!light_source(&g,&art,dome,0,facing,&foot,&range));
    }
}

static void rocket_windows(void)
{
    Image frame = LoadImage(TextFormat("assets/moves-in/%s",catalog[ROCKET].path));
    Image mask = light_mask(ROCKET,frame);
    CHECK(mask.data);
    // Sample all three panes and their silver and blue surroundings on
    // the supplied artwork. The hull itself must never light up.
    CHECK(GetImageColor(mask,90,100).a > 180);
    CHECK(GetImageColor(mask,40,143).a > 180);
    CHECK(GetImageColor(mask,145,197).a > 180);
    CHECK(!GetImageColor(mask,102,100).a && !GetImageColor(mask,130,122).a);
    UnloadImage(mask);
    UnloadImage(frame);
}

// The haunted buildings are painted with their lights on. From behind as well,
// every window shines, the walls stay dark, and only three stand in a haze.
static void haunted_buildings(void)
{
    static const struct { int kind; const char *rear; bool haze; Vector2 panes[4]; } houses[] = {
        {RIB_EYE,"rib-eye",true,{{58,154}}},
        {HAUNTED_HOUSE,"haunted-house",false,{{159,80},{84,90},{160,129},{75,173}}},
        {SPOOKY_HOUSE,"spooky-fish-house",true,{{48,120},{113,98},{91,162},{121,13}}},
        {HAUNTED_FISH_HOUSE,"haunted-fish-house",true,{{62,186},{144,116}}},
        {HAUNTED_OUTHOUSE,"haunted-outhouse",false,{{87,96}}}
    };
    for (int i = 0; i < 5; ++i)
        for (int rear = 0; rear < 2; ++rear) {
            const int kind = houses[i].kind;
            Image frame = LoadImage(rear ? TextFormat("assets/desktop/%s-rear.png",houses[i].rear) :
                                           TextFormat("assets/moves-in/%s",catalog[kind].path));
            Image mask = rear ? rear_light_mask(kind,frame) : light_mask(kind,frame);
            CHECK(frame.data && mask.width == frame.width && mask.height == frame.height);
            for (int j = 0; j < 4 && houses[i].panes[j].x; ++j) {
                // Its frame may cross a window, and one spot stands for two of them.
                const Vector2 p = houses[i].panes[j];
                int brightest = 0;
                for (int dy = -4; dy <= 4; ++dy)
                    for (int dx = -10; dx <= 10; ++dx) {
                        const int x = (int)((rear ? 220-p.x : p.x)+dx)*mask.width/220;
                        const int a = GetImageColor(mask,x,(int)(p.y+dy)*mask.height/220).a;
                        brightest = a > brightest ? a : brightest;
                    }
                CHECK(brightest > 240);
            }
            long solid = 0, lit = 0, haze = 0;
            for (int y = 0; y < mask.height; ++y)
                for (int x = 0; x < mask.width; ++x) {
                    const int a = GetImageColor(mask,x,y).a;
                    if (GetImageColor(frame,x,y).a > 200) {
                        ++solid;
                        lit += a > 60;
                    } else haze += a > 20;
                }
            CHECK(lit > solid/500 && lit < solid/8 && (houses[i].haze ? haze > solid/50 : !haze));
            UnloadImage(mask);
            UnloadImage(frame);
        }
}

static void street_pool(void)
{
    static Game g;
    static Art art;
    Object lamp = {STREET_LIGHT,17,17};
    art.objects[STREET_LIGHT] = (Texture2D){.id=1,.width=82,.height=156};
    g.sky_ticks = 750*SIM_HZ;
    camera_home(&g.camera);
    for (int zoom = ZOOM_MIN; zoom <= ZOOM_MAX; ++zoom) {
        g.camera.zoom = zoom;
        Vector2 left, right, base = cell_screen(g.camera,17,17);
        float range, mirrored;
        CHECK(light_source(&g,&art,lamp,0,0,&left,&range) > 0);
        CHECK(light_source(&g,&art,lamp,0,1,&right,&mirrored) > 0);
        CHECK(range == mirrored && range > 3*32*zoom_scale(zoom));
        CHECK(left.x < base.x && right.x > base.x && fabsf(left.x+right.x-2*base.x)<.001f);
        CHECK(fabsf(left.y-base.y) < .001f && fabsf(right.y-base.y) < .001f);
    }

    // Both the light and the displaced night color must fade together.
    // Otherwise an unlit rectangle shows around every lamp.
    Image falloff = spill_gradient();
    CHECK(falloff.data);
    int y = falloff.height/2;
    Color center = GetImageColor(falloff,falloff.width/2,y);
    Color side = GetImageColor(falloff,falloff.width*3/4,y);
    Color edge = GetImageColor(falloff,falloff.width-1,y);
    CHECK(center.r > 240 && side.r > 50 && side.r < center.r);
    CHECK(!edge.r && !edge.a && side.r == side.a);
    UnloadImage(falloff);
}

int main(void)
{
    side_light();
    rotated_buildings();
    treedome();
    rocket_windows();
    haunted_buildings();
    street_pool();
    const int noon = 300*SIM_HZ, sunset = 600*SIM_HZ, midnight = 750*SIM_HZ;
    CHECK(DAYLIGHT_TICKS == sunset && SKY_TICKS == 900*SIM_HZ);
    for (int minute = 0; minute < 60; minute += 15) {
        CHECK(sky_phase(minute,0,0) == 0);
        CHECK(sky_phase(minute+5,0,0) == noon);
        CHECK(sky_phase(minute+10,0,0) == sunset);
        CHECK(sky_phase(minute+12,30,0) == midnight);
        CHECK(sky_phase(minute+14,59,999999999L) == SKY_TICKS-1);
    }
    CHECK(night_amount(0) == .5f && dusk_amount(0) == 1);
    CHECK(night_amount(noon) == 0 && dusk_amount(noon) == 0);
    CHECK(night_amount(sunset) == .5f && dusk_amount(sunset) == 1);
    CHECK(night_amount(midnight) == 1 && dusk_amount(midnight) == 0);
    CHECK(night_amount(SKY_TICKS) == .5f && dusk_amount(SKY_TICKS) == 1);
    CHECK(night_amount(35*SIM_HZ) == 0 && night_amount(-35*SIM_HZ) == 1);
    CHECK(night_amount(15*SIM_HZ) > 0 && night_amount(-15*SIM_HZ) < 1);
    for (int i = 0; i < SKY_TICKS; ++i) {
        float n = night_amount(i), d = dusk_amount(i);
        CHECK(n >= 0 && n <= 1 && d >= 0 && d <= 1);
        CHECK(n == night_amount(i-SKY_TICKS) && d == dusk_amount(i+SKY_TICKS));
        CHECK(n == night_amount(sunset-i) && d == dusk_amount(sunset-i));
        float dn = night_amount(i+1)-n, dd = dusk_amount(i+1)-d;
        CHECK(fabsf(dn) < .001f && fabsf(dd) < .002f);
        CHECK(i >= noon && i < midnight ? dn >= 0 : dn <= 0);
        CHECK((i >= noon && i < sunset) || i >= midnight ? dd >= 0 : dd <= 0);
    }
    return 0;
}
