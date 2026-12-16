#include "game.h"
#include "render/lighting.h"
#include "render/shadows.h"

#include <math.h>
#include <rlgl.h>

enum { NAP = 6*SIM_HZ, HELLO_AT = 8, REPLY_AT = 44 };

static int actor(const Encounters *e)
{
    switch (e->kind) {
    case STREET_NAP: return PATRICK;
    case GIANT_BUBBLE: return SPONGEBOB;
    case STREET_STUMBLE:
    case STREET_JIG:
    case STREET_HELLO: return e->lead;
    case NET_COMPLAINT:
    case PARTY_COMPLAINT: return SQUIDWARD;
    default: return -1;
    }
}

static bool free_to_act(const Game *g, int who)
{
    return (unsigned)who < RESIDENT_COUNT && resident_available(g,who) && !g->day.visits[who] &&
           (who != SQUIDWARD || !g->clarinet_left) &&
           g->walkers[who].phase == STROLL && !day_working(&g->day,who) &&
           day_trip(&g->day,who) < 0 && !enjoying_meal(g,who) &&
           !(g->focus_left > 0 && g->focus_who == who);
}

// Patrick can be in the middle of a town trip or passing a friend on one.
// The original trip may finish while the animation is playing at 20x.
static bool net_partner(const Game *g)
{
    const Walker *w = &g->walkers[PATRICK];
    return resident_available(g,PATRICK) && !g->day.visits[PATRICK] &&
           !day_working(&g->day,PATRICK) && !enjoying_meal(g,PATRICK) &&
           (w->phase == STROLL || w->phase == FISHING) &&
           !w->offsite && !w->at_work && !w->lifting &&
           !(g->focus_left > 0 && g->focus_who == PATRICK);
}

bool net_mishap(const Game *g)
{
    const Encounters *e = &g->encounters;
    return e->snag && e->kind == NET_COMPLAINT && e->left > 0 &&
           free_to_act(g,SQUIDWARD) && net_partner(g);
}

bool street_reaction(const Game *g, int who)
{
    const Encounters *e = &g->encounters;
    return g->mode == STORY && (e->kind == STREET_HELLO || e->kind == STREET_STUMBLE || e->kind == STREET_JIG) &&
           e->left > 0 && (unsigned)who < RESIDENT_COUNT &&
           (who == e->lead || (e->audience & (1u<<who))) && free_to_act(g,who);
}

bool encounter_holds(const Game *g, int who)
{
    if ((who == KRABS || who == PLANKTON) && g->encounters.rivals.phase)
        return g->mode == STORY && free_to_act(g,who);
    return g->mode == STORY && g->encounters.left > 0 &&
           ((actor(&g->encounters) == who && free_to_act(g,who)) || street_reaction(g,who) ||
            (who == PATRICK && net_mishap(g)) || bubble_rider(g,who));
}

bool encounter_annoyed(const Game *g, int who)
{
    return who == SQUIDWARD && (g->encounters.retreat ||
           ((g->encounters.kind == NET_COMPLAINT ||
             g->encounters.kind == PARTY_COMPLAINT) && encounter_holds(g,who)));
}

bool encounter_napping(const Game *g, int who)
{
    return who == PATRICK && g->encounters.kind == STREET_NAP && encounter_holds(g,who);
}

bool encounter_left(const Game *g, int who)
{
    const Encounters *e = &g->encounters;
    if (who == SPONGEBOB && e->kind == GIANT_BUBBLE) return bubble_left(g);
    if ((who == PATRICK || who == SQUIDWARD) && net_mishap(g)) {
        Vector2 p = g->walkers[PATRICK].position, q = g->walkers[SQUIDWARD].position;
        return (p.x-p.y > q.x-q.y) == (who == PATRICK);
    }
    if (street_reaction(g,who)) {
        int target = e->lead;
        if (who == target) {
            if (e->kind != STREET_HELLO) return g->walkers[who].left;
            for (int i = 0; i < RESIDENT_COUNT; ++i)
                if (e->audience & (1u<<i)) { target = i; break; }
        }
        Vector2 a = g->walkers[who].position, b = g->walkers[target].position;
        return a.x-a.y > b.x-b.y;
    }
    return g->walkers[who].left;
}

