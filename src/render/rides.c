/* The Glove World rides (HEX-301): supplied models that keep turning.
 *
 * Their parts pass in front of and behind each other, so a frame draws each
 * kind once into a sheet of its own, with its own depth. The finished picture
 * then takes its place in the street like a house. Whoever sits in a glove of
 * the wheel is part of it. */
#include "render/rides.h"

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
    Rectangle box; // All parts and riders over the whole loop, in pixels from the middle of the lot.
    float contact;
    Rectangle bare; // The box without riders.
} rides[RIDE_KINDS] = {
    [FERRIS_WHEEL] = {"ferris-wheel",2,{2,3},93.5f,{-.141f,.2525f},{-100,-239,208,264},.302f,{-70,-200,157,225}},
    [ROLLERCOASTER] = {"rollercoaster",1,{5,5},75,{.305f,.419f},{-134,-267,229,326},.4f,{-134,-267,229,326}}
};

// The wheel's riders rest on the upper edge of a cuff. The gloves are numbered
// in the order they pass the ground, each lowest at its own frame of the clip.
// The coaster's car has a rider painted in. Points are in the space of their joint.
static const struct { const char *joint; float at[3]; int low; } seats[RIDE_KINDS][RIDE_SEATS] = {
    [FERRIS_WHEEL] = {
        {"BN_HAND3",{-150.7f,117.1f,-116.1f},1}, {"BN_HAND4",{-222.6f,152.5f,-38.2f},19},
        {"BN_HAND5",{-219,146.1f,-41},41}, {"BN_HAND6",{19.5f,133.6f,-4.2f},60},
        {"BN_HAND1",{85.3f,117.2f,-.5f},83}, {"BN_HAND2",{28.6f,161.8f,1.7f},100}
    },
    [ROLLERCOASTER] = {{"BN_CAR",{-41,35.3f,70.6f},0}}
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

enum { HOP = 8 }; // Ticks it takes to get on or off.

// The wheel's visitor. All times are ticks of the town's clock: at 20x the
// countdown runs faster than the wheel, so it can't tell the glove by itself.
static struct {
    CityId ride; // 0 while nobody is aboard.
    int who, seat;
    double since, off; // When they came, and when they have left the glove.
    float shown;       // 0 to 1 while they get on, and back while they get off.
    Rectangle extra;
} trip;

void reset_ride_pose(void)
{
    trip.ride = 0;
    trip.shown = 0;
    trip.extra = (Rectangle){0};
}

static float ramp(double ticks) { return (float)fmin(1,fmax(0,ticks/HOP)); }

// When a glove next reaches the ground, from some moment on.
static double lowest(int seat, double from, int turn)
{
    double wait = fmod(seats[FERRIS_WHEEL][seat].low-from,turn);
    return from+wait+(wait < 0 ? turn : 0);
}

// They take the first glove that comes by, and leave it on its last time round.
// The doorstep fades them out before the ride begins, and in after it ends.
static void follow(const Game *g, const Ride *ride, int turn)
{
    const double speed = g->fast ? 20 : 1, ticks = g->clock.ticks, now = ticks+g->clock.remainder;
    const double end = ticks+ride->ticks/speed;
    // A town just loaded, or slowed down after they had left early.
    const bool early = trip.ride && now > trip.off && end > now+2*turn;
    if (trip.ride != ride->id || trip.who != ride->visitor || now < trip.since || early) {
        trip.ride = ride->id;
        trip.who = ride->visitor;
        trip.since = early ? now : ticks-(RIDE_TICKS-ride->ticks)/speed;
        trip.off = INFINITY;
        trip.shown = 0;
    }
    double on = INFINITY;
    for (int i = 0; i < RIDE_SEATS; ++i) {
        double low = lowest(i,trip.since+HOP,turn);
        if (low < on) on = low, trip.seat = i;
    }
    if (now < trip.off-HOP) {
        trip.off = on+turn*floor((end-on)/turn);
        if (trip.off < now+HOP && trip.shown > 0) trip.off = end; // Sped up: no time for another turn.
    }
    trip.shown = ramp(now-on+HOP)*ramp(trip.off-now);
}

static void pose_ride(const Cast *cast, RideKind kind, const RigData *r, float frame)
{
    const Rectangle box = rides[kind].box;
    const float scale = SS*rides[kind].scale;
    Vector2 origin = {SS*(EDGE-box.x)-scale*rides[kind].foot.x,SS*(EDGE-box.y)+scale*rides[kind].foot.y};
    pose_rig(r,frame,cast->ride_skin[kind],cast->ride_cutout,cast->ride_sheet[kind],origin,scale);
}

// Only the front ring and the front legs with the cap of the hub pass in front
// of a rider: flat cards at a depth of .57 and .54. The spokes stay behind .47.
// The gloves lean through all of these, so take them out of the depth. They are
// the rig's last triangles, two each.
static void pose_visitor(const Game *g, const Art *art, float frame)
{
    const Cast *cast = art->cast;
    const Rectangle box = rides[FERRIS_WHEEL].box;
    RigData bare = cast->rides[FERRIS_WHEEL];
    bare.body_triangles -= 2*RIDE_SEATS;
    rlColorMask(false,false,false,false);
    pose_ride(cast,FERRIS_WHEEL,&bare,frame);
    rlColorMask(true,true,true,true);
    Vector3 seat = ride_seat(cast,FERRIS_WHEEL,trip.seat,frame);
    seat = (Vector3){SS*(EDGE-box.x+seat.x),SS*(EDGE-box.y+seat.y+3),.5f}; // 3 px deep in the cuff.
    trip.extra = seat_rider(g,art,trip.who,cast->ride_sheet[FERRIS_WHEEL],seat,trip.shown);
}

// A ride out of view can still throw its shadow into it.
static bool near_view(const Game *g, const Ride *ride)
{
    Rectangle b = ride_box(g,ride);
    float reach = b.width+b.height;
    return CheckCollisionRecs((Rectangle){b.x-reach,b.y-reach,b.width+2*reach,b.height+2*reach},view_bounds());
}

// Before a ride stands in town, the menu and the preview already show it.
static bool on_display(const Game *g, RideKind kind)
{
    if (g->panel == BUILD_PANEL) return g->build_page == RIDES_PAGE;
    return (placing_ride(g) || g->panel == RIDE_PANEL) && g->ride_kind == kind;
}

void pose_rides(const Game *g, const Art *art)
{
    if (g->mode != STORY) return;
    Cast *cast = art->cast;
    bool seen[RIDE_KINDS] = {false};
    const Ride *taken = NULL;
    for (size_t i = 0, n = city_ride_count(g->city); i < n; ++i) {
        const Ride *ride = city_ride(g->city,i);
        seen[ride->kind] = seen[ride->kind] || near_view(g,ride);
        if (ride->kind == FERRIS_WHEEL && ride->phase == RIDE_ABOARD) taken = ride;
    }
    if (taken) follow(g,taken,cast->rides[FERRIS_WHEEL].clips[0].count);
    else reset_ride_pose();
    for (int i = 0; i < RIDE_KINDS; ++i) {
        if (!seen[i] && !on_display(g,i)) continue;
        const float frame = ride_frame(g,cast,i);
        pose_ride(cast,i,&cast->rides[i],frame);
        if (i == FERRIS_WHEEL && trip.shown > 0) pose_visitor(g,art,frame);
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

// The wheel gets smaller while somebody is aboard, to make room for their head.
Rectangle ride_fit(RideKind kind, int facing, Rectangle area)
{
    const Rectangle a = rides[kind].bare, b = rides[kind].box;
    const float t = kind == FERRIS_WHEEL ? trip.shown : 0;
    const Rectangle seen = {a.x+t*(b.x-a.x),a.y+t*(b.y-a.y),a.width+t*(b.width-a.width),a.height+t*(b.height-a.height)};
    const float scale = fminf(area.width/seen.width,area.height/seen.height);
    float x = scale*(b.x-seen.x-.5f*seen.width);
    if (facing & 1) x = -x-scale*b.width;
    return (Rectangle){area.x+.5f*area.width+x,area.y+.5f*area.height+scale*(b.y-seen.y-.5f*seen.height),
                       scale*b.width,scale*b.height};
}

static Rectangle sheet_frame(Texture2D sheet, int facing)
{
    return (Rectangle){0,0,facing & 1 ? -sheet.width : sheet.width,-sheet.height};
}

// Around everything that moves, in pixels from the middle of the lot.
static const Vector2 outline[RIDE_KINDS][10] = {
    {{-63,-141},{-36,-184},{8,-198},{60,-165},{81,-103},{77,-67},{56,-8},{-6,23},{-59,-7},{-67,-102}},
    {{-129,-92},{-86,-229},{-22,-262},{37,-230},{88,-113},{86,-10},{78,41},{44,56},{-85,11},{-102,-9}}
};

bool ride_hit(const Game *g, const Art *art, const Ride *ride, Vector2 point)
{
    const Vector2 ground = ride_ground(g,ride);
    const float z = zoom_scale(g->camera.zoom);
    const Vector2 p = {(point.x-ground.x)/z*(ride->facing & 1 ? -1 : 1),(point.y-ground.y)/z};
    if (CheckCollisionPointPoly(p,outline[ride->kind],10)) return true;
    if (trip.ride != ride->id || trip.shown <= 0) return false;
    // Their head may stick out.
    const Vector3 seat = ride_seat(art->cast,ride->kind,trip.seat,ride_frame(g,art->cast,ride->kind));
    return CheckCollisionPointRec(p,(Rectangle){seat.x-28,seat.y-72,56,75}) ||
           CheckCollisionPointRec((Vector2){p.x-seat.x,p.y-seat.y-3},trip.extra);
}

void draw_ride(const Art *art, const Ride *ride, Rectangle box, bool mask, Color tint)
{
    Texture2D sheet = art->cast->ride_sheet[ride->kind].texture;
    float edge = EDGE*box.width/rides[ride->kind].box.width;
    Rectangle dst = {box.x-edge,box.y-edge,box.width+2*edge,box.height+2*edge};
    if (!mask) BeginShaderMode(art->cast->resolve);
    DrawTexturePro(sheet,sheet_frame(sheet,ride->facing),dst,(Vector2){0},0,tint);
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
