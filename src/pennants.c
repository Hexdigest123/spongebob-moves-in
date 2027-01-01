#include "editor.h"
#include "core/prizes.h"

// The shelf shows Story decorations first, then one card per kind of prize,
// then earned lengths in claim order.
static size_t first_pennant(const Game *g)
{
    int slots[PRIZE_LIMIT];
    return (size_t)(day_storage_count(&g->day)+prize_cards(&g->day,slots)+(g->day.snow.fort == FORT_STORED));
}

size_t stored_pennants(const Game *g)
{
    size_t count = 0;
    for (size_t i = 0; i < city_pennant_count(g->city); ++i) count += !city_pennant(g->city,i)->placed;
    return count;
}

size_t decoration_count(const Game *g)
{
    return (size_t)(day_storage_count(&g->day)+prizes_stored(&g->day,-1)+(g->day.snow.fort == FORT_STORED))+
           stored_pennants(g);
}

size_t storage_cards(const Game *g) { return first_pennant(g)+stored_pennants(g); }

// Action keys are one-based ordinals, never truncated City IDs.
int pennant_key(const Game *g, CityId id)
{
    const CityPennant *p = city_pennant_by_id(g->city,id);
    return p ? (int)(p-city_pennant(g->city,0)+1) : 0;
}

static void preview_pennant(Game *g, const CityPennant *p)
{
    g->pennant_moving = p->id;
    g->pennant_selected = p->placed ? p->id : 0;
    g->house_moving = g->house_hover = g->branch_moving = g->branch_selected = 0;
    g->branch_preview = false;
    g->restore_lot = 0;
    g->selected = g->hovered = g->moving = -1;
    g->preview = (Object){FESTIVAL_PENNANTS,p->at.x,p->at.y};
    g->preview_flipped = p->facing;
    g->pinned = p->placed;
    g->panel = NO_PANEL;
    g->tool = PLACE;
    g->following = g->house_follow = 0;
    g->message_time = g->find_left = g->house_highlight = 0;
    g->cue = CUE_TAP;
    if (!p->placed) editor_preview_at(g,g->pointer);
}

void pennant_select(Game *g, CityId id)
{
    const CityPennant *p = city_pennant_by_id(g->city,id);
    if (!p || !p->placed || g->mode != STORY || city_story(g->city) != &g->day ||
        g->panel != NO_PANEL || (g->tool != BROWSE && g->tool != RELOCATE) || g->drag_food >= 0) return;
    story_deselect(g);
    if (g->tool == RELOCATE) {
        preview_pennant(g,p);
        return;
    }
    g->following = g->house_follow = 0;
    g->pennant_selected = id;
    g->message_time = g->find_left = g->house_highlight = 0;
    g->panel = PENNANT_PANEL;
    g->cue = CUE_OPEN;
}

static void changed(Game *g, bool stored)
{
    g->panel = NO_PANEL;
    g->tool = BROWSE;
    g->pennant_selected = g->pennant_moving = g->house_hover = 0;
    g->pinned = false;
    g->preview_flipped = 0;
    g->dirty = true;
    g->cue = stored ? CUE_STASH : CUE_PLACE;
    if (story_layout_changed(g,FESTIVAL_PENNANTS))
        editor_message(g,stored ? "Pennants stored in Build > Decor > Storage." : "Festival Pennants placed!");
}

void pennant_action(Game *g, Action a)
{
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 || !a.value ||
        city_story(g->city) != &g->day) return;
    size_t index = (unsigned)a.value-1;
    const CityPennant *p = city_pennant(g->city,index);
    if (!p) return;
    if (a.type == ACT_PENNANT_RESTORE) {
        if (p->placed || g->panel != BUILD_PANEL || g->build_page != STORAGE_PAGE) return;
        size_t row = first_pennant(g);
        for (size_t i = 0; i < index; ++i) row += !city_pennant(g->city,i)->placed;
        if (row/STORED_PER_PAGE != (size_t)g->storage_page) return;
        preview_pennant(g,p);
        return;
    }
    if (g->panel != PENNANT_PANEL || g->pennant_selected != p->id || !p->placed) return;
    if (a.type == ACT_PENNANT_MOVE) preview_pennant(g,p);
    if (a.type == ACT_PENNANT_STORE && city_pennant_store(g->city,p->id)) changed(g,true);
}

void pennant_confirm(Game *g)
{
    if (g->mode != STORY || g->tool != PLACE || g->panel != NO_PANEL || !g->pinned ||
        g->preview.kind != FESTIVAL_PENNANTS || preview_result(g) != PLACE_OK) return;
    Cell at = {g->preview.x,g->preview.y};
    if (city_pennant_place(g->city,&g->town,g->pennant_moving,at,g->preview_flipped)) changed(g,false);
    else editor_message(g,"Choose a clear tile away from doors.");
}
