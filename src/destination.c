/* Destination input changes only the current trip's camera and site slots.
 * The town editor keeps its own selection, road history and projection. */
#include "editor.h"
#include "ui/widgets.h"

#include <math.h>
#include <stddef.h>

static void home(TownCamera *camera, int map)
{
    // Keep the original trap clearing in view with room for the new slopes.
    float middle = map == TICKI ? 6 : map == MEADOW ? 10 : (DEST_SIZE-1)*.5f;
    *camera = (TownCamera){project(middle,middle),ZOOM_HOME};
    if (map == LAGOON) camera->center.y -= 70; // Frame the swimmers below the title.
}

void destination_camera(Game *g, Vector2 delta, int zoom, Vector2 anchor)
{
    DestinationEditor *e = &g->destination;
    TownCamera *camera = &e->views[e->map];
    if (delta.x || delta.y) camera_pan(camera,delta);
    if (zoom < 1-camera->zoom) zoom = 1-camera->zoom;
    if (zoom) camera_zoom(camera,zoom,anchor);
    Vector2 p = screen_grid(*camera,(Vector2){VIEW_W/2,VIEW_H/2});
    float edge = destination_size(e->map)-2;
    camera->center = project(fminf(edge,fmaxf(1,p.x)),fminf(edge,fmaxf(1,p.y)));
}

static void reset_preview(DestinationEditor *e)
{
    e->kind = SITE_NONE;
    e->flipped = 0;
    e->pinned = false;
    e->pin = (Cell){-1,-1};
}

static void browse(Game *g)
{
    DestinationEditor *e = &g->destination;
    e->mode = DEST_BROWSE;
    e->selected = -1;
    reset_preview(e);
    g->field_jelly = 0;
    g->field_aim = (Vector2){0};
    g->message_time = 0;
}

void destination_open(Game *g, int map)
{
    if (g->mode != STORY || g->tool != BROWSE || !day_destination_open(&g->day,map)) return;
    story_deselect(g);
    browse(g);
    g->destination.map = map;
    if (map == TICKI) {
        g->tiki_start = g->clock.ticks;
        g->tiki_guest = g->day.tiki.phase == TIKI_HOME ? SPONGEBOB : g->day.tiki.visitor;
        if (g->day.tiki.phase == TIKI_ARRIVING)
            g->canoe_launch = g->clock.ticks+g->day.tiki.ticks;
    }
    TownCamera *view = &g->destination.views[map];
    if (!view->zoom || (map == LAGOON && (g->day.lagoon.phase != LAGOON_HOME ||
        g->lagoon_walker || g->day.beach.travel))) home(view,map);
    g->fisher = SPONGEBOB;
    g->panel = DESTINATION_PANEL;
    g->cue = CUE_OPEN;
    int guest = g->day.lagoon.visitor;
    if (meal_target(g,guest) && day_hungry(&g->day,guest))
        tray_reveal(g,g->day.wishes[guest].food);
    if (map == LAGOON && !g->day.larry_met) {
        g->day.larry_met = 1;
        g->dirty = true;
        editor_message(g,"Meet Larry! Open his beach menu to bring the Gym to town.");
    }
}

static void fish_here(Game *g, Vector2 spot)
{
    TownCamera *view = &g->destination.views[MEADOW];
    view->center = project(spot.x,spot.y);
    view->center.y -= 30;
    destination_camera(g,(Vector2){0},0,(Vector2){0});
}

Cell destination_preview(const Game *g)
{
    const DestinationEditor *e = &g->destination;
    // A turn can temporarily block confirmation without losing the chosen tile.
    if (e->pin.x >= 0) return e->pin;
    Footprint size = site_size(e->kind,e->flipped);
    return destination_cell(e->views[e->map],e->map,g->pointer,size);
}

