#include "editor.h"
#include "dialogue.h"
#include "core/level.h"
#include "core/daily.h"
#include "core/quests.h"
#include "core/selling.h"
#include "platform/intro.h"
#include "render/hunt.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

// These moments are transitions of already saved achievements. Loading
// a town or dismissing a line cannot re-run the transaction that led here.
int story_stage(const FirstDay *d)
{
    if (day_expansions(d)) return day_has_cleared(d) ? TALK_CLEAR : TALK_LAND;
    if (day_built(d,BAKERY_LOT)) return TALK_BAKERY;
    if (d->wishes[DAVE].served) return TALK_LUNCH;
    if (day_built(d,DAVE_LOT)) return TALK_DAVE;
    if (d->harvests & FIRST_BURGER) return TALK_COOK;
    if (day_built(d,PINEAPPLE_LOT)) return TALK_PINEAPPLE;
    return TALK_INTRO;
}

void story_talk(Game *g, int scene)
{
    if (g->mode != STORY || g->tool != BROWSE || !story_line(scene,0) ||
        (g->panel != NO_PANEL && g->panel != PRODUCTION_PANEL)) return;
    if (scene == TALK_KAREN) {
        if (!day_built(&g->day,CHUM_LOT)) return;
        if (!g->day.karen_line) {
            g->day.karen_line = 1;
            g->dirty = true;
        }
    }
    g->talk_return = g->panel;
    g->talk_scene = scene;
    g->talk_index = scene == TALK_KAREN ? g->day.karen_line-1 : 0;
    g->panel = TALK_PANEL;
}

// A queued welcome survives leaving town during a drag or another panel.
static void welcome_residents(Game *g)
{
    if (g->pending_talk || g->pressed || g->panning ||
        g->drag_food >= 0 || g->tool != BROWSE || g->panel != NO_PANEL) return;
    if (g->day.workshop_welcome) story_action(g,(Action){ACT_WORKSHOP,0});
    else if (g->day.police_welcome) story_action(g,(Action){ACT_POLICE,0});
}

void story_milestone(Game *g, int before)
{
    int now = story_stage(&g->day);
    if (now > before) g->pending_talk = now;
    if (g->pending_talk && !g->pressed && g->drag_food < 0 && g->panel != TALK_PANEL) {
        story_talk(g,g->pending_talk);
        if (g->panel == TALK_PANEL) g->pending_talk = 0;
    }
    welcome_residents(g);
}

void story_camera(TownCamera *camera)
{
    camera_home(camera);
    camera->zoom = ZOOM_HOME + 1;
    camera->center.y -= 36;
}

// Choose a nearby spot to stand whenever the layout changes. Prefer streets
// and the front of the building, with space for the resident's wish cloud.
static void home_spots(Game *g)
{
    const Town *town = &g->town;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!day_present(&g->day,who)) continue;
        int index = who == KRABS ? 0 : day_lot_index(&g->day,day_home_lot(who));
        if (index < 0 || index >= town->count) continue;
        Object home = town->objects[index];
        Footprint size = town_footprint(town,footprints,index);
        float best = INFINITY;
        for (int y = 0; y < TOWN_SIZE; ++y) {
            for (int x = 0; x < TOWN_SIZE; ++x) {
                Cell c = {x,y};
                if (!day_owned(&g->day,c) || town_at(town,footprints,c) >= 0) continue;
                float dx = x - (home.x + size.w + 1), dy = y - (home.y + size.h - 1);
                float score = dx*dx + dy*dy + (town->paths[y][x] ? 0 : 6);
                if (score >= best) continue;
                Vector2 p = project(x,y);
                for (int j = 0; j < who; ++j) {
                    if (!day_present(&g->day,j)) continue;
                    Vector2 q = project(g->neighbors[j].x,g->neighbors[j].y);
                    if (fabsf(p.x-q.x) < 100 && fabsf(p.y-q.y) < 110) score += 100;
                }
                for (int j = 0; j < town->count; ++j) {
                    Object o = town->objects[j];
                    Footprint f = town_footprint(town,footprints,j);
                    Vector2 q = project(o.x+(f.w-1)*.5f,o.y+(f.h-1)*.5f);
                    float height = o.kind == GARDEN ? 30 : 170;
                    if (fabsf(q.x-p.x) < catalog[o.kind].width*.5f+20 &&
                        q.y >= p.y && q.y-p.y < height) score += 80;
                }
                if (score < best) {
                    best = score;
                    g->neighbors[who] = c;
                }
            }
        }
    }
}

void story_neighbors(Game *g)
{
    home_spots(g);
    walk_reset(g);
    fields_restore(g);
}

void story_layout_changed(Game *g, int kind)
{
    home_spots(g);
    walk_layout_changed(g,kind);
}

static bool single_plot(const Game *g)
{
    return g->production_index >= 0 && g->production_index < g->town.count &&
           g->town.objects[g->production_index].kind == GARDEN;
}

int available_slot(const Game *g)
{
    const Job *jobs = g->day.kitchen.jobs;
    int count = day_slots(&g->day,g->station);
    bool single = single_plot(g);
    for (int i = 0; i < count; ++i) {
        int slot = job_slot(g->station,i);
        if ((!single || slot == g->slot) && jobs[slot].food == -1) return slot;
    }
    return -1;
}

static void center_building(Game *g, int index)
{
    Object o = g->town.objects[index];
    Footprint f = town_footprint(&g->town,footprints,index);
    g->camera.center = project(o.x+(f.w-1)*.5f,o.y+(f.h-1)*.5f);
    g->camera.center.y -= 52;
}

static void preview(Game *g, int kind, int moving)
{
    g->pinned = moving >= 0 && g->panel == LIST_PANEL && catalog_flippable(kind);
    g->panel = NO_PANEL;
    g->tool = PLACE;
    g->selected = g->hovered = -1;
    g->moving = moving;
    g->find_left = 0;
    g->preview_flipped = moving >= 0 ? g->town.flipped[moving] : 0;
    g->preview.kind = kind;
    if (g->pinned) {
        g->preview = g->town.objects[moving];
        center_building(g, moving);
    } else editor_preview_at(g, g->pointer);
    g->cue = CUE_TAP;
    g->message_time = 0;
}

static void preview_lot(Game *g, int lot)
{
    if (lot >= TREE_OFFER && lot < TREE_OFFER+TREE_TYPES) {
        int i = lot-TREE_OFFER, kind = APPLE_TREE+i;
        if (day_trees(&g->day,-1) < TREE_LIMIT &&
            day_trees(&g->day,kind) < day_tree_limit(&g->day,kind) &&
            g->day.kitchen.coins >= tree_defs[i].price) preview(g,kind,-1);
        return;
    }
    if (lot >= LIGHT_OFFER && lot < LIGHT_OFFER+LIGHT_COUNT) {
        int i = lot-LIGHT_OFFER;
        if (day_built(&g->day,PINEAPPLE_LOT) && day_lights(&g->day) < LIGHT_LIMIT &&
            g->day.kitchen.coins >= light_prices[i]) preview(g,light_kinds[i],-1);
        return;
    }
    if (lot == PLOT_OFFER) {
        if (day_slots(&g->day,FARM) < day_plot_limit(&g->day) &&
            day_plot_price(&g->day) <= g->day.kitchen.coins)
            preview(g,GARDEN,-1);
        return;
    }
    if ((unsigned)lot >= LOT_COUNT || !day_unlocked(&g->day, lot)) return;
    if (lot == DAVE_LOT && g->day.kitchen.coins < DAVE_PRICE) {
        editor_message(g, "Dave's house costs 150 coins. Collect Pineapple rent.");
        return;
    }
    if (lot == BAKERY_LOT && g->day.kitchen.coins < BAKERY_PRICE) {
        editor_message(g, "The bakery costs 50 coins. Serve an order to earn more.");
        return;
    }
    if (g->day.kitchen.coins < lot_prices[lot]) {
        editor_message(g,TextFormat("Need %d more coins. Serve wishes or collect rent.",
                                     lot_prices[lot]-g->day.kitchen.coins));
        return;
    }
    preview(g, lot_kinds[lot], -1);
}

