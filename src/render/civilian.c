#include "render/civilian.h"
#include "core/housing.h"

#include <math.h>

_Static_assert((int)STREET_FISH_COUNT == CIVILIAN_LOOKS, "Each saved look needs a sheet");
const char *const civilian_sheets[STREET_FISH_COUNT] = {
    [STREET_FRED] = "desktop/civilian-fred.png",
    [STREET_YELLOW] = "desktop/civilian-yellow.png",
    [STREET_SPOTTED] = "desktop/civilian-spotted.png",
    [STREET_SALMON] = "desktop/civilian-salmon.png",
};

// Lip contact in the untrimmed Aseprite cells, in tag order: idle, walk,
// eat, sip. Mirror around the foot anchor along with the character.
typedef struct { unsigned char x,y; } Lip;
static const Lip lips[STREET_FISH_COUNT][FISH_ROWS][FISH_FRAMES] = {
    [STREET_FRED] = {
        {{71,38},{71,38},{72,38},{72,38},{72,39},{72,39},{72,40},{72,40},{73,40},
         {73,40},{73,40},{72,40},{72,40},{72,39},{72,39},{72,38},{72,38},{71,38}},
        {{73,41},{74,42},{74,43},{75,43},{75,42},{74,40},{75,39},{74,39},{74,39},
         {73,41},{73,42},{73,43},{72,42},{72,41},{72,39},{72,38},{73,38},{73,39}},
        {{72,38},{73,44},{74,51},{75,50},{75,45},{73,40},{74,46},{75,46},{74,42},
         {73,41},{72,39},{70,37},{70,36},{71,38},{72,39},{72,38},{72,38},{72,38}},
        {{72,38},{72,40},{72,42},{73,42},{72,41},{71,40},{72,41},{72,42},{72,41},
         {71,40},{71,38},{71,37},{71,37},{72,38},{72,39},{72,38},{72,38},{72,38}},
    },
    [STREET_YELLOW] = {
        {{73,36},{73,36},{73,36},{74,36},{74,37},{74,37},{74,38},{75,38},{75,38},
         {75,38},{75,38},{75,38},{74,38},{74,37},{74,37},{74,36},{73,36},{73,36}},
        {{76,39},{76,40},{77,41},{77,41},{77,40},{77,39},{77,37},{77,37},{76,37},
         {76,39},{75,40},{75,41},{75,40},{74,39},{74,37},{75,36},{75,36},{75,37}},
        {{74,36},{75,42},{76,48},{78,48},{78,43},{75,38},{77,44},{78,44},{77,40},
         {75,39},{74,37},{72,35},{71,34},{73,36},{74,37},{74,36},{74,36},{74,36}},
        {{74,36},{74,38},{74,39},{75,40},{74,39},{73,38},{74,39},{74,40},{74,39},
         {73,38},{73,36},{73,35},{73,35},{74,36},{74,37},{74,36},{74,36},{74,36}},
    },
    [STREET_SPOTTED] = {
        {{81,33},{81,33},{81,33},{82,33},{82,34},{82,34},{82,35},{83,35},{83,35},
         {83,35},{83,35},{83,35},{82,35},{82,34},{82,34},{82,33},{81,33},{81,33}},
        {{84,36},{84,37},{85,38},{85,38},{85,37},{85,36},{85,35},{85,34},{84,35},
         {84,36},{83,37},{83,37},{83,37},{82,36},{82,34},{83,33},{83,33},{83,34}},
        {{82,33},{83,39},{84,46},{86,46},{85,40},{83,35},{84,42},{85,41},{85,37},
         {83,36},{82,34},{80,31},{79,31},{81,33},{82,34},{82,33},{82,33},{82,33}},
        {{82,33},{82,35},{82,36},{83,37},{82,36},{81,35},{82,36},{82,37},{82,36},
         {81,35},{81,33},{81,32},{81,32},{82,33},{82,33},{82,33},{82,33},{82,33}},
    },
    [STREET_SALMON] = {
        {{88,59},{88,59},{88,59},{88,59},{88,60},{88,60},{88,61},{88,61},{88,61},
         {88,61},{88,61},{88,61},{88,61},{88,60},{88,60},{88,59},{88,59},{88,59}},
        {{89,62},{89,64},{89,64},{89,64},{90,63},{90,62},{89,61},{89,60},{89,61},
         {89,62},{89,63},{88,63},{88,63},{88,62},{88,60},{88,59},{88,59},{89,60}},
        {{88,59},{88,65},{89,71},{90,71},{90,66},{88,61},{89,67},{90,67},{89,63},
         {88,62},{88,60},{87,57},{87,57},{88,58},{88,60},{88,59},{88,59},{88,59}},
        {{88,59},{88,61},{88,62},{88,63},{88,62},{88,61},{88,62},{88,63},{88,62},
         {88,61},{88,59},{87,58},{87,58},{88,59},{88,59},{88,59},{88,59},{88,59}},
    },
};

int civilian_model(uint32_t appearance)
{
    return city_fish_look(appearance);
}

// Center the standing soles on the path when switching directions. The
// source cells leave extra space on the side where the fish reaches.
float civilian_foot_x(uint32_t appearance, bool left)
{
    static const float soles[STREET_FISH_COUNT] = {
        [STREET_FRED]=62.5f, [STREET_YELLOW]=63, [STREET_SPOTTED]=56.5f, [STREET_SALMON]=58
    };
    float x = (soles[civilian_model(appearance)]-3)/106.f;
    return left ? 1-x : x;
}

static int row(FishPose pose)
{
    switch (pose) {
    case FISH_WAIT: return 0;
    case FISH_WALK: case FISH_ENTER: return 1;
    case FISH_EAT: return 2;
    case FISH_SIP: return 3;
    }
    return 0;
}

static int frame(float phase)
{
    if (!(phase >= 0 && phase < 1)) return 0;
    return (int)floorf(phase*FISH_FRAMES+.5f)%FISH_FRAMES;
}

Rectangle civilian_frame(FishPose pose, float phase)
{
    return (Rectangle){frame(phase)*FISH_WIDTH+3,row(pose)*FISH_HEIGHT+2,106,156};
}

Vector2 civilian_mouth(Rectangle box, uint32_t appearance, bool left, FishPose pose, float phase)
{
    Lip lip = lips[civilian_model(appearance)][row(pose)][frame(phase)];
    float x = (lip.x-3)/106.f, y = (lip.y-2)/156.f;
    return (Vector2){box.x+(left ? 1-x : x)*box.width,box.y+y*box.height};
}

void draw_civilian(const Art *art, Rectangle box, uint32_t appearance, bool left,
                   FishPose pose, float phase, Color tint)
{
    Texture2D texture = art->civilians[civilian_model(appearance)];
    Rectangle src = civilian_frame(pose,phase);
    if (left) src.width = -src.width;
    if (texture.id) DrawTexturePro(texture,src,box,(Vector2){0},0,tint);
}