static bool nearby(Vector2 a, Vector2 b)
{
    float x = a.x-b.x, y = a.y-b.y;
    return x*x + y*y <= 3.5f*3.5f;
}

static bool on_walk(const Game *g, int who)
{
    const Walker *w = &g->walkers[who];
    return free_to_act(g,who) && !w->offsite && !w->at_work && !w->lifting;
}

static void police_tick(Game *g)
{
    if (g->police_cooldown) --g->police_cooldown;
    Vector2 a = g->walkers[OFFICER_TALL].position, b = g->walkers[OFFICER_SHORT].position;
    Vector2 p = g->walkers[PATRICK].position;
    // Both must leave Patrick's vicinity before another pass counts. Pausing
    // to eat or opening a panel mid-pass mustn't rearm the same encounter.
    if (hypotf(a.x-p.x,a.y-p.y) > 5 && hypotf(b.x-p.x,b.y-p.y) > 5)
        g->police_near = false;
    if (g->panel != NO_PANEL || g->tool != BROWSE || g->pressed || g->drag_food >= 0 ||
        g->day.builder || !on_walk(g,OFFICER_TALL) || !on_walk(g,OFFICER_SHORT) ||
        !on_walk(g,PATRICK)) {
        g->police_grin = 0;
        return;
    }
    if (g->police_grin) {
        --g->police_grin;
    } else if (!g->police_near && !g->police_cooldown && nearby(a,p) && nearby(b,p) &&
               hypotf(a.x-b.x,a.y-b.y) <= 4.5f &&
               g->walkers[OFFICER_TALL].elapsed && g->walkers[OFFICER_SHORT].elapsed &&
               (g->walkers[PATRICK].elapsed || encounter_napping(g,PATRICK))) {
        g->police_near = true;
        g->police_grin = 2*SIM_HZ;
        g->police_cooldown = 24*SIM_HZ;
    }
}

// Check every participant, including the follower of a pair. A ready or
// remote trip can still have a walker in town or a stale target trail.
static bool nets_nearby(const Game *g, bool *at_home)
{
    Cell lot = g->day.lots[SQUIDWARD_LOT];
    Vector2 home = {lot.x+.5f,lot.y+.5f};
    bool by_house = false;
    for (int i = 0; i < TRIP_COUNT; ++i) {
        FishingTrip t = g->day.trips[i];
        if (!t.members || t.fields || t.ticks <= 0) continue;
        for (int who = 0; who < RESIDENT_COUNT; ++who) {
            if (!(t.members & (1 << who)) || !resident_available(g,who)) continue;
            Vector2 pos = g->walkers[who].position;
            if (nearby(pos,g->walkers[SQUIDWARD].position)) {
                *at_home = false;
                return true;
            }
            if (nearby(pos,home)) by_house = true;
        }
    }
    *at_home = by_house;
    return by_house;
}

static bool on_street(const Game *g)
{
    Vector2 p = g->walkers[PATRICK].position;
    Cell c = {(int)roundf(p.x),(int)roundf(p.y)};
    return town_inside(c) && g->town.paths[c.y][c.x];
}

// Local rolls never consume the walking, fishing or payout streams.
static unsigned roll(Encounters *e, unsigned limit)
{
    unsigned x = e->random;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    e->random = x;
    return x % limit;
}

static bool street_view(const Game *g, Vector2 pos)
{
    Vector2 foot = cell_screen(g->camera,pos.x,pos.y);
    return foot.x > 165 && foot.x < VIEW_W-105 &&
           foot.y > 105+74*zoom_scale(g->camera.zoom) && foot.y < VIEW_H-90;
}

static bool in_reach(const Game *g)
{
    Vector2 p = g->walkers[PATRICK].position, q = g->walkers[SQUIDWARD].position;
    if (!net_partner(g) || !nearby(p,q) || !street_view(g,p) || !street_view(g,q) ||
        g->police_grin || g->lagoon_walker == PATRICK+1 || g->lagoon_walker == SQUIDWARD+1)
        return false;
    // Work in projected pixels so both faces fit on opposite sides of the
    // handle, even when the street runs diagonally into the distance.
    float dx = fabsf((p.x-p.y)-(q.x-q.y))*32;
    float dy = fabsf((p.x+p.y)-(q.x+q.y))*16;
    if (dx < 55 || dx > 136 || dy > 50) return false;
    // A queued complaint may outlive the fishing trip that prompted it.
    bool home;
    return nets_nearby(g,&home) && !home && walk_can_retreat(g);
}

