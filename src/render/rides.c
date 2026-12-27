/* The Glove World rides (HEX-301): supplied models that keep turning.
 *
 * Their parts pass in front of and behind each other, so a frame draws each
 * kind once into a sheet of its own, with its own depth. The finished picture
 * then takes its place in the street like a house. */
#include "render/rides.h"
#include "render/patchy.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>

enum { SS = 3, EDGE = 4 }; // Sheet pixels per pixel at 100% zoom, and the clear rim in the latter.

static const struct {
    const char *name;
    int facings;
    Footprint lot;
    float scale;   // Pixels per unit of the model, which is one cell.
    Vector2 foot;  // The model's point over the middle of the lot.
    Rectangle box; // All parts over the whole loop, in pixels from the middle of the lot.
    float contact;
} rides[RIDE_KINDS] = {
    [FERRIS_WHEEL] = {"ferris-wheel",2,{2,3},93.5f,{-.141f,.2525f},{-70,-200,157,225},.4f},
    [ROLLERCOASTER] = {"rollercoaster",1,{5,5},75,{.305f,.419f},{-134,-267,229,326},.4f}
};

// The wheel's riders rest on the upper edge of a cuff. The gloves are numbered
// in the order they pass the ground. The coaster's car has a rider painted in.
// Points are in the space of their joint.
static const struct { const char *joint; float at[3]; } seats[RIDE_KINDS][RIDE_SEATS] = {
    [FERRIS_WHEEL] = {
        {"BN_HAND3",{-150.7f,117.1f,-116.1f}}, {"BN_HAND4",{-222.6f,152.5f,-38.2f}},
        {"BN_HAND5",{-219,146.1f,-41}}, {"BN_HAND6",{19.5f,133.6f,-4.2f}},
        {"BN_HAND1",{85.3f,117.2f,-.5f}}, {"BN_HAND2",{28.6f,161.8f,1.7f}}
    },
    [ROLLERCOASTER] = {{"BN_CAR",{-41,35.3f,70.6f}}}
};

// Like the cast's, but fine enough to keep the thin wire on the coaster whole.
static const char *const cutout =
    "#version 330\n"
    "in vec2 fragTexCoord;\n"
    "uniform sampler2D texture0; out vec4 finalColor;\n"
    "void main(){ vec4 c=texture(texture0,fragTexCoord); if(c.a < .36) discard; finalColor=vec4(c.rgb,1); }\n";

// The still shadows of the buildings are blurred once. Turning ones take the
// same softness from a small mipmap. Some drivers add the bias below to it.
static const char *const soft =
    "#version 330\n"
    "in vec2 fragTexCoord; in vec4 fragColor;\n"
    "uniform sampler2D texture0; out vec4 finalColor;\n"
    "void main(){ finalColor=vec4(fragColor.rgb,fragColor.a*textureLod(texture0,fragTexCoord,4.2).a); }\n";

bool rides_init(Cast *cast)
{
    cast->ride_cutout = LoadShaderFromMemory(NULL,cutout);
    cast->ride_shadow = LoadShaderFromMemory(NULL,soft);
    if (!IsShaderValid(cast->ride_cutout) || !IsShaderValid(cast->ride_shadow)) return false;
    for (int i = 0; i < RIDE_KINDS; ++i) {
        char path[1024];
        snprintf(path,sizeof path,"%sassets/desktop/rigs/%s.rig",GetApplicationDirectory(),rides[i].name);
        bool ok = rig_load(&cast->rides[i],path);
        for (int j = 0; j < ride_seats(i); ++j) ok = ok && rig_joint(&cast->rides[i],seats[i][j].joint) >= 0;
        if (!ok) {
            TraceLog(LOG_WARNING,"Missing or invalid ride model: %s",path);
            return false;
        }
        Rectangle b = rides[i].box;
        RenderTexture2D *sheet = &cast->ride_sheet[i];
        *sheet = LoadRenderTexture(SS*((int)b.width+2*EDGE),SS*((int)b.height+2*EDGE));
        if (!IsRenderTextureValid(*sheet)) return false;
        GenTextureMipmaps(&sheet->texture);
        SetTextureFilter(sheet->texture,TEXTURE_FILTER_TRILINEAR);
        // The resolve shader averages four samples, so each may be a level sharper.
        rlTextureParameters(sheet->texture.id,RL_TEXTURE_MIPMAP_BIAS_RATIO,-100);
    }
    return true;
}

