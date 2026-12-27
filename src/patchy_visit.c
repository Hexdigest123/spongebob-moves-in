/* A visit to Patchy's town. The player looks around and opens the day's
 * chests. Their own town keeps running, and its camera is never touched here. */
#include "patchy_visit.h"
#include "editor.h"
#include "core/level.h"
#include "core/patchy.h"
#include "core/patchy_map.h"

#include <math.h>

enum { CROSSING = SIM_HZ*3/2, CHEST_TICKS = SIM_HZ*2, QUIET_TICKS = SIM_HZ*2 };

bool patchy_ready(const Game *g)
{
    return g->mode == STORY && g->day.patchy.stage != PATCHY_UNKNOWN;
}

const PatchyLine *patchy_line(const Game *g, int ahead)
{
    const PatchyTown *t = &patchy_town;
    bool arrival = g->day.patchy.notice == PATCHY_ARRIVAL, back = g->day.patchy.stage == PATCHY_VISITED;
    const PatchyLine *lines = arrival ? t->arrival : back ? t->homecoming : t->invitation;
    int count = arrival ? t->arrival_count : back ? t->homecoming_count : t->invitation_count;
    int i = g->visit.line-1+ahead;
    return g->visit.line > 0 && i < count ? &lines[i] : NULL;
}

float patchy_crossing(const Game *g)
{
    if (g->visit.phase != VISIT_LEAVING && g->visit.phase != VISIT_RETURNING) return -1;
    return 1-(float)g->visit.ticks/CROSSING;
}

static void talk(Game *g)
{
    g->visit.line = 1;
    g->panel = PATCHY_TALK_PANEL;
    g->cue = CUE_OPEN;
}

// Only the reward is left. Like any other, it waits for room in the wallet.
static void thanked(Game *g)
{
    g->day.patchy.notice = PATCHY_THANKED;
    g->dirty = true;
    if (!day_can_credit(&g->day,patchy_quest)) editor_message(g,"Balance full. Patchy's reward is waiting.");
}

static void pay(Game *g)
{
    const LevelProgress before = level_progress(&g->day);
    Payout paid;
    if (!day_patchy_quest(&g->day,&paid)) return;
    g->dirty = true;
    g->cue = CUE_COLLECT;
    pickup_reward(g,(Vector2){VIEW_W/2,VIEW_H/2},paid);
    editor_message(g,TextFormat("First visit to Patchy's town!   +%d jelly   +%d XP",paid.jelly,paid.xp));
    level_feedback(g,before); // The loop only does this for clicks.
}

// What still waits at home: the invitation, or the talk after the first visit
// and its reward. Never on top of another talk, a message or a gesture.
static void at_home(Game *g, int ticks)
{
    const FirstDay *d = &g->day;
    bool quiet = g->mode == STORY && g->tool == BROWSE && g->panel == NO_PANEL && !g->pressed && !g->panning &&
                 g->drag_food < 0 && !g->activity_open && !g->arrivals && !g->pending_talk && !g->level_ticks &&
                 !g->discovery_ticks && !g->following && !g->house_follow && g->message_time <= 0 &&
                 !d->karen_line && !d->pearl_line;
    bool invite = patchy_open(d) && d->patchy.stage == PATCHY_UNKNOWN, back = d->patchy.stage == PATCHY_VISITED;
    if (!quiet || (!invite && !back)) {
        g->visit.quiet = 0;
        return;
    }
    if (d->patchy.notice == PATCHY_THANKED) {
        pay(g);
        return;
    }
    g->visit.quiet += ticks;
    if (g->visit.quiet < QUIET_TICKS) return;
    g->visit.quiet = 0;
    if (back) {
        // A restart always returns safely home. Finish the introduction
        // here, before the welcome back, unless the player visits again.
        if (d->patchy.notice == PATCHY_ARRIVAL && patchy_town.arrival_count) {
            talk(g);
            return;
        }
        g->day.patchy.notice = PATCHY_NO_NOTICE;
        if (patchy_town.homecoming_count) talk(g);
        else thanked(g);
        return;
    }
    if (patchy_town.invitation_count) talk(g);
    else {
        g->dirty |= patchy_invite(&g->day);
        g->cue = CUE_OPEN;
        editor_message(g,"You can visit Patchy's town now. The button is above Build.");
    }
}

static TownCamera overview(void)
{
    return (TownCamera){project((patchy_town.width-1)*.5f,(patchy_town.height-1)*.5f),ZOOM_HOME};
}

static void set_out(Game *g)
{
    if (g->tool != BROWSE || g->panel != NO_PANEL || g->drag_food >= 0 || !patchy_ready(g)) return;
    story_deselect(g);
    TownCamera camera = g->visit.framed ? g->visit.camera : overview();
    g->visit = (PatchyVisit){.camera = camera, .framed = true, .phase = VISIT_LEAVING, .ticks = CROSSING};
    g->panel = PATCHY_PANEL;
    g->message_time = 0;
    g->cue = CUE_OPEN;
}

static void go_home(Game *g)
{
    g->visit.phase = VISIT_RETURNING;
    g->visit.ticks = CROSSING;
    g->visit.line = g->visit.thing = g->visit.walker = g->visit.opening = 0;
    g->message_time = 0;
    g->cue = CUE_CLOSE;
}

void patchy_missing(Game *g)
{
    go_home(g);
    g->visit.phase = VISIT_OFF;
    g->panel = NO_PANEL;
    editor_message(g,"Couldn't load Patchy's town. Please try again later.");
}