static void complain(Game *g, EncounterKind kind, bool home)
{
    Encounters *e = &g->encounters;
    e->audience = 0;
    e->kind = kind;
    e->at_home = home;
    e->left = COMPLAINT_TICKS_LIVE;
    e->cooldown = 30*SIM_HZ;
    e->snag = kind == NET_COMPLAINT && !home && in_reach(g);
    // After a mishap Squidward puts up the sign himself at his front door.
    if (!e->snag && ++e->disturbances == 2) {
        e->sign = 24*SIM_HZ;
        e->disturbances = 0;
    }
}

static bool visible_walker(const Game *g, int who)
{
    Vector2 pos = g->walkers[who].position;
    return on_walk(g,who) && g->day.work[who].phase == WORK_IDLE && street_view(g,pos) &&
           !walk_obscured(&g->town,project(pos.x,pos.y));
}

// Use people already passing each other. A short pause in place avoids
// routing a crowd across roads or locking anyone into a new destination.
static bool neighbors(Game *g, EncounterKind kind)
{
    static const int cast[] = {SPONGEBOB,DAVE,PATRICK,SQUIDWARD,SANDY,JUDY,HARRY,LARRY,PUFF};
    Encounters *e = &g->encounters;
    int ids[RESIDENT_COUNT], count = 0;
    for (unsigned i = 0; i < sizeof cast/sizeof *cast; ++i) {
        int id = cast[i];
        if (!visible_walker(g,id) || (id == PATRICK && g->police_grin)) continue;
        int j = roll(e,count+1);
        if (j != count) ids[count] = ids[j];
        ids[j] = id;
        ++count;
    }
    bool hello = kind == STREET_HELLO;
    for (int i = 0; i < count; ++i) {
        int lead = ids[i];
        bool fish = lead == DAVE || lead == HARRY || lead == JUDY;
        if (kind == STREET_STUMBLE && !fish) continue;
        if (!fish && lead != SPONGEBOB && lead != PATRICK && lead != SANDY) continue;
        Vector2 a = g->walkers[lead].position;
        unsigned audience = 0;
        int listeners = 0;
        for (int j = 0; kind != STREET_JIG && j < count; ++j) {
            int other = ids[j];
            if (lead == other) continue;
            Vector2 b = g->walkers[other].position;
            float dx = fabsf((a.x-a.y)-(b.x-b.y));
            if (dx < 1.8f || dx > 6 || fabsf((a.x+a.y)-(b.x+b.y)) > 4.5f) continue;
            if (hello && count > 2 && ((1u<<lead)|(1u<<other)) == e->last_pair) continue;
            audience |= 1u<<other;
            if (++listeners == (hello ? 1 : 2)) break;
        }
        if (hello && !listeners) continue;
        e->lead = lead;
        e->audience = audience;
        if (hello) e->last_pair = audience | (1u<<lead);
        if (hello) e->variant = (e->variant+1+roll(e,3))%4;
        e->kind = kind;
        e->left = hello ? HELLO_TICKS : kind == STREET_JIG ? JIG_TICKS : STUMBLE_TICKS;
        return true;
    }
    return false;
}