static void pin_site(Game *g, Cell pin)
{
    DestinationEditor *e = &g->destination;
    PlaceResult result = day_site_check_facing(&g->day,e->map,e->kind,pin,e->selected,e->flipped);
    e->pinned = result == PLACE_OK;
    if (result != PLACE_OK) {
        if (e->map == TICKI && result == PLACE_OUTSIDE) {
            editor_message(g,"Pin on green sand tiles.");
            return;
        }
        if (e->map == TICKI && result == PLACE_OCCUPIED) {
            Footprint size = site_size(e->kind,e->flipped);
            for (int x = 0; x < size.w; ++x)
                for (int y = 0; y < size.h; ++y)
                    if (ticki_reserved((Cell){pin.x+x,pin.y+y})) {
                        editor_message(g,"Pin on green sand tiles.");
                        return;
                    }
        }
        editor_message(g,result == PLACE_OCCUPIED ? "That spot is taken. Pick another spot." :
                         result == PLACE_FULL ? "No more room for this piece." :
                         result == PLACE_INVALID ? "Not enough coins." : "Choose open ground inside the grid.");
        return;
    }
    e->pin = pin;
    g->message_time = 0;
    g->cue = CUE_TAP;
}

static void greet(Game *g, int index)
{
    // Cast order follows HEX-439 through HEX-452.
    static const char *const lines[TIKI_COUNT] = {
        "Hear that whistle? Right between my teeth!",
        "I'll call the tune. Both banks sing it back!",
        "I'm awake! Just resting my high notes.",
        "My specs are square. So are your pants!",
        "Through these goggles, every bubble's a note.",
        "Watch my brows! Up for high, down for low.",
        "Peekaboo! I sing from the flower beds.",
        "The sky matches my stripes at sundown.",
        "Don't let the horns fool you. I sing softly.",
        "Blue for the sea, pink for the melody!",
        "A wave gave me this crown. Want to sing along?",
        "Tap twice when I tip my hat!",
        "Orange up top, teal down low. Here we go!",
        "Two front teeth, two beats. Ticki, tacka!"
    };
    if (index < 0 || index >= TIKI_COUNT) return;
    TikiTrip *trip = &g->day.tiki;
    if (day_tiki_meet(&g->day,index)) g->dirty = true;
    if (trip->phase == TIKI_HOME || trip->phase == TIKI_RETURN)
        editor_message(g,"Bring SpongeBob or Squidward to Music Grove to meet the singers!");
    else if (trip->phase == TIKI_ARRIVING)
        editor_message(g,TextFormat("Here comes %s! Say hello when he arrives.",resident_names[trip->visitor]));
    else if (index == 3 && trip->visitor == SQUIDWARD)
        editor_message(g,"I spy a canoe! Is that a smile, Squidward?");
    else
        editor_message(g,lines[index]);
    g->cue = CUE_TAP;
}

