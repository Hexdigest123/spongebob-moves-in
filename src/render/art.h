#ifndef TOWN_ART_H
#define TOWN_ART_H

#include "core/day.h"
#include "render/mood.h"
#include "render/rig_data.h"
#include <raylib.h>

typedef enum {
    UI_OPTIONS, UI_BUILD, UI_PATH, UI_HOME, UI_TICK, UI_CANCEL,
    UI_ROUND, UI_MOVE, UI_REMOVE, UI_BUBBLE, UI_FLOWER,
    UI_WOOD, UI_PLANK, UI_BLUE, UI_GREEN, UI_RED,
    UI_COINS, UI_XP, UI_JELLY, UI_TIMER, UI_INVENTORY, UI_WISH,
    UI_SPLASH, UI_CHOOSE,
    UI_SOUND_ON, UI_SOUND_OFF, UI_MUSIC_ON, UI_MUSIC_OFF,
    UI_FOOD_MENU, UI_WISH_FOOTER, UI_WISH_TAB, UI_WISH_FULL,
    UI_HEART, UI_MEAL_FACES, UI_SPONGE_GRIN, UI_KRABS_FEAST, UI_NEIGHBOR_MEALS, UI_PATRICK_CHEER,
    UI_NET, UI_CLARINET, UI_TRAP, UI_CASTLE, UI_STADIUM, UI_KAREN, UI_PUFFED, UI_BOAT, UI_TODAY, UI_COUNT
} UiImage;

enum { PREVIEW_SANDY = RESIDENT_COUNT, PREVIEW_SPONGE, PREVIEW_MUSIC, PREVIEW_JOB,
       SCHOOL_DRIVER, SCHOOL_TEACHER, GARY_SLOT, ACTOR_SLOTS };
typedef struct {
    RigData models[RESIDENT_COUNT];
    RigData gary;
    Texture2D gary_skin;
    Texture2D skin[RESIDENT_COUNT], gloves, clarinet, headguard, drum, drum_reverse;
    Texture2D wand, money;
    int wand_first; // First prop triangle after SpongeBob's karate mitts.
    Texture2D officer_heads[2];
    RenderTexture2D sheet;
    Shader cutout, resolve, fur;
    int fur_region, fur_size, fur_style;
    bool furry[RESIDENT_COUNT];
    Vector2 anchor[ACTOR_SLOTS];
    Rectangle bot_bounds[BOT_BLUE-BOT_RED+1]; // Normalized to street figure height, relative to feet.
    int preview_actor;
} Cast;

typedef struct {
    Texture2D sand, outskirts, edge, corner, path[16];
    Texture2D objects[KIND_COUNT], ui[UI_COUNT];
    Texture2D lifted_rock, rock_sand, builder;
    Texture2D lifted_rear;
    Image lifted_rear_mask;
    Texture2D grill[4][2]; // Production frame, facing
    Image lifted_rock_mask;
    Texture2D reverse[KIND_COUNT]; // Signs corrected for the alternate facing
    Texture2D rear[KIND_COUNT], rear_shadow[KIND_COUNT], rear_glass[KIND_COUNT];
    Texture2D site_rear[SITE_COUNT];
    Image rear_masks[KIND_COUNT], site_rear_masks[SITE_COUNT];
    Texture2D stadium_reverse;
    Texture2D ticki_shore, grove, tikis, canoe, paddler;
    Texture2D bathers[3];
    Image tiki_masks;
    Texture2D glass[KIND_COUNT], shadow[KIND_COUNT], spill;
    Texture2D food[FOOD_COUNT], crops[FOOD_COUNT][3], people[RESIDENT_COUNT];
    Texture2D gary_portrait;
    Texture2D garden_closed;
    Texture2D growing[TREE_TYPES];
    Image growing_masks[TREE_TYPES];
    Texture2D expressions[RESIDENT_COUNT][FACE_COUNT-1];
    Cast *cast;
    Image masks[KIND_COUNT];
    Image venue_masks[3]; // UI_TRAP through UI_STADIUM
    Font title, body;
} Art;

bool art_load(Art *art);
void art_unload(Art *art);
bool cast_init(Cast *cast);
void cast_free(Cast *cast);
bool patrol_left(float seconds);
void life_ring(Vector3 grip, float scale, float seconds);
bool fur_init(Cast *cast);
void fur_sprite(const Cast *cast, int who, Texture2D texture, Rectangle src, Rectangle dst,
                Vector2 pivot, float angle, Color tint, Vector2 size, bool stage);

#endif
