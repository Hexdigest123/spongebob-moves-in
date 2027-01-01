/* Skins, parts and portraits of the supplied outfits (Costumes.csv). */
#include "render/outfit_art.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// Size in data/atlas-data/portraits.json. The export squeezed most of them into
// powers of two.
typedef struct { const char *path; int width, height; } Picture;

typedef struct {
    const char *skin, *sheet; // Without a sheet the parts are on one the cast has anyway.
    int vertex, vertices, first, end;
    bool hat;                 // The parts are where a head guard goes.
    HandColors hand;          // In place of the bare hand around a net or the bubble wand.
    Rectangle reach;          // What sticks out of the body in street pixels from the feet, facing right.
    Picture pictures[FACE_COUNT]; // Moods without a drawing of their own show the first.
    Rectangle face;           // In the first picture.
    int crown;                // Rows of the pictures above the resident's own head.
} Look;

// The parts are in the order of OUTFITS in tools/rigs/export.py. Some moods aren't
// in the atlas. Their sizes give the head, skirt or feet the shape they have in the
// first picture.
static const Look looks[OUTFIT_COUNT] = {
    [OUTFIT_ABRASIVE] = {
        .skin = "characters/spongebob/obb/costumes/SpongeBob_Abrasive.png",
        .pictures = {{"characters/spongebob/obb/portraits/Portrait_Spongebob_AbrasiveSide.png",142,208}},
        .face = {6,0,136,136}},
    [OUTFIT_TUXEDO] = {
        .skin = "characters/squidward/obb/costumes/Squidward_Fancy.png",
        .pictures = {
            [FACE_NORMAL] = {"characters/squidward/obb/portraits/Portrait_Squidward_Fancy.png",68,217},
            [FACE_HAPPY] = {"characters/squidward/obb/portraits/Portrait_Squidward_SmugTux.png",73,219},
            [FACE_CURIOUS] = {"characters/squidward/obb/portraits/Portrait_Squidward_SurprisedTux.png",73,225},
            [FACE_ANNOYED] = {"characters/squidward/obb/portraits/Portrait_Squidward_SourTux.png",72,224}},
        .face = {0,0,68,92}},
    [OUTFIT_SANTA] = {
        .skin = "characters/spongebob/obb/costumes/SpongeBob_SantaFull.png",
        .vertex = 0, .vertices = 4, .first = 0, .end = 2, .hat = true,
        .hand = {{122,0,16,255},{236,10,10,255},{255,104,92,255}},
        .reach = {-35,-85,60,45},
        .pictures = {{"characters/spongebob/obb/portraits/Portrait_Spongebob_SantaFull.png",176,254}},
        .face = {0,0,172,164}, .crown = 52},
    [OUTFIT_SQUIDWARD_SANTA] = {
        .skin = "characters/squidward/obb/costumes/Squidward_Santa.png",
        .vertex = 0, .vertices = 12, .first = 0, .end = 8,
        .reach = {-15,-96,31,30},
        .pictures = {
            [FACE_NORMAL] = {"characters/squidward/obb/portraits/Portrait_Squidward_Santa.png",76,230},
            [FACE_HAPPY] = {"characters/squidward/obb/portraits/Portrait_Squidward_Santa_Happy.png",181,230}},
        .face = {0,0,76,106}, .crown = 6},
    [OUTFIT_TREE] = {
        .skin = "characters/patrick/obb/costumes/Patrick_ChristmasTree.png",
        .sheet = "characters/patrick/obb/props/Patrick_T3.png",
        .vertex = 0, .vertices = 8, .first = 0, .end = 4,
        .reach = {-8,-105,19,35},
        .pictures = {
            [FACE_NORMAL] = {"characters/patrick/obb/portraits/Portrait_Patrick_ChristmasTree.png",158,293},
            [FACE_HAPPY] = {"characters/patrick/obb/portraits/Portrait_Patrick_ChristmasTree_Excited.png",161,295},
            [FACE_ANNOYED] = {"characters/patrick/obb/portraits/Portrait_Patrick_ChristmasTree_Stubborn.png",140,296}},
        .face = {22,46,122,138}, .crown = 70},
    [OUTFIT_SKELETON] = {
        .skin = "characters/spongebob/obb/costumes/SpongeBob_Skeleton.png",
        .hand = {{12,12,14,255},{236,236,236,255},{255,255,255,255}},
        .pictures = {{"characters/spongebob/obb/portraits/Portrait_Spongebob_Skeleton.png",121,154}},
        .face = {8,0,106,100}},
    [OUTFIT_MUMMY] = {
        .skin = "characters/patrick/obb/costumes/Patrick_Mummy.png",
        .pictures = {{"characters/patrick/obb/portraits/Portrait_Patrick_Mummy.png",138,190}},
        .face = {18,0,100,108}},
    [OUTFIT_CUPID] = {
        .skin = "characters/spongebob/obb/costumes/SpongeBob_S_Cupid.png",
        .vertex = 4, .vertices = 4, .first = 2, .end = 4,
        .reach = {-39,-69,20,30},
        .pictures = {{"characters/spongebob/obb/portraits/Portrait_Spongebob_Cupid.png",199,209}},
        .face = {26,0,152,130}},
    [OUTFIT_ANCHOR] = {
        .skin = "characters/spongebob/obb/costumes/SpongeBob_Costume_Anchor.png",
        .sheet = "characters/spongebob/obb/props/Spongebob_T4.png",
        .vertex = 8, .vertices = 24, .first = 4, .end = 16,
        .hand = {{198,50,56,255},{252,156,156,255},{255,200,194,255}},
        .reach = {-31,-50,61,30},
        .pictures = {{"characters/spongebob/obb/portraits/Portrait_Spongebob_Crossed_MuscleArms.png",194,218}},
        .face = {46,0,140,132}},
    [OUTFIT_MARTIAN] = {
        .skin = "characters/patrick/obb/costumes/Patrick_Martian.png",
        .sheet = "characters/patrick/obb/portraits/Portrait_Patrick_Martian.png", // For the back of the helmet
        .vertex = 8, .vertices = 6, .first = 4, .end = 8,
        .hand = {{50,18,20,255},{106,36,38,255},{146,62,58,255}},
        .pictures = {{"characters/patrick/obb/portraits/Portrait_Patrick_Martian.png",144,201}},
        .face = {24,0,94,110}},
    [OUTFIT_NAVY] = {
        .skin = "characters/mr-krabs/obb/costumes/MrKrabs_Navy_Outfit.png",
        .pictures = {{"characters/mr-krabs/obb/portraits/Portrait_MrKrabs_Navy.png",208,272}},
        .face = {50,40,102,124}}
};