static void open_building(Game *g, int lot)
{
    if (g->panel == CONSTRUCTION_PANEL && g->construction_lot == lot) g->panel = NO_PANEL;
    int who = day_tenant(lot);
    if (who == PATRICK || who == SQUIDWARD || who == SANDY || who == PLANKTON)
        g->arrivals |= 1u << who;
    if (who == PLANKTON) {
        g->day.karen_line = 1;
        editor_message(g,"Plankton opened the Chum Bucket!   +10 XP");
    } else if (who == PATRICK || who == SQUIDWARD) {
        editor_message(g,TextFormat("%s moved in!   +10 XP   Grill: %d   Bakery: %d   Plots: up to %d",
                       resident_names[who],day_slots(&g->day,GRILL),
                       day_slots(&g->day,OVEN),day_plot_limit(&g->day)));
    } else if (who == PUFF) {
        editor_message(g,"Mrs. Puff moved in! Click the school for SpongeBob's driving lesson.");
    } else if (lot == SCHOOL_LOT) {
        editor_message(g,"Boating School is open! Click it to place Mrs. Puff's house.");
    } else if (lot == WORKSHOP_LOT || lot == POLICE_LOT) {
        welcome_residents(g);
    } else if (who >= 0) {
        editor_message(g,TextFormat("%s moved in!",resident_names[who]));
    } else if (lot == CINEMA_LOT) {
        editor_message(g,"Click the Reef Cinema to send Dave to the movies.");
    } else if (lot == NET_LOT) {
        editor_message(g,"Click SpongeBob or Patrick to fish. Bake Toast at the Bakery!");
    } else if (lot == CHUMINATOR_LOT) {
        editor_message(g,"The Chuminator is ready. Click it to grind Chum Chunks!");
    } else if (lot == KELPSHAKE_LOT) {
        editor_message(g,"KelpShake is open! Blend two kelp into a shake.   +10 XP");
    } else editor_message(g,TextFormat("%s is open!",catalog[lot_kinds[lot]].name));
    story_layout_changed(g,lot_kinds[lot]);
    g->dirty = true;
    g->cue = CUE_READY;
}

void story_build_step(Game *g, int ticks)
{
    LevelProgress progress = level_progress(&g->day);
    int before = story_stage(&g->day);
    uint64_t completed = day_build_step(&g->day,ticks);
    story_build_feedback(g,completed,progress,before);
}

void story_build_feedback(Game *g, uint64_t completed, LevelProgress progress, int before)
{
    if (!completed) return;
    for (int lot = 0; lot < LOT_COUNT; ++lot)
        if (completed & (UINT64_C(1) << lot)) open_building(g,lot);
    level_feedback(g,progress);
    story_milestone(g,before);
}

static void confirm_lot(Game *g)
{
    if (g->tool != PLACE || g->panel != NO_PANEL) return;
    if (!g->pinned) {
        editor_message(g, "Click an open spot on your land first.");
        return;
    }
    Object o = g->preview;
    bool changed = true;
    if (g->moving >= 0) {
        Object original = g->town.objects[g->moving];
        bool turned = g->preview_flipped != g->town.flipped[g->moving];
        changed = turned || o.x != original.x || o.y != original.y;
        if (changed && !day_move_facing(&g->day, &g->town, g->moving, (Cell){o.x, o.y}, g->preview_flipped)) {
            editor_message(g, "Couldn't move here. Choose another spot.");
            return;
        }
        if (changed) editor_message(g, turned ? "Facing changed!" : "Moved to a new spot!");
        else g->message_time = 0;
    } else {
        if (!day_begin_build(&g->day, &g->town, o, g->preview_flipped)) {
            editor_message(g, preview_result(g) == PLACE_OK ? "Couldn't build here. Check your coins and lot."
                                                           : "Not enough room here. Choose another spot.");
            return;
        }
        int site = construction_site(g,o.kind);
        if (site >= 0) {
            int seconds = build_ticks(site)/SIM_HZ;
            editor_message(g,TextFormat("Building %s   %d:%02d   Click the sign for options.",
                                         catalog[o.kind].name,seconds/60,seconds%60));
        } else if (orchard_kind(o.kind)) {
            editor_message(g,TextFormat("%s planted! Click the tree to check its harvest.",catalog[o.kind].name));
        } else if (o.kind == GARDEN) {
            editor_message(g,TextFormat("Plot %d ready!   Pantry now holds %d of each crop.",
                                        day_slots(&g->day,FARM),day_stock_limit(&g->day,TOMATO)));
        } else if (o.kind == FIELDS_SIGN) editor_message(g,"Click the sign to visit Jellyfish Fields!");
        else if (o.kind == GOO_SIGN) editor_message(g,"Click the sign to visit Goo Lagoon!");
        else if (o.kind == TICKI_SIGN) editor_message(g,"Click the sign to visit Ticki Tacka Town!");
        else if (o.kind == WANTED_POSTER) editor_message(g,"Click the poster. Does that face look familiar?");
        else if (light_type(o.kind) >= 0) editor_message(g,"Click a light to change its color and brightness.");
        else editor_message(g,TextFormat("%s placed!",catalog[o.kind].name));
    }
    if (changed) {
        story_layout_changed(g,o.kind);
        g->dirty = true;
    }
    g->tool = BROWSE;
    g->moving = g->hovered = -1;
    g->pinned = false;
    g->preview_flipped = 0;
    g->cue = changed ? CUE_PLACE : CUE_CLOSE;
}

static void visit_parcel(Game *g, Action action)
{
    int id = action.value;
    if (g->panel != LAND_PANEL || id != g->parcel || id < 0 || id >= MAP_PARCELS) return;
    Cell c = parcel_origin(id);
    if (action.type == ACT_EXPAND) {
        bool first = day_expansions(&g->day) == 0;
        if (!day_expand(&g->day, id)) {
            editor_message(g, "Couldn't buy this parcel.");
            return;
        }
        g->dirty = true;
        g->cue = CUE_PLACE;
        editor_message(g, first ? "81 new tiles!   First expansion: +10 coins   +25 XP" :
                                  "81 new tiles! Use Move to bring a building here.");
    } else {
        if (!day_owned(&g->day, c)) return;
        g->cue = CUE_TAP;
    }
    float half = (DAY_EDGE - 1) * .5f;
    g->camera.center = project(c.x + half, c.y + half);
    g->camera.zoom = ZOOM_HOME;
    g->panel = NO_PANEL;
}

// Only an actual object click can open production. The seed shop oversees
// all plots; a specific garden never silently redirects to an empty neighbor.
static void station(Game *g, int index)
{
    if (!day_built(&g->day, PINEAPPLE_LOT)) {
        editor_message(g, g->day.construction[PINEAPPLE_LOT] ? "The Pineapple is still under construction."
                                                            : "Place SpongeBob's Pineapple first.");
        return;
    }
    int kind = g->town.objects[index].kind;
    g->station = kind == BAKERY ? OVEN : kind == KRUSTY_KRAB ? GRILL :
                 kind == CHUMINATOR ? CHUM_MILL : kind == CHUM_BUCKET ? CHUM_GRILL :
                 kind == MARKET ? FRUIT : kind == JUICE_BAR ? JUICER :
                 kind == KELPSHAKE ? SHAKE_BAR :
                 kind == PINEAPPLE ? HOME_KITCHEN : FARM;
    g->production_index = index;
    g->slot = -1;
    if (kind == GARDEN) {
        int plot = 0;
        for (int i = 0; i < index; ++i) plot += g->town.objects[i].kind == GARDEN;
        g->slot = job_slot(FARM,plot);
    }
    g->cue = CUE_OPEN;
    g->panel = PRODUCTION_PANEL;
    g->find_left = g->message_time = 0;
}

static void find_building(Game *g, int kind)
{
    int target = -1;
    for (int i = 0; i < g->town.count; ++i) {
        Object o = g->town.objects[i];
        if (o.kind != kind) continue;
        if (!orchard_kind(kind)) {
            target = i;
            break;
        }
        int slot = day_tree_at(&g->day,(Cell){o.x,o.y});
        if (slot < 0) continue;
        if (target < 0) target = i;
        if (!g->day.trees[slot].ticks) {
            target = i;
            break;
        }
    }
    if (target >= 0) {
        center_building(g, target);
        g->find_index = target;
        g->find_left = 5;
        g->panel = NO_PANEL;
        g->message_time = 0;
        g->cue = CUE_TAP;
        return;
    }
    editor_message(g, orchard_kind(kind) ? "Plant a tree in Build > Orchard." :
                   kind == BAKERY ? "Build the bakery to bake buns." : "This building isn't here yet.");
}

