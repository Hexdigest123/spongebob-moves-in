/* HEX-578: sample every supplied animation frame in both directions. */
#include "render/civilian.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Art art;

static void check_sheet(unsigned model, bool render)
{
    const char *path = TextFormat("assets/%s",civilian_sheets[model]);
    Image sheet = LoadImage(path);
    CHECK(IsImageValid(sheet) && sheet.width == FISH_WIDTH*FISH_FRAMES && sheet.height == FISH_HEIGHT*FISH_ROWS);
    Rectangle street = {0,0,53,78}, zoom = {-87.5f,123.25f,106,156};
    CHECK(civilian_model(model) == (int)model);
    if (render) art.civilians[model] = LoadTextureFromImage(sheet);
    for (int pose = FISH_WAIT; pose <= FISH_SIP; ++pose) {
        int changes = 0;
        Vector2 start = civilian_mouth(street,model,false,pose,0);
        for (int i = 0; i < FISH_FRAMES; ++i) {
            float t = (float)i/FISH_FRAMES;
            Vector2 a = civilian_mouth(street,model,false,pose,t);
            Vector2 b = civilian_mouth(street,model,true,pose,t);
            Vector2 z = civilian_mouth(zoom,model,true,pose,t);
            CHECK(a.x > 0 && a.x < 53 && a.y > 0 && a.y < 60);
            CHECK(fabsf(a.x+b.x-53) < .001f && fabsf(a.y-b.y) < .001f);
            CHECK(fabsf(z.x-zoom.x-2*b.x) < .001f && fabsf(z.y-zoom.y-2*b.y) < .001f);
            Rectangle src = civilian_frame(pose,t);
            CHECK(src.x == i*FISH_WIDTH+3 && src.width == 106 && src.height == 156);
            CHECK(GetImageColor(sheet,src.x+roundf(a.x*2),src.y+roundf(a.y*2)).a >= 128);
            int soles = 0, first = (int)src.width, last = 0;
            for (int x = 0; x < src.width; ++x) {
                soles += GetImageColor(sheet,(int)src.x+x,(int)src.y+154).a > 64;
                if (pose != FISH_WAIT) continue;
                for (int y = 146; y < src.height; ++y) {
                    if (GetImageColor(sheet,(int)src.x+x,(int)src.y+y).a <= 128) continue;
                    if (x < first) first = x;
                    last = x;
                }
            }
            CHECK(soles > 2);
            if (pose == FISH_WAIT) {
                float center = (first+last+1)*.5f/src.width;
                CHECK(fabsf(center-civilian_foot_x(model,false)) < .01f);
                CHECK(fabsf(1-center-civilian_foot_x(model,true)) < .01f);
            }
            changes += a.x != start.x || a.y != start.y;
        }
        Vector2 end = civilian_mouth(street,model,false,pose,1);
        CHECK(end.x == start.x && end.y == start.y);
        if (pose != FISH_WAIT) CHECK(changes);
    }
    if (render) {
        for (int scale = 1; scale <= 2; ++scale) {
            int w = 53*scale, h = 78*scale;
            RenderTexture2D target = LoadRenderTexture(w*FISH_FRAMES,h*2);
            CHECK(IsRenderTextureValid(target));
            for (int pose = FISH_WAIT; pose <= FISH_SIP; ++pose) {
                BeginTextureMode(target);
                ClearBackground(BLANK);
                for (int i = 0; i < FISH_FRAMES; ++i)
                    for (int side = 0; side < 2; ++side)
                        draw_civilian(&art,(Rectangle){i*w,side*h,w,h},model,side,pose,(float)i/FISH_FRAMES,WHITE);
                EndTextureMode();
                Image image = LoadImageFromTexture(target.texture);
                CHECK(IsImageValid(image));
                ImageFlipVertical(&image);
                for (int i = 0; i < FISH_FRAMES; ++i)
                    for (int side = 0; side < 2; ++side) {
                        Rectangle box = {i*w,side*h,w,h};
                        Vector2 lip = civilian_mouth(box,model,side,pose,(float)i/FISH_FRAMES);
                        int opaque = 0;
                        for (int y = -1; y <= 1; ++y)
                            for (int x = -1; x <= 1; ++x)
                                opaque += GetImageColor(image,(int)lip.x+x,(int)lip.y+y).a > 128;
                        CHECK(opaque);
                    }
                UnloadImage(image);
            }
            UnloadRenderTexture(target);
        }
        UnloadTexture(art.civilians[model]);
    }
    UnloadImage(sheet);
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
    for (int i = 0; i < STREET_FISH_COUNT; ++i) check_sheet(i,render);
    if (render) CloseWindow();
    return 0;
}