void rides_free(Cast *cast)
{
    for (int i = 0; i < RIDE_KINDS; ++i) {
        rig_free(&cast->rides[i]);
        if (cast->ride_mask[i].data) UnloadImage(cast->ride_mask[i]);
        if (cast->ride_skin[i].id) UnloadTexture(cast->ride_skin[i]);
        if (cast->ride_sheet[i].id) UnloadRenderTexture(cast->ride_sheet[i]);
    }
    if (cast->ride_cutout.id) UnloadShader(cast->ride_cutout);
    if (cast->ride_shadow.id) UnloadShader(cast->ride_shadow);
}

float ride_frame(const Game *g, const Cast *cast, RideKind kind)
{
    return (float)(g->clock.ticks%cast->rides[kind].clips[0].count+g->clock.remainder);
}

int ride_seats(RideKind kind)
{
    int n = 0;
    while (n < RIDE_SEATS && seats[kind][n].joint) ++n;
    return n;
}

Vector3 ride_seat(const Cast *cast, RideKind kind, int seat, float frame)
{
    const RigData *r = &cast->rides[kind];
    const float *at = seats[kind][seat].at, scale = rides[kind].scale;
    RigMatrix pose[48];
    rig_sample(r,0,frame,pose);
    const RigMatrix *joint = &pose[rig_joint(r,seats[kind][seat].joint)];
    float p[3];
    for (int i = 0; i < 3; ++i) {
        const float *row = joint->m[i];
        p[i] = row[0]*at[0]+row[1]*at[1]+row[2]*at[2]+row[3];
    }
    return (Vector3){scale*(p[0]-rides[kind].foot.x),scale*(rides[kind].foot.y-p[1]),p[2]};
}

// A ride out of view can still throw its shadow into it.
static bool near_view(const Game *g, const Ride *ride)
{
    Rectangle b = ride_box(g,ride);
    float reach = b.width+b.height;
    return CheckCollisionRecs((Rectangle){b.x-reach,b.y-reach,b.width+2*reach,b.height+2*reach},view_bounds());
}

void pose_rides(const Game *g, const Art *art)
{
    if (g->mode != STORY && !g->elsewhere) return;
    Cast *cast = art->cast;
    bool seen[RIDE_KINDS] = {false};
    for (int i = 0; g->elsewhere && i < g->elsewhere->thing_count; ++i) {
        if (g->elsewhere->things[i].kind != PATCHY_RIDE) continue;
        const Ride *ride = patchy_ride(&g->elsewhere->things[i]);
        seen[ride->kind] = seen[ride->kind] || near_view(g,ride);
    }
    for (size_t i = 0, n = city_ride_count(g->city); i < n; ++i) {
        const Ride *ride = city_ride(g->city,i);
        seen[ride->kind] = seen[ride->kind] || near_view(g,ride);
    }
    for (int i = 0; i < RIDE_KINDS; ++i) {
        if (!seen[i]) continue;
        float scale = SS*rides[i].scale;
        Vector2 origin = {SS*(EDGE-rides[i].box.x)-scale*rides[i].foot.x,
                          SS*(EDGE-rides[i].box.y)+scale*rides[i].foot.y};
        pose_rig(&cast->rides[i],ride_frame(g,cast,i),cast->ride_skin[i],cast->ride_cutout,cast->ride_sheet[i],
                 origin,scale);
        GenTextureMipmaps(&cast->ride_sheet[i].texture);
    }
}

Footprint ride_lot(RideKind kind, int facing) { return oriented(rides[kind].lot,facing); }

int ride_facings(RideKind kind) { return rides[kind].facings; }

float ride_contact(RideKind kind) { return rides[kind].contact; }

Vector2 ride_ground(const Game *g, const Ride *ride)
{
    Footprint f = ride_lot(ride->kind,ride->facing);
    return cell_screen(g->camera,ride->at.x+(f.w-1)*.5,ride->at.y+(f.h-1)*.5);
}

static Rectangle local_box(const Ride *ride)
{
    Rectangle b = rides[ride->kind].box;
    if (ride->facing & 1) b.x = -b.x-b.width;
    return b;
}

Rectangle ride_box(const Game *g, const Ride *ride)
{
    Rectangle b = local_box(ride);
    Vector2 ground = ride_ground(g,ride);
    float z = zoom_scale(g->camera.zoom);
    return (Rectangle){ground.x+z*b.x,ground.y+z*b.y,z*b.width,z*b.height};
}