static bool start_moment(Game *g, EncounterKind kind)
{
    Encounters *e = &g->encounters;
    switch (kind) {
    case STREET_NAP:
        if (!on_walk(g,PATRICK) || !on_street(g) || !street_view(g,g->walkers[PATRICK].position))
            return false;
        e->left = NAP;
        break;
    case GIANT_BUBBLE:
        if (!on_walk(g,SPONGEBOB) || !street_view(g,g->walkers[SPONGEBOB].position)) return false;
        e->kind = kind;
        e->left = BUBBLE_TICKS;
        bubble_invite(g);
        break;
    case STREET_HELLO:
    case STREET_JIG:
    case STREET_STUMBLE: return neighbors(g,kind);
    case COIN_DASH: return visible_walker(g,KRABS) && coin_start(g,e->random);
    case RESTAURANT_CHASE: {
        // The meeting point is at the live restaurant, not either home.
        // Don't spend a turn on a long approach from a distant expansion.
        if (!g->town.count || !day_present(&g->day,PLANKTON)) return false;
        Object shop = g->town.objects[0];
        Vector2 door = building_door(shop,g->town.flipped[0]);
        if (!street_view(g,door)) return false;
        for (int j = 0; j < 2; ++j) {
            Vector2 p = g->walkers[j ? KRABS : PLANKTON].position;
            if (!in_view(cell_screen(g->camera,p.x,p.y)) ||
                fabsf(p.x-door.x)+fabsf(p.y-door.y) > 20) return false;
        }
        return rivalry_start(g);
    }
    case GARY_SEARCH: return street_view(g,g->gary.position) && gary_search_start(g);
    default: return false;
    }
    e->kind = kind;
    return true;
}

static void ambient(Game *g)
{
    static const struct { int min, jitter; } gap[ENCOUNTER_COUNT] = {
        [GIANT_BUBBLE]={240,180}, [STREET_NAP]={80,55}, [COIN_DASH]={65,45},
        [STREET_HELLO]={45,35}, [STREET_STUMBLE]={160,90}, [STREET_JIG]={60,45}
    };
    Encounters *e = &g->encounters;
    if (e->quiet || e->retreat || g->coin.left || e->rivals.phase || g->gary.searching || g->activity_open ||
        g->panning || !day_built(&g->day,PINEAPPLE_LOT)) return;
    if (!e->random) {
        e->random = (g->walk_seed ^ 0x7ab31729u) | 1u;
        e->delay[GIANT_BUBBLE] = (90+roll(e,61))*SIM_HZ;
        e->quiet = (40+roll(e,21))*SIM_HZ;
        return;
    }
    // Shuffle event types, not participants. A larger cast shouldn't
    // drown out unique events. Never repeat, even if only one is possible.
    EncounterKind pool[ENCOUNTER_COUNT];
    int count = 0;
    for (int i = STREET_NAP; i < ENCOUNTER_COUNT; ++i) {
        if (e->delay[i] || (EncounterKind)i == e->previous) continue;
        int j = roll(e,count+1);
        if (j != count) pool[count] = pool[j];
        pool[j] = (EncounterKind)i;
        ++count;
    }
    for (int i = 0; i < count; ++i) {
        EncounterKind k = pool[i];
        if (!start_moment(g,k)) continue;
        e->previous = k;
        e->delay[k] = (gap[k].min+roll(e,gap[k].jitter+1))*SIM_HZ;
        e->quiet = (40+roll(e,21))*SIM_HZ;
        return;
    }
    e->quiet = (2+roll(e,4))*SIM_HZ;
}

void encounter_greet(Game *g, int who)
{
    Encounters *e = &g->encounters;
    if ((who == KRABS || who == PLANKTON) && e->rivals.phase)
        rivalry_end(&e->rivals,6);
    if (e->snag && (who == PATRICK || who == SQUIDWARD)) e->snag = false;
    if (street_reaction(g,who)) {
        e->left = 0;
        e->kind = ENCOUNTER_NONE;
        e->audience = 0;
        return;
    }
    if ((e->kind != STREET_NAP && e->kind != GIANT_BUBBLE) || actor(e) != who ||
        !encounter_holds(g,who)) return;
    g->dirty |= day_moment_ready(&g->day,who,e->random >> 8);
    e->rider = 0;
    e->left = 0;
    e->kind = ENCOUNTER_NONE;
}

