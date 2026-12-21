/* HEX-578: the street hit target and both meal props use the posed mouth. */
#include "render/civilian.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static const Rectangle street = {0,0,53,78};

static void check_socket(uint32_t seed, FishPose pose)
{
    Rectangle zoom = {-87.5f,123.25f,106,156};
    Vector2 start = civilian_mouth(street,seed,false,pose,0);
    Vector2 last = start;
    float motion = 0;
    for (int i = 1; i <= 100; ++i) {
        float phase = i*.01f;
        Vector2 a = civilian_mouth(street,seed,false,pose,phase);
        Vector2 b = civilian_mouth(street,seed,true,pose,phase);
        Vector2 z = civilian_mouth(zoom,seed,true,pose,phase);
        CHECK(a.x > 36 && a.x < 49 && a.y > 21 && a.y < 36);
        CHECK(fabsf(a.x+b.x-53) < .001f && fabsf(a.y-b.y) < .001f);
        CHECK(fabsf(z.x-zoom.x-2*b.x) < .001f && fabsf(z.y-zoom.y-2*b.y) < .001f);
        CHECK(hypotf(a.x-last.x,a.y-last.y) < 2);
        motion = fmaxf(motion,hypotf(a.x-start.x,a.y-start.y));
        last = a;
    }
    CHECK(motion > .7f);
    CHECK(last.x == start.x && last.y == start.y);
}

static void meal(uint32_t seed)
{
    Vector2 rest = civilian_mouth(street,seed,false,FISH_WAIT,0);
    Vector2 first = civilian_mouth(street,seed,false,FISH_EAT,5.f/50);
    Vector2 chew = civilian_mouth(street,seed,false,FISH_EAT,10.f/50);
    Vector2 last = civilian_mouth(street,seed,false,FISH_EAT,17.f/50);
    CHECK(first.y > chew.y+2 && last.y > chew.y+2);
    for (int frame = 5; frame <= 23; ++frame) {
        Vector2 sip = civilian_mouth(street,seed,false,FISH_SIP,frame/50.f);
        CHECK(sip.x > rest.x+2);
    }
}

// Optional local check with a display: run civilian_art_test --render.
// The ordinary CTest path needs neither a graphics context nor audio.
static void render(int scale)
{
    static const FishPose poses[] = {FISH_WAIT,FISH_WALK,FISH_WALK,FISH_ENTER,FISH_EAT,FISH_SIP};
    static const float times[] = {0,.25f,.5f,.35f,.1f,.14f};
    int w = 53*scale, h = 78*scale;
    RenderTexture2D target = LoadRenderTexture(w*6,h*2);
    CHECK(IsRenderTextureValid(target));
    BeginTextureMode(target);
    ClearBackground(BLANK);
    for (int i = 0; i < 6; ++i)
        for (int side = 0; side < 2; ++side)
            draw_civilian((Rectangle){i*w,side*h,w,h},27,side,poses[i],times[i],WHITE);
    EndTextureMode();
    Image sheet = LoadImageFromTexture(target.texture);
    CHECK(IsImageValid(sheet));
    ImageFlipVertical(&sheet);
    for (int side = 0; side < 2; ++side) {
        int feet[6] = {0};
        for (int i = 0; i < 6; ++i) {
            Rectangle box = {i*w,side*h,w,h};
            Vector2 lip = civilian_mouth(box,27,side,poses[i],times[i]);
            Color mouth = GetImageColor(sheet,(int)lip.x,(int)lip.y);
            CHECK(mouth.a > 200);
            if (poses[i] == FISH_SIP) CHECK(mouth.r < 100 && mouth.g < 100);
            int first = w, last = -1;
            for (int y = h-5*scale; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    if (GetImageColor(sheet,i*w+x,side*h+y).a < 128) continue;
                    if (x < first) first = x;
                    if (x > last) last = x;
                }
            feet[i] = last-first+1;
            CHECK(feet[i] > 4*scale);
        }
        // The airborne foot clears the ground on the passing frame.
        CHECK(feet[1]+6*scale < feet[2]);
        CHECK(feet[0] == feet[4] && feet[0] == feet[5]);
    }
    UnloadImage(sheet);
    UnloadRenderTexture(target);
}

int main(int argc, char **argv)
{
    for (uint32_t i = 0; i < 64; ++i) {
        uint32_t seed = i*0x85ebca6bu;
        for (int pose = FISH_WAIT; pose <= FISH_SIP; ++pose) check_socket(seed,pose);
        meal(seed);
    }
    if (argc == 2 && !strcmp(argv[1],"--render")) {
        SetConfigFlags(FLAG_WINDOW_HIDDEN);
        InitWindow(64,64,"Civilian poses");
        CHECK(IsWindowReady());
        render(1);
        render(2);
        CloseWindow();
    }
    return 0;
}
