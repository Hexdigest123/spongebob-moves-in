/* Interactive Story scenery. The drawable piece, not just the tile below
 * the pointer, determines which plant is offered and charged for. */
#include "editor.h"
#include "render/scenery.h"

#include <math.h>
#include <stdio.h>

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
    for (int id = 0; id < MAP_PARCELS; ++id) {
        Cell p = parcel_origin(id);
        if (!day_owned(&g->day,p)) continue;
        bool opening = (id == 5 || id == 6 || id == 9 || id == 10);
        for (int y = 0; y < DAY_EDGE; ++y) {
            for (int x = 0; x < DAY_EDGE; ++x) {
                Cell c = {p.x+x,p.y+y};
                g->camera.center = project(c.x,c.y);
                SceneryHit hit;
                if (!scenery_piece(g,art,c,0,&hit)) continue;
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
    g->cue = CUE_HARVEST;
    g->dirty = true;
}

void story_clear(Game *g)
{
    Cell c = g->clear_cell;
    if (!town_inside(c) || g->town.paths[c.y][c.x] || town_at(&g->town,footprints,c) >= 0) return;
    Payout paid;
    if (!day_start_clearing(&g->day,c,g->clear_part,g->clear_kind,&paid)) {
        editor_message(g,"Couldn't start clearing here.");
        return;
    }
    g->panel = NO_PANEL;
    if (paid.xp) reward(g,cell_screen(g->camera,c.x,c.y),g->clear_kind,paid);
    else {
        g->dirty = true;
        g->cue = CUE_PLANT;
        editor_message(g,TextFormat("Clearing %s. Pop the star when it's ready!",catalog[g->clear_kind].name));
    }
}

void story_clear_job(Game *g, int index)
{
    if (index < 0 || index >= CLEAR_JOB_COUNT) return;
    ClearingJob job = g->day.clearing[index];
    if (!job.kind) return;
    if (job.ticks) {
        int s = (job.ticks+SIM_HZ-1)/SIM_HZ;
        editor_message(g,TextFormat("Clearing %s   %d:%02d left",catalog[job.kind].name,s/60,s%60));
        g->cue = CUE_TAP;
        return;
    }
    Payout paid;
    if (day_collect_clearing(&g->day,index,&paid)) reward(g,g->pointer,job.kind,paid);
}
