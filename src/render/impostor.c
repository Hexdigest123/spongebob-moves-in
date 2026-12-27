#include "render/impostor.h"

#include <stdio.h>

// Idle spans 12.62 model units. Match SpongeBob's 68 px standing height.
// Leave space for the raised hands and the last jump of Cheer.
enum { CELL = 112, BASE = 94, FINE = 4 };
static const float scale = 5.4f, floor_y = .1f;

void impostor_free(Impostor *a)
{
    rig_free(&a->rig);
    if (a->skin.id) UnloadTexture(a->skin);
    if (a->portrait.id) UnloadTexture(a->portrait);
    if (a->sheet.id) UnloadRenderTexture(a->sheet);
    *a = (Impostor){0};
}

bool impostor_load(Impostor *a)
{
    const char *skin = "characters/mecha-spongebob/obb/parts/MechaSpongeBob.png";
    const char *portrait = "characters/mecha-spongebob/frames/debrisdeco/MechaSpongeBobPortrait.png";
    char path[1024];
    snprintf(path,sizeof path,"%sassets/desktop/rigs/mecha-spongebob.rig",GetApplicationDirectory());
    *a = (Impostor){0};
    if (!rig_load(&a->rig,path)) return false;
    bool ok = rig_joint(&a->rig,"BN_SHOULDER_L") >= 0 && rig_joint(&a->rig,"BN_HAND_R") >= 0;
    for (int i = 0; i < MECHA_CLIPS; ++i) ok = ok && a->rig.clips[i].count > 0;
    if (ok && art_upload(&a->skin,art_read(skin),skin) &&
        art_upload(&a->portrait,art_read(portrait),portrait)) {
        a->sheet = LoadRenderTexture(CELL*FINE,CELL*FINE);
        if (IsRenderTextureValid(a->sheet)) {
            SetTextureFilter(a->sheet.texture,TEXTURE_FILTER_BILINEAR);
            return true;
        }
    }
    impostor_free(a);
    return false;
}

static Vector2 joint(const Impostor *a, const RigMatrix *pose, const char *name)
{
    const RigMatrix *m = &pose[rig_joint(&a->rig,name)];
    return (Vector2){(a->left ? -scale : scale)*m->m[0][3],scale*(floor_y-m->m[1][3])};
}

void impostor_pose(Impostor *a, const Art *art, MechaClip clip, float frame, float weight)
{
    RigMatrix pose[48];
    rig_sample(&a->rig,clip,frame,pose);
    if (weight < 1) {
        const RigMatrix *rest = a->rig.clips[MECHA_IDLE].frames;
        for (int i = 0; i < a->rig.bones; ++i)
            for (int j = 0; j < 12; ++j) {
                float start = rest[i].m[j/4][j%4];
                pose[i].m[j/4][j%4] = start+weight*(pose[i].m[j/4][j%4]-start);
            }
    }
    a->shoulder = joint(a,pose,"BN_SHOULDER_L");
    a->hand = joint(a,pose,"BN_HAND_R");
    Vector2 origin = {.5f*CELL*FINE,(BASE+scale*floor_y)*FINE};
    pose_sheet(&a->rig,pose,a->skin,art->cast->cutout,a->sheet,origin,(Vector2){scale*FINE,-scale*FINE});
}

Vector2 impostor_point(const Impostor *a, TownCamera camera, Vector2 offset)
{
    Vector2 p = cell_screen(camera,a->position.x,a->position.y);
    float z = zoom_scale(camera.zoom);
    return (Vector2){p.x+z*offset.x,p.y+z*offset.y};
}

bool impostor_shoulder(const Impostor *a, TownCamera camera, Vector2 point)
{
    return CheckCollisionPointCircle(point,impostor_point(a,camera,a->shoulder),8*zoom_scale(camera.zoom));
}

void draw_impostor(const Art *art, TownCamera camera, bool mask)
{
    const Impostor *a = art->impostor;
    Texture2D t = a->sheet.texture;
    Vector2 p = impostor_point(a,camera,(Vector2){-CELL*.5f,-BASE});
    float size = CELL*zoom_scale(camera.zoom);
    Rectangle src = {0,0,a->left ? -t.width : t.width,-t.height};
    if (!mask) BeginShaderMode(art->cast->resolve);
    DrawTexturePro(t,src,(Rectangle){p.x,p.y,size,size},(Vector2){0},0,WHITE);
    if (!mask) EndShaderMode();
}
