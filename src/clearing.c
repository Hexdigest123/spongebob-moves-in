/* Interactive Story scenery. The drawable piece, not just the tile below
 * the pointer, determines which plant is offered and charged for. */
#include "editor.h"
#include "core/city_clear.h"
#include "core/drops.h"
#include "render/scenery.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static void select_piece(Game *g, SceneryHit hit)
{
    g->clear_cell = hit.cell;
    g->clear_part = hit.part;
    g->clear_kind = hit.kind;
}

// Quest 40040 points at a specific sprout in the supplied map. Here the
// player can expand in any direction. Prefer a sprout near the center of
// their new parcel, with a clear line of sight to at least one opaque pixel.
void story_locate_scenery(Game *g, const Art *art)
{
    g->locate_scenery = false;
    if (g->mode != STORY || g->panel != NO_PANEL || !day_expansions(&g->day)) return;
    TownCamera previous = g->camera;
    float best = INFINITY;
    g->camera.zoom = ZOOM_MAX;
    // Search a newly visited outer parcel first, without walking the entire city.
    Cell focus;
    Vector2 middle = {VIEW_W/2,VIEW_H/2}, at = screen_grid(previous,middle);
    bool outer = g->city && city_pick((CityCamera){at.x,at.y,previous.zoom},middle,&focus) &&
                 !town_inside(focus) && city_owned(g->city,focus);
    for (int id = outer ? -1 : 0; id < MAP_PARCELS; ++id) {
        if (!id && isfinite(best)) break;
        Cell p;
        if (id < 0) {
            Cell parcel = city_parcel(focus);
            p = (Cell){parcel.x*DAY_EDGE,parcel.y*DAY_EDGE};
        } else {
            p = parcel_origin(id);
            if (!day_owned(&g->day,p)) continue;
        }
        bool opening = (id == 5 || id == 6 || id == 9 || id == 10);
        for (int y = 0; y < DAY_EDGE; ++y) {
            for (int x = 0; x < DAY_EDGE; ++x) {
                Cell c = {p.x+x,p.y+y};
                g->camera.center = project(c.x,c.y);
                SceneryHit hit;
                if (day_clearing(&g->day,c,0) >= 0 || !scenery_piece(g,art,c,0,&hit)) continue;
                float cost = (opening ? 30 : 0) + (hit.kind == SPROUT ? 0 : 7) + hypotf(x-4,y-4);
                if (cost >= best) continue;
                Rectangle b = hit.box;
                for (int k = 0; k < 9; ++k) {
                    Vector2 q = {b.x+b.width*(1+k%3)/4,b.y+b.height*(1+k/3)/4};
                    SceneryHit top;
                    if (pick_object(g,art,q) >= 0 || !pick_scenery(g,art,q,&top) ||
                        top.cell.x != c.x || top.cell.y != c.y || top.part != 0) continue;
                    select_piece(g,hit);
                    best = cost;
                    break;
                }
            }
        }
    }
    if (!isfinite(best)) {
        g->camera = previous;
        editor_message(g,"No exposed scenery here. Try moving a building.");
        return;
    }
    g->camera.center = project(g->clear_cell.x,g->clear_cell.y);
    g->find_index = -1;
    g->find_left = 6;
    editor_message(g,TextFormat("Click the highlighted %s, then choose Clear.",catalog[g->clear_kind].name));
}

bool story_scenery(Game *g, const Art *art, bool click)
{
    if (g->mode != STORY || g->panel != NO_PANEL || g->tool != BROWSE ||
        (!click && (g->find_left > 0 || !day_expansions(&g->day)))) return false;
    SceneryHit hit;
    if (!pick_scenery(g,art,g->pointer,&hit)) return false;
    if (click) story_deselect(g);
    if (!day_expansions(&g->day)) {
        editor_message(g,"Buy your first parcel to unlock clearing.");
        return true;
    }
    select_piece(g,hit);
    if (!click) return true;
    g->find_left = g->message_time = 0;
    int job = day_clearing(&g->day,hit.cell,hit.part);
    if (job >= 0) story_clear_job(g,job);
    else {
        g->panel = CLEAR_PANEL;
        g->cue = CUE_TAP;
    }
    return true;
}

static void reward(Game *g, Vector2 point, Kind kind, Payout paid)
{
    char extra[48] = "";
    if (paid.jelly) snprintf(extra,sizeof extra,"   +%d jelly",paid.jelly);
    if (paid.coins)
        editor_message(g,TextFormat("First clear!   +%d coins   +%d XP%s",paid.coins,paid.xp,extra));
    else
        editor_message(g,TextFormat("%s cleared!   +%d XP%s",catalog[kind].name,paid.xp,extra));
    pickup_reward(g,point,paid);
    drops_resettle(&g->day,&g->town,g->city);
    g->cue = CUE_HARVEST;
    g->dirty = true;
}