static const char *const rigs[OUTFIT_WEARERS] = {
    [KRABS] = "krabs", [SPONGEBOB] = "spongebob", [PATRICK] = "patrick", [SQUIDWARD] = "squidward"
};

static bool known(int outfit) { return outfit >= 0 && outfit < OUTFIT_COUNT; }

static bool load(Texture2D *out, const char *path, int width, int height)
{
    Image image = art_read(path);
    if (image.data && width && (image.width != width || image.height != height)) ImageResize(&image,width,height);
    return art_upload(out,image,path);
}

static void drop(Texture2D *tex)
{
    if (tex->id) UnloadTexture(*tex);
    *tex = (Texture2D){0};
}

static void take_off(OutfitArt *o, int outfit)
{
    drop(&o->skin[outfit]);
    drop(&o->sheet[outfit]);
    drop(&o->detail[outfit]);
}

// The supplied wand comes with his bare fist, the only yellow in that corner of
// the sheet. Repaint it from its outline to its lights.
static bool load_wand(Texture2D *out, HandColors hand)
{
    const char *path = "characters/spongebob/obb/props/Spongebob_T3.png";
    Image image = art_read(path);
    if (!image.data || image.width != 256 || image.height != 256) {
        UnloadImage(image);
        return false;
    }
    for (int y = 210; y < 238; ++y)
        for (int x = 182; x < 210; ++x) {
            Color c = GetImageColor(image,x,y);
            if (c.g <= c.b+20) continue; // The pink handle
            float light = powf(fminf(1,fmaxf(0,(c.g-105)/135.f)),.6f);
            Color paint = ColorLerp(hand.ink,hand.skin,light);
            paint.a = c.a;
            ImageDrawPixel(&image,x,y,paint);
        }
    return art_upload(out,image,path);
}

