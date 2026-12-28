/* HEX-793. Only BN_DOOR moves. Resolve both sides and the thin edge in
 * the model's depth buffer before the street treats it as one sprite. */
#include "render/smitty.h"

#include <rlgl.h>
#include <stdio.h>

enum { SS = 2 }; // Supersample the thin edge as the lid turns through profile.

static int slot(const Game *g, Object o)
{
    for (int i = 0; i < SMITTY_COPIES; ++i)
        if (g->smitty[i].until > g->clock.ticks && g->smitty[i].at.x == o.x && g->smitty[i].at.y == o.y)
            return i;
    return -1;
}

bool smitty_open(Game *g, int index)
{
    if (index < 0 || index >= g->town.count || g->tool != BROWSE || g->panel != NO_PANEL) return false;
    Object o = g->town.objects[index];
    if (o.kind != SMITTY_COFFIN || slot(g,o) >= 0) return false;
    for (int i = 0; i < SMITTY_COPIES; ++i) {
        if (g->smitty[i].until > g->clock.ticks) continue;
        g->smitty[i].at = (Cell){o.x,o.y};
        g->smitty[i].until = g->clock.ticks+SMITTY_TICKS;
        return true;
    }
    return false;
}

// Moves and their undo keep the index. Removal shifts the array, so in
// that case follow the occupied cell. Undoing a removal restores a shut lid.
void smitty_edit(Game *g, const Town *next)
{
    for (int i = 0; i < SMITTY_COPIES; ++i) {
        if (g->smitty[i].until <= g->clock.ticks) continue;
        const Town *lookup = next->count == g->town.count ? &g->town : next;
        int j = town_at(lookup,footprints,g->smitty[i].at);
        if (j < 0 || next->objects[j].kind != SMITTY_COFFIN) g->smitty[i].until = 0;
        else g->smitty[i].at = (Cell){next->objects[j].x,next->objects[j].y};
    }
}

static void render(Cast *cast, SmittyPose *p, int tick, int facing)
{
    RigMatrix pose[48];
    Vector3 points[2048];
    rig_sample(&cast->smitty,0,tick,pose);
    begin_sheet(p->sheet,cast->cutout);
    // Fit the supplied upright to its portrait. Positive Y here puts the
    // texture in ordinary sprite orientation, including the CPU pick mask.
    draw_rig(&cast->smitty,pose,cast->smitty_skin[facing],(Vector2){215*SS,34*SS},(Vector2){-58*SS,64*SS},points);
    EndShaderMode();
    end_sheet();
    GenTextureMipmaps(&p->sheet.texture);
    if (p->mask.data) UnloadImage(p->mask);
    p->mask = (Image){0};
    p->tick = tick;
    p->facing = facing;
}

bool smitty_init(Art *art, Image skin)
{
    Cast *cast = art->cast;
    if (!cast || !skin.data || skin.width != 256 || skin.height != 256 ||
        skin.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) return false;
    char path[1024];
    snprintf(path,sizeof path,"%sassets/desktop/rigs/smitty.rig",GetApplicationDirectory());
    RigData *r = &cast->smitty;
    if (!rig_load(r,path) || r->vertices != 32 || r->triangles != 28 || r->clips[0].count != SMITTY_TICKS ||
        r->bones != 2 || rig_joint(r,"BN_ROOT") != 0 || rig_joint(r,"BN_DOOR") != 1) return false;
    // Both lid islands are solid wood out to their polygon edges. The UV
    // seams sample the atlas gutters; keep the loader's nearest edge color
    // there instead of punching pinholes in the lid. Leave the body alone.
    for (int y = 0; y < 256; ++y)
        for (int x = y < 170 ? 150 : 130; x < 256; ++x)
            ((Color *)skin.data)[y*256+x].a = 255;
    for (int i = 0; i < 2; ++i) {
        // Reflect the red #1 alone within the white cap before the map flip.
        if (i) {
            for (int y = 56; y <= 68; ++y) {
                Color *row = (Color *)skin.data+y*256;
                for (int x = 79; x < 88; ++x) {
                    int other = 175-x;
                    if (row[x].r <= row[x].g+8 && row[other].r <= row[other].g+8) continue;
                    Color swap = row[x];
                    row[x] = row[other];
                    row[other] = swap;
                }
            }
        }
        Texture2D tex = LoadTextureFromImage(skin);
        if (!IsTextureValid(tex)) return false;
        SetTextureFilter(tex,TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(tex,TEXTURE_WRAP_CLAMP);
        cast->smitty_skin[i] = tex;
    }
    for (int i = 0; i < SMITTY_COPIES; ++i) {
        RenderTexture2D *sheet = &cast->coffin[i].sheet;
        *sheet = LoadRenderTexture(384*SS,288*SS);
        if (!IsRenderTextureValid(*sheet)) return false;
        GenTextureMipmaps(&sheet->texture);
        SetTextureFilter(sheet->texture,TEXTURE_FILTER_TRILINEAR);
        rlTextureParameters(sheet->texture.id,RL_TEXTURE_MIPMAP_BIAS_RATIO,-50);
    }
    // Idle instances and placement previews share a single closed frame.
    render(cast,&cast->coffin[0],0,0);
    art->masks[SMITTY_COFFIN] = LoadImageFromTexture(cast->coffin[0].sheet.texture);
    return IsImageValid(art->masks[SMITTY_COFFIN]);
}

void smitty_free(Cast *cast)
{
    rig_free(&cast->smitty);
    for (int i = 0; i < 2; ++i)
        if (cast->smitty_skin[i].id) UnloadTexture(cast->smitty_skin[i]);
    for (int i = 0; i < SMITTY_COPIES; ++i) {
        SmittyPose *p = &cast->coffin[i];
        if (p->mask.data) UnloadImage(p->mask);
        if (p->sheet.id) UnloadRenderTexture(p->sheet);
    }
}

void pose_smitty(const Game *g, const Art *art)
{
    for (int i = 0; i < SMITTY_COPIES; ++i) {
        if (g->smitty[i].until <= g->clock.ticks) continue;
        int j = town_at(&g->town,footprints,g->smitty[i].at);
        if (j < 0 || g->town.objects[j].kind != SMITTY_COFFIN) continue;
        int tick = SMITTY_TICKS-(int)(g->smitty[i].until-g->clock.ticks);
        int facing = (g->moving == j ? g->preview_flipped : g->town.flipped[j]) & 1;
        SmittyPose *p = &art->cast->coffin[i];
        if (tick > 0 && (p->tick != tick || p->facing != facing))
            render(art->cast,p,tick,facing);
    }
}

SmittyPose *smitty_pose(const Game *g, const Art *art, Object o)
{
    int i = slot(g,o);
    if (i < 0 || !art->cast) return NULL;
    SmittyPose *p = &art->cast->coffin[i];
    return p->tick && g->smitty[i].until-g->clock.ticks == (unsigned)(SMITTY_TICKS-p->tick) ? p : NULL;
}

const Image *smitty_mask(const Game *g, const Art *art, Object o)
{
    SmittyPose *p = smitty_pose(g,art,o);
    if (!p) return &art->masks[SMITTY_COFFIN];
    // Only read back a pose when a pointer or a light actually tests it.
    if (!p->mask.data) p->mask = LoadImageFromTexture(p->sheet.texture);
    return &p->mask;
}