static void focus_resident(Game *g, int who)
{
    bool shore = lagoon_tray(g);
    bool locate = who == -1 || g->panel != NO_PANEL;
    if (shore) {
        if (who == -1) {
            who = g->day.lagoon.visitor;
            if (!meal_target(g,who)) {
                editor_message(g,"No one is strolling on the beach right now.");
                return;
            }
            destination_action(g,(Action){ACT_HOME,0});
        }
        if (!meal_target(g,who)) return;
    }
    if (who == -1) {
        for (int i = 1; i <= RESIDENT_COUNT; ++i) {
            int next = (g->focus_who+i) % RESIDENT_COUNT;
            if (resident_available(g,next) && day_hungry(&g->day,next)) {
                who = next;
                break;
            }
        }
        if (who == -1) {
            editor_message(g, g->day.wishes[DAVE].served ? "No wishes outside right now." :
                           "Move Dave in to get your first wish.");
            return;
        }
    }
    if (!day_present(&g->day,who)) return;
    if (!shore && lagoon_busy(&g->day,who)) {
        find_building(g,GOO_SIGN);
        editor_message(g,TextFormat("%s is at Goo Lagoon. Click the sign to visit!",resident_names[who]));
        return;
    }
    if (tiki_busy(&g->day,who)) {
        find_building(g,TICKI_SIGN);
        editor_message(g,TextFormat("%s is visiting Ticki Tacka Town. Click the sign to join him!",
                                    resident_names[who]));
        return;
    }
    if (!shore && !resident_available(g,who)) {
        editor_message(g,day_away(&g->day,who) ? "They're busy. Check their activity timer." :
                                                   "They're at home. Try again in a few seconds.");
        return;
    }
    encounter_greet(g,who);
    g->focus_who = who;
    g->focus_left = shore || enjoying_meal(g,who) ? 0 : 4;
    g->activity_open = false;
    if (g->focus_left > 0 && !locate) pin_activity_popup(g);
    g->find_left = 0;
    g->cue = CUE_TAP;
    if (!shore) g->panel = NO_PANEL;
    if (locate && !shore) {
        Rectangle b = resident_box(g,who);
        camera_pan(&g->camera,(Vector2){VIEW_W/2 - b.x - b.width/2, VIEW_H/2 - b.y});
    }
    Wish w = g->day.wishes[who];
    char text[128];
    if (day_hungry(&g->day,who)) {
        tray_reveal(g,w.food);
        Payout offer = day_offer(&g->day,who);
        snprintf(text,sizeof text,"%s: %s   +%d coins   +%d XP   + bonus",
                 resident_names[who],recipes[w.food].name,offer.coins,offer.xp);
    } else if (w.wait) {
        int sec = (w.wait+SIM_HZ-1)/SIM_HZ;
        snprintf(text,sizeof text,"%s is full for %d:%02d.",resident_names[who],sec/60,sec%60);
    } else {
        snprintf(text,sizeof text,"%s: Let's get Dave his first Krabby Patty!",resident_names[who]);
    }
    editor_message(g,text);
    g->focus_hint = true;
}

void story_drop(Game *g, int who)
{
    int food = g->drag_food;
    g->drag_food = -1;
    if (g->mode != STORY || g->tool != BROWSE ||
        !wish_food(food) || !day_recipe(&g->day,food) || !meal_target(g,who)) return;
    Wish w = g->day.wishes[who];
    if (!day_hungry(&g->day,who) || food != w.food) {
        focus_resident(g,who);
        if (day_hungry(&g->day,who)) {
            editor_message(g, TextFormat("%s wants %s. Your meal is back in the tray.",
                                         resident_names[who],recipes[w.food].name));
            g->focus_hint = true;
        }
        return;
    }
    Payout paid;
    int limit = day_plot_limit(&g->day);
    bool knew_croutons = day_recipe(&g->day,CROUTONS);
    bool knew_salad = day_recipe(&g->day,SEA_SIR_SALAD);
    if (!day_deliver(&g->day,who,w.served,&paid)) {
        editor_message(g,g->day.kitchen.stock[food] ? "Can't collect the reward. Your meal is back in the tray." :
                                                     "That meal is out of stock.");
        return;
    }
    if ((!knew_croutons && day_recipe(&g->day,CROUTONS)) ||
        (!knew_salad && day_recipe(&g->day,SEA_SIR_SALAD))) {
        g->discovery = knew_croutons ? SEA_SIR_SALAD : CROUTONS;
        g->discovery_ticks = 5*SIM_HZ;
    }
    encounter_greet(g,who);
    g->cue = recipe_drink(food) ? CUE_DRINK : CUE_FEED;
    bool celebrate = who == PUFF || who == SPONGEBOB || who == SANDY || who == KRABS ||
                     who == LARRY || who == PLANKTON || who == PATRICK;
    g->meals[who] = (Meal){food,MEAL_TICKS,carried_meal(g->pointer,meal_left(g,who)),paid,celebrate};
    g->celebration_left[who] = 0;
    g->focus_left = 0;
    g->activity_open = false;
    g->dirty = true;
    char text[128];
    snprintf(text,sizeof text,"%s: +%d coins   +%d XP%s",resident_names[who],
             paid.coins,paid.xp,paid.jelly == 2 ? "   +2 jelly" : paid.jelly ? "   +1 jelly" : "");
    if (day_plot_limit(&g->day) > limit) {
        size_t used = strlen(text);
        snprintf(text+used,sizeof text-used,"   Plot %d unlocked in Build!%s",limit+1,
                 limit+1 == 8 || limit+1 == 12 ? "   +1 grill and oven slot" : "");
    } else if (is_officer(who) && !w.served && day_police_ready(&g->day)) {
        size_t used = strlen(text);
        snprintf(text+used,sizeof text-used,"   Claim your Police Station gift!");
    }
    editor_message(g,text);
}

void story_click(Game *g, int index)
{
    if (g->panel != NO_PANEL) return;
    if (g->tool == RELOCATE) {
        if (index >= 0) story_action(g, (Action){ACT_MOVE, index});
        return;
    }
    if (g->tool != BROWSE) return;
    story_deselect(g);
    if (index < 0 || index >= g->town.count) {
        Cell c = g->hover_cell;
        if (town_inside(c) && !day_owned(&g->day, c))
            story_action(g, (Action){ACT_PARCEL, c.y / DAY_EDGE * MAP_SIDE + c.x / DAY_EDGE});
        return;
    }
    int kind = g->town.objects[index].kind;
    if (orchard_kind(kind)) {
        Object o = g->town.objects[index];
        story_action(g,(Action){ACT_HARVEST_TREE,day_tree_at(&g->day,(Cell){o.x,o.y})});
        return;
    }
    int site = construction_site(g,kind);
    if (site >= 0) {
        g->construction_lot = site;
        g->panel = CONSTRUCTION_PANEL;
        g->message_time = g->find_left = 0;
        g->cue = CUE_OPEN;
        return;
    }
    if (light_type(kind) >= 0 || (kind >= WISHING_WELL && kind <= JUKEBOX) ||
        kind == WANTED_POSTER || kind == SIGN ||
        kind == HAMMOCK || kind == BUBBLE_STAND) {
        g->decor_index = index;
        g->poster_flipped = false;
        g->message_time = 0;
        g->panel = DECOR_PANEL;
        g->cue = CUE_OPEN;
        return;
    }
    switch (kind) {
    case GARDEN: case SEED_SHOP: case KRUSTY_KRAB: case BAKERY:
    case MARKET: case JUICE_BAR: case KELPSHAKE: station(g, index); break;
    case PINEAPPLE:
        if (day_slots(&g->day,HOME_KITCHEN)) station(g,index);
        else story_action(g, (Action){ACT_RENT, PINEAPPLE_LOT});
        break;
    case DAVE_HOME: story_action(g, (Action){ACT_RENT, DAVE_LOT}); break;
    case ROCK_HOME: story_action(g, (Action){ACT_RENT, PATRICK_LOT}); break;
    case MOAI: story_action(g, (Action){ACT_RENT, SQUIDWARD_LOT}); break;
    case TREEDOME: story_action(g,(Action){ACT_RENT,SANDY_LOT}); break;
    case JUDY_HOME: story_action(g,(Action){ACT_RENT,JUDY_LOT}); break;
    case HARRY_HOME: story_action(g,(Action){ACT_RENT,HARRY_LOT}); break;
    case BOATING_SCHOOL:
        story_action(g,(Action){ACT_SCHOOL_PANEL,g->day.school.kind ? g->day.school.kind : DRIVING});
        break;
    case PUFF_HOME:
        if (day_rent_left(&g->day,PUFF) == 0) story_action(g,(Action){ACT_RENT,PUFF_LOT});
        else if (g->day.work[PUFF].phase != WORK_IDLE) story_action(g,(Action){ACT_WORK_PANEL,PUFF});
        else story_action(g,(Action){ACT_SCHOOL_PANEL,COMPLAINT});
        break;
    case MUSEUM: story_action(g,(Action){ACT_SCHOOL_PANEL,FIELD_TRIP}); break;
    case GYM:
        if (day_rent_left(&g->day,LARRY) == 0) story_action(g,(Action){ACT_RENT,GYM_LOT});
        else if (g->day.beach.kind && g->day.work[LARRY].phase == WORK_IDLE)
            story_action(g,(Action){ACT_BEACH_PANEL,0});
        else story_action(g,(Action){ACT_WORK_PANEL,LARRY});
        break;
    case FIELDS_SIGN: destination_open(g,MEADOW); break;
    case GOO_SIGN: destination_open(g,LAGOON); break;
    case TICKI_SIGN: destination_open(g,TICKI); break;
    case CINEMA: story_action(g,(Action){ACT_MOVIE_PANEL,DAVE}); break;
    case CHUM_BUCKET: case CHUMINATOR: station(g,index); break;
    case WORKSHOP: story_action(g,(Action){ACT_WORKSHOP,0}); break;
    case POLICE_STATION: story_action(g,(Action){ACT_POLICE,0}); break;
    case NET_STORE: story_action(g,(Action){ACT_FISH_PANEL,SPONGEBOB}); break;
    case CONE_HOME: story_action(g, (Action){ACT_BUILD, 0}); break;
    }
}

