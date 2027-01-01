#ifndef TOWN_ART_H
#define TOWN_ART_H

#include "core/outfits.h"
#include "core/elapsed.h"
#include "core/rides.h"
#include "render/mood.h"
#include "render/rig_data.h"
#include "render/snowball.h"
#include <raylib.h>

typedef enum {
    UI_OPTIONS, UI_BUILD, UI_PATH, UI_HOME, UI_TICK, UI_CANCEL,
    UI_ROUND, UI_MOVE, UI_REMOVE, UI_BUBBLE, UI_FLOWER,
    UI_WOOD, UI_PLANK, UI_BLUE, UI_GREEN, UI_RED,
    UI_COINS, UI_XP, UI_JELLY, UI_TIMER, UI_INVENTORY, UI_WISH,
    UI_SPLASH, UI_CHOOSE,
    UI_SOUND_ON, UI_SOUND_OFF, UI_MUSIC_ON, UI_MUSIC_OFF,
    UI_FOOD_MENU, UI_WISH_FOOTER, UI_WISH_TAB, UI_WISH_FULL,
    UI_HEART, UI_MEAL_FACES, UI_KRABS_FEAST, UI_NEIGHBOR_MEALS, UI_PATRICK_CHEER,
    UI_NET, UI_CLARINET, UI_TRAP, UI_CASTLE, UI_STADIUM, UI_KAREN, UI_PUFFED, UI_BOAT, UI_TODAY,
    UI_TREASURE, UI_DRIFTWOOD, UI_BOTTLE, UI_MYSTERY, UI_HOLIDAYS, UI_SNOW_LIGHTS, UI_CLIPBOARD, UI_TALKING_TUNA, UI_COUNT
} UiImage;

enum { PREVIEW_SANDY = RESIDENT_COUNT, PREVIEW_SPONGE, PREVIEW_MUSIC, PREVIEW_JOB,
       SCHOOL_DRIVER, SCHOOL_TEACHER, GARY_SLOT, CHEF_SPONGE, CHEF_KING,
       ALLOWANCE_PEARL, ALLOWANCE_KRABS, ACTOR_SLOTS };
enum { SANDY_GRIP = 23 }; // Distance from the center of the contest bar at normal zoom.
// The street jig can swing a glove 76 px sideways and 125 px up. Reserve
// room in the 144 px cell; drawing and hand placement use the full size.
#define MAN_RAY_STAGE .9f

static inline bool actor_eats_on_rig(int who)
{
    return who == SPONGEBOB || who == LARRY || who == PUFF || who == NEPTUNE || who == PEARL ||
           who == GENE || who == MAN_RAY || who == SQUILLIAM || is_bot(who) || is_officer(who);
}

// Unmirrored cast-cell pixels relative to the feet; positive y is down.
typedef struct { Vector2 grip; float angle, size, handle; } GiftProp;
// Details painted on the head and eye cards, without bones of their own.
typedef struct { float open, look_down; bool grin; } AllowanceFace;
AllowanceFace rig_allowance(const RigData *rig, RigMatrix *pose, int who, int line, float frame);
// How far the critic looks up or down and holds out his clipboard. Lines counts
// what he has written so far.
typedef struct { float up, down, notes, lines; bool active, stern; } CriticPose;
void rig_critic(const RigData *rig, RigMatrix *pose, CriticPose p);

// Read while the town is open, see outfit_art.h.
enum { OUTFIT_WEARERS = SQUIDWARD+1 };
typedef struct {
    RigData rigs[OUTFIT_WEARERS]; // Parts and meals
    Texture2D skin[OUTFIT_COUNT], sheet[OUTFIT_COUNT], pictures[OUTFIT_COUNT][FACE_COUNT];
    Texture2D detail[OUTFIT_COUNT]; // SpongeBob's wand in a matching hand, Squidward's grin
    bool unusable[OUTFIT_COUNT], unseen[OUTFIT_COUNT][FACE_COUNT]; // Don't try these again.
} OutfitArt;

// One street pose per active construction sign, shared with the night pass.
enum { WORKER_WALK = 28, WORKER_HAMMER = 280 };
typedef struct {
    Vector2 position;
    float frame;
    bool left, walking;
} SitePose;