// Hold each beat until the next one so a frame spanning several ticks
// still reaches the mixer. The three travelling events own separate clocks.
static AudioCue street_beat(const Game *g)
{
    const Encounters *e = &g->encounters;
    if (g->coin.left) return CUE_MONEY;
    if (g->gary.searching) return CUE_MEOW;
    if (e->rivals.phase == RIVAL_RUN) return CUE_CHASE;
    switch (e->kind) {
    case STREET_STUMBLE:
        return STUMBLE_TICKS-e->left >= STUMBLE_IMPACT ? CUE_OUCH : CUE_NONE;
    case STREET_HELLO:
        if (HELLO_TICKS-e->left >= REPLY_AT) return CUE_REPLY;
        return HELLO_TICKS-e->left >= HELLO_AT ? CUE_HELLO : CUE_NONE;
    case STREET_JIG: return CUE_JIG;
    case STREET_NAP: return CUE_SNORE;
    case GIANT_BUBBLE: return BUBBLE_TICKS-e->left >= BUBBLE_BURST*SIM_HZ ? CUE_POP : CUE_INFLATE;
    case NET_COMPLAINT:
        if (!net_mishap(g)) return CUE_NONE;
        if (COMPLAINT_TICKS_LIVE-e->left >= NET_RELEASE) return CUE_POP;
        return COMPLAINT_TICKS_LIVE-e->left >= NET_CONTACT-5 ? CUE_NET : CUE_NONE;
    default: return CUE_NONE;
    }
}

// Starts are already framed by start_moment(). Recheck delayed beats once
// at contact, so panning back later can't trigger a missed sound.
static bool beat_visible(const Game *g, AudioCue cue)
{
    const Encounters *e = &g->encounters;
    switch (cue) {
    case CUE_HELLO:
    case CUE_OUCH: return visible_walker(g,e->lead);
    case CUE_REPLY:
        for (int i = 0; i < RESIDENT_COUNT; ++i)
            if (e->audience & (1u<<i)) return visible_walker(g,i);
        return false;
    case CUE_NET:
    case CUE_POP: return street_view(g,g->walkers[e->kind == NET_COMPLAINT ? SQUIDWARD : SPONGEBOB].position);
    case CUE_CHASE: return street_view(g,g->walkers[KRABS].position);
    default: return true;
    }
}

void encounter_step(Game *g, int ticks)
{
    if (g->mode != STORY) return;
    Encounters *e = &g->encounters;
    bool party = g->day.work[SPONGEBOB].phase == WORK_INSIDE;
    for (int i = 0; i < ticks; ++i) {
        police_tick(g);
        if (!party) e->heard_party = false;
        if (e->sign) --e->sign;
        if (e->cooldown) --e->cooldown;
        if (g->panel == NO_PANEL && g->tool == BROWSE) {
            if (e->quiet) --e->quiet;
            for (int k = STREET_NAP; k < ENCOUNTER_COUNT; ++k)
                if (e->delay[k]) --e->delay[k];
        }
        if (e->left > 0) {
            if (e->rider && !bubble_rider(g,e->rider-1)) e->rider = 0;
            if (e->snag && !net_mishap(g)) e->snag = false;
            bool retreat = e->snag && e->left == 1;
            if (e->left == 1 && !retreat) encounter_greet(g,actor(e));
            if (e->left) --e->left;
            if (e->audience) {
                for (int j = 0; j < RESIDENT_COUNT; ++j)
                    if ((e->audience & (1u<<j)) && !on_walk(g,j)) e->audience &= ~(1u<<j);
            }
            if (!encounter_holds(g,actor(e)) || (e->kind == STREET_HELLO && !e->audience)) {
                e->left = e->at_home = 0;
                e->kind = ENCOUNTER_NONE;
                e->audience = 0;
                e->rider = 0;
                e->snag = false;
                if (retreat && !walk_retreat(g)) {
                    // Someone may have stepped in front of the door during
                    // the swing. Give them a chance to move out of the way.
                    e->retreat = -1;
                }
            }
        }
        if (g->panel != NO_PANEL || g->tool != BROWSE || g->pressed || g->drag_food >= 0)
            continue;
        // A 20x trip can finish before a nap. Remember the disturbance,
        // but let the current gag finish and award its pickup first.
        if (e->cooldown || e->retreat || !free_to_act(g,SQUIDWARD)) {
            e->pending_complaint = ENCOUNTER_NONE;
        } else if (party && !e->heard_party && g->party_ticks >= SIM_HZ) {
            e->heard_party = true;
            e->pending_complaint = PARTY_COMPLAINT;
            e->pending_home = true;
        } else if (!e->pending_complaint && nets_nearby(g,&e->pending_home)) {
            e->pending_complaint = NET_COMPLAINT;
        }
        if (!e->left && e->pending_complaint) {
            complain(g,e->pending_complaint,e->pending_home);
            e->pending_complaint = ENCOUNTER_NONE;
        }
        if (!e->left) ambient(g);
    }
    AudioCue cue = street_beat(g);
    if (cue != e->cue) e->cue_offscreen = !beat_visible(g,cue);
    e->cue = cue;
}