bool patchy_chest(const Game *g, int chest, Cell *cell)
{
    // A chest that is still open keeps its place past midnight.
    bool open = g->visit.opening == chest+1;
    int today = open ? g->visit.today : g->local_date;
    if (!open && !((patchy_chests(&g->day,today) >> chest) & 1)) return false;
    *cell = patchy_chest_cell(&patchy_town,today,chest);
    return true;
}

static void open_chest(Game *g, int chest)
{
    Payout paid;
    int today = g->local_date;
    if (!((patchy_chests(&g->day,today) >> chest) & 1)) return;
    if (!day_patchy_claim(&g->day,today,chest,&paid)) {
        editor_message(g,"You can't carry more coins. The chest stays closed for now.");
        return;
    }
    g->visit.opening = chest+1;
    g->visit.lid = 0;
    g->visit.today = today;
    g->visit.thing = g->visit.walker = 0;
    g->dirty = true;
    g->cue = CUE_COINS;
    pickup_reward(g,g->pointer,paid);
    editor_message(g,patchy_chests(&g->day,today) ? TextFormat("+%d coins for your town!",paid.coins) :
                     TextFormat("+%d coins! That was the last chest for today.",paid.coins));
}

static void finish_arrival(Game *g)
{
    g->day.patchy.notice = PATCHY_NO_NOTICE;
    g->dirty = true;
}

static void next_line(Game *g, bool skip)
{
    bool more = !skip && patchy_line(g,1);
    g->visit.line = more ? g->visit.line+1 : 0;
    g->cue = more ? CUE_TAP : CUE_CLOSE;
    if (more) return;
    if (g->panel == PATCHY_TALK_PANEL) g->panel = NO_PANEL;
    if (g->day.patchy.notice == PATCHY_ARRIVAL) finish_arrival(g);
    else if (g->day.patchy.stage == PATCHY_VISITED) thanked(g);
    else g->dirty |= patchy_invite(&g->day);
}

void patchy_action(Game *g, Action action)
{
    if (g->mode != STORY) return;
    if (action.type == ACT_PATCHY) {
        set_out(g);
        return;
    }
    if (g->panel == PATCHY_TALK_PANEL || (g->panel == PATCHY_PANEL && g->visit.line)) {
        if (action.type == ACT_TALK_NEXT) next_line(g,false);
        else if (action.type == ACT_TALK_SKIP || action.type == ACT_CLOSE) next_line(g,true);
        else if (action.type == ACT_PATCHY_HOME && g->panel == PATCHY_PANEL) {
            finish_arrival(g); // Deliberate exit, unlike closing the game.
            go_home(g);
        }
        return;
    }
    if (g->panel != PATCHY_PANEL || g->visit.phase != VISIT_THERE) return;
    switch (action.type) {
    case ACT_CLOSE: case ACT_PATCHY_HOME: go_home(g); break;
    case ACT_ZOOM: patchy_camera(g,(Vector2){0},action.value,(Vector2){VIEW_W/2,VIEW_H/2}); break;
    case ACT_HOME: g->visit.camera = overview(); break;
    case ACT_SPEED: story_action(g,action); break;
    case ACT_PATCHY_CHEST:
        if (action.value >= 0 && action.value < PATCHY_CHESTS) open_chest(g,action.value);
        break;
    case ACT_PATCHY_THING: case ACT_PATCHY_WALKER: case ACT_PATCHY_GROUND: {
        bool thing = action.type == ACT_PATCHY_THING && action.value >= 0 && action.value < patchy_town.thing_count;
        bool walker = action.type == ACT_PATCHY_WALKER && action.value >= 0 && action.value < patchy_town.walker_count;
        g->visit.thing = thing ? action.value+1 : 0;
        g->visit.walker = walker ? action.value+1 : 0;
        g->visit.tag = screen_grid(g->visit.camera,g->pointer);
        if (thing || walker) g->cue = CUE_TAP;
        break;
    }
    default: break;
    }
}

void patchy_camera(Game *g, Vector2 delta, int zoom, Vector2 anchor)
{
    if (g->visit.phase != VISIT_THERE || g->visit.line) return;
    TownCamera *camera = &g->visit.camera;
    if (delta.x || delta.y) story_pan(camera,delta);
    if (zoom) story_zoom(camera,zoom,anchor);
    Vector2 p = screen_grid(*camera,(Vector2){VIEW_W/2,VIEW_H/2});
    camera->center = project(fminf(patchy_town.width-3,fmaxf(2,p.x)),fminf(patchy_town.height-3,fmaxf(2,p.y)));
}

void patchy_step(Game *g, int ticks)
{
    PatchyVisit *v = &g->visit;
    if (ticks <= 0) return;
    if (g->panel != PATCHY_PANEL) {
        at_home(g,ticks);
        return;
    }
    if (v->opening) {
        v->lid += ticks;
        if (v->lid >= CHEST_TICKS) v->opening = 0;
    }
    if (v->phase != VISIT_LEAVING && v->phase != VISIT_RETURNING) return;
    v->ticks -= ticks;
    if (v->ticks > 0) return;
    v->ticks = 0;
    if (v->phase == VISIT_RETURNING) {
        v->phase = VISIT_OFF;
        g->panel = NO_PANEL;
        return;
    }
    v->phase = VISIT_THERE;
    if (patchy_arrive(&g->day)) {
        if (patchy_town.arrival_count) g->day.patchy.notice = PATCHY_ARRIVAL;
        g->dirty = true;
    }
    if (g->day.patchy.notice == PATCHY_ARRIVAL && patchy_town.arrival_count) v->line = 1;
}