typedef struct {
    RigData models[RESIDENT_COUNT];
    RigData gary;
    OutfitArt outfits;
    Texture2D gary_skin;
    RigData worker_walk, worker_work;
    Texture2D worker_skin;
    SitePose sites[TOWN_WORK_LIMIT];
    int site_count;
    Texture2D skin[RESIDENT_COUNT], pearl_reverse, gloves, clarinet, mirror, headguard, drum, drum_reverse;
    Texture2D wand, money, camera, bun, presents[2];
    int wand_first; // First prop triangle after SpongeBob's karate mitts.
    Texture2D officer_heads[2];
    RenderTexture2D sheet;
    RigData rides[RIDE_KINDS];
    Texture2D ride_skin[RIDE_KINDS];
    RenderTexture2D ride_sheet[RIDE_KINDS];
    RigData stan, shooter; // The winter event.
    Texture2D stan_skin, shooter_skin;
    RenderTexture2D stan_sheet, shooter_sheet;
    float shooter_frame; // The one in the sheet.
    RigData throw_rig[RESIDENT_COUNT], fort;
    Vector2 snow_offset[RESIDENT_COUNT]; // Extra room for the high jump and the tree hat.
    Rectangle snow_body[RESIDENT_COUNT], snow_outfit[RESIDENT_COUNT]; // Posed street pixels from the feet.
    Rectangle release[RESIDENT_COUNT]; // Last held ball, relative to the feet.
    Texture2D tower, fort_parts, snow_heap;
    RenderTexture2D fort_sheet, snow_sheet[SNOW_HOUSES];
    bool snow_visible[SNOW_HOUSES];
    int fort_frame;
    Shader cutout, resolve, fur, ride_cutout, ride_shadow;
    bool masking; // Keep the active cutout shader when replaying poses for light occlusion.
    int fur_region, fur_size, fur_style;
    bool furry[RESIDENT_COUNT];
    Vector2 anchor[ACTOR_SLOTS];
    GiftProp gift[RESIDENT_COUNT];
    Vector2 sponge_mouth; // Relative to the feet in body heights, independent of the leash hand.
    Vector2 dressed_mouth[OUTFIT_WEARERS]; // The same for the others, who eat on the rig in an outfit.
    Rectangle bot_bounds[BOT_BLUE-BOT_RED+1]; // Normalized to street figure height, relative to feet.
    int preview_actor;
} Cast;

// Boardwalk tiles from the shore to the outer edge, the same five on a locked
// section, then the beams over the water.
typedef enum {
    PLANK_SHORE, PLANK_SHORE2, PLANK_INNER, PLANK_INNER2, PLANK_OUTER, PLANK_DARK,
    BEAM_CORNER = 2*PLANK_DARK, BEAM_PLAIN, BEAM_POST, BEAM_POST_SHORE, BOARDWALK_TILES
} BoardwalkTile;

// The first four looks each have a sheet. The ten crowd sheets follow in look order.
enum { STREET_FRED, STREET_YELLOW, STREET_SPOTTED, STREET_SALMON,
       STREET_CROWD, STREET_SHEET_COUNT = STREET_CROWD+10 };
typedef struct {
    Texture2D sand, outskirts, edge, corner, path[16], boardwalk[BOARDWALK_TILES];
    Texture2D civilians[STREET_SHEET_COUNT];
    unsigned char *civilian_masks[STREET_SHEET_COUNT]; // One hit bit per full-resolution pixel.
    Texture2D objects[KIND_COUNT], ui[UI_COUNT];
    Texture2D lifted_rock, rock_sand, builder, barbell, mirror;
    Texture2D lifted_rear;
    Image lifted_rear_mask;
    Texture2D grill[4][2]; // Production frame, facing
    Texture2D marquee; // Facing columns, permanent numeral and removable ribbon rows.
    Image marquee_mask;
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
    Texture2D gary_portrait, stan_portrait, stan_figure, flake;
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
// Pictures that are only read while the town is open, prepared like the others.
Image art_read(const char *path); // Without data when the file can't be used
bool art_upload(Texture2D *out, Image image, const char *path); // Frees the image.
void draw_marquee(const Art *art, Rectangle box, int facing, bool opening, Color tint);
void art_unload(Art *art);
bool cast_init(Cast *cast);
void cast_free(Cast *cast);
// Draw a model outside the cast into a sheet of its own.
void pose_rig(const RigData *rig, float frame, Texture2D skin, Shader cutout, RenderTexture2D sheet,
              Vector2 origin, float scale);
// The same for a pose already worked out. A negative y scale is upright.
void pose_sheet(const RigData *rig, const RigMatrix *pose, Texture2D skin, Shader cutout, RenderTexture2D sheet,
                Vector2 origin, Vector2 scale);
bool winter_init(Cast *cast);
void winter_free(Cast *cast);
bool snow_init(Cast *cast);
void snow_free(Cast *cast);
bool patrol_left(float seconds);
void life_ring(Vector3 grip, float scale, float seconds);
void held_prop(const Cast *cast, int who, Vector2 hip, Vector2 grip, float scale);
Vector2 pencil_tip(CriticPose p); // From the hand holding the board, y down.
void held_clipboard(const Cast *cast, Texture2D board, Vector2 grip, CriticPose p, float scale);
bool fur_init(Cast *cast);
void fur_sprite(const Cast *cast, int who, Texture2D texture, Rectangle src, Rectangle dst,
                Vector2 pivot, float angle, Color tint, Vector2 size, bool stage);

#endif
