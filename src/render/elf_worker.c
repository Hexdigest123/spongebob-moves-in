#include "render/elf_worker.h"

#include <stdio.h>

// Same model scale as Stan and Fran. Reserve headroom for the leap in Cheer.
enum { CELL = 112, BASE = 102, FINE = 6 };
static const float scale = 11.6f;

static void release_appearance(ElfAppearance *look)
{
    for (int i = 0; i < ELF_MOODS; ++i) {
        rig_free(&look->rig[i]);
        if (look->skin[i].id) UnloadTexture(look->skin[i]);
    }
}

void elf_workers_free(ElfWorkers *crew)
{
    for (int i = 0; i < ELF_WORKERS; ++i)
        if (crew->actor[i].sheet.id) UnloadRenderTexture(crew->actor[i].sheet);
    release_appearance(&crew->male);
    release_appearance(&crew->female);
    if (crew->portrait.id) UnloadRenderTexture(crew->portrait);
    *crew = (ElfWorkers){0};
}

static bool canvas(RenderTexture2D *out, int width, int height)
{
    *out = LoadRenderTexture(width,height);
    if (!IsRenderTextureValid(*out)) return false;
    SetTextureFilter(out->texture,TEXTURE_FILTER_BILINEAR);
    return true;
}

static bool load_mood(ElfAppearance *look, ElfMood mood, const char *name, const char *skin)
{
    char path[1024];
    snprintf(path,sizeof path,"%sassets/desktop/rigs/%s.rig",GetApplicationDirectory(),name);
    RigData *r = &look->rig[mood];
    if (!rig_load(r,path) || rig_joint(r,"BN_HAND_L") < 0 || rig_joint(r,"BN_MOUTH") < 0) return false;
    for (int i = 0; i < ELF_CLIPS; ++i) if (!r->clips[i].count) return false;
    return art_upload(&look->skin[mood],art_read(skin),skin);
}

bool elf_workers_load(ElfWorkers *pair, const Art *art)
{
    *pair = (ElfWorkers){0};
    bool ok = load_mood(&pair->male,ELF_NORMAL,"elf-worker",
                        "characters/elf-worker/obb/parts/ChristmasElfJerk.png") &&
              load_mood(&pair->male,ELF_IRRITABLE,"elf-worker-jerk",
                        "characters/elf-worker/obb/parts/ChristmasElfJerk_Jerk.png");
    for (int i = 0; ok && i < ELF_PAIR_SIZE; ++i)
        ok = canvas(&pair->actor[i].sheet,CELL*FINE,CELL*FINE);
    if (!ok || !canvas(&pair->portrait,332,384)) {
        elf_workers_free(pair);
        return false;
    }
    // Portrait_ChristmasElf_Jerky.png is absent. Use the worker's own
    // irritable pose in Stan's dialogue bounds, independent of both actors.
    const RigData *r = &pair->male.rig[ELF_IRRITABLE];
    pose_sheet(r,r->clips[ELF_IDLE].frames,pair->male.skin[ELF_IRRITABLE],art->cast->cutout,
               pair->portrait,(Vector2){150,468},(Vector2){62,-62});
    return true;
}

bool elf_crew_load(ElfWorkers *crew, const Art *art)
{
    if (!elf_workers_load(crew,art)) return false;
    if (load_mood(&crew->female,ELF_NORMAL,"elf-worker-female",
                  "characters/elf-worker-female/obb/parts/ChristmasFemaleElf_Origin.png") &&
        load_mood(&crew->female,ELF_IRRITABLE,"elf-worker-female-jerk",
                  "characters/elf-worker-female/obb/parts/ChristmasFemaleElfJerk_Origin.png") &&
        canvas(&crew->actor[ELF_3047].sheet,CELL*FINE,CELL*FINE) &&
        canvas(&crew->actor[ELF_3050].sheet,CELL*FINE,CELL*FINE)) return true;
    elf_workers_free(crew);
    return false;
}

const ElfAppearance *elf_appearance(const ElfWorkers *crew, ElfSlot slot)
{
    return slot == ELF_3047 || slot == ELF_3050 ? &crew->female : &crew->male;
}

static Vector2 offset(const RigMatrix *joint, bool left)
{
    return (Vector2){(left ? -scale : scale)*joint->m[0][3],-scale*joint->m[1][3]};
}

void elf_worker_pose(ElfWorkers *pair, const Art *art, ElfSlot slot, ElfClip clip, float frame)
{
    ElfWorker *a = &pair->actor[slot];
    const ElfAppearance *look = elf_appearance(pair,slot);
    const RigData *r = &look->rig[a->mood];
    RigMatrix pose[48];
    rig_sample(r,clip,frame,pose);
    a->hand = offset(&pose[rig_joint(r,"BN_HAND_L")],a->left);
    a->mouth = offset(&pose[rig_joint(r,"BN_MOUTH")],a->left);
    Vector2 origin = {.5f*CELL*FINE,BASE*FINE};
    pose_sheet(r,pose,look->skin[a->mood],art->cast->cutout,a->sheet,origin,(Vector2){scale*FINE,-scale*FINE});
}

void draw_elf_worker(const Art *art, TownCamera camera, ElfSlot slot, bool mask)
{
    const ElfWorker *a = &art->workers->actor[slot];
    Texture2D t = a->sheet.texture;
    Vector2 p = cell_screen(camera,a->position.x,a->position.y);
    float z = zoom_scale(camera.zoom);
    Rectangle src = {0,0,a->left ? -t.width : t.width,-t.height};
    Rectangle dst = {p.x-.5f*CELL*z,p.y-BASE*z,CELL*z,CELL*z};
    if (!mask) BeginShaderMode(art->cast->resolve);
    DrawTexturePro(t,src,dst,(Vector2){0},0,WHITE);
    if (!mask) EndShaderMode();
}

void draw_elf_portrait(const Art *art, Rectangle box)
{
    Texture2D t = art->workers->portrait.texture;
    BeginShaderMode(art->cast->resolve);
    DrawTexturePro(t,(Rectangle){0,0,t.width,-t.height},box,(Vector2){0},0,WHITE);
    EndShaderMode();
}
