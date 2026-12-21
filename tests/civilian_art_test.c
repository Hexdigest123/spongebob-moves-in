/* HEX-578: sample every supplied animation frame in both directions. */
#include "render/civilian.h"
#include "core/housing.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: look %d pose %d sample %d: %s\n", \
            __FILE__,__LINE__,current_look,current_pose,sample,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Art art;
static int current_look, current_pose, sample;

// Sample both ends of each hold, including the short blink and the two
// separate bites. The door uses the same eight steps as a street stride.
typedef struct { int duration, count, start[8], cell[8]; } Track;
static const Track tracks[] = {
    [FISH_WAIT] = {100,6,{0,19,38,58,77,81},{0,1,0,1,2,0}},
    [FISH_WALK] = {8,8,{0,1,2,3,4,5,6,7},{3,4,5,6,7,8,9,10}},
    [FISH_EAT] = {50,8,{0,2,4,9,15,19,25,36},{0,11,12,13,12,13,15,0}},
    [FISH_SIP] = {50,8,{0,2,4,10,15,20,27,33},{0,11,14,15,14,15,11,0}}
};

static void check_soles(Image sheet, Rectangle src, int look, FishPose pose, bool rest)
{
    bool packed = look >= STREET_CROWD;
    int bottom = packed ? (int)src.height-1 : 156;
    int first = (int)src.width, last = -1, soles = 0;
    for (int x = 0; x < src.width; ++x) {
        for (int y = bottom-(packed ? 8 : 10); y < src.height; ++y) {
            int alpha = GetImageColor(sheet,(int)src.x+x,(int)src.y+y).a;
            if (y >= bottom) CHECK(alpha <= 64);
            if (y == bottom-2 || (packed && y == bottom-1)) soles += alpha > 64;
            if (alpha <= 128 || (packed && y < bottom-7)) continue;
            if (x < first) first = x;
            last = x;
        }
    }
    CHECK(soles > (packed ? 0 : 2));
    // crowd.inc centers the original standing pose. An inhale can move
    // the other shoe into the bottom eight rows without moving the anchor.
    if (pose != FISH_WAIT || (packed && !rest)) return;
    Vector2 a = civilian_foot(look,false), b = civilian_foot(look,true);
    float center = (first+last+1)*.5f/src.width;
    CHECK(last >= first && fabsf(center-a.x)*src.width <= 1);
    CHECK(fabsf(a.x+b.x-1) < .001f && a.y == b.y);
    CHECK(fabsf(a.y*src.height-bottom) < .001f);
}

static bool opaque_near(Image image, int x, int y, int tolerance)
{
    for (int dy = -tolerance; dy <= tolerance; ++dy)
        for (int dx = -tolerance; dx <= tolerance; ++dx)
            if (GetImageColor(image,x+dx,y+dy).a >= 128) return true;
    return false;
}

static void render_pose(int look, FishPose pose, const float *phases, int count)
{
    for (int scale = 1; scale <= 2; ++scale) {
        int w = 53*scale, h = 78*scale;
        RenderTexture2D target = LoadRenderTexture(w*count,h*2);
        CHECK(IsRenderTextureValid(target));
        BeginTextureMode(target);
        ClearBackground(BLANK);
        for (int i = 0; i < count; ++i)
            for (int side = 0; side < 2; ++side)
                draw_civilian(&art,(Rectangle){i*w,side*h,w,h},look,side,pose,phases[i],WHITE);
        EndTextureMode();
        Image image = LoadImageFromTexture(target.texture);
        CHECK(IsImageValid(image));
        ImageFlipVertical(&image);
        for (int i = 0; i < count; ++i)
            for (int side = 0; side < 2; ++side) {
                Rectangle box = {i*w,side*h,w,h};
                Vector2 lip = civilian_mouth(box,look,side,pose,phases[i]);
                sample = i;
                CHECK(opaque_near(image,(int)lip.x,(int)lip.y,1));
            }
        UnloadImage(image);
        UnloadRenderTexture(target);
    }
}