static void fishing_action(Game *g, Action action)
{
    int who = action.value;
    FirstDay *d = &g->day;
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
        (who != SPONGEBOB && who != PATRICK) ||
        !day_present(d,PATRICK) || !day_present(d,SQUIDWARD)) return;
    bool fields = g->panel == DESTINATION_PANEL;
    if (fields && g->destination.map != MEADOW) return;
    if (action.type == ACT_FISH_PANEL || action.type == ACT_FIELDS) {
        if (g->panel != NO_PANEL && g->panel != FISH_PANEL && g->panel != TASK_PANEL && !fields) return;
        if (action.type == ACT_FIELDS) {
            if (!day_built(d,FIELDS_LOT)) return;
            if (!fields) {
                destination_open(g,MEADOW);
                int slot = day_trip(d,who);
                if (slot >= 0 && d->trips[slot].fields && d->trips[slot].ticks) {
                    Vector2 c = fields_clearing(g,slot);
                    TownCamera *view = &g->destination.views[MEADOW];
                    view->center = project(c.x,c.y);
                    view->center.y -= 48;
                }
            }
            g->destination.mode = DEST_FISH;
        } else {
            g->cue = g->panel == FISH_PANEL || fields ? CUE_TAP : CUE_OPEN;
            if (!fields) g->panel = FISH_PANEL;
        }
        g->fisher = who;
        g->message_time = 0;
        return;
    }
    if (action.type == ACT_FISH_CLAIM) {
        if (g->panel != NO_PANEL && ((!fields && g->panel != FISH_PANEL) || g->fisher != who)) return;
        int id = day_trip(d,who);
        if (id < 0) return;
        FishingTrip trip = d->trips[id];
        Payout paid;
        if (!day_fish_claim(d,who,&paid)) return;
        if (trip.members & (1<<SPONGEBOB)) g->speech = SPEECH_FINISH;
        g->cue = CUE_COLLECT;
        pickup_reward(g,g->pointer,paid);
        const char *result = trip.caught ? "Rare catch!" :
            trip.color != JELLY_PINK ? "The rare one got away!" : "Catch collected!";
        if (d->fishing_done == 1)
            editor_message(g,TextFormat("+%d jelly   +%d XP   Jellyfish Fields unlocked in Build > Places",
                                        paid.jelly,paid.xp));
        else editor_message(g,TextFormat("%s   +%d jelly   +%d XP",result,paid.jelly,paid.xp));
    } else {
        if ((!fields && g->panel != FISH_PANEL) || g->fisher != who) return;
        bool pair = action.type == ACT_FISH_PAIR;
        int friend = who == SPONGEBOB ? PATRICK : SPONGEBOB;
        if (!resident_available(g,who) || enjoying_meal(g,who) ||
            (pair && (!resident_available(g,friend) || enjoying_meal(g,friend))) ||
            !(fields ? fields_start(g,who,pair) : day_fish_start(d,who,pair))) return;
        g->cue = CUE_NET;
        if (!fields) {
            Vector2 p = g->walkers[who].position;
            g->camera.center = project(p.x,p.y);
            g->camera.center.y -= 40;
            editor_message(g,pair ? "SpongeBob and Patrick are jellyfishing!" :
                                    TextFormat("%s is jellyfishing!",resident_names[who]));
        } else g->message_time = 0;
    }
    story_deselect(g);
    g->find_left = 0;
    if (!fields) g->panel = NO_PANEL;
    g->dirty = true;
}

static void leash_action(Game *g, Action action)
{
    int kind = action.value;
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
        !day_leash_unlocked(&g->day,kind)) return;
    if (action.type == ACT_LEASH_PANEL) {
        if (g->panel != NO_PANEL) return;
        story_deselect(g);
        g->companion = kind;
        g->panel = LEASH_PANEL;
        g->message_time = 0;
        g->cue = CUE_OPEN;
        return;
    }
    bool bubble = action.type == ACT_LEASH_CLAIM && g->panel == NO_PANEL;
    if (!bubble && (g->panel != LEASH_PANEL || g->companion != kind)) return;
    if (action.type == ACT_LEASH_START) {
        if ((kind == LEASH_GARY && g->gary.searching) || enjoying_meal(g,SPONGEBOB) ||
            !resident_available(g,SPONGEBOB) || !day_leash_start(&g->day,kind)) return;
        // A click can be drawn before the next simulation tick. Attach Gary
        // now so the first frame never stretches the leash back to his house.
        if (kind == LEASH_GARY) gary_join_walk(g);
        Vector2 p = g->walkers[SPONGEBOB].position;
        g->camera.center = project(p.x,p.y);
        g->camera.center.y -= 50;
        g->cue = CUE_TAP;
        editor_message(g,kind == LEASH_GARY ? "SpongeBob and Gary are out for a walk!" :
                                               "SpongeBob is walking a jellyfish!");
    } else {
        Payout paid;
        if (!day_leash_claim(&g->day,kind,&paid)) return;
        pickup_reward(g,g->pointer,paid);
        g->speech = SPEECH_FINISH;
        g->cue = CUE_COLLECT;
        editor_message(g,TextFormat("Walk complete!   +%d coins   +%d XP",paid.coins,paid.xp));
    }
    story_deselect(g);
    g->find_left = 0;
    g->panel = NO_PANEL;
    g->dirty = true;
}