// Squidward's grin in the portrait, without the white beard around it.
static bool load_grin(Texture2D *out, Picture p)
{
    Image image = art_read(p.path);
    if (!image.data) return false;
    ImageResize(&image,p.width,p.height);
    ImageCrop(&image,(Rectangle){60,64,24,15});
    for (int y = 0; y < image.height; ++y)
        for (int x = 0; x < image.width; ++x) {
            Color c = GetImageColor(image,x,y);
            float a = fminf(1,fmaxf(0,(190-c.g)/110.f)), white = 255*(1-a);
            Color paint = a <= 0 ? (Color){70,12,12,0} :
                          (Color){fmaxf(0,(c.r-white)/a),fmaxf(0,(c.g-white)/a),fmaxf(0,(c.b-white)/a),255*a};
            ImageDrawPixel(&image,x,y,paint);
        }
    return art_upload(out,image,p.path);
}

// The parts are posed with the resident's own joints, so both files have to
// number them alike.
static bool fits(const RigData *extra, const RigData *own, const Look *look)
{
    if (!extra->points || extra->bones > own->bones || look->end > extra->triangles ||
        look->vertex+look->vertices > extra->vertices) return false;
    for (int i = 0; i < extra->bones; ++i)
        if (strcmp(extra->names[i],own->names[i])) return false;
    for (int i = 3*look->first; i < 3*look->end; ++i) {
        int v = extra->indices[i]-look->vertex;
        if (v < 0 || v >= look->vertices) return false;
    }
    return true;
}

static bool load_parts(Cast *cast, int outfit)
{
    int who = outfit_defs[outfit].who;
    RigData *extra = &cast->outfits.rigs[who];
    if (!extra->points) {
        char path[1024];
        snprintf(path,sizeof path,"%sassets/desktop/rigs/%s-outfits.rig",GetApplicationDirectory(),rigs[who]);
        if (!rig_load(extra,path)) TraceLog(LOG_WARNING,"Missing or invalid outfit parts: %s",path);
    }
    return fits(extra,&cast->models[who],&looks[outfit]) &&
           (who == SPONGEBOB || extra->clips[0].count == MEAL_TICKS);
}

static bool dress(const Art *art, int outfit)
{
    Cast *cast = art->cast;
    OutfitArt *o = &cast->outfits;
    const Look *look = &looks[outfit];
    int who = outfit_defs[outfit].who;
    // SpongeBob's own rig has his meal.
    if ((look->vertices || who != SPONGEBOB) && !load_parts(cast,outfit)) return false;
    if (look->sheet && !load(&o->sheet[outfit],look->sheet,0,0)) return false;
    if (who == SPONGEBOB && look->hand.skin.a && !load_wand(&o->detail[outfit],look->hand)) return false;
    if (outfit == OUTFIT_SQUIDWARD_SANTA && !load_grin(&o->detail[outfit],look->pictures[FACE_HAPPY])) return false;
    return load(&o->skin[outfit],look->skin,0,0);
}

