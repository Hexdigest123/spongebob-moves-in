#include "render/civilian.h"
#include "core/housing.h"

#include <math.h>
#include <stdlib.h>

const char *const civilian_sheets[STREET_SHEET_COUNT] = {
    [STREET_FRED] = "desktop/civilian-fred.png",
    [STREET_YELLOW] = "desktop/civilian-yellow.png",
    [STREET_SPOTTED] = "desktop/civilian-spotted.png",
    [STREET_SALMON] = "desktop/civilian-salmon.png",
    [STREET_CROWD] = "desktop/civilian-crowd-0.png",
    "desktop/civilian-crowd-1.png",
    "desktop/civilian-crowd-2.png",
    "desktop/civilian-crowd-3.png",
    "desktop/civilian-crowd-4.png",
    "desktop/civilian-crowd-5.png",
    "desktop/civilian-crowd-6.png",
    "desktop/civilian-crowd-7.png",
    "desktop/civilian-crowd-8.png",
    "desktop/civilian-crowd-9.png",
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

// A crowd sheet stacks complete four-row looks, with no padding between them.
enum { CROWD_LOOKS = CIVILIAN_LOOKS-STREET_CROWD,
       CROP_X = 3, CROP_Y = 2, CROP_WIDTH = FISH_WIDTH-2*CROP_X, CROP_HEIGHT = FISH_HEIGHT-2*CROP_Y };
static const struct { unsigned char foot, width; Lip lips[FISH_ROWS][FISH_FRAMES]; } crowd[] = {
#include "render/crowd.inc"
};
_Static_assert(sizeof crowd/sizeof *crowd == CROWD_LOOKS, "Missing crowd anchors");
_Static_assert((CROWD_LOOKS+CROWD_PER_SHEET-1)/CROWD_PER_SHEET == STREET_SHEET_COUNT-STREET_CROWD,
               "Wrong number of crowd sheets");

static int valid_look(int look)
{
    return (unsigned)look < CIVILIAN_LOOKS ? look : STREET_FRED;
}

int civilian_sheet(int look)
{
    look = valid_look(look);
    return look < STREET_CROWD ? look : STREET_CROWD+(look-STREET_CROWD)/CROWD_PER_SHEET;
}

unsigned char *civilian_mask(int sheet, Image image)
{
    if ((unsigned)sheet >= STREET_SHEET_COUNT || !IsImageValid(image) ||
        image.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) return NULL;
    int looks = 1;
    if (sheet >= STREET_CROWD) {
        looks = CROWD_LOOKS-(sheet-STREET_CROWD)*CROWD_PER_SHEET;
        if (looks > CROWD_PER_SHEET) looks = CROWD_PER_SHEET;
    }
    if (image.width != FISH_FRAMES*FISH_WIDTH || image.height != looks*FISH_ROWS*FISH_HEIGHT)
        return NULL;
    size_t count = (size_t)image.width*image.height;
    const Color *pixels = image.data;
    unsigned char *bits = calloc((count+7)/8,1);
    if (!bits) return NULL;
    for (size_t i = 0; i < count; ++i)
        if (pixels[i].a >= 48) bits[i/8] |= 1u << (i%8);
    return bits;
}

bool civilian_mask_hit(const unsigned char *mask, int x, int y)
{
    // The caller has already checked the cell bounds against civilian_frame.
    size_t offset = (size_t)y*(FISH_WIDTH*FISH_FRAMES)+x;
    return (mask[offset/8] & (1u << (offset%8))) != 0;
}

static float crop_x(float x, bool left)
{
    float u = (x-CROP_X)/CROP_WIDTH;
    return left ? 1-u : u;
}

// Center the standing soles on the path when switching directions. The
// source cells leave extra space on the side where the fish reaches.
Vector2 civilian_foot(int look, bool left)
{
    static const float soles[STREET_CROWD] = {
        [STREET_FRED]=62.5f, [STREET_YELLOW]=63, [STREET_SPOTTED]=56.5f, [STREET_SALMON]=58
    };
    look = valid_look(look);
    float x = look < STREET_CROWD ? soles[look] : crowd[look-STREET_CROWD].foot;
    return (Vector2){crop_x(x,left),1};
}

float civilian_width(int look)
{
    look = valid_look(look);
    return look < STREET_CROWD ? 53 : crowd[look-STREET_CROWD].width;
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

Rectangle civilian_frame(int look, FishPose pose, float phase)
{
    look = valid_look(look);
    int slot = look < STREET_CROWD ? 0 : (look-STREET_CROWD)%CROWD_PER_SHEET;
    return (Rectangle){frame(phase)*FISH_WIDTH+CROP_X,(slot*FISH_ROWS+row(pose))*FISH_HEIGHT+CROP_Y,
                       CROP_WIDTH,CROP_HEIGHT};
}

Vector2 civilian_mouth(Rectangle box, int look, bool left, FishPose pose, float phase)
{
    look = valid_look(look);
    int r = row(pose), f = frame(phase);
    Lip lip = look < STREET_CROWD ? lips[look][r][f] : crowd[look-STREET_CROWD].lips[r][f];
    float y = (lip.y-CROP_Y)/(float)CROP_HEIGHT;
    return (Vector2){box.x+crop_x(lip.x,left)*box.width,box.y+y*box.height};
}

void draw_civilian(const Art *art, Rectangle box, int look, bool left,
                   FishPose pose, float phase, Color tint)
{
    Texture2D texture = art->civilians[civilian_sheet(look)];
    Rectangle src = civilian_frame(look,pose,phase);
    if (left) src.width = -src.width;
    if (texture.id) DrawTexturePro(texture,src,box,(Vector2){0},0,tint);
}

void draw_civilian_portrait(const Art *art, const CityHome *home, SimClock clock,
                            Vector2 center, float width, float height)
{
    // Reserve room for the longest tufts in both the small diner row and
    // the circular home portraits. Keep the standing pose centered.
    float w = civilian_width(home->look);
    float pad = home->wish.fur_ticks > 0 ? 7.5f : 0;
    float scale = fminf(width/(w+2*pad),height/(78+2*pad));
    Rectangle box = {center.x-w*scale*.5f,center.y-39*scale,w*scale,78*scale};
    int period = 3*SIM_HZ;
    float phase = ((clock.ticks+home->appearance)%period)/(float)period;
    draw_home_fish(art,box,home,false,FISH_WAIT,phase,WHITE);
}
