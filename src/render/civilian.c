#include "render/civilian.h"
#include "core/housing.h"

#include <math.h>

const char *const civilian_sheets[STREET_SHEET_COUNT] = {
    [STREET_FRED] = "desktop/civilian-fred.png",
    [STREET_YELLOW] = "desktop/civilian-yellow.png",
    [STREET_SPOTTED] = "desktop/civilian-spotted.png",
    [STREET_SALMON] = "desktop/civilian-salmon.png",
    [STREET_CROWD] = "desktop/civilian-crowd.png",
};

// Lip contact in the untrimmed Aseprite cells, in tag order: idle, walk,
// eat, sip. Mirror around the foot anchor along with the character.
typedef struct { unsigned char x,y; } Lip;
static const Lip lips[STREET_CROWD][FISH_ROWS][FISH_FRAMES] = {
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

// A 7x7 grid of characters, each in a 4x4 block of full cells.
enum { CROWD_GRID = 7, CROWD_BLOCK = 4, CROWD_WIDTH = 96, CROWD_HEIGHT = 136 };
static const struct { unsigned char foot, trim; Lip lips[16]; } crowd[] = {
#include "render/crowd.inc"
};
_Static_assert(sizeof crowd/sizeof *crowd == CIVILIAN_LOOKS-STREET_CROWD, "Missing crowd anchors");
_Static_assert(CROWD_GRID*CROWD_GRID == CIVILIAN_LOOKS-STREET_CROWD, "Wrong crowd grid");

int civilian_sheet(int look)
{
    if ((unsigned)look >= CIVILIAN_LOOKS) return STREET_FRED;
    return look < STREET_CROWD ? look : STREET_CROWD;
}

bool civilian_prepare_mask(int sheet, Image *image)
{
    if (!IsImageValid(*image)) return false;
    if (sheet != STREET_CROWD)
        return image->width == FISH_FRAMES*FISH_WIDTH && image->height == FISH_ROWS*FISH_HEIGHT;
    if (image->width != CROWD_GRID*CROWD_BLOCK*CROWD_WIDTH ||
        image->height != CROWD_GRID*CROWD_BLOCK*CROWD_HEIGHT ||
        image->format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) return false;
    Image alpha = ImageFromChannel(*image,3);
    if (!IsImageValid(alpha)) return false;
    UnloadImage(*image);
    *image = alpha;
    return true;
}

// Center the standing soles on the path when switching directions. The
// source cells leave extra space on the side where the fish reaches.
Vector2 civilian_foot(int look, bool left)
{
    static const float soles[STREET_CROWD] = {
        [STREET_FRED]=62.5f, [STREET_YELLOW]=63, [STREET_SPOTTED]=56.5f, [STREET_SALMON]=58
    };
    int sheet = civilian_sheet(look);
    Vector2 foot;
    if (sheet == STREET_CROWD) {
        int i = look-STREET_CROWD;
        foot = (Vector2){crowd[i].foot/(float)CROWD_WIDTH,1-1.f/(CROWD_HEIGHT-crowd[i].trim)};
    } else foot = (Vector2){(soles[sheet]-3)/106.f,1};
    if (left) foot.x = 1-foot.x;
    return foot;
}

float civilian_width(int look)
{
    if (civilian_sheet(look) != STREET_CROWD) return 53;
    return 53.f*CROWD_HEIGHT/(CROWD_HEIGHT-crowd[look-STREET_CROWD].trim);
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

static int crowd_frame(FishPose pose, float phase)
{
    if (!(phase >= 0 && phase < 1)) phase = 0;
    float tick = phase*CIVILIAN_MEAL_TICKS;
    switch (pose) {
    case FISH_WAIT:
        if (phase < .19f) return 0;
        if (phase < .38f) return 1;
        if (phase < .58f) return 0;
        if (phase < .77f) return 1;
        return phase < .81f ? 2 : 0;
    case FISH_WALK: case FISH_ENTER:
        return 3+(int)(phase*8);
    case FISH_EAT:
        if (tick < 2) return 0;
        if (tick < 4) return 11;
        if (tick < 9) return 12;
        if (tick < 15) return 13;
        if (tick < 19) return 12;
        if (tick < 25) return 13;
        return tick < 36 ? 15 : 0;
    case FISH_SIP:
        if (tick < 2) return 0;
        if (tick < 4) return 11;
        if (tick < 10) return 14;
        if (tick < 15) return 15;
        if (tick < 20) return 14;
        if (tick < 27) return 15;
        return tick < 33 ? 11 : 0;
    }
    return 0;
}

Rectangle civilian_frame(int look, FishPose pose, float phase)
{
    if (civilian_sheet(look) == STREET_CROWD) {
        int index = look-STREET_CROWD, f = crowd_frame(pose,phase);
        int x = index%CROWD_GRID*CROWD_BLOCK + f%CROWD_BLOCK;
        int y = index/CROWD_GRID*CROWD_BLOCK + f/CROWD_BLOCK;
        int trim = crowd[index].trim;
        return (Rectangle){x*CROWD_WIDTH,y*CROWD_HEIGHT+trim,CROWD_WIDTH,CROWD_HEIGHT-trim};
    }
    return (Rectangle){frame(phase)*FISH_WIDTH+3,row(pose)*FISH_HEIGHT+2,106,156};
}

Vector2 civilian_mouth(Rectangle box, int look, bool left, FishPose pose, float phase)
{
    int sheet = civilian_sheet(look);
    float x, y;
    if (sheet == STREET_CROWD) {
        int i = look-STREET_CROWD;
        Lip lip = crowd[i].lips[crowd_frame(pose,phase)];
        x = lip.x/(float)CROWD_WIDTH;
        y = (lip.y-crowd[i].trim)/(float)(CROWD_HEIGHT-crowd[i].trim);
    } else {
        Lip lip = lips[sheet][row(pose)][frame(phase)];
        x = (lip.x-3)/106.f;
        y = (lip.y-2)/156.f;
    }
    return (Vector2){box.x+(left ? 1-x : x)*box.width,box.y+y*box.height};
}

void draw_civilian(const Art *art, Rectangle box, int look, bool left,
                   FishPose pose, float phase, Color tint)
{
    Texture2D texture = art->civilians[civilian_sheet(look)];
    Rectangle src = civilian_frame(look,pose,phase);
    if (left) src.width = -src.width;
    if (texture.id) DrawTexturePro(texture,src,box,(Vector2){0},0,tint);
}