void destination_action(Game *g, Action action)
{
    DestinationEditor *e = &g->destination;
    int map = e->map, i = action.value;
    FirstDay *d = &g->day;
    if (g->mode != STORY || g->panel != DESTINATION_PANEL || !day_destination_open(d,map)) return;
    if (action.type == ACT_FLIP || action.type == ACT_TURN_BACK) i = e->selected;
    const Site *s = i >= 0 && i < DEST_LIMIT ? &d->sites[map][i] : NULL;
    bool selected = s && s->kind && e->mode == DEST_INSPECT && i == e->selected;
    switch (action.type) {
    case ACT_MEAL: case ACT_TRAY_SCROLL: case ACT_RESIDENT:
        if (lagoon_tray(g)) story_action(g,action);
        return;
    case ACT_CLOSE:
    case ACT_DEST_RETURN:
        g->drag_food = -1;
        if (action.type == ACT_CLOSE && e->mode == DEST_PLACE) {
            e->mode = e->selected < 0 ? DEST_BUILD : DEST_INSPECT;
            reset_preview(e);
            g->message_time = 0;
            g->cue = CUE_CLOSE;
            return;
        }
        if (action.type == ACT_DEST_RETURN || e->mode == DEST_BROWSE) g->panel = NO_PANEL;
        browse(g);
        g->cue = CUE_CLOSE;
        return;
    case ACT_SPEED: story_action(g,action); return;
    case ACT_ZOOM: destination_camera(g,(Vector2){0},i,(Vector2){VIEW_W/2,VIEW_H/2}); return;
    case ACT_GRID: e->grid = !e->grid; return;
    case ACT_HOME: home(&e->views[map],map); return;
    case ACT_TIKI_PANEL:
        if (map != TICKI || e->mode != DEST_BROWSE) return;
        e->mode = DEST_TIKI;
        g->message_time = 0;
        g->cue = CUE_OPEN;
        return;
    case ACT_TIKI_MEET:
        if (map == TICKI && e->mode == DEST_BROWSE) greet(g,i);
        return;
    case ACT_TIKI_CHOOSE:
        if (map != TICKI || e->mode != DEST_TIKI || d->tiki.phase != TIKI_HOME ||
            (i != SPONGEBOB && i != SQUIDWARD)) return;
        g->tiki_guest = i;
        g->cue = CUE_TAP;
        return;
    case ACT_TIKI_VISIT:
    case ACT_TIKI_START:
    case ACT_TIKI_RETURN:
    case ACT_TIKI_CLAIM: {
        if (map != TICKI || e->mode != DEST_TIKI) return;
        Payout paid = {0};
        if (action.type == ACT_TIKI_VISIT) {
            if (d->tiki.phase != TIKI_HOME || tiki_visit_blocker(g) ||
                !day_tiki_visit_for(d,g->tiki_guest == SQUIDWARD ? SQUIDWARD : SPONGEBOB)) return;
            g->canoe_launch = g->clock.ticks+TIKI_TRAVEL;
        } else if (action.type == ACT_TIKI_START) {
            if (!day_tiki_start(d)) return;
        } else if (action.type == ACT_TIKI_RETURN) {
            if (!day_tiki_return(d)) return;
        } else if (!day_tiki_claim(d,&paid)) return;
        browse(g);
        home(&e->views[map],map);
        if (action.type == ACT_TIKI_CLAIM) {
            pickup_reward(g,g->pointer,paid);
            editor_message(g,TextFormat("+%d coins   +%d XP   +%d jelly",paid.coins,paid.xp,paid.jelly));
            g->cue = CUE_COLLECT;
        } else {
            if (action.type == ACT_TIKI_VISIT)
                editor_message(g,"Click a singer to say hello or Music Grove to start the chorus.");
            g->cue = CUE_TAP;
        }
        break;
    }
    case ACT_BEACH_PANEL:
        if (map != LAGOON || e->mode != DEST_BROWSE || !d->larry_met) return;
        e->mode = DEST_BEACH;
        g->message_time = 0;
        g->cue = CUE_OPEN;
        return;
    case ACT_GYM_SITE:
        if (map != LAGOON || e->mode != DEST_BEACH || !d->larry_met) return;
        browse(g);
        g->panel = NO_PANEL;
        if (day_placed(d,GYM_LOT)) story_action(g,(Action){ACT_FIND,GYM});
        else story_action(g,(Action){ACT_LOT,GYM_LOT});
        return;
    case ACT_BEACH_START:
        if (map != LAGOON || e->mode != DEST_BEACH || !resident_available(g,LARRY) ||
            enjoying_meal(g,LARRY) || (i == CONTEST && (!resident_available(g,SANDY) || enjoying_meal(g,SANDY))) ||
            !day_beach_start(d,i)) return;
        browse(g);
        home(&e->views[LAGOON],LAGOON);
        editor_message(g,i == CONTEST ? "Larry and Sandy are walking to the Goo Lagoon sign." :
                                        "Larry is walking to the Goo Lagoon sign.");
        g->cue = CUE_TAP;
        break;
    case ACT_LARRY_CLAIM:
    case ACT_BEACH_CLAIM: {
        if (map != LAGOON || e->mode != DEST_BEACH) return;
        Payout paid;
        if (action.type == ACT_LARRY_CLAIM ? !day_larry_claim(d,&paid) : !day_beach_claim(d,i,&paid))
            return;
        pickup_reward(g,g->pointer,paid);
        editor_message(g,TextFormat("+%d coins   +%d XP%s",paid.coins,paid.xp,paid.jelly ? "   +1 jelly" : ""));
        g->cue = CUE_COLLECT;
        break;
    }
    case ACT_FIELD_JELLY:
        if (map != MEADOW || e->mode != DEST_BROWSE || e->grid || (unsigned)i >= FIELD_SWIMMERS) return;
        if (fields_taken(g) & (1u<<i)) return;
        g->field_jelly = i+1;
        g->field_tap = g->clock.ticks;
        g->field_aim = field_jelly_spot(g,i);
        g->fisher = !ui_activity_available(g,SPONGEBOB) && ui_activity_available(g,PATRICK) ?
                    PATRICK : SPONGEBOB;
        fish_here(g,g->field_aim);
        e->mode = DEST_FISH;
        g->message_time = 0;
        g->cue = CUE_TAP;
        return;
    case ACT_FIELDS:
        if (map != MEADOW || e->mode != DEST_BROWSE || day_trip(d,i) < 0 ||
            !d->trips[day_trip(d,i)].fields) return;
        story_action(g,action);
        return;
    case ACT_DEST_FISH:
        if (map != MEADOW || e->mode != DEST_BROWSE) return;
        for (int j = 0; j < TRIP_COUNT; ++j) {
            FishingTrip trip = d->trips[j];
            if (!trip.fields || !trip.members) continue;
            g->fisher = j ? PATRICK : SPONGEBOB;
            if (!trip.ticks) break;
        }
        e->mode = DEST_FISH;
        g->cue = CUE_OPEN;
        return;
    case ACT_FISH_PANEL: case ACT_FISH_SOLO: case ACT_FISH_PAIR: case ACT_FISH_CLAIM: {
        if (map != MEADOW || e->mode != DEST_FISH) return;
        bool start = action.type == ACT_FISH_SOLO || action.type == ACT_FISH_PAIR;
        int before = day_trip(d,i);
        story_action(g,action);
        int trip = day_trip(d,i);
        if (action.type == ACT_FISH_CLAIM && before >= 0 && trip < 0) {
            // A second click must not hit a different trip's Start button.
            browse(g);
            return;
        }
        if (start && before < 0 && trip >= 0) {
            Vector2 c = g->field_spot[trip];
            Vector2 p = field_jelly_spot(g,d->field_target[trip]-1);
            fish_here(g,(Vector2){(p.x+c.x)*.5f,(p.y+c.y)*.5f});
            if (g->field_jelly) browse(g);
        }
        return;
    }
    case ACT_BUILD:
        browse(g);
        e->mode = DEST_BUILD;
        g->cue = CUE_OPEN;
        return;
    case ACT_PICK:
        if (e->mode != DEST_BUILD || i <= SITE_NONE || i >= SITE_COUNT ||
            site_defs[i].map != map || d->kitchen.coins < site_defs[i].price ||
            site_count(d,map,i) >= site_defs[i].limit) return;
        e->kind = i;
        e->mode = DEST_PLACE;
        g->cue = CUE_TAP;
        return;
    case ACT_DEST_TILE:
        if (e->mode == DEST_PLACE) {
            e->pin = (Cell){-1,-1};
            pin_site(g,destination_preview(g));
        }
        else browse(g);
        return;
    case ACT_SITE_SELECT:
        if (!s || !s->kind || e->mode == DEST_PLACE) return;
        browse(g);
        e->selected = i;
        e->mode = DEST_INSPECT;
        g->cue = CUE_TAP;
        return;
    case ACT_MOVE:
    case ACT_FLIP:
    case ACT_TURN_BACK:
        if (selected) {
            e->kind = s->kind;
            e->flipped = site_flipped(d,map,i);
            e->mode = DEST_PLACE;
        } else if (action.type == ACT_MOVE || e->mode != DEST_PLACE) return;
        g->message_time = 0;
        g->cue = CUE_TAP;
        if (action.type != ACT_MOVE) {
            int count = site_rotatable(e->kind) ? 4 : 2;
            int step = action.type == ACT_TURN_BACK ? -1 : 1;
            e->flipped = (e->flipped+count+step)%count;
            if (e->pin.x < 0 && s) e->pin = (Cell){s->x,s->y};
            if (e->pin.x >= 0) pin_site(g,e->pin);
        }
        return;
    case ACT_CONFIRM:
        if (e->mode != DEST_PLACE || !e->pinned ||
            !day_site_place_facing(d,map,e->kind,e->pin,e->selected,e->flipped)) return;
        browse(g);
        g->cue = CUE_PLACE;
        break;
    case ACT_REMOVE:
        if (!selected || !day_site_remove(d,map,i)) return;
        browse(g);
        g->cue = CUE_STASH;
        break;
    case ACT_SITE_START:
        if (!selected || !day_site_start(d,map,i)) return;
        browse(g);
        g->cue = CUE_TAP;
        break;
    case ACT_SITE_CLAIM: {
        Payout paid;
        if ((!selected && e->mode != DEST_BROWSE) || !day_site_claim(d,map,i,&paid)) return;
        pickup_reward(g,g->pointer,paid);
        browse(g);
        g->cue = CUE_COLLECT;
        break;
    }
    default: return;
    }
    g->dirty = true;
}