static const Color ink = {31,41,84,255}, cream = {255,250,220,255};

static void label(Font font, const char *text, Vector2 center, float size, Color color)
{
    Vector2 extent = MeasureTextEx(font,text,size,1);
    Vector2 pos = {center.x-extent.x/2,center.y-extent.y/2};
    DrawTextEx(font,text,pos,size,1,color);
}

// Keep the speech to one side of the wish cloud. Never pin a speech balloon
// to the screen once the speaker has gone off camera.
static void speech(const Game *g, Font font, int who, const char *text, int other_who)
{
    const Encounters *e = &g->encounters;
    Rectangle b = resident_box(g,who);
    float width = MeasureTextEx(font,text,23,1).x + 32;
    float x = b.x+b.width/2, y = b.y+b.height*.22f;
    if (!in_view((Vector2){x,y})) return;
    float side = x < VIEW_W/2 ? 1 : -1;
    // Keep both faces and the net swing visible when there's room to
    // complain on the other side of the house.
    if (other_who >= 0) {
        Rectangle other = resident_box(g,other_who);
        side = other.x+other.width*.5f < x ? 1 : -1;
        if ((side < 0 && x < 203+width) || (side > 0 && x > VIEW_W-70-width)) side *= -1;
    } else if (x > width+70 && x < VIEW_W-width-70 && e->kind == NET_COMPLAINT) {
        float nearest = INFINITY;
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            int id = day_trip(&g->day,i);
            if (id < 0 || !g->day.trips[id].ticks || g->day.trips[id].fields) continue;
            Rectangle other = resident_box(g,i);
            float dx = other.x+other.width*.5f-x;
            if (fabsf(dx) < nearest) {
                nearest = fabsf(dx);
                side = dx < 0 ? 1 : -1;
            }
        }
    }
    float cy = fminf(VIEW_H-90,fmaxf(105,y-29));
    float edge = x + side*60;
    Rectangle box = {edge-(side < 0 ? width : 0),cy-24,width,48};
    Vector2 tip = {x+side*(b.width*.5f+6),y};
    Vector2 a = {edge+side*3,cy-7*side}, c = {edge+side*3,cy+9*side};
    // At a gathering there can be faces on both sides. Stack the line
    // over the speaker and leave room for their wish and its countdown.
    float top = b.y-(day_hungry(&g->day,who) ? 86 : 11);
    if (street_reaction(g,who) && top > 164 && x > 150+width/2 && x < VIEW_W-70-width/2) {
        cy = top-42;
        box = (Rectangle){x-width/2,cy-24,width,48};
        tip = (Vector2){x,top};
        a = (Vector2){x-12,cy+22};
        c = (Vector2){x+4,cy+22};
    }
    Color paper = ColorTint(cream,bubble_tint(g->sky_ticks));
    DrawRectangleRounded((Rectangle){box.x+2,box.y+5,width,48},.85f,12,ColorAlpha(ink,.3f));
    DrawRectangleRounded(box,.85f,12,paper);
    DrawRectangleRoundedLinesEx(box,.85f,12,3,ink);
    DrawTriangle(a,tip,c,paper);
    DrawLineEx(a,tip,3,ink);
    DrawLineEx(tip,c,3,ink);
    label(font,text,(Vector2){box.x+width/2,cy},23,ink);
}

bool quiet_sign_base(const Game *g, Vector2 *point)
{
    if (g->mode != STORY || !g->encounters.sign || !day_present(&g->day,SQUIDWARD) ||
        g->moving == day_lot_index(&g->day,SQUIDWARD_LOT)) return false;
    Cell c = g->day.lots[SQUIDWARD_LOT];
    int facing = day_lot_facing(&g->day,SQUIDWARD_LOT);
    Vector2 offset = facing & 1 ? (Vector2){2.25f,.55f} : (Vector2){.55f,2.25f};
    if (facing & 2) offset = (Vector2){1-offset.x,1-offset.y};
    *point = cell_screen(g->camera,c.x+offset.x,c.y+offset.y);
    return true;
}