static void work_action(Game *g, Action action)
{
    int who = action.type == ACT_SPAR_PANEL ? SANDY : action.value;
    FirstDay *d = &g->day;
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
        !day_work_unlocked(d,who)) return;
    if (action.type == ACT_MOVIE_PANEL && (who != DAVE || !day_built(d,CINEMA_LOT))) return;
    if (action.type == ACT_WORK_PANEL || action.type == ACT_SPAR_PANEL || action.type == ACT_MOVIE_PANEL) {
        if (g->panel != NO_PANEL && g->panel != TASK_PANEL &&
            !(g->panel == WORKSHOP_PANEL && is_bot(who)) &&
            !(g->panel == POLICE_PANEL && is_officer(who)) &&
            !(action.type == ACT_SPAR_PANEL && g->panel == WORK_PANEL && g->worker == SPONGEBOB)) return;
        g->worker = who;
        g->work_return = g->panel == WORKSHOP_PANEL || g->panel == POLICE_PANEL ? g->panel : NO_PANEL;
        g->movie_preview = who == DAVE && (action.type == ACT_MOVIE_PANEL || d->movie);
        g->spar_preview = action.type == ACT_SPAR_PANEL;
        g->panel = WORK_PANEL;
        g->message_time = 0;
        g->cue = CUE_OPEN;
        return;
    }
    bool bubble = action.type == ACT_WORK_CLAIM && g->panel == NO_PANEL;
    if (!bubble && (g->panel != WORK_PANEL || g->worker != who)) return;
    if (action.type == ACT_MOVIE_START) {
        if (who != DAVE || !g->movie_preview || !resident_available(g,DAVE) ||
            g->meals[DAVE].left || !day_movie_start(d)) return;
        find_building(g,CINEMA);
        g->cue = CUE_TAP;
        editor_message(g,"Dave is on his way to the Reef Cinema!");
    } else if (action.type == ACT_SPAR_START) {
        if (who != SANDY || !g->spar_preview || !resident_available(g,SANDY) ||
            !resident_available(g,SPONGEBOB) || enjoying_meal(g,SANDY) || enjoying_meal(g,SPONGEBOB)) return;
        Vector2 p = spar_center(g);
        if (p.y < 0) {
            editor_message(g,"Give Sandy and SpongeBob a little more room to spar.");
            return;
        }
        if (!day_spar_start(d)) return;
        g->camera.center = project(p.x,p.y);
        g->camera.center.y -= 55;
        g->cue = CUE_TAP;
        editor_message(g,"Sandy and SpongeBob are meeting up for karate!");
    } else if (action.type == ACT_WORK_START) {
        if ((who == SANDY && g->spar_preview) || (who == DAVE && g->movie_preview)) return;
        if (!resident_available(g,who) || enjoying_meal(g,who) || !day_work_start(d,who)) return;
        if (is_bot(who)) g->bot_start[who-BOT_RED] = g->clock.ticks;
        if (d->work[who].phase == WORK_GOING) {
            int kind = who == KRABS ? KRUSTY_KRAB : lot_kinds[day_home_lot(who)];
            if (g->work_return == NO_PANEL) find_building(g,kind);
            editor_message(g,is_officer(who) ? TextFormat("%s is heading to the Police Station!",resident_names[who]) :
                             who == KRABS ? "Mr. Krabs is heading to the Krusty Krab." :
                             who == LARRY ? "Larry is heading to the Gym!" :
                             who == PUFF ? "Mrs. Puff is going home for a chat with her lamp." :
                             who == PLANKTON ? "Plankton is heading to the Chum Bucket!" :
                             who == PATRICK ? "Patrick is heading home to lift his rock!" :
                                               "SpongeBob is heading home to start the party!");
        } else {
            if (g->work_return == NO_PANEL) {
                Vector2 p = g->walkers[who].position;
                g->camera.center = project(p.x,p.y);
                g->camera.center.y -= 50;
            }
            g->cue = CUE_TAP;
            editor_message(g,TextFormat("%s: %s!",resident_names[who],work_name(who)));
        }
    } else {
        Payout paid;
        bool pair = d->work[who].phase == WORK_SPAR_READY;
        bool first_shift = is_officer(who) && !day_police_ready(d);
        if (!day_work_claim(d,who,&paid)) return;
        if (who == SPONGEBOB || pair) g->speech = SPEECH_FINISH;
        pickup_reward(g,g->pointer,paid);
        if (paid.jelly) editor_message(g,TextFormat("Dance complete!   +%d jelly   +%d XP",paid.jelly,paid.xp));
        else if (paid.coins) editor_message(g,TextFormat("%s   +%d coins   +%d XP%s",
            pair ? "Karate partners!" : resident_names[who],paid.coins,paid.xp,
            first_shift && day_police_ready(d) ? "   Claim your Police Station gift!" : ""));
        else editor_message(g,TextFormat("%s   +%d XP",resident_names[who],paid.xp));
        g->cue = CUE_COLLECT;
    }
    story_deselect(g);
    g->find_left = 0;
    g->panel = g->panel == WORK_PANEL ? g->work_return : NO_PANEL;
    g->work_return = NO_PANEL;
    g->dirty = true;
}

int pantry_items(const FirstDay *day, int items[PANTRY_ITEMS])
{
    int count = 0;
    for (int i = 0; i < FOOD_COUNT; ++i)
        if (day_recipe(day,i)) items[count++] = i;
    if (day_built(day,NET_LOT)) items[count++] = PANTRY_JAR;
    if (day_built(day,CHUM_LOT)) items[count++] = PANTRY_PARTS;
    return count;
}

static void pantry_action(Game *g, Action action)
{
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0) return;
    int value = action.value;
    FirstDay *d = &g->day;
    if (g->panel == PANTRY_PANEL) {
        if (action.type == ACT_PANTRY_PAGE) {
            int items[PANTRY_ITEMS], count = pantry_items(d,items);
            if (count <= PANTRY_CAPACITY || value < 0 || value > (count-1)/PRODUCTS_PER_PAGE) return;
            g->pantry_page = value;
        } else if (action.type == ACT_RECIPES) {
            g->book_page = g->book_depth = 0;
            g->book_product = recipes[BURGER].did;
            g->selling = false;
            g->panel = RECIPES_PANEL;
        } else if (action.type == ACT_SELL_MODE && d->wishes[DAVE].served) {
            g->selling = !g->selling;
        } else if (action.type == ACT_SALE_OPEN && g->selling && value >= 0 &&
                   value < FOOD_COUNT && sale_quote(d,value,1)) {
            g->sale_food = value;
            g->sale_stock = d->kitchen.stock[value];
            g->sale_quantity = 1;
            g->panel = SALE_PANEL;
        } else return;
    } else if (g->panel == SALE_PANEL) {
        int food = g->sale_food;
        if (food < 0 || food >= FOOD_COUNT) return;
        if (action.type == ACT_SALE_DELTA) {
            if (value == 1 && g->sale_quantity < g->sale_stock) ++g->sale_quantity;
            else if (value == -1 && g->sale_quantity > 1) --g->sale_quantity;
            else return;
        } else if (action.type == ACT_SALE_ALL) {
            g->sale_quantity = g->sale_stock;
        } else if (action.type == ACT_SALE_CONFIRM) {
            int amount = g->sale_quantity;
            int coins = d->kitchen.coins;
            if (g->sale_stock != d->kitchen.stock[food] || !day_sell(d,food,amount)) {
                editor_message(g,"Sale unavailable. Check your stock and coin balance.");
                return;
            }
            g->panel = PANTRY_PANEL;
            g->dirty = true;
            g->cue = CUE_COINS;
            editor_message(g,TextFormat("Sold %d %s   +%d coins",amount,recipes[food].name,d->kitchen.coins-coins));
            return;
        } else return;
    } else if (g->panel == RECIPES_PANEL && action.type == ACT_BOOK_PAGE) {
        if (!BOOK_PAGED || value < 0 || value > (FOOD_COUNT-1)/PRODUCTS_PER_PAGE) return;
        g->book_page = value;
    } else if (g->panel == RECIPES_PANEL && (action.type == ACT_BOOK_SELECT ||
               action.type == ACT_BOOK_LINK || action.type == ACT_BOOK_BACK)) {
        if (action.type == ACT_BOOK_BACK) {
            if (!g->book_depth) return;
            value = g->book_history[--g->book_depth];
        }
        int i = 0;
        while (i < FOOD_COUNT && recipes[i].did != value) ++i;
        if (i == FOOD_COUNT) return;
        if (action.type == ACT_BOOK_LINK) {
            if (!BOOK_PAGED || g->book_depth >= FOOD_COUNT) return;
            g->book_history[g->book_depth++] = g->book_product;
        } else if (action.type == ACT_BOOK_SELECT) g->book_depth = 0;
        g->book_page = BOOK_PAGED ? i / PRODUCTS_PER_PAGE : 0;
        g->book_product = value;
    } else return;
    g->message_time = 0;
    g->cue = CUE_TAP;
}

static void start_jobs(Game *g, int food, bool all)
{
    FirstDay *d = &g->day;
    if (g->panel != PRODUCTION_PANEL || g->tool != BROWSE || food < 0 ||
        food >= FOOD_COUNT || recipes[food].station != g->station) return;
    // Prioritize the selected plot when supplies are limited.
    int first = available_slot(g);
    int vacant = first >= 0;
    int started = vacant && day_start(d,first,food);
    int count = all ? day_slots(d,g->station) : 0;
    for (int i = 0; i < count; ++i) {
        int slot = job_slot(g->station,i);
        if (slot == first || d->kitchen.jobs[slot].food >= 0) continue;
        ++vacant;
        if (day_start(d,slot,food)) ++started;
    }
    if (!started) return;
    g->cue = g->station == FARM ? CUE_PLANT : g->station == GRILL ? CUE_GRILL : CUE_BAKE;
    g->dirty = true;
    g->message_time = 0;
    if (all) {
        const char *reason = "";
        if (started < vacant)
            reason = d->kitchen.coins < recipes[food].price ? " (need more coins)" :
                     d->jelly < recipe_jelly(food) ? " (need more jelly)" : " (need more ingredients)";
        editor_message(g,TextFormat("%s: started %d of %d%s",recipes[food].name,started,vacant,reason));
    }
}

