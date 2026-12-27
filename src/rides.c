#include "editor.h"
#include "core/boardwalk.h"
#include "render/view.h"

#include <math.h>

static bool ready(const Game *g)
{
    return g->mode == STORY && g->drag_food < 0 && city_story(g->city) == &g->day;
}

void ride_center(Game *g, const Ride *r)
{
    Footprint f = ride_size(r->kind,r->facing);
    g->camera.center = project(r->at.x+(f.w-1)*.5f,r->at.y+(f.h-1)*.5f);
    g->camera.center.y -= 95; // Half their height.
}

bool ride_section_ready(const City *city)
{
    for (int section = 1; section <= BOARDWALK_SECTIONS; ++section)
        if (!boardwalk_left(city,section)) return true;
    return false;
}

// Rides stand on finished sections only, so bring the nearest one into view.
static void show_section(Game *g)
{
    const float row = screen_grid(g->camera,(Vector2){VIEW_W*.5f,VIEW_H*.5f}).y;
    const int half = DAY_EDGE/2, column = city_boardwalk(g->city).column*DAY_EDGE+half;
    float best = INFINITY;
    for (int section = 1; section <= BOARDWALK_SECTIONS; ++section) {
        float middle = (BOARDWALK_TOP+section-1)*DAY_EDGE+half, distance = fabsf(middle-row);
        if (boardwalk_left(g->city,section) || distance >= best) continue;
        best = distance;
        g->camera.center = project(column,middle);
    }
}

// moving is NULL for a purchase.
static void start_preview(Game *g, RideKind kind, const Ride *moving)
{
    g->pennant_selected = g->pennant_moving = 0;
    g->house_moving = g->house_hover = g->branch_moving = g->branch_selected = 0;
    g->branch_preview = false;
    g->restore_lot = 0;
    g->selected = g->hovered = g->moving = -1;
    g->ride_kind = kind;
    g->ride_visitor = -1;
    g->preview.kind = RIDE_PREVIEW;
    g->preview_flipped = 0;
    g->panel = NO_PANEL;
    g->tool = PLACE;
    g->following = g->house_follow = 0;
    g->message_time = g->find_left = g->house_highlight = 0;
    g->cue = CUE_TAP;
    g->pinned = moving != NULL;
    if (moving) {
        g->preview.x = moving->at.x;
        g->preview.y = moving->at.y;
        g->preview_flipped = moving->facing;
        ride_center(g,moving);
    } else {
        show_section(g);
        editor_preview_at(g,g->pointer);
    }
}

static void move(Game *g, const Ride *r)
{
    if (ride_taken(r))
        editor_message(g,TextFormat("You can move the %s once %s is back.",ride_name(r->kind),resident_names[r->visitor]));
    else start_preview(g,r->kind,r);
}

void ride_select(Game *g, CityId id)
{
    const Ride *r = city_ride_by_id(g->city,id);
    if (!r || !ready(g) || g->panel != NO_PANEL || (g->tool != BROWSE && g->tool != RELOCATE)) return;
    story_deselect(g);
    if (g->tool == RELOCATE) {
        move(g,r);
        return;
    }
    g->following = g->house_follow = 0;
    g->message_time = g->find_left = g->house_highlight = 0;
    g->ride_kind = r->kind;
    g->ride_visitor = -1;
    g->panel = RIDE_PANEL;
    g->cue = CUE_OPEN;
}

void ride_turn(Game *g, CityId id)
{
    const Ride *r = city_ride_by_id(g->city,id);
    if (!r || !ready(g) || ride_turns(r->kind) < 2) return;
    story_deselect(g);
    move(g,r);
}

void ride_find(Game *g, RideKind kind)
{
    const Ride *r = city_ride_kind(g->city,kind);
    if (!r) return;
    story_deselect(g);
    ride_center(g,r);
    g->following = g->house_follow = 0;
    g->house_selected = r->id;
    g->house_highlight = 5;
    g->message_time = g->find_left = 0;
    g->panel = NO_PANEL;
    g->cue = CUE_TAP;
}