void outfit_art_sync(const Art *art, const FirstDay *day)
{
    if (!art->cast) return;
    OutfitArt *o = &art->cast->outfits;
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        int who = outfit_defs[i].who;
        if (!day || !day_present(day,who) || outfit_worn(day,who) != i) take_off(o,i);
        else if (!o->skin[i].id && !o->unusable[i]) {
            o->unusable[i] = !dress(art,i);
            if (o->unusable[i]) take_off(o,i);
        }
    }
    if (day) {
        // A saved walk can resume in the usual clothes. It only needs the motion.
        for (int i = 0; i < OUTFIT_JOB_COUNT; ++i) {
            if (day->outfit_jobs[i].phase != WORK_OUTSIDE) continue;
            int outfit = outfit_job_defs[i].outfit;
            if (!o->unusable[outfit] && !o->rigs[outfit_defs[outfit].who].points)
                o->unusable[outfit] = !load_parts(art->cast,outfit);
        }
        return;
    }
    for (int i = 0; i < OUTFIT_WEARERS; ++i) rig_free(&o->rigs[i]);
    for (int i = 0; i < OUTFIT_COUNT; ++i)
        for (int j = 0; j < FACE_COUNT; ++j) drop(&o->pictures[i][j]);
    *o = (OutfitArt){0};
}

// The pajamas are painted over Squidward's usual shirt.
static int shown(const Game *g, int who)
{
    return who == SQUIDWARD && encounter_pajamas(g) ? -1 : outfit_worn(&g->day,who);
}

Dress resident_dress(const Art *art, const Game *g, int who)
{
    const Cast *cast = art->cast;
    if (!cast) return (Dress){.outfit = -1};
    Dress usual = {.outfit = -1, .skin = cast->skin[who], .wand = cast->wand};
    int i = shown(g,who);
    const OutfitArt *o = &cast->outfits;
    int job = day_outfit_job(&g->day,who);
    if (job >= 0 && g->day.outfit_jobs[job].phase == WORK_OUTSIDE &&
        !o->unusable[outfit_job_defs[job].outfit] && o->rigs[who].clips[1].count)
        usual.walk = &o->rigs[who];
    if (i < 0 || !o->skin[i].id) return usual;
    const Look *look = &looks[i];
    bool bob = who == SPONGEBOB;
    return (Dress){
        .outfit = i, .skin = o->skin[i], .wand = bob && o->detail[i].id ? o->detail[i] : cast->wand,
        .meal = bob ? NULL : &o->rigs[who], .rig = &o->rigs[who], .walk = usual.walk,
        .sheet = look->sheet ? o->sheet[i] : bob ? cast->wand : cast->clarinet,
        .vertex = look->vertex, .vertices = look->vertices, .first = look->first, .end = look->end,
        .hat = look->hat, .grin = bob ? (Texture2D){0} : o->detail[i], .hand = look->hand
    };
}

// On his side he keeps the feet where they are and the hat goes past his head.
static Rectangle lying(const Look *look, Rectangle body)
{
    Picture p = look->pictures[FACE_NORMAL];
    float k = body.width/(p.height-look->crown), length = k*p.height, across = k*p.width;
    return (Rectangle){body.x+body.width-length,body.y+body.height-across,length,across};
}

// The tool belt of the builder is part of a drawing in the usual clothes.
static const Look *visible(const Game *g, int who)
{
    int i = shown(g,who);
    bool building = who == PATRICK && g->day.builder > 0 && !reacting(g,who);
    return i < 0 || building ? NULL : &looks[i];
}

static bool facing_left(const Game *g, int who)
{
    return enjoying_meal(g,who) || lagoon_busy(&g->day,who) ? meal_left(g,who) : encounter_left(g,who);
}

static Rectangle reach(int who, const Look *look, Rectangle body, bool left)
{
    float z = actor_scale(who,body), feet = body.x+body.width*.5f;
    Rectangle r = look->reach;
    float x = left ? -r.x-r.width : r.x;
    return (Rectangle){feet+z*x,body.y+body.height+z*r.y,z*r.width,z*r.height};
}

Rectangle resident_shape_facing(const Game *g, int who, Rectangle body, bool left)
{
    const Look *look = visible(g,who);
    if (!look) return body;
    if (encounter_napping(g,who)) return lying(look,body);
    if (!look->reach.width) return body;
    Rectangle r = reach(who,look,body,left);
    float x = fminf(body.x,r.x), y = fminf(body.y,r.y);
    float right = fmaxf(body.x+body.width,r.x+r.width), bottom = fmaxf(body.y+body.height,r.y+r.height);
    return (Rectangle){x,y,right-x,bottom-y};
}