static void collect_jobs(Game *g, int target, bool all)
{
    FirstDay *d = &g->day;
    Kitchen *k = &d->kitchen;
    Station station = job_station(target);
    if (station == STATION_COUNT || g->tool != BROWSE || g->drag_food >= 0) return;
    if (g->panel == PRODUCTION_PANEL) {
        if (station != g->station || (single_plot(g) && target != g->slot)) return;
    } else if (g->panel != NO_PANEL) return;

    // A stale pickup must not claim newly finished neighbors.
    int food = k->jobs[target].food;
    if (food < 0 || k->jobs[target].ticks) return;
    int xp = k->xp, earned = 0, collected = 0, waiting = 0;
    bool mixed = false, knew_patty = d->jelly_toast_made;
    int count = all ? day_slots(d,station) : 1;
    for (int i = 0; i < count; ++i) {
        int slot = all ? job_slot(station,i) : target;
        Job job = k->jobs[slot];
        if (job.food < 0 || job.ticks) continue;
        // Check each yield against the updated pantry. Other ready recipes
        // at the same building can still fit even if the clicked one cannot.
        if (!day_batch_fits(d,job.food)) {
            ++waiting;
            continue;
        }
        int coins = k->coins, before = k->xp;
        if (!day_collect(d,slot)) continue;
        int bonus = k->coins - coins - level_rewards(before,k->xp).coins;
        pickup_begin(g,job.food,bonus,k->xp-before);
        earned += bonus;
        if (!collected) food = job.food;
        else mixed |= job.food != food;
        ++collected;
    }
    if (!collected) {
        if (!day_batch_fits(d,food)) {
            g->full_slot = target;
            g->full_food = food;
            g->full_return = g->panel;
            g->panel = FULL_PANEL;
            g->message_time = 0;
            g->cue = CUE_OPEN;
        }
        return;
    }
    g->cue = station == FARM ? CUE_HARVEST : CUE_COLLECT;
    g->dirty = true;
    char text[128];
    if (mixed)
        snprintf(text,sizeof text,"Collected %d jobs   +%d XP",collected,k->xp-xp);
    else
        snprintf(text,sizeof text,"+%d %s   +%d XP",collected*recipes[food].yield,
                 recipes[food].name,k->xp-xp);
    if (earned) snprintf(text+strlen(text),sizeof text-strlen(text),"   +%d coins",earned);
    if (waiting) snprintf(text+strlen(text),sizeof text-strlen(text),"   %d waiting for space",waiting);
    if (!knew_patty && d->jelly_toast_made)
        snprintf(text+strlen(text),sizeof text-strlen(text),"   Jelly Patty unlocked at the Krusty Krab!");
    editor_message(g,text);
}

static void school_action(Game *g, Action action)
{
    FirstDay *d = &g->day;
    int value = action.value;
    if (g->tool != BROWSE || !day_built(d,SCHOOL_LOT) || g->drag_food >= 0) return;
    bool map = g->panel == NO_PANEL;
    if (action.type == ACT_SCHOOL_PANEL) {
        if ((!map && g->panel != TASK_PANEL) || !school_duration(value)) return;
        g->panel = SCHOOL_PANEL;
        g->class_kind = value;
        g->class_guests = 0;
        g->message_time = 0;
        g->cue = CUE_OPEN;
        return;
    }
    if (g->panel != SCHOOL_PANEL && !(map && action.type == ACT_CLASS_CLAIM)) return;
    if (action.type == ACT_CLASS_SELECT) {
        if (!school_duration(value)) return;
        g->class_kind = value;
        g->cue = CUE_TAP;
        return;
    }
    if (action.type == ACT_CLASS_GUEST) {
        if (g->class_kind != FIELD_TRIP || d->school.kind || (unsigned)value >= RESIDENT_COUNT) return;
        int bit = 1<<value;
        if (!(g->class_guests & bit)) {
            int count = 0;
            for (int set = g->class_guests; set; set &= set-1) ++count;
            if (count >= 3 || !school_guest(d,value) || !resident_available(g,value) || enjoying_meal(g,value)) return;
        }
        g->class_guests ^= bit;
        g->cue = CUE_TAP;
        return;
    }
    if (action.type == ACT_CLASS_START) {
        if (value != g->class_kind || !school_duration(value)) return;
        int guests = value == FIELD_TRIP ? g->class_guests : 0;
        int group = (1<<PUFF) | (value == DRIVING ? 1<<SPONGEBOB : value == COMPLAINT ? 1<<SQUIDWARD : guests);
        for (int i = 0; i < RESIDENT_COUNT; ++i)
            if ((group & (1<<i)) && (!resident_available(g,i) || enjoying_meal(g,i))) return;
        if (!day_school_start(d,value,guests)) return;
        g->panel = NO_PANEL;
        center_building(g,day_lot_index(d,school_lot(value)));
        if (value == DRIVING) {
            g->lesson_start = g->clock.ticks + CLASS_TRAVEL;
            g->lesson_seed = d->random ^ (unsigned)g->clock.ticks ^ g->walk_seed;
            g->camera.center.y += 20;
        } else g->camera.center.y += 52;
        g->class_guests = 0;
        g->message_time = g->find_left = 0;
        g->cue = CUE_TAP;
    } else {
        Payout paid;
        bool gift = action.type == ACT_PUFF_CLAIM;
        if (gift ? !day_puff_claim(d,&paid) :
            ((!map && value != g->class_kind) || !day_school_claim(d,value,&paid))) return;
        pickup_reward(g,g->pointer,paid);
        editor_message(g,TextFormat("%s   +%d coins   +%d XP%s",gift ? "Welcome, Mrs. Puff!" : school_name(value),
                                   paid.coins,paid.xp,paid.jelly ? "   +1 jelly" : ""));
        g->cue = CUE_COLLECT;
    }
    g->dirty = true;
}