// Match the cutout shader's linearly filtered alpha, clamped at the skin edges.
static bool painted(Image mask, float u, float v)
{
    float x = fminf(mask.width-1,fmaxf(0,u*mask.width-.5f));
    float y = fminf(mask.height-1,fmaxf(0,v*mask.height-.5f));
    int x0 = (int)x, y0 = (int)y;
    int x1 = x0+1 < mask.width ? x0+1 : x0, y1 = y0+1 < mask.height ? y0+1 : y0;
    float dx = x-x0, dy = y-y0;
    float top = (1-dx)*GetImageColor(mask,x0,y0).a+dx*GetImageColor(mask,x1,y0).a;
    float bottom = (1-dx)*GetImageColor(mask,x0,y1).a+dx*GetImageColor(mask,x1,y1).a;
    return (1-dy)*top+dy*bottom >= .36f*255;
}

// Pick the posed triangles, including gaps in each painted part. Input can
// precede the first draw, so use the same pose without reading the GPU sheet.
bool ride_hit(const Game *g, const Art *art, const Ride *ride, Vector2 point)
{
    const Cast *cast = art->cast;
    RideKind kind = ride->kind;
    if (!cast || !cast->ride_mask[kind].data || !CheckCollisionPointRec(point,ride_box(g,ride))) return false;
    Image mask = cast->ride_mask[kind];
    const RigData *r = &cast->rides[kind];
    Vector2 foot = ride_ground(g,ride);
    float scale = rides[kind].scale*zoom_scale(g->camera.zoom);
    if (ride->facing & 1) point.x = 2*foot.x-point.x;
    Vector2 origin = {foot.x-scale*rides[kind].foot.x,foot.y+scale*rides[kind].foot.y};
    Vector3 points[2048];
    rig_points(r,ride_frame(g,cast,kind),origin,scale,points);
    for (int i = 0; i < r->body_triangles; ++i) {
        const uint16_t *idx = r->indices+3*i;
        Vector3 a = points[idx[0]], b = points[idx[1]], c = points[idx[2]];
        float det = (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
        if (!det) continue;
        float x = point.x-a.x, y = point.y-a.y;
        float v = (x*(c.y-a.y)-y*(c.x-a.x))/det;
        float w = (y*(b.x-a.x)-x*(b.y-a.y))/det;
        if (v < 0 || w < 0 || v+w > 1) continue;
        const float *s = r->points[idx[0]].uv, *t = r->points[idx[1]].uv, *u = r->points[idx[2]].uv;
        float tx = s[0]*(1-v-w)+t[0]*v+u[0]*w, ty = s[1]*(1-v-w)+t[1]*v+u[1]*w;
        if (painted(mask,tx,ty)) return true;
    }
    return false;
}

static Rectangle sheet_frame(Texture2D sheet, int facing)
{
    return (Rectangle){0,0,facing & 1 ? -sheet.width : sheet.width,-sheet.height};
}

void draw_ride(const Art *art, const Ride *ride, Rectangle box, bool mask)
{
    Texture2D sheet = art->cast->ride_sheet[ride->kind].texture;
    float edge = EDGE*box.width/rides[ride->kind].box.width;
    Rectangle dst = {box.x-edge,box.y-edge,box.width+2*edge,box.height+2*edge};
    if (!mask) BeginShaderMode(art->cast->resolve);
    DrawTexturePro(sheet,sheet_frame(sheet,ride->facing),dst,(Vector2){0},0,WHITE);
    if (!mask) EndShaderMode();
}

void draw_ride_shadow(const Art *art, const Ride *ride, Vector2 foot, Vector2 dir, float height, float length, Color tint)
{
    Texture2D sheet = art->cast->ride_sheet[ride->kind].texture;
    Rectangle b = local_box(ride);
    float x = height/-b.y, y = length/-b.y;
    Rectangle dst = {0,0,x*(b.width+2*EDGE),y*(b.height+2*EDGE)};
    BeginShaderMode(art->cast->ride_shadow);
    rlPushMatrix();
    rlTranslatef(foot.x,foot.y,0);
    rlScalef(1,.5f,1);
    DrawTexturePro(sheet,sheet_frame(sheet,ride->facing),dst,(Vector2){x*(EDGE-b.x),y*(EDGE-b.y)},
                   atan2f(dir.x,-dir.y)*RAD2DEG,tint);
    rlPopMatrix();
    EndShaderMode();
}