void draw_quiet_sign(const Game *g, const Art *art, const Shadows *shadows, Vector2 p)
{
    float scale = zoom_scale(g->camera.zoom);
    float shade = shade_at(shadows,p,scale*19);
    Color wood = ColorBrightness((Color){139,91,59,255},shade-1);
    Color board = ColorBrightness((Color){129,67,61,255},shade-1);
    Color paint = ColorBrightness((Color){242,220,170,255},shade-1);
    Color edge = {63,43,49,255};
    DrawEllipseV(p,14*scale,3*scale,(Color){16,25,61,56});
    rlPushMatrix();
    rlTranslatef(p.x,p.y,0);
    rlScalef(scale,scale,1);
    rlRotatef(-5,0,0,1);
    DrawRectangle(-3,-24,6,25,edge);
    DrawRectangle(-2,-24,3,24,wood);
    Rectangle plank = {-28,-46,56,30};
    DrawRectangleRounded(plank,.12f,4,wood);
    DrawRectangleRoundedLinesEx(plank,.12f,4,1.5f,edge);
    DrawRectangle(-26,-44,52,25,board);
    DrawLine(-27,-31,27,-31,ColorAlpha(edge,.5f));
    DrawCircle(-24,-38,1,edge);
    DrawCircle(24,-38,1,edge);
    label(art->title,"DO NOT",(Vector2){0,-38},11,paint);
    label(art->title,"DISTURB",(Vector2){0,-25},11,paint);
    rlPopMatrix();
}

// Coordinates in the supplied annoyed expression's 128 x 256 crop.
static void pajamas(Rectangle b, float t)
{
    Color blue = {87,109,218,255}, pale = {174,226,255,255};
    rlPushMatrix();
    rlTranslatef(b.x,b.y,0);
    rlScalef(b.width/128,b.height/256,1);
    DrawLineEx((Vector2){28,121},(Vector2){64,100},26,ink);
    DrawLineEx((Vector2){64,100},(Vector2){101,121},26,ink);
    DrawLineEx((Vector2){28,121},(Vector2){64,100},19,blue);
    DrawLineEx((Vector2){64,100},(Vector2){101,121},19,blue);
    Rectangle shirt = {39,99,53,66};
    DrawRectangleRounded(shirt,.35f,8,blue);
    for (int i = 0; i < 3; ++i) DrawRectangle(39,112+17*i,53,8,pale);
    DrawRectangleRoundedLinesEx(shirt,.35f,8,4,ink);
    DrawCircle(65,115,4,cream);
    DrawCircle(65,132,4,cream);
    DrawCircle(65,149,4,cream);
    DrawEllipse(63,-6,45,27,ink);
    DrawEllipse(63,-6,41,23,blue);
    Vector2 tip = {4,9+7*sinf(9*t)};
    DrawSplineSegmentBezierQuadratic((Vector2){51,-22},(Vector2){21,-42},tip,23,ink);
    DrawSplineSegmentBezierQuadratic((Vector2){51,-22},(Vector2){21,-42},tip,15,blue);
    DrawCircleV(tip,14,ink);
    DrawCircleV(tip,10,cream);
    Rectangle band = {15,7,97,17};
    DrawRectangleRounded(band,1,8,pale);
    DrawRectangleRoundedLinesEx(band,1,8,4,ink);
    rlPopMatrix();
}

static void snore(Font font, Rectangle b, float age, Color tint)
{
    for (int i = 0; i < 3; ++i) {
        float u = fmodf(age*.44f+i/3.f,1);
        float opacity = fminf(1,5*sinf(PI*u));
        Vector2 p = {b.x+b.width+16+20*u,b.y+b.height*.55f-u*75};
        label(font,"Z",(Vector2){p.x+2,p.y+2},16+20*u,ColorTint(ColorAlpha(ink,opacity),tint));
        label(font,"Z",p,16+20*u,ColorAlpha(tint,opacity));
    }
}