Rectangle resident_shape(const Game *g, int who, Rectangle body)
{
    return visible(g,who) ? resident_shape_facing(g,who,body,facing_left(g,who)) : body;
}

static bool inside(Rectangle r, Vector2 p, float margin)
{
    return CheckCollisionPointRec(p,(Rectangle){r.x-margin,r.y-margin,r.width+2*margin,r.height+2*margin});
}

bool resident_hit(const Game *g, int who, Rectangle body, Vector2 point, float margin)
{
    const Look *look = visible(g,who);
    if (look && encounter_napping(g,who)) return inside(lying(look,body),point,margin);
    return inside(body,point,margin) ||
           (look && look->reach.width && inside(reach(who,look,body,facing_left(g,who)),point,margin));
}

bool street_hit(const Game *g, const Art *art, int who, Rectangle body, Vector2 point, float margin)
{
    if (!snow_busy(g,who) || !art->cast || !art->cast->snow_body[who].width)
        return resident_hit(g,who,body,point,margin);
    // Keep the ground mark for depth, shadows and timers. Test only the
    // moving body and clothes, never the gap back down to the ground.
    float z = actor_scale(who,body);
    Vector2 p = {(point.x-body.x-body.width*.5f)/z,(point.y-body.y-body.height)/z};
    if (encounter_left(g,who)) p.x = -p.x;
    Rectangle extra = art->cast->snow_outfit[who];
    return inside(art->cast->snow_body[who],p,margin/z) || (extra.width && inside(extra,p,margin/z));
}

static Texture2D picture(const Art *art, int outfit, Face face)
{
    if (!art->cast) return (Texture2D){0};
    if (!looks[outfit].pictures[face].path) face = FACE_NORMAL;
    OutfitArt *o = &art->cast->outfits;
    Picture p = looks[outfit].pictures[face];
    Texture2D *tex = &o->pictures[outfit][face];
    if (!tex->id && !o->unseen[outfit][face])
        o->unseen[outfit][face] = !load(tex,p.path,p.width,p.height);
    return *tex;
}

Texture2D outfit_picture(const Art *art, int outfit)
{
    if (!known(outfit)) return (Texture2D){0};
    Texture2D tex = picture(art,outfit,FACE_NORMAL);
    return tex.id ? tex : art->people[outfit_defs[outfit].who];
}

Texture2D resident_picture(const Art *art, const FirstDay *day, int who, Face face)
{
    int outfit = outfit_worn(day,who);
    Texture2D tex = outfit < 0 ? (Texture2D){0} : picture(art,outfit,face);
    if (tex.id) return tex;
    return face == FACE_NORMAL ? art->people[who] : art->expressions[who][face-1];
}

static bool usual_picture(const Art *art, int who, Texture2D tex)
{
    bool usual = tex.id == art->people[who].id;
    for (int i = 0; i < FACE_COUNT-1; ++i) usual = usual || tex.id == art->expressions[who][i].id;
    return usual || !tex.height;
}

Rectangle picture_frame(const Art *art, int who, Texture2D tex, Rectangle box)
{
    if (usual_picture(art,who,tex)) return box;
    float width = box.height*tex.width/tex.height;
    return (Rectangle){box.x+(box.width-width)*.5f,box.y,width,box.height};
}

Rectangle picture_body(const Art *art, const FirstDay *day, int who, Texture2D tex, Rectangle box)
{
    if (usual_picture(art,who,tex)) return box;
    float height = box.height*tex.height/(tex.height-looks[outfit_worn(day,who)].crown);
    return picture_frame(art,who,tex,(Rectangle){box.x,box.y+box.height-height,box.width,height});
}

Rectangle picture_face(const FirstDay *day, int who)
{
    int outfit = outfit_worn(day,who);
    return outfit < 0 ? (Rectangle){0} : looks[outfit].face;
}
