#include "render/fran.h"

#include <stdio.h>

// Same model units as Stan. Leave room for the outstretched arm in Idle.
enum { CELL = 88, BASE = 80, FINE = 6 };
static const float scale = 11.6f, floor_y[] = {.15f,.23f};

void fran_free(Fran *a)
{
    for (int i = 0; i < FRAN_MOODS; ++i) {
        rig_free(&a->rig[i]);
        if (a->skin[i].id) UnloadTexture(a->skin[i]);
        if (a->portrait[i].id) UnloadRenderTexture(a->portrait[i]);
    }
    if (a->cheer.id) UnloadTexture(a->cheer);
    if (a->sheet.id) UnloadRenderTexture(a->sheet);
    *a = (Fran){0};
}

static bool load_mood(Fran *a, const Art *art, int i)
{
    static const char *const names[] = {"fran","fran-jerk"};
    static const char *const skins[] = {
        "characters/fran/obb/parts/Fran_sketch.png",
        "characters/fran/obb/parts/Fran_sketch_jerk.png"
    };
    char path[1024];
    snprintf(path,sizeof path,"%sassets/desktop/rigs/%s.rig",GetApplicationDirectory(),names[i]);
    RigData *r = &a->rig[i];
    if (!rig_load(r,path) || rig_joint(r,"BN_HAND_L") < 0 || rig_joint(r,"BN_MOUTH") < 0) return false;
    for (int j = 0; j < FRAN_CLIPS; ++j) if (!r->clips[j].count) return false;
    if (!art_upload(&a->skin[i],art_read(skins[i]),skins[i])) return false;

    // Fran_Dialog_Origin.png is missing. Frame the first Idle pose in the
    // same space as Stan's portrait, independently of the live street sheet.
    a->portrait[i] = LoadRenderTexture(332,384);
    if (!IsRenderTextureValid(a->portrait[i])) return false;
    SetTextureFilter(a->portrait[i].texture,TEXTURE_FILTER_BILINEAR);
    pose_sheet(r,r->clips[FRAN_IDLE].frames,a->skin[i],art->cast->cutout,a->portrait[i],
               (Vector2){156,624},(Vector2){96,-96});
    return true;
}

bool fran_load(Fran *a, const Art *art)
{
    const char *cheer = "shared/frames/debrisdeco/HolidayCheer_Origin.png";
    *a = (Fran){0};
    if (load_mood(a,art,FRAN_NORMAL) && load_mood(a,art,FRAN_IRRITABLE) &&
        art_upload(&a->cheer,art_read(cheer),cheer)) {
        a->sheet = LoadRenderTexture(CELL*FINE,CELL*FINE);
        if (IsRenderTextureValid(a->sheet)) {
            SetTextureFilter(a->sheet.texture,TEXTURE_FILTER_BILINEAR);
            return true;
        }
    }
    fran_free(a);
    return false;
}

static Vector2 offset(const RigMatrix *joint, bool left, float floor)
{
    return (Vector2){(left ? -scale : scale)*joint->m[0][3],scale*(floor-joint->m[1][3])};
}

void fran_pose(Fran *a, const Art *art, FranMood mood, FranClip clip, float frame, float weight)
{
    // Both skeletons have twenty joints, but the arm and face indices differ.
    const RigData *r = &a->rig[mood];
    RigMatrix pose[48];
    rig_sample(r,clip,frame,pose);
    if (weight < 1) {
        const RigMatrix *rest = r->clips[FRAN_IDLE].frames;
        for (int i = 0; i < r->bones; ++i)
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 4; ++k)
                    pose[i].m[j][k] = rest[i].m[j][k]+weight*(pose[i].m[j][k]-rest[i].m[j][k]);
    }
    a->hand = offset(&pose[rig_joint(r,"BN_HAND_L")],a->left,floor_y[mood]);
    a->mouth = offset(&pose[rig_joint(r,"BN_MOUTH")],a->left,floor_y[mood]);
    Vector2 origin = {.5f*CELL*FINE,(BASE+scale*floor_y[mood])*FINE};
    pose_sheet(r,pose,a->skin[mood],art->cast->cutout,a->sheet,origin,(Vector2){scale*FINE,-scale*FINE});
}

void draw_fran_portrait(const Art *art, FranMood mood, Rectangle box)
{
    Texture2D t = art->fran->portrait[mood].texture;
    BeginShaderMode(art->cast->resolve);
    DrawTexturePro(t,(Rectangle){0,0,t.width,-t.height},box,(Vector2){0},0,WHITE);
    EndShaderMode();
}

void draw_fran(const Art *art, TownCamera camera, bool mask)
{
    const Fran *a = art->fran;
    Texture2D t = a->sheet.texture;
    Vector2 p = cell_screen(camera,a->position.x,a->position.y);
    float z = zoom_scale(camera.zoom);
    Rectangle src = {0,0,a->left ? -t.width : t.width,-t.height};
    Rectangle dst = {p.x-.5f*CELL*z,p.y-BASE*z,CELL*z,CELL*z};
    if (!mask) BeginShaderMode(art->cast->resolve);
    DrawTexturePro(t,src,dst,(Vector2){0},0,WHITE);
    if (!mask) EndShaderMode();
}