static void humming(Rectangle b, float frame, bool left, Color tint)
{
    float z = b.height/76, side = left ? -1 : 1;
    for (int i = 0; i < 7; ++i) {
        float u = (frame-i*12)/30;
        if (u <= 0 || u >= 1) continue;
        Vector2 p = {b.x+b.width*.5f+side*(b.width*.52f+(12+24*u)*z),
                     b.y+(.43f-.77f*u)*b.height};
        for (int j = 0; j < 2; ++j) {
            Color fill = i%2 ? (Color){255,215,70,255} : (Color){81,248,241,255};
            Color c = ColorAlpha(ColorTint(j ? fill : ink,tint),sinf(PI*u));
            Vector2 top = {p.x+4*z,p.y-15*z};
            DrawLineEx((Vector2){top.x,p.y},top,(j ? 2 : 5)*z,c);
            DrawLineEx(top,(Vector2){top.x+7*z,top.y+4*z},(j ? 3 : 6)*z,c);
            DrawEllipseV(p,(j ? 5 : 6.5f)*z,(j ? 3.8f : 5)*z,c);
        }
    }
}

static void exchange(const Game *g, Font font, int who)
{
    const Encounters *e = &g->encounters;
    if (e->kind == STREET_JIG) {
        humming(resident_box(g,who),JIG_TICKS-e->left+g->clock.remainder,
                g->walkers[who].left,bubble_tint(g->sky_ticks));
        return;
    }
    if (e->kind != STREET_HELLO) return;
    int other = -1;
    for (int j = 0; j < RESIDENT_COUNT; ++j)
        if (e->audience & (1u<<j)) { other = j; break; }
    static const char *const hello[] = {"Ahoy!", "Hi there!", "Nice day!", "Howdy!"};
    static const char *const answer[] = {"Ahoy!", "Hey!", "Sure is!", "Hi!"};
    int f = HELLO_TICKS-e->left;
    if (f < HELLO_AT || f >= 84 || other < 0) return;
    if (f < REPLY_AT) {
        const char *line = hello[e->variant];
        if (e->variant == 2 && night_amount(g->sky_ticks) > .5f) line = "Nice night!";
        speech(g,font,who,line,other);
    } else {
        speech(g,font,other,answer[e->variant],e->lead);
    }
}

void draw_encounters(const Game *g, const Art *art)
{
    if (g->encounters.kind == GIANT_BUBBLE && encounter_holds(g,SPONGEBOB))
        draw_giant_bubble(g,art);
    if (g->mode != STORY || g->panel != NO_PANEL || g->tool != BROWSE || g->drag_food >= 0)
        return;
    const Encounters *e = &g->encounters;
    if (e->rivals.phase == RIVAL_CAUGHT ||
        (e->rivals.phase == RIVAL_RUN && e->rivals.ticks >= 3*SIM_HZ)) {
        bool caught = e->rivals.phase == RIVAL_CAUGHT;
        int speaker = caught ? PLANKTON : KRABS;
        speech(g,art->title,speaker,caught ? "Just browsing!" : "Hands off me recipe!",
               caught ? KRABS : PLANKTON);
    }
    draw_coin(g,art);
    int who = actor(e);
    if (!encounter_holds(g,who)) return;
    Rectangle b = resident_box(g,who);
    float left = (e->left-(float)g->clock.remainder)/SIM_HZ;
    if (street_reaction(g,who)) {
        exchange(g,art->title,who);
    } else if (who == SQUIDWARD) {
        if (net_mishap(g)) {
            int f = COMPLAINT_TICKS_LIVE-e->left;
            if (f < NET_CONTACT-10) speech(g,art->title,who,"Watch those nets!",PATRICK);
            if (f >= NET_RELEASE) speech(g,art->title,who,"Patrick!",PATRICK);
            return;
        }
        if (e->kind == PARTY_COMPLAINT) pajamas(b,left);
        const char *text = e->kind == PARTY_COMPLAINT ? "Some of us are trying to sleep!" :
                           e->at_home ? "Get those nets off my lawn!" :
                           e->sign ? "Can't you read the sign?!" : "Go jellyfishing somewhere else!";
        speech(g,art->title,who,text,-1);
    } else if (who == PATRICK) {
        snore(art->title,b,NAP/SIM_HZ-left,resident_foreground_tint(g->sky_ticks));
    }
}
