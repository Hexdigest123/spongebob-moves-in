#include "clear_brush.h"
#include "core/city_clear.h"
#include "render/scenery.h"

#include <math.h>
#include <string.h>

int brush_slots(const Game *g)
{
    int slots = 0;
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) slots += !g->day.clearing[i].kind;
    int available = city_work_slots(g->city,&g->day);
    return slots < available ? slots : available;
}

void brush_begin(Game *g)
{
    memset(&g->brush,0,sizeof g->brush);
}

static bool enabled(const Game *g)
{
    return g && g->mode == STORY && g->tool == CLEAR_BRUSH &&
           day_expansions(&g->day) && day_has_cleared(&g->day);
}

// A classic clump's two visible pieces have separate prices and timers.
static bool selected(const Game *g, SceneryHit hit, int count)
{
    for (int i = 0; i < count; ++i) {
        ClearingJob j = g->brush.items[i];
        if (j.cell.x == hit.cell.x && j.cell.y == hit.cell.y && j.part == hit.part) return true;
    }
    return false;
}

// Both pick_scenery and scenery_piece check ownership, roads, buildings,
// and the current generated kind or surviving classic part.
static ClearOffer quote(const Game *g, SceneryHit hit)
{
    const FirstDay *d = &g->day;
    if (day_clearing(d,hit.cell,hit.part) >= 0) return (ClearOffer){0};
    if (town_inside(hit.cell)) {
        if (day_find_at(d,hit.cell) >= 0 || day_tree_at(d,hit.cell) >= 0) return (ClearOffer){0};
    } else if (!d->outer_parcels || city_story(g->city) != d) return (ClearOffer){0};
    ClearOffer offer = day_clear_offer(d,hit.kind);
    // The instant tutorial award is exclusively a single-piece transaction.
    return offer.seconds > 0 ? offer : (ClearOffer){0};
}

void brush_sample(Game *g, const Art *art, Vector2 start, Vector2 finish)
{
    if (!enabled(g) || !art || g->panel != NO_PANEL || !in_view(start) || !in_view(finish)) return;
    int slots = brush_slots(g);
    g->brush.full = g->brush.count >= slots;
    if (g->brush.full) return;

    // Trace opaque pixels between frames, including overhanging fronds.
    // Always visit the exact endpoints, even for a stationary click.
    float dx = finish.x-start.x, dy = finish.y-start.y;
    int steps = (int)ceilf(hypotf(dx,dy)/(2*zoom_scale(g->camera.zoom)));
    for (int i = 0; i <= steps; ++i) {
        Vector2 p = i == steps ? finish : (Vector2){start.x+dx*i/steps,start.y+dy*i/steps};
        SceneryHit hit;
        if (!pick_scenery(g,art,p,&hit) || selected(g,hit,g->brush.count) || pick_object(g,art,p) >= 0)
            continue;
        ClearOffer offer = quote(g,hit);
        if (!offer.cost) continue;
        g->brush.items[g->brush.count++] = (ClearingJob){hit.cell,hit.part,hit.kind,offer.seconds*SIM_HZ};
        g->brush.cost += offer.cost;
        if (g->brush.count == slots) {
            g->brush.full = true;
            break;
        }
    }
}

bool brush_confirm(Game *g, const Art *art)
{
    if (!enabled(g) || !art || g->panel != BRUSH_PANEL || g->brush.count < 1 ||
        g->brush.count > brush_slots(g) || g->brush.cost > g->day.kitchen.coins) return false;
    int cost = 0;
    for (int i = 0; i < g->brush.count; ++i) {
        ClearingJob j = g->brush.items[i];
        SceneryHit hit;
        if (!scenery_piece(g,art,j.cell,j.part,&hit) || hit.kind != j.kind || selected(g,hit,i)) return false;
        ClearOffer offer = quote(g,hit);
        if (!offer.cost || offer.seconds*SIM_HZ != j.ticks) return false;
        cost += offer.cost;
    }
    if (cost != g->brush.cost) return false;

    // Signed jobs require the exact attached day. Timed starts change only
    // that day; the exterior root stays intact until its star is collected.
    FirstDay before = g->day;
    for (int i = 0; i < g->brush.count; ++i) {
        ClearingJob j = g->brush.items[i];
        if (!city_start_clearing(g->city,&g->day,j.cell,j.part,j.kind,NULL)) {
            g->day = before;
            return false;
        }
    }
    if (city_home_count(g->city)) city_houses_replan(g->city);
    return true;
}