static void check_look(int look, Image sheet, bool render)
{
    Rectangle street = {0,0,53,78}, zoom = {-87.5f,123.25f,106,156};
    bool packed = look >= STREET_CROWD;
    current_look = look;
    CHECK(civilian_sheet(look) == (packed ? STREET_CROWD : look));
    for (int pose = FISH_WAIT; pose <= FISH_SIP; ++pose) {
        current_pose = pose;
        const Track *track = &tracks[pose == FISH_ENTER ? FISH_WALK : pose];
        int count = packed ? track->count : FISH_FRAMES;
        float phases[FISH_FRAMES];
        int changes = 0;
        Vector2 start = civilian_mouth(street,look,false,pose,0);
        for (int i = 0; i < count; ++i) {
            sample = i;
            float t = packed ? (float)track->start[i]/track->duration : (float)i/FISH_FRAMES;
            phases[i] = t;
            Vector2 a = civilian_mouth(street,look,false,pose,t);
            Vector2 b = civilian_mouth(street,look,true,pose,t);
            Vector2 z = civilian_mouth(zoom,look,true,pose,t);
            CHECK(a.x > 0 && a.x < 53 && a.y > 0 && a.y < (packed ? 78 : 60));
            CHECK(fabsf(a.x+b.x-53) < .001f && fabsf(a.y-b.y) < .001f);
            CHECK(fabsf(z.x-zoom.x-2*b.x) < .001f && fabsf(z.y-zoom.y-2*b.y) < .001f);
            Rectangle src = civilian_frame(look,pose,t);
            CHECK(src.x >= 0 && src.y >= 0 && src.x+src.width <= sheet.width && src.y+src.height <= sheet.height);
            if (packed) {
                int index = look-4, cell = track->cell[i];
                CHECK(src.width == 96 && src.height >= 76 && src.height <= 136);
                CHECK(src.x == (4*(index%7)+cell%4)*96 && src.y+src.height == (4*(index/7)+cell/4+1)*136);
                CHECK(fabsf(civilian_width(look)*src.height - 53*136) < .01f);
                int next = i+1 == count ? track->duration : track->start[i+1];
                Rectangle held = civilian_frame(look,pose,(next-.01f)/track->duration);
                CHECK(held.x == src.x && held.y == src.y);
            } else {
                int row = pose > FISH_WALK ? pose-1 : pose;
                CHECK(src.x == i*FISH_WIDTH+3 && src.y == row*FISH_HEIGHT+2 && src.width == 106 && src.height == 156);
            }
            int x = (int)roundf(a.x*src.width/street.width), y = (int)roundf(a.y*src.height/street.height);
            CHECK(GetImageColor(sheet,(int)src.x+x,(int)src.y+y).a >= 128);
            check_soles(sheet,src,look,pose,i == 0);
            changes += a.x != start.x || a.y != start.y;
        }
        const float outside[] = {-1,1,INFINITY,NAN};
        Rectangle first = civilian_frame(look,pose,0);
        for (size_t i = 0; i < sizeof outside/sizeof *outside; ++i) {
            Rectangle src = civilian_frame(look,pose,outside[i]);
            CHECK(src.x == first.x && src.y == first.y);
            Vector2 end = civilian_mouth(street,look,false,pose,outside[i]);
            CHECK(end.x == start.x && end.y == start.y);
        }
        if (!packed && pose != FISH_WAIT) CHECK(changes);
        if (render) render_pose(look,pose,phases,count);
    }
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    bool render = argc == 2 && !strcmp(argv[1],"--render");
    if (render) {
        SetConfigFlags(FLAG_WINDOW_HIDDEN);
        InitWindow(64,64,"Civilian poses");
        CHECK(IsWindowReady());
    }
    const int invalid[] = {-1,CIVILIAN_LOOKS,255};
    for (size_t i = 0; i < sizeof invalid/sizeof *invalid; ++i) {
        int look = invalid[i];
        CHECK(civilian_sheet(look) == STREET_FRED);
        CHECK(civilian_frame(look,FISH_WAIT,0).width == 106);
        CHECK(civilian_foot(look,false).x == civilian_foot(STREET_FRED,false).x);
        CHECK(civilian_mouth((Rectangle){0,0,106,156},look,false,FISH_WAIT,0).x == 68);
    }
    for (int i = 0; i < STREET_SHEET_COUNT; ++i) {
        Image sheet = LoadImage(TextFormat("assets/%s",civilian_sheets[i]));
        CHECK(IsImageValid(sheet));
        CHECK(sheet.width == (i == STREET_CROWD ? 2688 : FISH_WIDTH*FISH_FRAMES));
        CHECK(sheet.height == (i == STREET_CROWD ? 3808 : FISH_HEIGHT*FISH_ROWS));
        if (render) art.civilians[i] = LoadTextureFromImage(sheet);
        int end = i == STREET_CROWD ? CIVILIAN_LOOKS : i+1;
        for (int look = i; look < end; ++look) check_look(look,sheet,render);
        if (render) UnloadTexture(art.civilians[i]);
        UnloadImage(sheet);
    }
    if (render) CloseWindow();
    return 0;
}