static void claim(Game *g, const Ride *r)
{
    Payout paid;
    if (r->phase != RIDE_PAYS) return;
    if (!city_ride_claim(g->city,r->id,&paid)) {
        editor_message(g,"No room for coins. The pay is waiting.");
        return;
    }
    pickup_reward(g,g->pointer,paid);
    editor_message(g,TextFormat("%s   +%d coins   +%d XP",ride_name(r->kind),paid.coins,paid.xp));
    g->cue = CUE_COLLECT;
    g->dirty = true;
}

static void choose(Game *g, const Ride *r, int who)
{
    // Someone who became busy after the choice must still be removable.
    if (who == g->ride_visitor) g->ride_visitor = -1;
    else if (r->phase == RIDE_OPEN && ride_carries(r->kind,who) && ride_guest(&g->day,who) &&
             resident_available(g,who) && !reacting(g,who)) g->ride_visitor = who;
    else return;
    g->cue = CUE_TAP;
}

static void start(Game *g, const Ride *r, int who)
{
    if (who != g->ride_visitor || !resident_available(g,who) || reacting(g,who) ||
        !city_ride_start(g->city,r->id,who)) return;
    editor_message(g,TextFormat("%s is on the way to the %s!",resident_names[who],ride_name(r->kind)));
    g->ride_visitor = -1;
    g->panel = NO_PANEL;
    g->cue = CUE_TAP;
    g->dirty = true;
}

void ride_action(Game *g, Action a)
{
    if (!ready(g) || g->tool != BROWSE) return;
    const bool map = g->panel == NO_PANEL, panel = g->panel == RIDE_PANEL;
    const bool shop = g->panel == BUILD_PANEL && g->build_page == RIDES_PAGE;
    const bool visitor = a.type == ACT_RIDE_VISITOR || a.type == ACT_RIDE_START;
    const RideKind kind = visitor ? g->ride_kind : (RideKind)a.value;
    const Ride *r = city_ride_kind(g->city,kind);
    if (!visitor && panel && kind != g->ride_kind) return;
    if (a.type == ACT_RIDE_BUY) {
        if (shop && !r && ride_price(kind) && g->day.kitchen.coins >= ride_price(kind) && ride_section_ready(g->city))
            start_preview(g,kind,NULL);
        return;
    }
    if (!r) return;
    if (a.type == ACT_RIDE_MOVE && (shop || panel)) move(g,r);
    if (a.type == ACT_RIDE_FIND && shop) ride_find(g,kind);
    if (a.type == ACT_RIDE_PANEL && map) ride_select(g,r->id);
    if (a.type == ACT_RIDE_CLAIM && (map || panel)) claim(g,r);
    if (a.type == ACT_RIDE_VISITOR && panel) choose(g,r,a.value);
    if (a.type == ACT_RIDE_START && panel) start(g,r,a.value);
}

void ride_confirm(Game *g)
{
    if (!placing_ride(g) || !ready(g) || g->panel != NO_PANEL) return;
    const RideKind kind = g->ride_kind;
    const Ride *own = city_ride_kind(g->city,kind);
    const Cell at = {g->preview.x,g->preview.y};
    const bool moving = own != NULL;
    if (!g->pinned || !(moving ? city_ride_move(g->city,&g->town,own->id,at,g->preview_flipped) :
                                 city_ride_buy(g->city,&g->town,kind,at,g->preview_flipped) != 0)) {
        editor_message(g,"Choose a free spot on a finished boardwalk section.");
        return;
    }
    g->tool = BROWSE;
    g->pinned = false;
    g->preview_flipped = 0;
    g->house_hover = 0;
    g->cue = CUE_PLACE;
    g->dirty = true;
    story_layout_changed(g,-1);
    editor_message(g,moving ? TextFormat("%s moved for free.",ride_name(kind)) :
                              TextFormat("%s is open! Click it to invite a visitor.   +1 XP",ride_name(kind)));
}