void story_action(Game *g, Action action)
{
    if (g->panel == SOUND_PANEL || g->panel == TALK_PANEL) return;
    FirstDay *d = &g->day;
    Kitchen *k = &d->kitchen;
    char text[128];
    int value = action.value;
    if (g->panel == FILMS_PANEL) {
        if (action.type == ACT_PLAY_FILM && (unsigned)value < MOVIE_COUNT && !g->replay &&
            (g->films_available & (1u<<value)) && film_unlocked(d,value))
            g->replay = value+1;
        return;
    }
    switch (action.type) {
    case ACT_POLICE: case ACT_WORKSHOP: {
        bool police = action.type == ACT_POLICE;
        if (g->mode != STORY || !day_built(d,police ? POLICE_LOT : WORKSHOP_LOT) || g->tool != BROWSE ||
            g->drag_food >= 0 || g->panel != NO_PANEL) return;
        story_deselect(g);
        g->panel = police ? POLICE_PANEL : WORKSHOP_PANEL;
        g->cue = CUE_OPEN;
        g->message_time = g->find_left = 0;
        int *welcome = police ? &d->police_welcome : &d->workshop_welcome;
        if (*welcome) {
            *welcome = 0;
            g->dirty = true;
            editor_message(g,police ? "Officers Sage and Coral moved in!   +10 XP" : "Three robots moved in!   +10 XP");
        }
        break;
    }
    case ACT_POLICE_CLAIM: {
        Payout paid;
        if (g->mode != STORY || g->panel != POLICE_PANEL || !day_police_claim(d,&paid)) return;
        pickup_reward(g,g->pointer,paid);
        editor_message(g,TextFormat("First shift complete!   +%d coins   +%d XP   +%d jelly",paid.coins,paid.xp,paid.jelly));
        g->dirty = true;
        g->cue = CUE_COLLECT;
        break;
    }
    case ACT_LAB_PANEL:
        if (!day_built(d,CHUM_LOT) || g->tool != BROWSE || g->drag_food >= 0 ||
            !(g->panel == NO_PANEL || (g->panel == PRODUCTION_PANEL && g->station == CHUM_GRILL))) return;
        g->lab_return = g->panel;
        g->panel = LAB_PANEL;
        g->cue = CUE_OPEN;
        g->message_time = 0;
        break;
    case ACT_LAB_START:
        if (g->panel != LAB_PANEL || !resident_available(g,PLANKTON) ||
            enjoying_meal(g,PLANKTON) || !day_lab_start(d)) return;
        g->dirty = true;
        g->cue = CUE_TAP;
        g->message_time = 0;
        break;
    case ACT_LAB_CLAIM: case ACT_LAB_SELL: {
        bool sell = action.type == ACT_LAB_SELL;
        Payout paid = {10,0,0};
        if (g->panel != LAB_PANEL || !(sell ? day_lab_sell(d) : day_lab_claim(d,&paid))) return;
        g->dirty = true;
        g->cue = CUE_COLLECT;
        editor_message(g,sell ? "Sold a robot part for 10 coins." :
                       TextFormat("+1 robot part   +%d coins   +%d XP",paid.coins,paid.xp));
        break;
    }
    case ACT_SCHOOL_PANEL: case ACT_CLASS_SELECT: case ACT_CLASS_GUEST:
    case ACT_CLASS_START: case ACT_CLASS_CLAIM: case ACT_PUFF_CLAIM:
        school_action(g,action);
        break;
    case ACT_FILMS:
        if (g->mode != STORY || g->drag_food >= 0 ||
            (g->panel != PAUSE_PANEL && (g->panel != NO_PANEL || g->tool != BROWSE))) return;
        g->films_return = g->panel;
        g->panel = FILMS_PANEL;
        g->message_time = 0;
        g->cue = CUE_OPEN;
        break;
    case ACT_TIKI_PANEL:
        if (g->panel == NO_PANEL && g->drag_food < 0) destination_open(g,TICKI);
        break;
    case ACT_LAGOON_PANEL:
        if (g->panel == NO_PANEL && g->drag_food < 0) destination_open(g,LAGOON);
        break;
    case ACT_BEACH_PANEL:
        if ((g->panel != NO_PANEL && g->panel != TASK_PANEL) || g->tool != BROWSE ||
            !d->larry_met || g->drag_food >= 0) return;
        destination_open(g,LAGOON);
        if (g->panel == DESTINATION_PANEL) g->destination.mode = DEST_BEACH;
        break;
    case ACT_LARRY_CLAIM: {
        Payout paid;
        if (g->panel != TASK_PANEL || !day_larry_claim(d,&paid)) return;
        pickup_reward(g,g->pointer,paid);
        editor_message(g,TextFormat("Welcome, Larry!   +%d coins   +%d XP   +1 jelly",paid.coins,paid.xp));
        g->cue = CUE_COLLECT;
        g->dirty = true;
        break;
    }
    case ACT_POPUP: break;
    case ACT_TRAY_SCROLL: tray_scroll_by(g,value); break;
    case ACT_DISCARD_BATCH:
        if (g->panel != FULL_PANEL || g->full_slot != value || !day_discard(d,value,g->full_food)) return;
        g->panel = g->full_return;
        g->dirty = true;
        g->cue = CUE_STASH;
        editor_message(g,TextFormat("Discarded one batch of %s. Slot available.",recipes[g->full_food].name));
        break;
    case ACT_SKIP_BUILD:
        if (g->panel == CONSTRUCTION_PANEL && g->construction_lot == value &&
            day_skip_build(d,value)) open_building(g,value);
        break;
    case ACT_BUILDER:
        if (g->panel != CONSTRUCTION_PANEL || g->construction_lot != value || !day_skip_cost(d,value)) return;
        if (d->builder == value+1 || d->builder == -(value+1)) {
            d->builder = 0;
            editor_message(g,"Patrick is off duty. Construction continues.");
        } else {
            if (!resident_available(g,PATRICK) || enjoying_meal(g,PATRICK) || !day_send_builder(d,value)) return;
            editor_message(g,"Patrick is on his way! He'll build twice as fast.");
        }
        g->panel = NO_PANEL;
        g->dirty = true;
        g->cue = CUE_TAP;
        break;
    case ACT_UPGRADE_PANEL:
        if (g->panel != PRODUCTION_PANEL || value != (int)g->station || (unsigned)value >= STATION_COUNT ||
            !day_built(d,PINEAPPLE_LOT) || !day_slots(d,g->station)) return;
        g->message_time = 0;
        g->panel = UPGRADE_PANEL;
        g->cue = CUE_OPEN;
        break;
    case ACT_BOOST_5: case ACT_BOOST_10: {
        int minutes = action.type == ACT_BOOST_5 ? 5 : 10;
        if (g->panel != UPGRADE_PANEL || value != (int)g->station || !day_boost(d,g->station,minutes)) return;
        g->panel = PRODUCTION_PANEL;
        g->dirty = true;
        g->cue = CUE_COLLECT;
        editor_message(g,TextFormat("2x production for %d minutes!   %d jelly left",minutes,d->jelly));
        break;
    }
    case ACT_UPGRADE:
        if (g->panel != UPGRADE_PANEL || value != (int)g->station || !day_upgrade(d,g->station)) return;
        g->panel = PRODUCTION_PANEL;
        g->dirty = true;
        g->cue = CUE_COLLECT;
        editor_message(g,TextFormat("Upgraded!   %d%% less production time.",d->upgrades[g->station]*10));
        break;
    case ACT_KAREN:
        if (g->panel == NO_PANEL && !g->arrivals && g->drag_food < 0) story_talk(g,TALK_KAREN);
        break;
    case ACT_PANTRY_PAGE: case ACT_BOOK_PAGE: case ACT_BOOK_LINK: case ACT_BOOK_BACK:
    case ACT_RECIPES: case ACT_BOOK_SELECT: case ACT_SELL_MODE: case ACT_SALE_OPEN:
    case ACT_SALE_DELTA: case ACT_SALE_ALL: case ACT_SALE_CONFIRM:
        pantry_action(g,action);
        break;
    case ACT_MOMENT_CLAIM: {
        Payout paid;
        if (g->mode != STORY || g->tool != BROWSE || g->panel != NO_PANEL ||
            g->drag_food >= 0 || !resident_available(g,value) || !day_moment_claim(d,value,&paid)) return;
        if (value == SPONGEBOB) g->speech = SPEECH_FINISH;
        pickup_reward(g,g->pointer,paid);
        editor_message(g,TextFormat("%s   +1 XP%s",value == PATRICK ? "Power nap!" : "Giant bubble!",
                                    paid.jelly ? "   +1 jelly" : ""));
        g->cue = CUE_COLLECT;
        g->dirty = true;
        break;
    }
    case ACT_FIELDS: case ACT_FISH_PANEL: case ACT_FISH_SOLO: case ACT_FISH_PAIR: case ACT_FISH_CLAIM:
        fishing_action(g,action);
        break;
    case ACT_SPAR_PREVIEW:
        if (g->panel == WORK_PANEL && g->worker == SANDY && d->work[SANDY].phase == WORK_IDLE) {
            g->spar_preview = value == 1;
            g->cue = CUE_TAP;
        }
        break;
    case ACT_LEASH_PANEL: case ACT_LEASH_START: case ACT_LEASH_CLAIM:
        leash_action(g,action);
        break;
    case ACT_SPAR_PANEL: case ACT_SPAR_START:
    case ACT_MOVIE_PANEL: case ACT_MOVIE_START:
    case ACT_WORK_PANEL: case ACT_WORK_START: case ACT_WORK_CLAIM:
        work_action(g,action);
        break;
    case ACT_BUILD_PAGE:
        if (g->panel == BUILD_PANEL && value >= 0 && value <= 7) {
            g->build_page = value;
            g->cue = CUE_TAP;
        }
        break;
    case ACT_QUEST_PAGE:
        if (g->panel == TASK_PANEL && value >= 0 && value <= 4+day_built(d,LAGOON_LOT)) {
            g->quest_page = value;
            g->cue = CUE_TAP;
        }
        break;
    case ACT_QUEST_CLAIM: {
        Payout reward;
        if (g->panel == TASK_PANEL && day_quest_claim(d,value,&reward)) {
            g->dirty = true;
            g->cue = CUE_COINS;
            pickup_reward(g,g->pointer,reward);
            editor_message(g,TextFormat("Completed!   +%d coins   +%d XP%s",reward.coins,reward.xp,
                                        reward.jelly ? "   +1 jelly" : ""));
        }
        break;
    }
    case ACT_REMOVE_LIGHT:
        if (g->panel == DECOR_PANEL && value == g->decor_index && day_remove_light(d,&g->town,value)) {
            g->panel = NO_PANEL;
            g->dirty = true;
            g->find_left = 0;
            g->cue = CUE_STASH;
            story_layout_changed(g,-1);
            editor_message(g,"Light removed. Coins returned.");
        }
        break;
    case ACT_DAILY:
        if (g->mode == STORY && g->tool == BROWSE && g->panel == LEVEL_PANEL) {
            g->panel = DAILY_PANEL;
            g->message_time = 0;
            g->cue = CUE_OPEN;
        }
        break;
    case ACT_DAILY_CLAIM: {
        Payout paid;
        if (g->mode != STORY || g->panel != DAILY_PANEL || g->tool != BROWSE || value != g->local_date ||
            !day_daily_claim(d,g->local_date,&paid)) return;
        g->dirty = true;
        g->cue = paid.jelly ? CUE_COLLECT : CUE_COINS;
        pickup_reward(g,g->pointer,paid);
        break;
    }
    case ACT_LEVEL:
        if (g->tool == BROWSE && (g->panel == NO_PANEL || g->panel == TASK_PANEL)) {
            g->panel = LEVEL_PANEL;
            g->cue = CUE_OPEN;
            g->message_time = 0;
        }
        break;
    case ACT_GUIDE:
    case ACT_BUILD:
    case ACT_LIST:
    case ACT_LAND:
    case ACT_PARCEL:
        if (action.type == ACT_LIST && g->tool == RELOCATE) g->tool = BROWSE;
        if (g->tool != BROWSE) return;
        if (action.type == ACT_PARCEL && (value < 0 || value >= MAP_PARCELS)) return;
        g->parcel = action.type == ACT_PARCEL ? value : -1;
        g->move_page = 0;
        g->build_page = g->quest_page = 0;
        if (action.type == ACT_GUIDE && value == KELP_PAGE && day_kelp_ready(d))
            g->quest_page = KELP_PAGE;
        g->cue = g->panel == LAND_PANEL ? CUE_TAP : CUE_OPEN;
        g->panel = action.type == ACT_GUIDE ? TASK_PANEL : action.type == ACT_LIST ? LIST_PANEL :
                   action.type == ACT_BUILD ? BUILD_PANEL : LAND_PANEL;
        g->message_time = 0;
        break;
    case ACT_MOVE_PAGE:
        if (g->panel == LIST_PANEL && value >= 0 && value < g->town.count) {
            g->move_page = value;
            g->cue = CUE_TAP;
        }
        break;
    case ACT_VISIT:
    case ACT_EXPAND:
        visit_parcel(g, action);
        break;
    case ACT_MOVE:
        if (value == -1) {
            g->tool = RELOCATE;
            g->panel = NO_PANEL;
            g->hovered = -1;
            g->message_time = 0;
            g->cue = CUE_TAP;
        } else if (value >= 0 && value < g->town.count) {
            preview(g, g->town.objects[value].kind, value);
        }
        break;
    case ACT_LOT:
        preview_lot(g, value);
        break;
    case ACT_CONFIRM:
        confirm_lot(g);
        break;
    case ACT_FIND:
        find_building(g, value);
        break;
    case ACT_FIND_SCENERY:
        if (g->panel == TASK_PANEL && day_expansions(d)) {
            g->panel = NO_PANEL;
            g->locate_scenery = true;
            g->cue = CUE_TAP;
        }
        break;
    case ACT_CLEAR:
        if (g->panel == CLEAR_PANEL && g->tool == BROWSE) story_clear(g);
        break;
    case ACT_CLEAR_JOB:
        if (g->panel == NO_PANEL && g->tool == BROWSE) story_clear_job(g,value);
        break;
    case ACT_START_JOB: case ACT_START_ALL:
        start_jobs(g,value,action.type == ACT_START_ALL);
        break;
    case ACT_HARVEST_TREE: {
        if (g->mode != STORY || g->panel != NO_PANEL || g->tool != BROWSE ||
            g->drag_food >= 0 || (unsigned)value >= TREE_LIMIT) return;
        FruitTree tree = d->trees[value];
        if (!orchard_kind(tree.kind)) return;
        story_deselect(g);
        int food = tree_defs[tree.kind-APPLE_TREE].food;
        const char *name = recipes[food].name;
        if (tree.ticks) {
            int seconds = 1+(tree.ticks-1)/(SIM_HZ*(g->fast ? 20 : 1));
            const char *clock = seconds >= 3600 ?
                TextFormat("%d:%02d:%02d",seconds/3600,seconds/60%60,seconds%60) :
                TextFormat("%d:%02d",seconds/60,seconds%60);
            editor_message(g,TextFormat("%s x%d   Ready in %s at %dx",name,tree.yield,clock,g->fast ? 20 : 1));
            g->cue = CUE_TAP;
            return;
        }
        int xp = k->xp, stock = k->stock[food];
        int space = day_stock_limit(d,food)-stock;
        if (!day_harvest_tree(d,value)) {
            editor_message(g,space < tree.yield ?
                TextFormat("Pantry full! Make room for %s x%d. Space left: %d.",name,tree.yield,space) :
                "Couldn't harvest this tree.");
            return;
        }
        pickup_begin(g,food,0,k->xp-xp);
        editor_message(g,TextFormat("+%d %s   +%d XP",k->stock[food]-stock,name,k->xp-xp));
        g->cue = CUE_HARVEST;
        g->dirty = true;
        break;
    }
    case ACT_MARKET_BUY: {
        // A refresh between press and release invalidates the displayed price.
        if (g->mode != STORY || g->tool != BROWSE || g->panel != PRODUCTION_PANEL ||
            g->station != FRUIT || g->production_index < 0 ||
            g->production_index != day_lot_index(d,MARKET_LOT) ||
            value < 0 || value / MARKET_OFFERS != d->market.round) return;
        int index = value % MARKET_OFFERS;
        MarketOffer offer = day_market_offer(d,index);
        if (!day_market_buy(d,index)) return;
        g->dirty = true;
        g->cue = CUE_STASH;
        editor_message(g,TextFormat("+1 %s   -%d coins   Pantry: %d / %d",recipes[offer.food].name,
                                    offer.price,k->stock[offer.food],day_stock_limit(d,offer.food)));
        break;
    }
    case ACT_COLLECT: case ACT_COLLECT_ALL:
        if (g->panel == FULL_PANEL) {
            if (action.type != ACT_COLLECT || value != g->full_slot || job_station(value) == STATION_COUNT ||
                k->jobs[value].food != g->full_food || !day_batch_fits(d,g->full_food)) return;
            g->panel = g->full_return;
        }
        collect_jobs(g,value,action.type == ACT_COLLECT_ALL);
        break;
    case ACT_SPEED:
        fields_speed_change(g);
        g->fast = !g->fast;
        g->cue = CUE_TAP;
        break;
    case ACT_PANTRY:
        g->pantry_page = 0;
        g->selling = false;
        g->panel = PANTRY_PANEL;
        g->cue = CUE_OPEN;
        break;
    case ACT_RESIDENT:
        if (g->panel == NO_PANEL && value == SPONGEBOB && resident_available(g,value) &&
            !enjoying_meal(g,value)) g->speech = SPEECH_SELECT;
        focus_resident(g, value);
        break;
    case ACT_MEAL:
        if ((g->panel != NO_PANEL && !lagoon_tray(g)) || g->tool != BROWSE ||
            !wish_food(value) || !day_recipe(d,value)) return;
        if (k->stock[value]) {
            g->drag_food = value;
            g->message_time = g->find_left = 0;
            g->cue = CUE_TAP;
        } else {
            snprintf(text,sizeof text,"No %s left. Click the %s to make more.",recipes[value].name,
                     value == KELP_SHAKE ? "KelpShake restaurant" :
                     recipes[value].station == JUICER ? "Juice Bar" : value == CHUM_BURGER ? "Chum Bucket" :
                      value == TOAST ? "Bakery" : value == JELLIED_TOAST ? "Pineapple" : "Krusty Krab");
            editor_message(g,text);
        }
        break;
    case ACT_POLICE_RENT: case ACT_RENT: {
        bool police = action.type == ACT_POLICE_RENT;
        if (police && (!is_officer(value) || g->mode != STORY || g->tool != BROWSE ||
            g->drag_food >= 0 || (g->panel != POLICE_PANEL && g->panel != NO_PANEL))) return;
        if (!police && value == POLICE_LOT) return;
        int who = police ? value : day_tenant(value);
        if (who < 0) return;
        const char *name = police ? resident_names[who] : catalog[lot_kinds[value]].name;
        int left = day_rent_left(d,who);
        if (left < 0) return;
        int coins = k->coins, xp = k->xp;
        if (day_take_rent(d,who)) {
            int earned = k->coins - coins - level_rewards(xp,k->xp).coins;
            pickup_begin(g, -1, earned, k->xp-xp);
            g->cue = CUE_COINS;
            g->dirty = true;
            snprintf(text,sizeof text,"%s   +%d coins   +%d XP",police ? TextFormat("%s paid rent!",name) :
                     "Rent collected!",earned,k->xp-xp);
        } else if (left) {
            int seconds = (left + SIM_HZ - 1) / SIM_HZ;
            if (seconds >= 3600)
                snprintf(text,sizeof text,"%s rent ready in %d:%02d:%02d",
                         name,seconds/3600,seconds/60%60,seconds%60);
            else snprintf(text, sizeof text, "%s rent ready in %d:%02d",name,
                          seconds/60, seconds%60);
        } else snprintf(text,sizeof text,"Couldn't collect rent.");
        editor_message(g,text);
        break;
    }
    default: break;
    }
}
