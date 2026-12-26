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

// Compare the projected contacts to the untrimmed pixels in the export.
static const struct { unsigned char foot, width, lips[4][18][2]; } exported[] = {
#include "render/crowd.inc"
};

static void check_soles(Image sheet, Rectangle src, int look, FishPose pose)
{
    int first = (int)src.width, last = -1;
    for (int x = 0; x < src.width; ++x) {
        for (int y = (int)src.height-10; y < src.height; ++y) {
            if (GetImageColor(sheet,(int)src.x+x,(int)src.y+y).a <= 128) continue;
            if (x < first) first = x;
            last = x;
            break;
        }
    }
    CHECK(last >= first);
    if (pose != FISH_WAIT) return; // A walking foot can leave the ground.
    Vector2 a = civilian_foot(look,false), b = civilian_foot(look,true);
    float center = (first+last+1)*.5f;
    CHECK(fabsf(a.x*src.width-center) <= .501f);
    CHECK(fabsf(a.x+b.x-1) < .001f && a.y == 1 && b.y == 1);
    if (look >= STREET_CROWD)
        CHECK(fabsf(a.x*src.width+3-exported[look-STREET_CROWD].foot) < .001f);
}

static bool opaque_near(Image image, int x, int y, int tolerance)
{
    for (int dy = -tolerance; dy <= tolerance; ++dy)
        for (int dx = -tolerance; dx <= tolerance; ++dx)
            if (GetImageColor(image,x+dx,y+dy).a >= 128) return true;
    return false;
}

static void render_pose(int look, FishPose pose, Image sheet)
{
    for (int scale = 1; scale <= 2; ++scale) {
        // Check the actual street width, then the crop at one texel per pixel.
        int w = scale == 1 ? (int)civilian_width(look) : 106, h = 78*scale;
        RenderTexture2D target = LoadRenderTexture(w*FISH_FRAMES,h*2);
        CHECK(IsRenderTextureValid(target));
        BeginTextureMode(target);
        ClearBackground(BLANK);
        for (int i = 0; i < FISH_FRAMES; ++i)
            for (int side = 0; side < 2; ++side)
                draw_civilian(&art,(Rectangle){i*w,side*h,w,h},look,side,pose,(float)i/FISH_FRAMES,WHITE);
        EndTextureMode();
        Image image = LoadImageFromTexture(target.texture);
        CHECK(IsImageValid(image));
        ImageFlipVertical(&image);
        for (int i = 0; i < FISH_FRAMES; ++i) {
            sample = i;
            float t = (float)i/FISH_FRAMES;
            Rectangle src = civilian_frame(look,pose,t);
            for (int side = 0; side < 2; ++side) {
                Rectangle box = {i*w,side*h,w,h};
                Vector2 lip = civilian_mouth(box,look,side,pose,t);
                CHECK(opaque_near(image,(int)lip.x,(int)lip.y,1));
                if (scale == 1) continue;
                for (int y = 0; y < h; y += 5)
                    for (int x = 0; x < w; x += 5) {
                        int sx = side ? w-1-x : x;
                        int alpha = GetImageColor(sheet,(int)src.x+sx,(int)src.y+y).a;
                        if (alpha == 0 || alpha == 255)
                            CHECK(GetImageColor(image,i*w+x,side*h+y).a == alpha);
                    }
            }
        }
        UnloadImage(image);
        UnloadRenderTexture(target);
    }
}

static void check_look(int look, int slot, Image sheet, bool render)
{
    static const int rows[] = {0,1,1,2,3}; // Door movement uses the walk row.
    current_look = look;
    float width = civilian_width(look);
    CHECK(width >= 48 && width <= 82);
    CHECK(width == (look < STREET_CROWD ? 53 : exported[look-STREET_CROWD].width));
    Rectangle street = {0,0,width,78}, zoom = {-87.5f,123.25f,2*width,156};
    for (int pose = FISH_WAIT; pose <= FISH_SIP; ++pose) {
        current_pose = pose;
        int changes = 0;
        Vector2 start = civilian_mouth(street,look,false,pose,0);
        for (int i = 0; i < FISH_FRAMES; ++i) {
            sample = i;
            float t = (float)i/FISH_FRAMES;
            Vector2 a = civilian_mouth(street,look,false,pose,t);
            Vector2 b = civilian_mouth(street,look,true,pose,t);
            Vector2 z = civilian_mouth(zoom,look,true,pose,t);
            CHECK(a.x > 0 && a.x < width && a.y > 0 && a.y < street.height);
            CHECK(fabsf(a.x+b.x-width) < .001f && fabsf(a.y-b.y) < .001f);
            CHECK(fabsf(z.x-zoom.x-2*b.x) < .001f && fabsf(z.y-zoom.y-2*b.y) < .001f);
            Rectangle src = civilian_frame(look,pose,t);
            CHECK(src.x == i*112+3 && src.y == slot*640+rows[pose]*160+2);
            CHECK(src.width == 106 && src.height == 156);
            // Both the sprite and its lip round to the nearest frame, including the wrap to zero.
            for (int sign = -1; sign <= 1; sign += 2) {
                float phase = (i+sign*.49f)/FISH_FRAMES;
                if (phase < 0) phase += 1;
                Rectangle held = civilian_frame(look,pose,phase);
                Vector2 lip = civilian_mouth(street,look,false,pose,phase);
                CHECK(held.x == src.x && held.y == src.y && lip.x == a.x && lip.y == a.y);
            }
            float x = a.x*src.width/street.width, y = a.y*src.height/street.height;
            if (look >= STREET_CROWD) {
                const unsigned char *lip = exported[look-STREET_CROWD].lips[rows[pose]][i];
                CHECK(fabsf(x+3-lip[0]) < .001f && fabsf(y+2-lip[1]) < .001f);
            }
            CHECK(GetImageColor(sheet,(int)src.x+(int)roundf(x),(int)src.y+(int)roundf(y)).a >= 128);
            check_soles(sheet,src,look,pose);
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
        if (pose != FISH_WAIT) CHECK(changes);
        if (render) render_pose(look,pose,sheet);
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
        CHECK(civilian_width(look) == 53);
        CHECK(civilian_foot(look,false).x == civilian_foot(STREET_FRED,false).x);
        CHECK(civilian_mouth((Rectangle){0,0,106,156},look,false,FISH_WAIT,0).x == 68);
    }
    CHECK(STREET_CROWD == 4 && STREET_SHEET_COUNT == 14);
    int look = 0;
    for (int i = 0; i < STREET_SHEET_COUNT; ++i) {
        int count = i < 4 ? 1 : i == 13 ? 4 : 5;
        Image sheet = LoadImage(TextFormat("assets/%s",civilian_sheets[i]));
        CHECK(IsImageValid(sheet));
        CHECK(sheet.width == 2016 && sheet.height == 640*count);
        if (render) {
            art.civilians[i] = LoadTextureFromImage(sheet);
            CHECK(IsTextureValid(art.civilians[i]));
        }
        for (int slot = 0; slot < count; ++slot, ++look) {
            CHECK(civilian_sheet(look) == i);
            check_look(look,slot,sheet,render);
        }
        if (render) UnloadTexture(art.civilians[i]);
        UnloadImage(sheet);
    }
    CHECK(look == CIVILIAN_LOOKS);
    if (render) CloseWindow();
    return 0;
}