void story_clear(Game *g)
{
    if (g->mode != STORY || g->tool != BROWSE || g->panel != CLEAR_PANEL || g->cake.preview) return;
    Cell c = g->clear_cell;
    if (city_at(g->city,c) || (town_inside(c) && g->town.paths[c.y][c.x]) ||
        town_at(&g->town,footprints,c) >= 0) return;
    Payout paid;
    if (day_clear_offer(&g->day,g->clear_kind).seconds && !city_work_slots(g->city,&g->day)) {
        editor_message(g,"Both jobs are busy. Wait for a build or clearing to finish.");
        return;
    }
    if (!city_start_clearing(g->city,&g->day,c,g->clear_part,g->clear_kind,&paid)) {
        editor_message(g,"Couldn't start clearing here.");
        return;
    }
    if (city_home_count(g->city)) city_houses_replan(g->city);
    g->panel = NO_PANEL;
    if (paid.xp) reward(g,cell_screen(g->camera,c.x,c.y),g->clear_kind,paid);
    else {
        g->dirty = true;
        g->cue = CUE_PLANT;
        editor_message(g,TextFormat("Clearing %s. Pop the star when it's ready!",catalog[g->clear_kind].name));
    }
}

CakeArea story_cake_area(const Game *g, const Art *art)
{
    if (!g || !art || g->mode != STORY || g->panel != CLEAR_PANEL || g->tool != BROWSE ||
        !day_cake_unlocked(&g->day) || !cake_center_in_range(g->clear_cell) ||
        !town_land(g,g->clear_cell)) return (CakeArea){0};

    CakeArea area = {.center=g->clear_cell};
    bool selected = false;
    for (int y = 0; y < CAKE_SIDE; ++y) {
        for (int x = 0; x < CAKE_SIDE; ++x) {
            Cell c = {area.center.x+x-CAKE_RADIUS,area.center.y+y-CAKE_RADIUS};
            int parts = city_cake_parts(g->city,&g->day,&g->town,c);
            for (int part = 0; part < 2; ++part) {
                SceneryHit hit;
                if (!(parts & (1 << part)) || !scenery_piece(g,art,c,part,&hit)) continue;
                if (y == CAKE_RADIUS && x == CAKE_RADIUS && part == g->clear_part &&
                    hit.kind == g->clear_kind) selected = true;
                area.parts[y][x] |= 1 << part;
                ++area.count;
            }
        }
    }
    // A surviving companion or neighbor cannot stand in for the clicked piece.
    return selected ? area : (CakeArea){0};
}

bool story_use_cake(Game *g, const Art *art)
{
    if (!g || !g->cake.preview) return false;
    CakeArea area = story_cake_area(g,art);
    const CakeArea *shown = &g->cake.area;
    if (!area.count || area.count != shown->count ||
        area.center.x != shown->center.x || area.center.y != shown->center.y ||
        memcmp(area.parts,shown->parts,sizeof area.parts)) return false;
    if (!city_use_cake(g->city,&g->day,&g->town,&area)) return false;
    drops_resettle(&g->day,&g->town,g->city);
    g->cake.preview = false;
    g->dirty = true;
    g->panel = NO_PANEL;
    g->cue = CUE_TAP;
    editor_message(g,TextFormat("Exploding cake cleared %d piece%s!",area.count,area.count == 1 ? "" : "s"));
    return true;
}

void story_clear_job(Game *g, int index)
{
    if (g->mode != STORY || g->tool != BROWSE || g->panel != NO_PANEL ||
        index < 0 || index >= CLEAR_JOB_COUNT) return;
    ClearingJob job = g->day.clearing[index];
    if (!job.kind || (unsigned)job.kind >= KIND_COUNT || job.ticks < 0 || city_at(g->city,job.cell)) return;
    if (job.ticks) {
        int s = 1 + (job.ticks-1)/SIM_HZ;
        bool queued = city_work_queued(g->city,&g->day,&g->day.clearing[index].ticks);
        editor_message(g,queued ? "Waiting for a free worker. Clearing will resume automatically." :
                       TextFormat("Clearing %s   %d:%02d left",catalog[job.kind].name,s/60,s%60));
        g->cue = CUE_TAP;
        return;
    }
    Payout paid;
    if (city_collect_clearing(g->city,&g->day,index,&paid)) reward(g,g->pointer,job.kind,paid);
}
