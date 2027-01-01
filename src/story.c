#include "editor.h"
#include "dialogue.h"
#include "core/boardwalk.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/daily.h"
#include "core/prizes.h"
#include "city_menu.h"
#include "core/quests.h"
#include "core/selling.h"
#include "platform/intro.h"
#include "render/hunt.h"
#include "render/homes.h"
#include "ui/widgets.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// These moments are transitions of already saved achievements. Loading
// a town or dismissing a line cannot re-run the transaction that led here.
int story_stage(const FirstDay *d)
{
    if (day_built(d,BAKERY_LOT)) {
        if (!day_expansions(d)) return TALK_BAKERY;
        return day_has_cleared(d) ? TALK_CLEAR : TALK_LAND;
    }
    if (d->wishes[DAVE].served) return TALK_LUNCH;
    if (day_built(d,DAVE_LOT)) return TALK_DAVE;
    if (d->harvests & FIRST_BURGER) return TALK_COOK;
    if (day_built(d,PINEAPPLE_LOT)) return TALK_PINEAPPLE;
    return TALK_INTRO;
}

static void center_building(Game *g, int index);

void story_talk(Game *g, int scene)
{
    if (g->mode != STORY || g->tool != BROWSE || !story_line(scene,0) ||
        (g->panel != NO_PANEL && g->panel != PRODUCTION_PANEL)) return;
    int *line = story_saved_line(&g->day,scene);
    if (scene == TALK_KAREN) {
        if (!day_built(&g->day,CHUM_LOT)) return;
        if (!g->day.karen_line) {
            g->day.karen_line = 1;
            g->dirty = true;
        }
    } else if (scene == TALK_PEARL) {
        int index = day_lot_index(&g->day,ANCHOR_LOT);
        if (!g->day.pearl_line || !day_present(&g->day,PEARL) ||
            index < 0 || index >= g->town.count || g->panel != NO_PANEL) return;
        story_deselect(g);
        center_building(g,index);
    } else if (scene >= TALK_SNOW && scene <= TALK_SNOW_FAREWELL) {
        if (scene != snow_scene(&g->day) || g->panel != NO_PANEL || g->talk_pause) return;
        story_deselect(g);
    } else if (scene >= TALK_BILL) {
        int who = BILL+scene-TALK_BILL, index = day_lot_index(&g->day,day_home_lot(who));
        if (*line == LINES_DONE || !day_newcomer_ready(&g->day,who) || g->panel != NO_PANEL) return;
        if (!*line) {
            *line = 1;
            g->dirty = true;
        }
        story_deselect(g);
        // Squilliam talks at his tower. Bill has no house yet when he comes by.
        if (who != BILL && index >= 0 && index < g->town.count) center_building(g,index);
    }
    g->talk_return = g->panel;
    g->talk_scene = scene;
    g->talk_index = line ? *line-1 : 0;
    g->panel = TALK_PANEL;
}

// A queued welcome survives leaving town during a drag or another panel.
static void welcome_residents(Game *g)
{
    if (g->pending_talk || g->pressed || g->panning ||
        g->drag_food >= 0 || g->tool != BROWSE || g->panel != NO_PANEL) return;
    if (g->day.workshop_welcome) story_action(g,(Action){ACT_WORKSHOP,0});
    else if (g->day.police_welcome) story_action(g,(Action){ACT_POLICE,0});
    else if (!g->arrivals && !g->day.karen_line) {
        if (g->day.pearl_line) story_talk(g,TALK_PEARL);
        // A newcomer who isn't due yet or has had their say is turned down there.
        for (int i = 0; i < NEWCOMERS && g->panel == NO_PANEL; ++i) story_talk(g,TALK_BILL+i);
    }
}

void story_milestone(Game *g, int before)
{
    int now = story_stage(&g->day);
    // Opening the Bakery can also earn both land lessons. Keep the earliest
    // pending scene while a panel or a drag delays the conversation.
    if (now > before && !g->pending_talk) g->pending_talk = before+1;
    if (g->talk_pause && g->talk_scene >= TALK_SNOW && g->talk_scene <= TALK_SNOW_FAREWELL) return;
    if (g->pending_talk && !g->pressed && !g->panning && g->drag_food < 0 && g->panel != TALK_PANEL) {
        story_talk(g,g->pending_talk);
        if (g->panel == TALK_PANEL) g->pending_talk = g->talk_scene < now ? g->talk_scene+1 : 0;
    }
    welcome_residents(g);
}

void story_finds_step(Game *g, int ticks)
{
    if (g->mode != STORY || g->tool != BROWSE || ticks <= 0) return;
    unsigned arrived = city_finds_step(g->city,&g->day,&g->town,ticks);
    g->dirty |= arrived != 0;
    g->pending_finds |= arrived;
    if (g->panel == FINDS_PANEL) g->pending_finds = 0;
    if (!g->pending_finds || g->panel != NO_PANEL || g->message_time > 0 ||
        g->activity_open || g->drag_food >= 0 || g->pressed) return;
    editor_message(g,g->pending_finds == (1u<<FIND_CHEST) ? "Treasure washed up! Press T to find the chest." :
                     g->pending_finds == (1u<<FIND_WOOD) ? "Driftwood washed up! Press T to find it." :
                     "Treasure and driftwood washed up! Press T to find them.");
    g->pending_finds = 0;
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
        // Search around the current home, independent of how far the rest
        // of the town stretches. Keep the original search order for old towns.
        int left = 0, top = 0;
        if (g->city && g->day.outer_parcels) {
            left = home.x - TOWN_SIZE/2;
            top = home.y - TOWN_SIZE/2;
        }
        for (int y = top; y < top+TOWN_SIZE; ++y) {
            for (int x = left; x < left+TOWN_SIZE; ++x) {
                float dx = x - (home.x + size.w + 1), dy = y - (home.y + size.h - 1);
                // Road, neighbor and building penalties can only raise this score.
                float distance = dx*dx + dy*dy;
                if (distance >= best) continue;
                Cell c = {x,y};
                if (!town_land(g,c) || city_at(g->city,c) || (!town_inside(c) && city_obstacle(g->city,c)) ||
                    town_at(town,footprints,c) >= 0) continue;
                bool road = town_inside(c) ? town->paths[y][x] : city_street(g->city,c);
                float score = distance + (road ? 0 : 6);
                if (score >= best) continue;
                Vector2 p = project(x,y);
                for (int j = 0; j < who; ++j) {
                    if (!day_present(&g->day,j)) continue;
                    Vector2 q = project(g->neighbors[j].x,g->neighbors[j].y);
                    if (fabsf(p.x-q.x) < 100 && fabsf(p.y-q.y) < 110) score += 100;
                }
                for (int j = 0; j < town->count && score < best; ++j) {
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
    if (g->city && !city_sync_story(g->city,&g->town)) {
        TraceLog(LOG_ERROR,"Story: could not initialize the town layout");
        editor_message(g,"Couldn't restore the streets. Check the town layout.");
        return;
    }
    home_spots(g);
    walk_reset(g);
    memset(g->site_entry,0,sizeof g->site_entry);
    fields_restore(g);
}

bool story_layout_changed(Game *g, int kind)
{
    if (g->city && !city_sync_story(g->city,&g->town)) {
        TraceLog(LOG_WARNING,"Story: conflicting layout after editing building kind %d",kind);
        editor_message(g,"This edit conflicts with another address.");
        return false;
    }
    if (city_home_count(g->city)) city_houses_replan(g->city);
    home_spots(g);
    walk_layout_changed(g,kind);
    return true;
}

static bool single_plot(const Game *g)
{
    return g->production_index >= 0 && g->production_index < g->town.count &&
           (g->town.objects[g->production_index].kind == GARDEN ||
            g->town.objects[g->production_index].kind == FLOWER_POT);
}

static int planting_slot(const Game *g, int index)
{
    int number = g->station == FARM ? garden_number(g,index) : pot_number(g,index);
    if (number <= 0 || number > day_slots(&g->day,g->station)) return -1;
    return job_slot(g->station,number-1);
}

// Manage pots uses the original shop's index for the shared grid, with the
// optional branch address reserved for the return trip.
static bool pot_selection(const Game *g)
{
    int index = g->production_index;
    const FirstDay *d = &g->day;
    if (g->station != POTS || g->branch_selected || index < 0 || index >= g->town.count ||
        (g->city && city_story(g->city) != d) || !day_slots(d,POTS)) return false;
    int kind = g->town.objects[index].kind;
    if (kind == FLOWER_POT)
        return g->slot >= 0 && g->slot == planting_slot(g,index);
    if (g->slot != -1 || (kind != FLOWER_SHOP && kind != PERFUME_SHOP)) return false;
    Station shop = kind == FLOWER_SHOP ? FLORIST : PERFUMERY;
    if (!chain_open(d,shop) || index != day_lot_index(d,shop == FLORIST ? FLOWER_LOT : PERFUME_LOT))
        return false;
    if (!g->house_selected) return true;
    const CityBranch *b = city_location(g->city,g->house_selected);
    return b && b->station == shop && !b->construction && !b->opening;
}

// A branch uses its permanent address in place of a Story object index.
static const CityBranch *production_branch(const Game *g)
{
    const CityBranch *b = city_location(g->city,g->branch_selected);
    if (!b || b->station != g->station || b->construction || b->opening || !branch_slots_valid(b) ||
        g->production_index != -1 || city_story(g->city) != &g->day) return NULL;
    return b;
}

GardenStatus garden_status(const Game *g, int page)
{
    GardenStatus status = {0};
    if (g->station != FARM && g->station != POTS) return status;
    GardenPage range = planting_page(g->station,day_slots(&g->day,g->station),page);
    if (range.index != page) return status;
    for (int i = range.first; i < range.end; ++i) {
        Job job = g->day.kitchen.jobs[job_slot(g->station,i)];
        if (job.food < 0) ++status.empty;
        else if (job.ticks) {
            if (!status.next_ticks || job.ticks < status.next_ticks) status.next_ticks = job.ticks;
        } else if (city_batch_fits(g->city,&g->day,job.food)) ++status.ready;
        else ++status.full;
    }
    return status;
}

// Choose once on entry. A crop ripening must never turn the page under the pointer.
static int initial_garden_page(const Game *g)
{
    int pages = planting_page(g->station,day_slots(&g->day,g->station),0).pages;
    if (pages <= 1) return 0;
    int full = -1, empty = -1, soonest = 0, ticks = INT_MAX;
    for (int page = 0; page < pages; ++page) {
        GardenStatus s = garden_status(g,page);
        if (s.ready) return page;
        if (s.full && full < 0) full = page;
        if (s.empty && empty < 0) empty = page;
        if (s.next_ticks && s.next_ticks < ticks) {
            ticks = s.next_ticks;
            soonest = page;
        }
    }
    return full >= 0 ? full : empty >= 0 ? empty : soonest;
}

int available_slot(const Game *g)
{
    if (g->branch_selected) {
        const CityBranch *b = production_branch(g);
        if (b)
            for (int i = 0; i < b->slots; ++i)
                if (b->jobs[i].food < 0) return i;
        return -1;
    }
    const Job *jobs = g->day.kitchen.jobs;
    int count = day_slots(&g->day,g->station);
    bool single = single_plot(g);
    int first = 0;
    if (!single && (g->station == FARM || g->station == POTS)) {
        GardenPage range = planting_page(g->station,count,g->garden_page);
        first = range.first;
        count = range.end;
    }
    for (int i = first; i < count; ++i) {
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
    g->pennant_selected = g->pennant_moving = 0;
    g->branch_preview = false;
    g->branch_moving = g->branch_selected = 0;
    g->house_moving = 0;
    g->restore_lot = 0;
    g->season_prop = false;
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

void story_place_season(Game *g)
{
    preview(g,season_def(&g->day)->prop,-1);
    g->season_prop = true;
}

// Keep the Fort out of both the lot and prize slot ranges.
enum { FORT_OFFER = PRIZE_OFFER + PRIZE_LIMIT };

void story_place_snow(Game *g, int kind)
{
    const FirstDay *d = &g->day;
    int offer = 0, facing = 0;
    if (kind == FORT_SQUIDWARD && d->snow.fort == FORT_STORED) offer = FORT_OFFER;
    else if (kind == PINK_CORAL_TREE || kind == SILVER_TREE) {
        for (int i = 0; i < PRIZE_LIMIT && d->prizes[i].kind; ++i) {
            if (d->prizes[i].kind != kind || d->prizes[i].placed) continue;
            offer = PRIZE_OFFER+i;
            facing = d->prizes[i].facing;
            break;
        }
    }
    if (!offer) return;
    preview(g,kind,-1);
    g->restore_lot = offer;
    g->preview_flipped = facing;
    g->build_page = STORAGE_PAGE;
    editor_preview_at(g,g->pointer);
}

static void house_list(Game *g, Panel from)
{
    g->house_return = from;
    g->panel = HOUSES_PANEL;
    g->house_selected = 0;
    size_t n = city_home_count(g->city);
    g->house_page = n ? (n-1)/HOUSE_PAGE_SIZE : 0;
    g->cue = CUE_OPEN;
    g->message_time = g->find_left = 0;
}

void story_house_select(Game *g, CityId address, bool from_list)
{
    const CityHome *home = city_address(g->city,address);
    if (!home || home->id != address || g->mode != STORY || g->drag_food >= 0 ||
        (from_list ? g->panel != HOUSES_PANEL : g->panel != NO_PANEL)) return;
    if (g->tool != BROWSE && g->tool != RELOCATE) return;
    story_deselect(g);
    g->following = 0;
    g->house_follow = 0;
    g->house_from_list = from_list;
    g->house_selected = home->id;
    g->house_highlight = 0;
    g->message_time = g->find_left = 0;
    g->panel = HOUSE_PANEL;
    g->cue = CUE_OPEN;
    if (g->tool == RELOCATE) {
        g->tool = BROWSE;
        story_action(g,(Action){ACT_HOUSE_MOVE,0});
    }
}

static void house_tools(Game *g, Action action)
{
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 || !g->city) return;
    if (action.type == ACT_HOUSES) {
        if (g->panel != LEVEL_PANEL && g->panel != BUILD_PANEL && g->panel != PASSPORT_PANEL &&
            g->panel != CITY_PANEL) return;
        if (day_housing_status(&g->day) == HOUSING_READY) house_list(g,g->panel);
        else {
            g->passport_level = PASSPORT_LAST;
            g->panel = PASSPORT_PANEL;
            g->cue = CUE_OPEN;
            g->message_time = 0;
        }
        return;
    }
    if (day_housing_status(&g->day) != HOUSING_READY) return;
    if (g->panel == HOUSES_PANEL) {
        if (action.type == ACT_HOUSE_BUILD) {
            if (g->day.kitchen.coins >= HOUSE_PRICE) preview(g,city_next_house_kind(g->city),-1);
        } else if (action.type == ACT_HOUSE_SELECT && (unsigned)action.value < HOUSE_PAGE_SIZE) {
            size_t index = g->house_page*HOUSE_PAGE_SIZE+(unsigned)action.value;
            const CityHome *h = city_home(g->city,index);
            if (h) story_house_select(g,h->id,true);
        } else if (action.type == ACT_HOUSE_PAGE) {
            if (action.value == -1 && g->house_page) --g->house_page;
            else if (action.value == 1 && (g->house_page+1)*HOUSE_PAGE_SIZE < city_home_count(g->city))
                ++g->house_page;
            else return;
            g->cue = CUE_TAP;
        }
        return;
    }
    if (g->panel != HOUSE_PANEL) return;
    const CityHome *h = city_address(g->city,g->house_selected);
    if (!h || h->id != g->house_selected) return;
    if (action.type == ACT_HOUSE_RENT) {
        Payout paid;
        if (!city_house_collect(g->city,h->id,&paid)) {
            editor_message(g,h->rent ? "Rent isn't due yet." : "No room for coins. Rent is waiting.");
            return;
        }
        pickup_reward(g,g->pointer,paid);
        g->dirty = true;
        g->cue = CUE_COINS;
        editor_message(g,TextFormat("Rent collected: +%d coins",paid.coins));
    } else if (action.type == ACT_HOUSE_FOLLOW && !h->construction) {
        g->house_follow = h->id;
        g->panel = NO_PANEL;
        g->cue = CUE_TAP;
        if (civilian_hungry(h)) tray_reveal(g,h->wish.food);
        story_follow_camera(g);
    } else if (action.type == ACT_HOUSE_MOVE || action.type == ACT_HOUSE_VIEW) {
        g->camera.center = project(h->at.x+.5f,h->at.y+.5f);
        g->camera.center.y -= 52;
        g->panel = NO_PANEL;
        g->cue = CUE_TAP;
        g->message_time = 0;
        g->house_highlight = action.type == ACT_HOUSE_VIEW ? 4 : 0;
        if (action.type == ACT_HOUSE_MOVE) {
            preview(g,city_house_kind(h->id),-1);
            g->house_moving = h->id;
            g->preview = (Object){city_house_kind(h->id),h->at.x,h->at.y};
            g->preview_flipped = h->facing;
            g->pinned = true;
        }
    }
}

const char *civilian_drop_blocker(const Game *g, const CityHome *home, uint64_t offer)
{
    int food = g->drag_food;
    if (!civilian_hungry(home) || home->wish.offer != offer)
        return "That wish has changed. Pick up the meal again.";
    if (home->wish.food != food)
        return TextFormat("%s wants %s.",city_first_name(home->name),recipes[home->wish.food].name);
    if (!g->day.kitchen.stock[food]) return "That meal is out of stock.";
    if (civilian_reserved(&g->day,food)) return "All servings are reserved for Story wishes.";
    return NULL;
}

void story_feed_fish(Game *g, CityId fish, uint64_t offer)
{
    if (g->mode != STORY || g->tool != BROWSE || g->panel != NO_PANEL ||
        g->drag_food < 0 || !wish_food(g->drag_food) || showing_gifts(g)) return;
    const CityHome *home = city_address(g->city,fish);
    if (!home || home->fish != fish) return;
    int food = g->drag_food;
    const Festival *round = festival_active(g->city);
    int before = round ? round->count : 0;
    Payout paid;
    if (!city_deliver(g->city,fish,offer,food,&paid)) {
        const char *why = civilian_drop_blocker(g,home,offer);
        editor_message(g,why ? why : "Can't collect the reward. Your meal is back in the tray.");
        return;
    }
    g->dirty = true;
    g->cue = recipe_drink(food) ? CUE_DRINK : CUE_FEED;
    pickup_reward(g,g->pointer,paid);
    const char *notice = round && round->count > before ? festival_notice(g->city) : "";
    editor_message(g,TextFormat("%s: +%d coins   +%d XP%s%s",city_first_name(home->name),paid.coins,paid.xp,
                                paid.jelly == 2 ? "   +2 jelly" : paid.jelly ? "   +1 jelly" : "",notice));
}

static bool gift_shop_selected(const Game *g);

static void preview_lot(Game *g, int lot)
{
    if (lot >= TREE_OFFER && lot < TREE_OFFER+TREE_TYPES) {
        if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
            g->panel != BUILD_PANEL || g->build_page != ORCHARD_PAGE) return;
        int kind = APPLE_TREE+(lot-TREE_OFFER), slot = day_trees(&g->day,-1);
        if (!tree_available(g,kind,slot)) return;
        g->tree_kind = kind;
        g->tree_slot = slot;
        preview(g,kind,-1);
        return;
    }
    if (lot >= LIGHT_OFFER && lot < LIGHT_OFFER+LIGHT_COUNT) {
        int i = lot-LIGHT_OFFER;
        if (day_built(&g->day,PINEAPPLE_LOT) && day_lights(&g->day) < LIGHT_LIMIT &&
            g->day.kitchen.coins >= light_prices[i]) preview(g,light_kinds[i],-1);
        return;
    }
    if (lot == PLOT_OFFER) {
        int number = day_slots(&g->day,FARM)+1, cost = city_plot_price(g->city,&g->day);
        if (number > city_plot_limit(g->city,&g->day) || cost <= 0 || cost > g->day.kitchen.coins) return;
        g->plot_number = number;
        g->plot_cost = cost;
        preview(g,GARDEN,-1);
        return;
    }
    if ((unsigned)lot >= LOT_COUNT) return;
    if (lot_kinds[lot] == FLOWER_POT) {
        bool gifts = g->panel == BUILD_PANEL && g->build_page == GIFT_PAGE;
        bool shop = g->panel == PRODUCTION_PANEL &&
                    (pot_selection(g) || (g->station == FLORIST && gift_shop_selected(g)));
        if (g->tool != BROWSE || g->drag_food >= 0 || (!gifts && !shop) ||
            !city_pot_available(g->city,&g->day,lot)) return;
    } else if (!day_unlocked(&g->day,lot)) return;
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
    if (lot_kinds[lot] == FLOWER_POT) g->pot_offer = lot;
    preview(g, lot_kinds[lot], -1);
}

static void open_building(Game *g, int lot)
{
    AudioCue action = g->cue;
    if (g->panel == CONSTRUCTION_PANEL && g->construction_lot == lot) g->panel = NO_PANEL;
    int who = day_tenant(lot);
    if (who == PATRICK || who == SQUIDWARD || who == SANDY || who == PLANKTON)
        g->arrivals |= 1u << who;
    if (who == PLANKTON) {
        g->day.karen_line = 1;
        editor_message(g,"Plankton opened the Chum Bucket!   +10 XP");
    } else if (who == PATRICK || who == SQUIDWARD) {
        editor_message(g,TextFormat("%s moved in!   +10 XP   Grill: %d   Bakery: %d   Plots: up to %d",
                       resident_names[who],city_slots(g->city,&g->day,GRILL),
                       city_slots(g->city,&g->day,OVEN),city_plot_limit(g->city,&g->day)));
    } else if (who == PEARL) {
        editor_message(g,"Pearl moved into the Anchor House!   +10 XP");
    } else if (who == MAN_RAY) {
        g->speech |= SPEECH_RAY_WELCOME;
        editor_message(g,"Man Ray moved in!   +10 XP   Click the Jail for Visiting hours.");
    } else if (who == PUFF) {
        editor_message(g,"Mrs. Puff moved in! Click the school for SpongeBob's driving lesson.");
    } else if (lot == SCHOOL_LOT) {
        editor_message(g,"Boating School is open! Click it to place Mrs. Puff's house.");
    } else if (lot == WORKSHOP_LOT || lot == POLICE_LOT) {
        welcome_residents(g);
    } else if (lot == MUSEUM_LOT) {
        editor_message(g,day_neptune_ready(&g->day) ? "Click the Fry Cook Museum to welcome King Neptune!" :
                       "Fry Cook Museum open! Collect a Krabby Patty to invite King Neptune.");
    } else if (lot == CINEMA_LOT) {
        editor_message(g,"The Reef Cinema is open! Click it to welcome the critic.");
    } else if (who >= 0) {
        editor_message(g,TextFormat("%s moved in!",resident_names[who]));
    } else if (lot == NET_LOT) {
        editor_message(g,"Click SpongeBob or Patrick to fish. Bake Toast at the Bakery!");
    } else if (lot == CHUMINATOR_LOT) {
        editor_message(g,"The Chuminator is ready. Click it to grind Chum Chunks!");
    } else if (lot == KELPSHAKE_LOT) {
        editor_message(g,"KelpShake is open! Blend two kelp into a shake.   +10 XP");
    } else if (lot == FLOWER_LOT) {
        editor_message(g,"Flower Shop open! Click it to place your first free pot.   +10 XP");
    } else if (lot == PERFUME_LOT) {
        editor_message(g,"Perfume Shop open! Mix Flowers and Cup Coral for a gift.   +10 XP");
    } else if (lot == ICE_CREAM_LOT) {
        editor_message(g,day_present(&g->day,PATRICK) ?
                       "Ice Cream Shop open! Make a scoop or send Patrick to check his stash.   +10 XP" :
                       "Ice Cream Shop open! Make your first scoop of Sea Salt Ice Cream.   +10 XP");
    } else editor_message(g,TextFormat("%s is open!",catalog[lot_kinds[lot]].name));
    story_layout_changed(g,lot_kinds[lot]);
    if ((who == PEARL || who == MAN_RAY) && !g->day.visits[who]) {
        walk_home_arrival(g,who);
        if (who == MAN_RAY && g->panel == NO_PANEL && g->drag_food < 0)
            tray_reveal(g,g->day.wishes[who].food);
    }
    g->dirty = true;
    // A site can finish on the same frame as a player's station action.
    g->cue = action == CUE_NONE ? CUE_READY : action;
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
    // Paid pots are instant. Only the original lots have construction bits.
    _Static_assert(FIRST_CITY_POT <= 64, "Extend completed building mask");
    for (int lot = 0; lot < FIRST_CITY_POT; ++lot)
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
    if (g->moving < 0 && orchard_kind(o.kind) && !tree_offer_current(g)) {
        editor_message(g,"Check your coins and choose a tree again in Build > Orchard.");
        return;
    }
    if (g->moving < 0 && o.kind == FLOWER_POT && !pot_offer_current(g)) {
        editor_message(g,"Check your coins and choose a pot again in Build > Gifts.");
        return;
    }
    // A turn or an edit after pinning can invalidate even one corner of
    // the site. Check again before spending or changing the old address.
    if (preview_result(g) != PLACE_OK) {
        editor_message(g,"Choose a clear spot entirely on your land.");
        return;
    }
    if (placement_needs_work(g) && !city_work_slots(g->city,&g->day)) {
        editor_message(g,"Both jobs are busy. Wait for a build or clearing to finish.");
        return;
    }
    if (g->branch_preview) {
        restaurant_confirm(g);
        return;
    }
    if (o.kind == FESTIVAL_PENNANTS) {
        pennant_confirm(g);
        return;
    }
    if (civilian_house_kind(o.kind)) {
        Cell at = {o.x,o.y};
        bool move = g->house_moving != 0;
        CityId bought = move ? 0 : city_house_buy(g->city,&g->town,at,g->preview_flipped);
        bool ok = move ? city_house_move(g->city,&g->town,g->house_moving,at,g->preview_flipped) : bought != 0;
        if (!ok) {
            editor_message(g,move ? "Couldn't move this house. Try an open doorstep." :
                                  "Couldn't build this house. Check the site and your coins.");
            return;
        }
        g->tool = BROWSE;
        g->house_moving = g->house_selected = g->house_hover = 0;
        g->pinned = false;
        g->preview_flipped = 0;
        g->cue = CUE_PLACE;
        g->dirty = true;
        story_layout_changed(g,CIVILIAN_HOME);
        if (bought) site_started(g,bought);
        editor_message(g,move ? "House moved for free." : "House started! Check progress in Build > Houses.");
        return;
    }
    FirstDay before = g->day;
    Town previous = g->town;
    int restore_lot = g->restore_lot;
    int site = -1;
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
    } else if (g->restore_lot == FORT_OFFER) {
        if (!snow_fort_place(&g->day,&g->town,o,g->preview_flipped)) {
            editor_message(g,"Choose an open spot. Fort Squidward is still in storage.");
            return;
        }
        g->restore_lot = 0;
        editor_message(g,"Fort Squidward is open! Click the Fort to check the rent.");
    } else if (g->restore_lot) {
        bool prize = g->restore_lot >= PRIZE_OFFER;
        if (prize ? !prize_place(&g->day,&g->town,g->restore_lot-PRIZE_OFFER,o,g->preview_flipped) :
                    decor_lot(o.kind) != g->restore_lot ||
                    !day_restore_decor(&g->day,&g->town,o,g->preview_flipped)) {
            editor_message(g,"Choose an open spot. Your decoration is still in storage.");
            return;
        }
        g->restore_lot = 0;
        editor_message(g,TextFormat(prize ? "%s placed!" : "%s is back in town!",catalog[o.kind].name));
    } else if (g->season_prop) {
        if (!season_place(&g->day,&g->town,o)) {
            editor_message(g,"Couldn't place it here. Choose another spot.");
            return;
        }
        editor_message(g,TextFormat("%s placed!",catalog[o.kind].name));
    } else {
        if (o.kind == GARDEN && !plot_offer_current(g)) {
            editor_message(g,"Check your coins and choose a plot again in Build.");
            return;
        }
        if (!city_begin_build(g->city, &g->day, &g->town, o, g->preview_flipped)) {
            editor_message(g, preview_result(g) == PLACE_OK ? "Couldn't build here. Check your coins and lot."
                                                           : "Not enough room here. Choose another spot.");
            return;
        }
        site = construction_site(g,o.kind);
        if (site >= 0) {
            int seconds = build_ticks(site)/SIM_HZ;
            editor_message(g,TextFormat("Building %s   %d:%02d   Click the sign for options.",
                                         catalog[o.kind].name,seconds/60,seconds%60));
        } else if (orchard_kind(o.kind)) {
            editor_message(g,TextFormat("%s planted! Click the tree to check its harvest.",catalog[o.kind].name));
        } else if (o.kind == FLOWER_POT) {
            editor_message(g,TextFormat("Flower Pot %d ready! Click to plant.   +5 XP",day_slots(&g->day,POTS)));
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
        if (!story_layout_changed(g,o.kind)) {
            // city_sync_story publishes the whole new index or leaves the
            // old one intact. Restore the corresponding fixed slots too.
            g->town = previous;
            g->day = before;
            g->restore_lot = restore_lot;
            return;
        }
        if (site >= 0) site_started(g,site+1);
        g->dirty = true;
        if (before.snow.step != g->day.snow.step) pickup_reward(g,g->pointer,snow_step_reward);
    }
    g->tool = BROWSE;
    g->moving = g->hovered = -1;
    g->pinned = g->season_prop = false;
    g->preview_flipped = 0;
    g->cue = changed ? CUE_PLACE : CUE_CLOSE;
}

static void select_land(Game *g, Cell p)
{
    g->land_plot = p;
    g->land_selected = true;
    g->land_quote = (CityQuote){0};
    city_quote(g->city,p,&g->land_quote);
    g->message_time = 0;
    g->cue = CUE_TAP;
}

static void visit_parcel(Game *g, Action action)
{
    if (g->city) {
        if (g->panel != LAND_PANEL || !g->land_selected) return;
        Cell p = g->land_plot;
        if (action.type == ACT_EXPAND) {
            CityQuote quote = g->land_quote;
            if (!quote.cost || p.x != quote.parcel.x || p.y != quote.parcel.y ||
                !city_purchase(g->city,quote)) {
                select_land(g,p);
                editor_message(g,"Check the price and available coins, then try again.");
                return;
            }
            g->dirty = true;
            g->cue = CUE_PLACE;
            editor_message(g,quote.first_bonus ? "First expansion: +10 coins   +25 XP" :
                           "81 new tiles! Open Land to keep expanding.");
        } else {
            if (!city_owned(g->city,(Cell){p.x*DAY_EDGE,p.y*DAY_EDGE})) return;
            g->cue = CUE_TAP;
        }
        g->camera.center = project(p.x*DAY_EDGE+4,p.y*DAY_EDGE+4);
        g->camera.zoom = ZOOM_HOME;
        g->land_selected = false;
        g->panel = NO_PANEL;
        return;
    }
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
                 kind == KELPSHAKE ? SHAKE_BAR : kind == ICE_CREAM ? FREEZER :
                 kind == FLOWER_POT ? POTS : kind == FLOWER_SHOP ? FLORIST :
                 kind == PERFUME_SHOP ? PERFUMERY :
                 kind == PINEAPPLE ? HOME_KITCHEN : FARM;
    g->production_index = index;
    g->branch_selected = 0;
    g->garden_page = kind == SEED_SHOP ? initial_garden_page(g) : 0;
    g->slot = -1;
    if (kind == FLOWER_POT || kind == GARDEN) {
        g->slot = planting_slot(g,index);
        if (g->slot < 0) return;
    }
    // Shops.csv: KK_Select. CharacterBuildings.csv: PineappleSelect includes
    // GaryMeow_Normal. Rent, Locate and returning from upgrades bypass this.
    g->cue = kind == KRUSTY_KRAB ? CUE_KK_SELECT : kind == PINEAPPLE ? CUE_HOME_SELECT : CUE_OPEN;
    g->panel = PRODUCTION_PANEL;
    g->find_left = g->message_time = 0;
}

void story_show(Game *g, int index)
{
    if (index < 0 || index >= g->town.count) return;
    center_building(g,index);
    g->following = 0;
    g->house_follow = g->branch_selected = 0;
    g->house_highlight = 0;
    g->find_index = index;
    g->find_left = 5;
    g->panel = NO_PANEL;
    g->message_time = 0;
    g->cue = CUE_TAP;
}

// Find and the stock warnings agree on which crop can be picked. Keep the
// first ripe tree as a fallback when all harvests need more pantry space.
static const FruitTree *tree_target(const Game *g, int food, bool *fits)
{
    const FirstDay *d = &g->day;
    int room = city_stock_limit(g->city,d,food)-d->kitchen.stock[food];
    const FruitTree *first = NULL, *ripe = NULL;
    for (int i = 0; i < TREE_LIMIT && d->trees[i].kind; ++i) {
        const FruitTree *tree = d->trees+i;
        if (!orchard_kind(tree->kind) || tree_defs[tree->kind-APPLE_TREE].food != food) continue;
        if (!first) first = tree;
        if (tree->ticks) continue;
        if (!ripe) ripe = tree;
        if (tree->yield <= room) {
            ripe = tree;
            break;
        }
    }
    // Until a tree ripens, keep the usual minimum-yield warning.
    if (fits) *fits = room >= (ripe ? ripe->yield : recipes[food].yield);
    return ripe ? ripe : first;
}

bool story_product_fits(const Game *g, int food)
{
    if (!g) return false;
    if (!orchard_only(food)) return city_batch_fits(g->city,&g->day,food);
    bool fits;
    tree_target(g,food,&fits);
    return fits;
}

// Locate the requested harvest first. While it grows, a vacant pot lets
// the player start another batch. A full pantry points back to the harvest.
int story_pot_target(const Game *g, int food)
{
    if (food != SEA_FLOWER && food != CUP_CORAL) return -1;
    const FirstDay *d = &g->day;
    int count = day_slots(d,POTS), empty = -1, match = -1, ticks = INT_MAX;
    for (int i = 0; i < count; ++i) {
        Job job = d->kitchen.jobs[job_slot(POTS,i)];
        if (job.food < 0 && empty < 0) empty = i;
        if (job.food != food || job.ticks >= ticks) continue;
        if (!job.ticks) return i;
        match = i;
        ticks = job.ticks;
    }
    if (empty >= 0 && (match < 0 ||
        (story_product_fits(g,food) && day_can_start(d,job_slot(POTS,empty),food))))
        return empty;
    return match >= 0 ? match : count ? 0 : -1;
}

static void find_pot(Game *g, int food)
{
    int pot = story_pot_target(g,food);
    if (pot >= 0) story_show(g,day_lot_index(&g->day,pot_lot(pot)));
    else editor_message(g,"Place a Flower Pot in Build > Gifts.");
}

static void find_building(Game *g, int kind)
{
    if (g->panel == RECIPES_PANEL && kind != NET_STORE && kind != CHUM_BUCKET) {
        int i = 0;
        while (i < FOOD_COUNT && recipes[i].did != g->book_product) ++i;
        Action current = ui_producer_target(g,i,NULL);
        if (current.type != ACT_FIND || current.value != kind) return;
    }
    if (g->panel == NO_PANEL && showing_gifts(g) && (kind == FLOWER_SHOP || kind == PERFUME_SHOP)) {
        int food = kind == FLOWER_SHOP ? BOUQUET : CAPSIZE;
        if (g->day.kitchen.stock[food] || ui_producer_target(g,food,NULL).type != ACT_FIND) return;
    }
    if (kind == FLOWER_POT && g->panel == RECIPES_PANEL) {
        if (g->book_product == recipes[SEA_FLOWER].did) find_pot(g,SEA_FLOWER);
        if (g->book_product == recipes[CUP_CORAL].did) find_pot(g,CUP_CORAL);
        return;
    }
    int target = -1;
    if (orchard_kind(kind)) {
        if (g->tool != BROWSE || g->drag_food >= 0 ||
            (g->panel == BUILD_PANEL && g->build_page != ORCHARD_PAGE) ||
            (g->city && city_story(g->city) != &g->day)) return;
        const FruitTree *tree = tree_target(g,tree_defs[kind-APPLE_TREE].food,NULL);
        if (tree) target = town_at(&g->town,footprints,(Cell){tree->x,tree->y});
    } else {
        for (int i = 0; i < g->town.count; ++i)
            if (g->town.objects[i].kind == kind) {
                target = i;
                break;
            }
    }
    if (target >= 0) {
        story_show(g,target);
        return;
    }
    editor_message(g, orchard_kind(kind) ? "Plant a tree in Build > Orchard." :
                   kind == BAKERY ? "Build the bakery to bake buns." : "This building isn't here yet.");
}

static void tray_hint(Game *g, int food)
{
    Station s = recipes[food].station;
    if (!city_second(g->city,s)) {
        editor_message(g,food == BOUQUET ? "Arrange a bouquet at the Flower Shop." :
                         food == CAPSIZE ? "Mix a bottle at the Perfume Shop." : meal_hint(food));
        return;
    }
    int seconds;
    Action target = ui_producer_target(g,food,&seconds);
    const CityBranch *b = target.type == ACT_BRANCH_FIND ? city_branch(g->city,target.value) : NULL;
    const char *shop = TextFormat("%s %d",chain_name(s),b ? b->number : 1);
    const char *name = recipes[food].name;
    editor_message(g,seconds == 0 ? TextFormat("Collect %s at the %s.",name,shop) :
                     seconds > 0 ? TextFormat("%s: %s ready in %d:%02d.",shop,name,seconds/60,seconds%60) :
                                   TextFormat("Make %s at the %s.",name,shop));
}

static void center_resident(Game *g, int who)
{
    Rectangle b = resident_box(g,who);
    Vector2 shift = {VIEW_W/2 - b.x - b.width/2, VIEW_H/2 - b.y};
    if (g->city) story_pan(&g->camera,shift);
    else camera_pan(&g->camera,shift);
}

// Unlike the meal picker, following a resident must never pause the trip.
// When they go inside, leave the player at the active venue or travel sign.
void story_follow_camera(Game *g)
{
    if (g->house_follow) {
        const CityHome *h = city_address(g->city,g->house_follow);
        if (g->panel != NO_PANEL || g->tool != BROWSE || !h || h->construction) {
            g->house_follow = 0;
            return;
        }
        Vector2 p = civilian_position(h);
        g->camera.center = project(p.x,p.y);
        g->camera.center.y -= 50;
        return;
    }
    int who = g->following-1;
    if ((unsigned)who >= RESIDENT_COUNT || g->mode != STORY || g->tool != BROWSE ||
        g->panel != NO_PANEL || !day_present(&g->day,who)) {
        g->following = 0;
        return;
    }
    const FirstDay *d = &g->day;
    const Walker *w = &g->walkers[who];
    if (day_away(d,who) && !heading_home(g,who)) {
        int lot = w->venue ? w->venue-1 : day_home_lot(who);
        if (tiki_busy(d,who)) lot = TICKI_LOT;
        else if (lagoon_busy(d,who) || beach_busy(d,who)) lot = LAGOON_LOT;
        else if (school_busy(d,who)) lot = school_lot(d->school.kind);
        else if (who == PLANKTON && d->lab_ticks > 0) lot = CHUMINATOR_LOT;
        else if (day_trip(d,who) >= 0) lot = FIELDS_LOT;
        else if (outing_busy(d,who)) lot = outing_defs[d->outing.kind].lot;
        int index = snow_job(d,who).phase == WORK_INSIDE ? snow_target(d,&g->town,who) :
                    lot < 0 ? 0 : day_lot_index(d,lot);
        if (index >= 0 && index < g->town.count) center_building(g,index);
        g->following = 0;
        return;
    }
    g->camera.center = project(w->position.x,w->position.y);
    g->camera.center.y -= 50;
}

static void focus_resident(Game *g, int who)
{
    g->gift_tray = false;
    bool shore = lagoon_tray(g);
    bool locate = who == -1 || g->panel != NO_PANEL;
    // The board with his wish leads to him from anywhere in town.
    if (who >= 0 && g->special_wish == who+1 && g->discovery_ticks > 0 && resident_available(g,who) &&
        !CheckCollisionRecs(resident_box(g,who),view_bounds())) locate = true;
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
            if (resident_available(g,next) && !snow_assigned(g,next) && day_hungry(&g->day,next)) {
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
    if (outing_busy(&g->day,who) && day_away(&g->day,who)) {
        find_building(g,lot_kinds[outing_defs[g->day.outing.kind].lot]);
        editor_message(g,TextFormat("%s: %s. Click the timer to check on them.",
                                    resident_names[who],outing_defs[g->day.outing.kind].name));
        return;
    }
    if (contest_member(&g->day,who) && day_away(&g->day,who)) {
        find_building(g,KRUSTY_KRAB);
        editor_message(g,"Grill contest at the Krusty Krab. Click the timer to watch!");
        return;
    }
    if (allowance_member(&g->day,who) && day_away(&g->day,who)) {
        find_building(g,KRUSTY_KRAB);
        editor_message(g,"Pearl and Mr. Krabs are talking. Click Pearl's timer at the Krusty Krab.");
        return;
    }
    if (!shore && !resident_available(g,who)) {
        editor_message(g,day_away(&g->day,who) ? "They're busy. Check their activity timer." :
                                                   "They're at home. Try again in a few seconds.");
        return;
    }
    encounter_greet(g,who);
    g->focus_who = who;
    g->focus_left = shore || reacting(g,who) ? 0 : 4;
    g->activity_open = false;
    if (g->focus_left > 0 && !locate) pin_activity_popup(g);
    g->find_left = 0;
    g->cue = CUE_TAP;
    if (!shore) g->panel = NO_PANEL;
    if (locate && !shore) center_resident(g,who);
    Wish w = g->day.wishes[who];
    char text[128];
    if (snow_assigned(g,who)) {
        editor_message(g,TextFormat("%s is busy with Snow Wars.",resident_names[who]));
        return;
    }
    if (day_hungry(&g->day,who)) {
        tray_reveal(g,w.food);
        Payout offer = day_offer(&g->day,who);
        snprintf(text,sizeof text,"%s%s: %s   +%d coins   +%d XP   + bonus",
                 resident_names[who],g->day.usual_wish[who] ? "'s Special Wish" : "",
                 recipes[w.food].name,offer.coins,offer.xp);
    } else if (w.wait) {
        int sec = (w.wait+SIM_HZ-1)/SIM_HZ;
        snprintf(text,sizeof text,"%s is full for %d:%02d.",resident_names[who],sec/60,sec%60);
    } else {
        snprintf(text,sizeof text,"%s: Let's get Dave his first Krabby Patty!",resident_names[who]);
    }
    editor_message(g,text);
    g->focus_hint = true;
}

static void give_gift(Game *g, int food, int who)
{
    if (!showing_gifts(g) || g->panel != NO_PANEL || g->mode != STORY || g->tool != BROWSE) return;
    int target = gift_recipient(&g->day,food);
    if (target < 0) return;
    if (target != who) {
        editor_message(g,TextFormat("That's for %s! Your gift is back in the tray.",resident_names[target]));
        return;
    }
    if (!gift_target(g,who,food)) {
        editor_message(g,"Try again when they're free. Your gift is still in the tray.");
        return;
    }
    Payout paid;
    if (!day_give(&g->day,who,food,g->gift_serial,&paid)) {
        editor_message(g,"Can't deliver this gift. Check your stock and wallet.");
        return;
    }
    encounter_greet(g,who);
    g->receiving[who] = (GiftReaction){food,GIFT_TICKS,carried_meal(g->pointer,meal_left(g,who))};
    g->dirty = true;
    g->cue = food == BOUQUET ? CUE_FLOWERS : CUE_SPRITZ;
    g->focus_left = 0;
    g->activity_open = false;
    pickup_reward(g,g->pointer,paid);
    editor_message(g,TextFormat("%s: Thank you!   +%d coins   +%d XP",resident_names[who],paid.coins,paid.xp));
}

void story_drop(Game *g, int who)
{
    int food = g->drag_food;
    g->drag_food = -1;
    if (gift_item(food)) {
        give_gift(g,food,who);
        return;
    }
    if (g->mode != STORY || g->tool != BROWSE || (unsigned)who >= RESIDENT_COUNT ||
        !wish_food(food) || !day_recipe(&g->day,food) || !meal_target(g,who)) return;
    if (g->receiving[who].left) {
        editor_message(g,TextFormat("%s is enjoying a gift. Your meal is back in the tray.",resident_names[who]));
        return;
    }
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
    bool requested = request_pending(&g->day,who);
    if (!day_deliver(&g->day,who,w.served,&paid)) {
        editor_message(g,g->day.kitchen.stock[food] ? "Can't collect the reward. Your meal is back in the tray." :
                                                     "That meal is out of stock.");
        return;
    }
    if ((!knew_croutons && day_recipe(&g->day,CROUTONS)) ||
        (!knew_salad && day_recipe(&g->day,SEA_SIR_SALAD))) {
        g->discovery = knew_croutons ? SEA_SIR_SALAD : CROUTONS;
        // An outfit's board makes way and comes back afterwards.
        if (g->discovery_ticks > 0 && g->new_outfit) g->outfits_seen &= ~(UINT32_C(1) << (g->new_outfit-1));
        if (g->discovery_ticks > 0 && g->special_wish > 0 && g->special_wish <= 32)
            g->wishes_seen &= ~(UINT32_C(1) << (g->special_wish-1));
        g->new_outfit = g->special_wish = 0;
        g->discovery_ticks = 5*SIM_HZ;
    }
    encounter_greet(g,who);
    g->cue = recipe_drink(food) ? CUE_DRINK : CUE_FEED;
    bool celebrate = who == PUFF || who == SPONGEBOB || who == SANDY || who == KRABS ||
                     who == LARRY || who == PLANKTON || who == PATRICK ||
                     who == NEPTUNE || who == PEARL || who == GENE || who == MAN_RAY;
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
        snprintf(text+used,sizeof text-used,"   +1 garden plot in Build!%s",
                 limit+1 == 8 || limit+1 == 12 ? "   +1 grill and oven slot" : "");
    } else if (is_officer(who) && !w.served && day_police_ready(&g->day)) {
        size_t used = strlen(text);
        snprintf(text+used,sizeof text-used,"   Claim your Police Station gift!");
    } else if (who == MAN_RAY && !w.served) {
        size_t used = strlen(text);
        snprintf(text+used,sizeof text-used,"   %s",g->day.work_done[who] ?
                 "Visiting hours complete!" : "Visit cronies at the Jail.");
    }
    if (requested) {
        size_t used = strlen(text);
        snprintf(text+used,sizeof text-used,"   %s",request_progress(&g->day) == 2 ?
                 "Both delivered! Claim in Q." : "Town request: 1/2");
    }
    editor_message(g,text);
}

bool can_store_decor(const Game *g, int lot)
{
    if (g->mode != STORY) return false;
    if (lot >= PRIZE_OFFER) return prize_index(&g->day,&g->town,lot-PRIZE_OFFER) >= 0;
    if (!day_can_store(&g->day,lot)) return false;
    // The pair can still be stepping out when the reward is collected.
    return lot != ROCKET_LOT || (g->walkers[SPONGEBOB].venue != ROCKET_LOT+1 &&
                                g->walkers[PATRICK].venue != ROCKET_LOT+1);
}

static bool outfit_job_at(const Game *g, int who, int lot)
{
    int job = day_outfit_job(&g->day,who);
    return job >= 0 && outfit_job_defs[job].place == lot;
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
        if (g->city && !city_owned(g->city,c)) {
            story_action(g,(Action){ACT_LAND,0});
            select_land(g,city_parcel(c));
        } else if (town_inside(c) && !day_owned(&g->day, c))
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
    if (light_type(kind) >= 0 || decor_lot(kind) >= 0 || kind == FORT_SQUIDWARD ||
        prize_slot(&g->day,&g->town,index) >= 0) {
        g->decor_index = index;
        g->poster_flipped = false;
        g->message_time = 0;
        g->panel = DECOR_PANEL;
        g->cue = CUE_OPEN;
        return;
    }
    switch (kind) {
    case GARDEN: case SEED_SHOP: case KRUSTY_KRAB: case BAKERY:
    case FLOWER_POT: case FLOWER_SHOP: case PERFUME_SHOP:
    case MARKET: case JUICE_BAR: case KELPSHAKE: case ICE_CREAM: station(g, index); break;
    case PINEAPPLE:
        if (day_slots(&g->day,HOME_KITCHEN)) station(g,index);
        else story_action(g, (Action){ACT_RENT, PINEAPPLE_LOT});
        break;
    case DAVE_HOME: story_action(g, (Action){ACT_RENT, DAVE_LOT}); break;
    case ROCK_HOME:
        if (g->day.stash && day_rent_left(&g->day,PATRICK))
            story_action(g,(Action){ACT_STASH_PANEL,PATRICK});
        else story_action(g,(Action){ACT_RENT,PATRICK_LOT});
        break;
    case MOAI:
        if (g->day.tuxedo.phase != WORK_IDLE && day_rent_left(&g->day,SQUIDWARD))
            story_action(g,(Action){ACT_TUXEDO_PANEL,SQUIDWARD});
        else if (outfit_job_at(g,SQUIDWARD,SQUIDWARD_LOT) && day_rent_left(&g->day,SQUIDWARD))
            story_action(g,(Action){ACT_OUTFIT_JOB,day_outfit_job(&g->day,SQUIDWARD)});
        else story_action(g, (Action){ACT_RENT, SQUIDWARD_LOT});
        break;
    case TREEDOME: story_action(g,(Action){ACT_RENT,SANDY_LOT}); break;
    case JUDY_HOME: story_action(g,(Action){ACT_RENT,JUDY_LOT}); break;
    case HARRY_HOME: story_action(g,(Action){ACT_RENT,HARRY_LOT}); break;
    case FRANK_HOME: story_action(g,(Action){ACT_RENT,FRANK_LOT}); break;
    case MARTHA_HOME: story_action(g,(Action){ACT_RENT,MARTHA_LOT}); break;
    case TOMMY_HOME: story_action(g,(Action){ACT_RENT,TOMMY_LOT}); break;
    case BILL_HOME: story_action(g,(Action){ACT_RENT,BILL_LOT}); break;
    case TOWER_HOME: story_action(g,(Action){ACT_RENT,SQUILLIAM_LOT}); break;
    case ANCHOR_HOME: story_action(g,(Action){ACT_RENT,ANCHOR_LOT}); break;
    case BOATING_SCHOOL:
        story_action(g,(Action){ACT_SCHOOL_PANEL,g->day.school.kind ? g->day.school.kind : DRIVING});
        break;
    case PUFF_HOME:
        if (day_rent_left(&g->day,PUFF) == 0) story_action(g,(Action){ACT_RENT,PUFF_LOT});
        else if (g->day.work[PUFF].phase != WORK_IDLE) story_action(g,(Action){ACT_WORK_PANEL,PUFF});
        else story_action(g,(Action){ACT_SCHOOL_PANEL,COMPLAINT});
        break;
    case MUSEUM: story_action(g,(Action){ACT_MUSEUM,JUDY}); break;
    case GYM:
        if (day_rent_left(&g->day,LARRY) == 0) story_action(g,(Action){ACT_RENT,GYM_LOT});
        else if (g->day.beach.kind && g->day.work[LARRY].phase == WORK_IDLE)
            story_action(g,(Action){ACT_BEACH_PANEL,0});
        else story_action(g,(Action){ACT_WORK_PANEL,LARRY});
        break;
    case FIELDS_SIGN: destination_open(g,MEADOW); break;
    case GOO_SIGN: destination_open(g,LAGOON); break;
    case TICKI_SIGN: destination_open(g,TICKI); break;
    case CINEMA: case JAIL:
        g->panel = kind == JAIL ? JAIL_PANEL : CINEMA_PANEL;
        g->message_time = g->find_left = 0;
        g->cue = CUE_OPEN;
        break;
    case CHUM_BUCKET: case CHUMINATOR: station(g,index); break;
    case WORKSHOP: story_action(g,(Action){ACT_WORKSHOP,0}); break;
    case POLICE_STATION: story_action(g,(Action){ACT_POLICE,0}); break;
    case NET_STORE: story_action(g,(Action){ACT_FISH_PANEL,SPONGEBOB}); break;
    case BOTTLE_SHOOTER: season_action(g,(Action){ACT_SEASON_LAUNCH,0}); break;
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
        if (trip.members & (1<<SPONGEBOB)) g->speech |= SPEECH_FINISH;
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
        if (!resident_available(g,who) || reacting(g,who) ||
            (pair && (!resident_available(g,friend) || reacting(g,friend))) ||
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

static void outing_action(Game *g, Action action)
{
    FirstDay *d = &g->day;
    int kind = action.value;
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
        !day_present(d,SPONGEBOB) || !day_present(d,PATRICK)) return;
    if (action.type == ACT_OUTING_PANEL) {
        if (g->panel != NO_PANEL && g->panel != CINEMA_PANEL &&
            !(g->panel == WORK_PANEL && g->movie_preview && g->worker == DAVE) &&
            !(g->panel == DECOR_PANEL && g->decor_index == day_lot_index(d,ROCKET_LOT))) return;
        story_deselect(g);
        g->outing_return = g->panel;
        g->panel = OUTING_PANEL;
        g->message_time = g->find_left = 0;
        g->cue = CUE_OPEN;
        return;
    }
    if (kind <= OUTING_NONE || kind >= OUTING_COUNT) return;
    if (action.type == ACT_OUTING_START) {
        if (g->panel != OUTING_PANEL || !resident_available(g,SPONGEBOB) ||
            !resident_available(g,PATRICK) || reacting(g,SPONGEBOB) ||
            enjoying_meal(g,PATRICK) || !day_outing_start(d,kind)) return;
        find_building(g,lot_kinds[outing_defs[kind].lot]);
        g->find_left = 0;
        editor_message(g,kind == MOVIE_NIGHT ? "SpongeBob and Patrick are off to the Reef Cinema!" :
                                               "SpongeBob and Patrick are heading to Sandy's rocket!");
    } else {
        Payout paid;
        if ((g->panel != OUTING_PANEL && g->panel != NO_PANEL) || !day_outing_claim(d,kind,&paid)) return;
        pickup_reward(g,g->pointer,paid);
        g->speech |= SPEECH_FINISH;
        g->cue = CUE_COLLECT;
        editor_message(g,TextFormat("%s!   +%d coins   +%d XP   +%d jelly",
                                    outing_defs[kind].name,paid.coins,paid.xp,paid.jelly));
    }
    story_deselect(g);
    g->panel = NO_PANEL;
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
        if (reacting(g,SPONGEBOB) || !resident_available(g,SPONGEBOB) ||
            !day_leash_start(&g->day,kind)) return;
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
        g->speech |= SPEECH_FINISH;
        g->cue = CUE_COLLECT;
        editor_message(g,TextFormat("Walk complete!   +%d coins   +%d XP",paid.coins,paid.xp));
    }
    story_deselect(g);
    g->find_left = 0;
    g->panel = NO_PANEL;
    g->dirty = true;
}

// The last published headline follows the saved claim count, including after reload.
const char *gene_review(int edition)
{
    static const char *const reviews[] = {
        "That shark thriller had real bite!",
        "The clam mystery? A pearl of a plot!",
        "A flounder comedy that fell flat.",
        "The anchor movie sank without a trace!",
        "An electric eel with a shocking past!"
    };
    return edition > 0 ? reviews[(edition-1) % (sizeof reviews/sizeof *reviews)] : "Every film needs a good pun.";
}

// The supplied lines for his Krabby Patties, in turn with the saved visit count.
const char *critic_verdict(int visit)
{
    static const char *const verdicts[] = {
        "Some days I just can't get enough of that Krabby grease.",
        "I've had one Krabby Patty too many!",
        "Whooo-eee! That WAS fast!",
        "Now can I have another Krabby Patty?"
    };
    return verdicts[visit > 0 ? (visit-1) % (sizeof verdicts/sizeof *verdicts) : 0];
}

// Close these panels when a job starts so the player can follow the walk.
static bool follow_worker(Panel panel)
{
    return panel == NO_PANEL || panel == CINEMA_PANEL || panel == JAIL_PANEL || panel == WARDROBE_PANEL;
}

static void work_action(Game *g, Action action)
{
    int who = action.type == ACT_SPAR_PANEL ? SANDY : action.value;
    FirstDay *d = &g->day;
    if (who == NEPTUNE || who == PEARL || contest_member(d,who) || allowance_member(d,who) ||
        (who == JUDY && d->museum_visit)) return;
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
        !day_work_unlocked(d,who)) return;
    if (action.type == ACT_MOVIE_PANEL && (who != DAVE || !day_built(d,CINEMA_LOT))) return;
    if (action.type == ACT_STASH_PANEL && (who != PATRICK || !day_built(d,ICE_CREAM_LOT))) return;
    if (action.type == ACT_CRITIC_PANEL && who != GENE) return;
    if (action.type == ACT_TUXEDO_PANEL && (who != SQUIDWARD || !day_tuxedo_offered(d))) return;
    if (action.type == ACT_WORK_PANEL || action.type == ACT_SPAR_PANEL || action.type == ACT_MOVIE_PANEL ||
        action.type == ACT_STASH_PANEL || action.type == ACT_CRITIC_PANEL ||
        action.type == ACT_TUXEDO_PANEL) {
        if (g->panel != NO_PANEL && g->panel != TASK_PANEL &&
            !(g->panel == CINEMA_PANEL && (action.type == ACT_MOVIE_PANEL || who == GENE)) &&
            !(g->panel == JAIL_PANEL && action.type == ACT_WORK_PANEL && who == MAN_RAY) &&
            !(g->panel == PASSPORT_PANEL && action.type == ACT_STASH_PANEL) &&
            !(g->panel == WARDROBE_PANEL && action.type == ACT_TUXEDO_PANEL) &&
            !(g->panel == WORKSHOP_PANEL && is_bot(who)) &&
            !(g->panel == POLICE_PANEL && is_officer(who)) &&
            !(action.type == ACT_SPAR_PANEL && g->panel == WORK_PANEL && g->worker == SPONGEBOB)) return;
        g->worker = who;
        g->work_return = g->panel == WORKSHOP_PANEL || g->panel == POLICE_PANEL ||
                         g->panel == PASSPORT_PANEL || g->panel == CINEMA_PANEL ||
                         g->panel == JAIL_PANEL || g->panel == WARDROBE_PANEL ? g->panel : NO_PANEL;
        g->movie_preview = who == DAVE && (action.type == ACT_MOVIE_PANEL || d->movie);
        g->stash_preview = action.type == ACT_STASH_PANEL;
        g->critic_preview = action.type == ACT_CRITIC_PANEL;
        g->tuxedo_preview = action.type == ACT_TUXEDO_PANEL;
        g->spar_preview = action.type == ACT_SPAR_PANEL;
        g->outfit_job = 0;
        g->panel = WORK_PANEL;
        g->message_time = 0;
        g->cue = CUE_OPEN;
        return;
    }
    bool bubble = (action.type == ACT_WORK_CLAIM || action.type == ACT_STASH_CLAIM ||
                   action.type == ACT_CRITIC_CLAIM || action.type == ACT_TUXEDO_CLAIM) && g->panel == NO_PANEL;
    if (!bubble && (g->panel != WORK_PANEL || g->worker != who || g->outfit_job)) return;
    if (action.type == ACT_STASH_START) {
        if (who != PATRICK || !g->stash_preview || !resident_available(g,who) ||
            enjoying_meal(g,who) || !day_stash_start(d)) return;
        find_building(g,ROCK_HOME);
        editor_message(g,"Patrick is heading home to search for his secret ice cream!");
    } else if (action.type == ACT_TUXEDO_START) {
        if (who != SQUIDWARD || !g->tuxedo_preview || !resident_available(g,who) ||
            reacting(g,who) || !day_tuxedo_start(d)) return;
        find_building(g,MOAI);
        g->cue = CUE_TAP;
        editor_message(g,"Squidward is heading home to look for his old tuxedo!");
    } else if (action.type == ACT_TUXEDO_CLAIM) {
        Payout paid;
        if (who != SQUIDWARD || (!bubble && !g->tuxedo_preview) || !day_tuxedo_claim(d,&paid)) return;
        pickup_reward(g,g->pointer,paid);
        g->cue = CUE_COLLECT;
        editor_message(g,TextFormat("Squidward found his tuxedo!   +%d coins   +%d XP",paid.coins,paid.xp));
    } else if (action.type == ACT_MOVIE_START) {
        if (who != DAVE || !g->movie_preview || !resident_available(g,DAVE) ||
            reacting(g,DAVE) || !day_movie_start(d)) return;
        find_building(g,CINEMA);
        g->cue = CUE_TAP;
        editor_message(g,"Dave is on his way to the Reef Cinema!");
    } else if (action.type == ACT_CRITIC_START) {
        if (!g->critic_preview || !resident_available(g,GENE) || reacting(g,GENE) || !day_critic_start(d)) return;
        g->cue = CUE_TAP;
        editor_message(g,"The critic is off to inspect the Krusty Krab!");
    } else if (action.type == ACT_CRITIC_CLAIM) {
        Payout paid;
        if ((!bubble && !g->critic_preview) || !critic_returned(g) || !day_critic_claim(d,&paid)) return;
        pickup_reward(g,g->pointer,paid);
        editor_message(g,TextFormat("\"%s\"   +%d coins   +%d XP",critic_verdict(d->critic.done),
                                    paid.coins,paid.xp));
        g->cue = CUE_COLLECT;
    } else if (action.type == ACT_SPAR_START) {
        if (who != SANDY || !g->spar_preview || !resident_available(g,SANDY) ||
            !resident_available(g,SPONGEBOB) || enjoying_meal(g,SANDY) || reacting(g,SPONGEBOB)) return;
        Vector2 p;
        if (!spar_position(g,&p)) {
            editor_message(g,"Give Sandy and SpongeBob a little more room to spar.");
            return;
        }
        if (!day_spar_start(d)) return;
        g->camera.center = project(p.x,p.y);
        g->camera.center.y -= 55;
        g->cue = CUE_TAP;
        editor_message(g,"Sandy and SpongeBob are meeting up for karate!");
    } else if (action.type == ACT_WORK_START) {
        if ((who == SANDY && g->spar_preview) || (who == DAVE && g->movie_preview) ||
            (who == PATRICK && g->stash_preview) || (who == GENE && g->critic_preview) ||
            (who == SQUIDWARD && g->tuxedo_preview)) return;
        if (!resident_available(g,who) || reacting(g,who) || !day_work_start(d,who)) return;
        if (is_bot(who)) g->bot_start[who-BOT_RED] = g->clock.ticks;
        if (d->work[who].phase == WORK_GOING) {
            int kind = who == KRABS || who == BILL ? KRUSTY_KRAB : lot_kinds[day_home_lot(who)];
            if (follow_worker(g->work_return)) find_building(g,kind);
            editor_message(g,is_officer(who) ? TextFormat("%s is heading to the Police Station!",resident_names[who]) :
                             who == KRABS ? "Mr. Krabs is heading to the Krusty Krab." :
                             who == BILL ? "Bill is heading to the Krusty Krab for lunch." :
                             who == LARRY ? "Larry is heading to the Gym!" :
                             who == PUFF ? "Mrs. Puff is going home for a chat with her lamp." :
                             who == GENE ? "The critic is off to the Reef to write his next review!" :
                             who == MAN_RAY ? "Man Ray is heading to the Jail to visit his cronies." :
                             who == PLANKTON ? "Plankton is heading to the Chum Bucket!" :
                             who == PATRICK ? "Patrick is heading home to lift his rock!" :
                             who == SPONGEBOB ? "SpongeBob is heading home to start the party!" :
                             who == FRANK ? "Frank is heading home to organize receipts." :
                             who == MARTHA ? "Martha is heading home to watch soap operas." :
                             who == TOMMY ? "Tommy is heading home to polish the monocle." :
                                            TextFormat("%s is heading to work.",resident_names[who]));
        } else {
            if (g->work_return == NO_PANEL) {
                Vector2 p = g->walkers[who].position;
                g->camera.center = project(p.x,p.y);
                g->camera.center.y -= 50;
            }
            g->cue = CUE_TAP;
            editor_message(g,who == SQUILLIAM ? "Squilliam is taking a stroll to groom his unibrow." :
                             TextFormat("%s: %s!",resident_names[who],work_name(who)));
        }
    } else {
        Payout paid;
        bool stash = who == PATRICK && d->stash;
        if (stash != (action.type == ACT_STASH_CLAIM) ||
            (!bubble && ((who == PATRICK && stash != g->stash_preview) ||
                         (who == GENE && g->critic_preview)))) return;
        if (stash && !city_batch_fits(g->city,d,SEA_SALT)) {
            editor_message(g,"Make room for Sea Salt Ice Cream in the Pantry first.");
            return;
        }
        bool pair = d->work[who].phase == WORK_SPAR_READY;
        bool first_shift = is_officer(who) && !day_police_ready(d);
        if (!city_work_claim(g->city,d,who,&paid)) return;
        if (who == SPONGEBOB || pair) g->speech |= SPEECH_FINISH;
        else if (who == MAN_RAY) g->speech |= SPEECH_RAY_FINISH;
        if (stash) {
            pickup_begin(g,SEA_SALT,paid.coins,paid.xp);
            tray_reveal(g,SEA_SALT);
        } else pickup_reward(g,g->pointer,paid);
        if (stash) editor_message(g,TextFormat("Patrick found Sea Salt Ice Cream!   +1 scoop   +%d coins   +%d XP",
                                               paid.coins,paid.xp));
        else if (who == GENE) editor_message(g,TextFormat("%s   +%d coins   +%d XP",
                                             gene_review(d->work_done[GENE]),paid.coins,paid.xp));
        else if (who == MAN_RAY && d->work_done[who] == 1)
            editor_message(g,TextFormat("%s   +%d coins   +%d XP",d->wishes[who].served ?
                           "Visiting hours complete!" : "Visit complete! Serve Man Ray a meal.",paid.coins,paid.xp));
        else if (paid.jelly) editor_message(g,TextFormat("Dance complete!   +%d jelly   +%d XP",paid.jelly,paid.xp));
        else if (paid.coins) editor_message(g,TextFormat("%s   +%d coins   +%d XP%s",
            pair ? "Karate partners!" : resident_names[who],paid.coins,paid.xp,
            first_shift && day_police_ready(d) ? "   Claim your Police Station gift!" : ""));
        else editor_message(g,TextFormat("%s   +%d XP",resident_names[who],paid.xp));
        g->cue = CUE_COLLECT;
    }
    story_deselect(g);
    g->find_left = 0;
    g->panel = g->panel == WORK_PANEL && !follow_worker(g->work_return) ? g->work_return : NO_PANEL;
    g->work_return = NO_PANEL;
    g->dirty = true;
    if (action.type != ACT_CRITIC_START) return;
    // The walk is part of the show. Stay with him until he goes inside.
    g->following = GENE+1;
    story_follow_camera(g);
}

// Jobs that come with an outfit share the job panel, but not the work slot behind it.
static void outfit_job_action(Game *g, Action action)
{
    FirstDay *d = &g->day;
    int job = action.value;
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 || (unsigned)job >= OUTFIT_JOB_COUNT) return;
    const OutfitJobDef *def = &outfit_job_defs[job];
    int who = outfit_defs[def->outfit].who;
    if (action.type == ACT_OUTFIT_JOB) {
        // One that has begun can still be opened after a change of clothes.
        if ((g->panel != NO_PANEL && g->panel != WARDROBE_PANEL) ||
            (!day_outfit_job_open(d,job) && day_outfit_job(d,who) != job)) return;
        g->worker = who;
        g->work_return = g->panel;
        g->movie_preview = g->stash_preview = g->critic_preview = g->tuxedo_preview = g->spar_preview = false;
        g->outfit_job = job+1;
        g->panel = WORK_PANEL;
        g->message_time = 0;
        g->cue = CUE_OPEN;
        return;
    }
    bool shown = g->panel == WORK_PANEL && g->outfit_job == job+1;
    if (action.type == ACT_OUTFIT_JOB_START) {
        if (!shown || !resident_available(g,who) || reacting(g,who) || !day_outfit_job_start(d,job)) return;
        if (def->place == JOB_WANDER) {
            Vector2 p = g->walkers[who].position;
            g->camera.center = project(p.x,p.y);
            g->camera.center.y -= 50;
        } else find_building(g,def->place == JOB_KRUSTY_KRAB ? KRUSTY_KRAB : lot_kinds[def->place]);
        g->cue = CUE_TAP;
        editor_message(g,TextFormat("%s: %s!",resident_names[who],def->name));
    } else {
        Payout paid;
        if ((!shown && g->panel != NO_PANEL) || !day_outfit_job_claim(d,job,&paid)) return;
        pickup_reward(g,g->pointer,paid);
        g->cue = CUE_COLLECT;
        editor_message(g,TextFormat("%s   +%d coins   +%d XP",resident_names[who],paid.coins,paid.xp));
    }
    story_deselect(g);
    g->find_left = 0;
    g->panel = g->work_return = NO_PANEL;
    g->dirty = true;
}

// Changing is free and works everywhere, also for someone who's at work or out of town.
static void wardrobe_action(Game *g, Action action)
{
    FirstDay *d = &g->day;
    int list[OUTFIT_COUNT], who = action.value;
    bool open = g->panel == WARDROBE_PANEL;
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 || (!open && g->panel != NO_PANEL)) return;
    if (action.type == ACT_OUTFITS) {
        if (!outfits_shown(d,who,list) || (open && who == g->wardrobe)) return;
        if (g->new_outfit && outfit_defs[g->new_outfit-1].who == who) g->discovery_ticks = 0;
        story_deselect(g);
        g->wardrobe = who;
        g->panel = WARDROBE_PANEL;
        g->message_time = g->find_left = 0;
        g->cue = open ? CUE_TAP : CUE_OPEN;
    } else if (open && outfit_worn(d,g->wardrobe) != action.value &&
               outfit_wear(d,g->wardrobe,action.value)) {
        g->cue = CUE_TAP;
        g->dirty = true;
    }
}

// Each new outfit gets the discovery board once, whatever granted it. It waits behind
// recipes, other outfits and an open menu that it would cover, and for a resident who
// hasn't moved in yet.
// A special wish brings its line along when the cloud can be seen.
void story_outfits(Game *g)
{
    const FirstDay *d = &g->day;
    g->dirty |= outfits_step(&g->day);
    // The announcement and OUTF both use the outfit owners' 32-bit mask.
    for (int i = 0; i < RESIDENT_COUNT && i < 32; ++i) {
        if (d->usual_wish[i]) continue;
        g->wishes_seen &= ~(UINT32_C(1) << i);
        if (g->special_wish == i+1) g->special_wish = g->discovery_ticks = 0;
    }
    if (g->discovery_ticks > 0 || g->activity_open) return;
    g->special_wish = 0;
    for (int i = 0; i < OUTFIT_COUNT; ++i) {
        uint32_t bit = UINT32_C(1) << i;
        if (!(g->day.outfits & ~g->outfits_seen & bit) || !day_present(&g->day,outfit_defs[i].who)) continue;
        g->outfits_seen |= bit;
        g->new_outfit = i+1;
        g->discovery_ticks = 5*SIM_HZ;
        if (g->cue == CUE_NONE) g->cue = CUE_COLLECT;
        return;
    }
    for (int i = 0; i < RESIDENT_COUNT && i < 32; ++i) {
        uint32_t bit = UINT32_C(1) << i;
        if (!d->usual_wish[i] || (g->wishes_seen & bit) || !day_hungry(d,i) || !resident_available(g,i)) continue;
        g->wishes_seen |= bit;
        g->special_wish = i+1;
        g->new_outfit = 0;
        g->discovery_ticks = 8*SIM_HZ; // A whole sentence to read.
        return;
    }
}

int pantry_items(const FirstDay *day, int items[PANTRY_ITEMS])
{
    int count = 0;
    for (int i = 0; i < FOOD_COUNT; ++i)
        if (day_recipe(day,i)) items[count++] = i;
    if (day_built(day,NET_LOT)) items[count++] = PANTRY_JAR;
    if (day_built(day,CHUM_LOT)) items[count++] = PANTRY_PARTS;
    if (day->finds.driftwood) items[count++] = PANTRY_WOOD;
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
            g->passport_book = false;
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

// Recipes.csv Start Sound → Sound.csv. Patty and Krabby Patty use GrillSizzle.
// Fried, garden, baked, flower, perfume and stinky starts all resolve to
// Bwoop. Keep the action effects for unstaged voice sets and desktop recipes.
static AudioCue start_sound(int food)
{
    switch (recipes[food].station) {
    case GRILL: return food == KETCHUP || food == KELP_FRIES ? CUE_GRILL_PREP : CUE_GRILL;
    case FARM: case POTS: return CUE_PLANT;
    case CHUM_GRILL: return food == CHUM_PATTY ? CUE_PREP : CUE_BAKE;
    case OVEN: case HOME_KITCHEN: case FRUIT: case JUICER: case CHUM_MILL:
    case FREEZER: case FLORIST: case PERFUMERY: return CUE_PREP;
    default: return CUE_BAKE;
    }
}

// Resources.csv Collected Sound is separate from the recipe's Ready Sound.
// GardenCropCollected includes ketchup, juice, ice cream and finished gifts.
static AudioCue collect_sound(int food)
{
    switch (recipes[food].station) {
    case FARM: case POTS: return CUE_HARVEST;
    case FRUIT: case JUICER: case FREEZER: case FLORIST: case PERFUMERY: return CUE_INGREDIENT;
    default: return food == KETCHUP ? CUE_INGREDIENT : CUE_COLLECT;
    }
}

// Prioritize the selected plot or pot when supplies are limited. A quote
// runs these same starts against a copy, including all recipe checks.
static int start_original_jobs(const Game *g, FirstDay *d, int food, bool all, int limit, int *vacant)
{
    // Both grids use purchase order across all pages for a batch. Only a
    // single planting uses the visible page's Next.
    bool grid = (g->station == FARM || g->station == POTS) && !single_plot(g);
    int first = all && grid ? -1 : available_slot(g);
    *vacant = first >= 0;
    int started = *vacant && day_start(d,first,food);
    int count = all ? day_slots(d,g->station) : 0;
    for (int i = 0; i < count && started < limit; ++i) {
        int slot = job_slot(g->station,i);
        if (slot == first || d->kitchen.jobs[slot].food >= 0) continue;
        ++(*vacant);
        if (day_start(d,slot,food)) ++started;
    }
    return started;
}

// A confirmation belongs to the exact quantity and total shown on its button.
static void renew_planting_quote(Game *g)
{
    g->planting.serial = g->planting.serial == INT_MAX ? 1 : g->planting.serial+1;
}

static bool planting_selection(const Game *g)
{
    int index = g->production_index;
    if (g->mode != STORY || g->tool != BROWSE || g->branch_selected || g->drag_food >= 0 ||
        (g->city && city_story(g->city) != &g->day) ||
        index < 0 || index >= g->town.count) return false;
    if (g->station == POTS) return pot_selection(g);
    int kind = g->town.objects[index].kind;
    return g->station == FARM && (kind == SEED_SHOP ? g->slot == -1 :
           kind == GARDEN && g->slot >= 0 && g->slot == planting_slot(g,index));
}

static CityId planting_shop(const Game *g)
{
    return g->station == POTS && g->slot == -1 ? g->house_selected : 0;
}

// Estimate the space left for a new planting after collecting every
// matching crop, including ripe batches and plots on other pages.
// This is a warning only: the player can use or sell stock before harvest.
int planting_room(const Game *g, int food)
{
    if ((unsigned)food >= FOOD_COUNT) return 0;
    Station station = recipes[food].station;
    if (station != FARM && station != POTS) return 0;
    const Kitchen *k = &g->day.kitchen;
    int room = city_stock_limit(g->city,&g->day,food)-k->stock[food];
    int yield = recipes[food].yield, slots = day_slots(&g->day,station);
    for (int i = 0; i < slots && room > 0; ++i)
        if (k->jobs[job_slot(station,i)].food == food) room -= yield;
    return room > 0 ? room-room%yield : 0;
}

bool planting_current(const Game *g)
{
    int food = g->planting.food;
    return (unsigned)food < FOOD_COUNT && recipes[food].station == g->station &&
           g->production_index == g->planting.index && g->slot == g->planting.slot &&
           g->planting.shop == planting_shop(g) &&
           review_planting(g) && planting_selection(g) && day_recipe(&g->day,food) &&
           g->planting.count > 0 && g->planting.count <= g->planting.maximum &&
           g->day.kitchen.coins == g->planting.balance &&
           g->planting.slots == day_slots(&g->day,g->station) &&
           plot_mask_equal(g->planting.empty,planting_mask(&g->day,g->station));
}

static int plant_batch(Game *g, int food, int *vacant)
{
    if (!planting_selection(g)) return 0;
    FirstDay next = g->day;
    int limit = g->panel == PLANT_PANEL ? g->planting.count : JOB_COUNT;
    int count = start_original_jobs(g,&next,food,true,limit,vacant);
    if (g->panel == PRODUCTION_PANEL) {
        if (!count) return 0;
        renew_planting_quote(g);
        g->planting.food = food;
        g->planting.index = g->production_index;
        g->planting.slot = g->slot;
        g->planting.slots = day_slots(&g->day,g->station);
        g->planting.shop = planting_shop(g);
        g->planting.maximum = g->planting.count = count;
        g->planting.balance = g->day.kitchen.coins;
        g->planting.empty = planting_mask(&g->day,g->station);
        g->panel = PLANT_PANEL;
        g->cue = CUE_OPEN;
        g->message_time = 0;
        return 0;
    }

    // Keep progress made while the offer was open. Never buy a smaller
    // batch or redirect a planting to newly vacant slots on confirmation.
    g->panel = PRODUCTION_PANEL;
    if (!count || count != g->planting.count || !planting_current(g)) {
        editor_message(g,"The planting order changed. Shift-click again to review.");
        return 0;
    }
    g->day = next;
    return count;
}

// Match the address range from shop_action before using the local value.
// The full-pantry review also retains the original button's address, even
// when opened by a map pickup without an active production panel.
static bool production_value(const Game *g, Action action, int *value)
{
    if (action.value < 0 || g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
        (g->city && city_story(g->city) != &g->day)) return false;
    CityId address = g->branch_selected;
    if (g->panel == FULL_PANEL) {
        if (action.value != g->full_slot) return false;
    } else if (g->panel == NO_PANEL) {
        address = 0; // Branch map bubbles use ACT_BRANCH_PICKUP instead.
    } else if (g->panel == PRODUCTION_PANEL || g->panel == UPGRADE_PANEL) {
        if ((unsigned)g->station >= STATION_COUNT) return false;
        if (address) {
            if (!production_branch(g)) return false;
        } else if (g->station == POTS || g->station == FARM) {
            if (!planting_selection(g)) return false;
            if (action.type == ACT_FLOWER_STATION && !single_plot(g)) address = g->house_selected;
        } else if (chain_kind(g->station) >= 0) {
            int i = g->production_index;
            if (i < 0 || i >= g->town.count || g->town.objects[i].kind != chain_kind(g->station) ||
                !chain_open(&g->day,g->station)) return false;
        }
    } else return false;
    const CityBranch *b = city_location(g->city,address);
    if (address && (!b || b->construction || b->opening)) return false;
    int target = b ? branch_target(b->station,b->number) : 0;
    if (action.value / JOB_COUNT != target) return false;
    *value = action.value % JOB_COUNT;
    return true;
}

static bool gift_shop_selected(const Game *g)
{
    Station s = g->station;
    if ((s != FLORIST && s != PERFUMERY) || (g->city && city_story(g->city) != &g->day) ||
        !chain_open(&g->day,s)) return false;
    if (g->branch_selected) return production_branch(g) != NULL;
    int index = g->production_index;
    return index >= 0 && index < g->town.count &&
           index == day_lot_index(&g->day,s == FLORIST ? FLOWER_LOT : PERFUME_LOT) &&
           g->town.objects[index].kind == chain_kind(s);
}

static void flower_station(Game *g, int target)
{
    const FirstDay *d = &g->day;
    if (g->mode != STORY || g->panel != PRODUCTION_PANEL || g->tool != BROWSE || g->drag_food >= 0) return;
    if (target == POTS) {
        if (!gift_shop_selected(g) || !day_slots(d,POTS)) return;
        // The pot grid belongs to Story. Keep the selected map address for
        // the return button only; jobs and boosts must use the shared pots.
        g->house_selected = g->branch_selected;
        g->house_highlight = 0;
        g->branch_selected = 0;
        g->production_index = day_lot_index(d,g->station == FLORIST ? FLOWER_LOT : PERFUME_LOT);
        g->station = POTS;
    } else {
        if (!pot_selection(g)) return;
        int kind = g->town.objects[g->production_index].kind;
        Station shop = kind == PERFUME_SHOP ? PERFUMERY : FLORIST;
        CityId address = kind == FLOWER_POT ? 0 : g->house_selected;
        if (target != (int)shop || !chain_open(d,shop)) return;
        g->station = shop;
        g->branch_selected = address;
        g->production_index = address ? -1 : day_lot_index(d,shop == FLORIST ? FLOWER_LOT : PERFUME_LOT);
    }
    g->slot = -1;
    g->garden_page = target == POTS ? initial_garden_page(g) : 0;
    g->message_time = 0;
    g->cue = CUE_TAP;
}

static void add_gift_slot(Game *g, int quote)
{
    if (g->mode != STORY || g->panel != PRODUCTION_PANEL || g->tool != BROWSE ||
        g->drag_food >= 0 || !gift_shop_selected(g)) return;
    const CityBranch *b = city_location(g->city,g->branch_selected);
    int slots = b ? b->slots : day_slots(&g->day,g->station);
    // The next job slot identifies the recipe station and the local count.
    if (slots < 1 || slots >= GIFT_SLOTS) return;
    if (quote != job_slot(g->station,slots)) return;
    if (!(b ? branch_add_gift_slot(g->city,b->id,g->station,slots) :
              day_add_gift_slot(&g->day,g->station))) return;
    g->dirty = true;
    g->cue = CUE_COLLECT;
    const char *name = chain_name(g->station);
    if (city_second(g->city,g->station)) name = TextFormat("%s %d",name,b ? b->number : 1);
    editor_message(g,TextFormat("%s: Slot %d ready!   %d jelly left",name,slots+1,g->day.jelly));
}

static void start_jobs(Game *g, int food, bool all)
{
    FirstDay *d = &g->day;
    if (g->tool != BROWSE || (unsigned)food >= FOOD_COUNT || recipes[food].station != g->station) return;
    bool review = all && review_planting(g);
    if (g->panel != PRODUCTION_PANEL && !(review && g->panel == PLANT_PANEL)) return;
    int vacant = 0, started = 0;
    if (review) {
        started = plant_batch(g,food,&vacant);
    } else if (g->branch_selected) {
        const CityBranch *b = production_branch(g);
        if (!b) return;
        for (int i = 0; i < b->slots; ++i) {
            if (b->jobs[i].food >= 0) continue;
            ++vacant;
            if (branch_start(g->city,b->id,i,food)) ++started;
            if (!all) break;
        }
    } else {
        if (g->station == POTS && !pot_selection(g)) return;
        started = start_original_jobs(g,d,food,all,JOB_COUNT,&vacant);
    }
    if (!started) return;
    g->cue = start_sound(food);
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

// The selected location maps Story slot values to its own job array.
static int local_slot(const CityBranch *b, int slot)
{
    int ordinal;
    return job_address(slot,&ordinal) == b->station && ordinal < b->slots ? ordinal : -1;
}

// A Shift pickup can span the whole station only if the clicked card
// still belongs to the current grid. Saved job IDs interleave plots and pots.
static bool planting_pickup(const Game *g, Station station, int ordinal)
{
    int first = 0, end = day_slots(&g->day,station);
    if (g->panel == PRODUCTION_PANEL && !single_plot(g)) {
        GardenPage page = planting_page(station,end,g->garden_page);
        first = page.first;
        end = page.end;
    }
    return ordinal >= first && ordinal < end;
}

static void collect_jobs(Game *g, int target, bool all, CityId address)
{
    FirstDay *d = &g->day;
    Kitchen *k = &d->kitchen;
    int ordinal;
    Station station = job_address(target,&ordinal);
    if (station == STATION_COUNT || g->tool != BROWSE || g->drag_food >= 0) return;
    if ((station == FARM || station == POTS) && !planting_pickup(g,station,ordinal)) return;
    const CityBranch *b = city_location(g->city,address);
    if (address && (!b || b->construction || b->opening || b->station != station || !branch_slots_valid(b))) return;
    if (b && ordinal >= b->slots) return;
    int first = b ? ordinal : target;
    const Job *jobs = b ? b->jobs : k->jobs;
    int food = jobs[first].food;
    if (food < 0 || jobs[first].ticks) return;
    if (g->panel == FULL_PANEL) {
        if (all || target != g->full_slot % JOB_COUNT || food != g->full_food || !city_batch_fits(g->city,d,food)) return;
        g->panel = g->full_return;
        if (g->panel == NO_PANEL) g->branch_selected = 0;
    }
    if (g->panel == PRODUCTION_PANEL) {
        if (station != g->station || (single_plot(g) && target != g->slot)) return;
    } else if (g->panel != NO_PANEL) return;

    int xp = k->xp, earned = 0, collected = 0, waiting = 0;
    bool mixed = false, knew_patty = d->jelly_toast_made, invited = day_neptune_ready(d);
    int count = all ? (b ? b->slots : day_slots(d,station)) : 1;
    for (int i = 0; i < count; ++i) {
        int slot = all ? (b ? i : job_slot(station,i)) : first;
        Job job = jobs[slot];
        if (job.food < 0 || job.ticks) continue;
        // Check each yield against the updated pantry. Other ready recipes
        // at the same building can still fit even if the clicked one cannot.
        if (!city_batch_fits(g->city,d,job.food)) {
            ++waiting;
            continue;
        }
        int coins = k->coins, before = k->xp;
        if (!(b ? branch_collect(g->city,b->id,slot) : city_original_collect(g->city,d,slot))) continue;
        int bonus = k->coins - coins - level_rewards(before,k->xp).coins;
        pickup_begin(g,job.food,bonus,k->xp-before);
        earned += bonus;
        // One cue per click. Prefer the selected result if it fit.
        if (collected) mixed |= job.food != food;
        if (!collected || slot == first) food = job.food;
        ++collected;
    }
    if (!collected) {
        if (!city_batch_fits(g->city,d,food)) {
            g->branch_selected = address;
            g->full_slot = target + (b ? branch_target(station,b->number)*JOB_COUNT : 0);
            g->full_food = food;
            g->full_return = g->panel;
            g->panel = FULL_PANEL;
            g->message_time = 0;
            g->cue = CUE_OPEN;
        }
        return;
    }
    g->cue = collect_sound(food);
    if (gift_item(food)) {
        g->gift_tray = true;
        g->gift_focus = food;
    }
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
    if (!invited && day_neptune_ready(d))
        snprintf(text+strlen(text),sizeof text-strlen(text),"   Welcome King Neptune at the Fry Cook Museum!");
    editor_message(g,text);
}

static void school_action(Game *g, Action action)
{
    FirstDay *d = &g->day;
    int value = action.value;
    if (g->tool != BROWSE || !day_built(d,SCHOOL_LOT) || g->drag_food >= 0) return;
    bool map = g->panel == NO_PANEL;
    if (action.type == ACT_SCHOOL_PANEL) {
        if ((!map && g->panel != TASK_PANEL && g->panel != MUSEUM_PANEL) || !school_duration(value)) return;
        g->event_return = g->panel == MUSEUM_PANEL ? MUSEUM_PANEL : NO_PANEL;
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
            if (count >= 3 || !school_guest(d,value) || !resident_available(g,value) || reacting(g,value)) return;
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
                if ((group & (1<<i)) && (!resident_available(g,i) || reacting(g,i))) return;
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

// Inviting a resident to an existing building leaves visitors' routes intact.
static void welcome_at_door(Game *g, int who)
{
    home_spots(g);
    walk_home_arrival(g,who);
    g->panel = NO_PANEL;
    g->focus_who = who;
    g->focus_left = 4;
    g->activity_open = false;
    g->find_left = 0;
    g->camera.center = project(g->walkers[who].cell.x,g->walkers[who].cell.y);
    g->camera.center.y -= 86;
    g->gift_tray = false;
    tray_reveal(g,g->day.wishes[who].food);
    g->cue = CUE_READY;
    g->dirty = true;
}

static void museum_action(Game *g, Action action)
{
    FirstDay *d = &g->day;
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 || !day_built(d,MUSEUM_LOT)) return;
    bool map = g->panel == NO_PANEL, museum = g->panel == MUSEUM_PANEL;
    Payout paid;
    switch (action.type) {
    case ACT_MUSEUM:
        if (!map && g->panel != COOKOFF_PANEL && g->panel != LEVEL_PANEL && g->panel != PASSPORT_PANEL) return;
        if (g->panel != COOKOFF_PANEL || g->event_return != MUSEUM_PANEL)
            g->museum_return = g->panel == LEVEL_PANEL || g->panel == PASSPORT_PANEL ? g->panel : NO_PANEL;
        g->panel = MUSEUM_PANEL;
        g->message_time = 0;
        g->cue = CUE_OPEN;
        return;
    case ACT_WELCOME_NEPTUNE:
        if (!museum || !day_welcome_neptune(d)) return;
        welcome_at_door(g,NEPTUNE);
        editor_message(g,"King Neptune moved in!   +10 XP   Drag a Krabby Patty to his wish.");
        break;
    case ACT_VISIT_MUSEUM:
        if (!museum || !resident_available(g,JUDY) || reacting(g,JUDY) || !day_museum_start(d)) return;
        find_building(g,MUSEUM);
        editor_message(g,"Judy is on her way to the Fry Cook Museum!");
        break;
    case ACT_MUSEUM_CLAIM:
        if ((!map && !museum) || !judy_returned(g) || !day_work_claim(d,JUDY,&paid)) return;
        pickup_reward(g,g->pointer,paid);
        editor_message(g,TextFormat("Judy's museum visit   +%d coins   +%d XP",paid.coins,paid.xp));
        g->cue = CUE_COLLECT;
        break;
    case ACT_COOKOFF:
        if (!day_present(d,NEPTUNE) || (!map && !museum &&
            !(g->panel == PRODUCTION_PANEL && g->station == GRILL && !g->branch_selected))) return;
        g->event_return = g->panel;
        g->panel = COOKOFF_PANEL;
        g->cue = CUE_OPEN;
        g->message_time = 0;
        return;
    case ACT_COOKOFF_START:
        if (g->panel != COOKOFF_PANEL || !resident_available(g,SPONGEBOB) ||
            !resident_available(g,NEPTUNE) || reacting(g,SPONGEBOB) || reacting(g,NEPTUNE) ||
            !day_contest_start(d)) return;
        find_building(g,KRUSTY_KRAB);
        editor_message(g,"Both chefs are heading to the Krusty Krab. Click their timer to watch!");
        break;
    case ACT_COOKOFF_CLAIM:
        if ((!map && g->panel != COOKOFF_PANEL) || d->work[NEPTUNE].phase != WORK_READY) return;
        if (!city_contest_room(g->city,d)) {
            editor_message(g,"Make room for 3 Krabby Patties in the Pantry first.");
            return;
        }
        if (!city_contest_claim(g->city,d,&paid)) return;
        pickup_begin(g,BURGER,0,paid.xp);
        tray_reveal(g,BURGER);
        editor_message(g,TextFormat("Grill contest!   +%d Krabby Patties   +%d XP",CONTEST_PATTIES,paid.xp));
        g->cue = CUE_COLLECT;
        break;
    default: return;
    }
    g->dirty = true;
}

bool allowance_available(const Game *g, int who)
{
    return (who == KRABS || who == PEARL) && !g->day.pearl_line &&
           day_job(&g->day,who).phase == WORK_IDLE && resident_available(g,who) &&
           !g->day.visits[who] && !day_working(&g->day,who) && !reacting(g,who) &&
           !encounter_holds(g,who) && (who != KRABS || !g->coin.left);
}

static void allowance_action(Game *g, Action action)
{
    FirstDay *d = &g->day;
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
        !day_present(d,PEARL) || d->pearl_line) return;
    bool panel = g->panel == ALLOWANCE_PANEL;
    if (action.type == ACT_ALLOWANCE) {
        if (g->panel != NO_PANEL &&
            !(g->panel == PRODUCTION_PANEL && g->station == GRILL && !g->branch_selected)) return;
        g->event_return = g->panel;
        g->panel = ALLOWANCE_PANEL;
        g->allowance_line = d->work[PEARL].phase == WORK_READY ? ALLOWANCE_LINES-1 : 0;
        g->allowance_start = g->clock.ticks;
        g->message_time = 0;
        g->cue = CUE_OPEN;
    } else if (action.type == ACT_ALLOWANCE_LINE && panel) {
        g->allowance_line = (g->allowance_line+1)%ALLOWANCE_LINES;
        g->allowance_start = g->clock.ticks;
        g->cue = allowance_reaction(g->allowance_line);
    } else if (action.type == ACT_ALLOWANCE_START && panel) {
        if (!allowance_available(g,PEARL) || !allowance_available(g,KRABS) ||
            !day_allowance_start(d)) return;
        find_building(g,KRUSTY_KRAB);
        editor_message(g,"Meeting at the Krusty Krab. Click Pearl's timer to follow the conversation.");
        g->dirty = true;
    } else if (action.type == ACT_ALLOWANCE_CLAIM && (panel || g->panel == NO_PANEL)) {
        Payout paid;
        if (!day_allowance_claim(d,&paid)) return;
        if (g->allowance_line != ALLOWANCE_LINES-1) g->allowance_start = g->clock.ticks;
        g->allowance_line = ALLOWANCE_LINES-1;
        pickup_reward(g,g->pointer,paid);
        editor_message(g,TextFormat("Allowance agreed!   +%d coins   +%d XP",paid.coins,paid.xp));
        g->cue = CUE_COLLECT;
        g->dirty = true;
    }
}

void story_action(Game *g, Action action)
{
    if (g->panel == SOUND_PANEL || g->panel == TALK_PANEL) return;
    if (action.type == ACT_COUNTER || (action.type != ACT_SPEED &&
        (g->panel == COUNTER_PANEL || g->panel == COUNTER_EDIT_PANEL))) {
        counter_action(g,action);
        return;
    }
    if (g->panel == PLANT_PANEL) {
        if (action.type == ACT_PLANT_DELTA && planting_current(g) &&
            (action.value == -1 || action.value == 1)) {
            int count = g->planting.count + action.value;
            if (count > 0 && count <= g->planting.maximum) {
                g->planting.count = count;
                renew_planting_quote(g);
                g->cue = CUE_TAP;
            }
        }
        if (action.type == ACT_PLANT_CONFIRM && action.value == g->planting.serial && action.value > 0)
            start_jobs(g,g->planting.food,true);
        return;
    }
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
    case ACT_START_JOB: case ACT_START_ALL: case ACT_COLLECT: case ACT_COLLECT_ALL:
    case ACT_DISCARD_BATCH: case ACT_UPGRADE_PANEL: case ACT_UPGRADE: case ACT_BOOST_5: case ACT_BOOST_10:
    case ACT_ADD_FREEZER: case ACT_GIFT_SLOT: case ACT_FLOWER_STATION: case ACT_GIFT_TRAY: case ACT_MARKET_BUY:
        if (!production_value(g,action,&value)) return;
        break;
    default: break;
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
    case ACT_WELCOME_GENE:
        if (g->mode != STORY || g->panel != CINEMA_PANEL || g->tool != BROWSE ||
            g->drag_food >= 0 || !day_welcome_gene(d)) return;
        welcome_at_door(g,GENE);
        editor_message(g,"The critic moved in!   +10 XP   Drag Toast to his wish.");
        break;
    case ACT_ALLOWANCE: case ACT_ALLOWANCE_LINE: case ACT_ALLOWANCE_START: case ACT_ALLOWANCE_CLAIM:
        allowance_action(g,action);
        break;
    case ACT_MUSEUM: case ACT_WELCOME_NEPTUNE: case ACT_VISIT_MUSEUM: case ACT_MUSEUM_CLAIM:
    case ACT_COOKOFF: case ACT_COOKOFF_START: case ACT_COOKOFF_CLAIM:
        museum_action(g,action);
        break;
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
    case ACT_DISCARD_BATCH: {
        if (g->panel != FULL_PANEL) return;
        if (g->branch_selected) {
            const CityBranch *b = city_location(g->city,g->branch_selected);
            if (!b || !branch_discard(g->city,b->id,local_slot(b,value),g->full_food)) return;
        } else if (!city_original_discard(g->city,d,value,g->full_food)) return;
        g->panel = g->full_return;
        if (g->panel == NO_PANEL) g->branch_selected = 0;
        g->dirty = true;
        g->cue = CUE_STASH;
        editor_message(g,TextFormat("Discarded one batch of %s. Slot available.",recipes[g->full_food].name));
        break;
    }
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
    case ACT_FLOWER_STATION:
        flower_station(g,value);
        break;
    case ACT_GIFT_SLOT:
        add_gift_slot(g,value);
        break;
    case ACT_ADD_FREEZER: {
        if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
            g->panel != PRODUCTION_PANEL || g->station != FREEZER) return;
        const CityBranch *b = production_branch(g);
        if (b) {
            if (!branch_add_freezer(g->city,b->id,value)) return;
        } else {
            int index = g->production_index;
            if (index < 0 || index >= g->town.count || index != day_lot_index(d,ICE_CREAM_LOT) ||
                g->town.objects[index].kind != ICE_CREAM || (g->city && city_story(g->city) != d) ||
                value != day_slots(d,FREEZER) || !day_add_freezer(d)) return;
        }
        g->dirty = true;
        g->cue = CUE_COLLECT;
        int counter = counter_index(FREEZER,b ? b->number : 1);
        editor_message(g,TextFormat("%s: Freezer %d is ready!   %d jelly left",
                                    counter_title(g->city,counter),value+1,d->jelly));
        break;
    }
    case ACT_UPGRADE_PANEL:
        if (g->panel != PRODUCTION_PANEL || value != (int)g->station || (unsigned)value >= STATION_COUNT ||
            !day_built(d,PINEAPPLE_LOT) || !day_slots(d,g->station)) return;
        g->message_time = 0;
        g->panel = UPGRADE_PANEL;
        g->cue = CUE_OPEN;
        break;
    case ACT_BOOST_5: case ACT_BOOST_10: {
        int minutes = action.type == ACT_BOOST_5 ? 5 : 10;
        if (g->panel != UPGRADE_PANEL || value != (int)g->station) return;
        if (!(g->branch_selected ? branch_boost(g->city,g->branch_selected,minutes) :
                                  day_boost(d,g->station,minutes))) return;
        g->panel = PRODUCTION_PANEL;
        g->dirty = true;
        g->cue = CUE_COLLECT;
        editor_message(g,TextFormat("2x production for %d minutes!   %d jelly left",minutes,d->jelly));
        break;
    }
    case ACT_UPGRADE: {
        if (g->panel != UPGRADE_PANEL) return;
        int tier = city_second(g->city,g->station) ? d->upgrades[g->station] : 0;
        if (value != (int)g->station+tier*STATION_COUNT || !city_upgrade(g->city,d,g->station)) return;
        g->panel = PRODUCTION_PANEL;
        g->dirty = true;
        g->cue = CUE_COLLECT;
        editor_message(g,TextFormat("Upgraded!   %d%% less production time.",d->upgrades[g->station]*10));
        break;
    }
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
        if (value == SPONGEBOB) g->speech |= SPEECH_FINISH;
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
    case ACT_FINDS:
        if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
            (g->panel != NO_PANEL && g->panel != PANTRY_PANEL && g->panel != SEASON_PANEL)) return;
        if (!d->wishes[DAVE].served) {
            editor_message(g,"Serve Dave his first meal to unlock town finds.");
            return;
        }
        story_deselect(g);
        g->finds_return = g->panel;
        g->pending_finds = 0;
        g->panel = FINDS_PANEL;
        g->cue = CUE_OPEN;
        g->message_time = g->find_left = 0;
        break;
    case ACT_LOCATE_FIND: case ACT_CLAIM_FIND: {
        if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
            (g->panel != FINDS_PANEL && g->panel != NO_PANEL) ||
            (unsigned)value >= FIND_COUNT || !d->finds.item[value].tile) return;
        Cell c = find_cell(&d->finds.item[value]);
        bool wood = value == FIND_WOOD;
        if (action.type == ACT_LOCATE_FIND) {
            g->camera.center = project(c.x,c.y);
            g->camera.center.y -= 16;
            if (g->camera.zoom < ZOOM_HOME+1) g->camera.zoom = ZOOM_HOME+1;
            editor_message(g,wood ? "Click the driftwood to pick it up for free!" :
                                   "Click the chest to collect your treasure!");
            g->cue = CUE_TAP;
        } else {
            GroundFind paid;
            if (!day_find_claim(d,value,&paid)) {
                editor_message(g,wood ? "No room for more driftwood." : "Balance full. The chest is safe.");
                return;
            }
            g->pending_finds &= ~(1u<<value);
            if (wood) pickup_begin(g,PANTRY_WOOD,0,0);
            else pickup_reward(g,g->pointer,(Payout){0,paid.xp,paid.amount});
            if (wood) editor_message(g,TextFormat("+%d driftwood   /   %d in Pantry (I)",paid.amount,d->finds.driftwood));
            else if (paid.amount) editor_message(g,TextFormat("Treasure!   +%d XP   +%d jelly",paid.xp,paid.amount));
            else editor_message(g,TextFormat("Treasure!   +%d XP",paid.xp));
            g->cue = CUE_COLLECT;
            g->dirty = true;
        }
        story_deselect(g);
        g->find_left = 0;
        g->panel = NO_PANEL;
        break;
    }
    case ACT_OUTING_PANEL: case ACT_OUTING_START: case ACT_OUTING_CLAIM:
        outing_action(g,action);
        break;
    case ACT_LEASH_PANEL: case ACT_LEASH_START: case ACT_LEASH_CLAIM:
        leash_action(g,action);
        break;
    case ACT_OUTFITS: case ACT_WEAR:
        wardrobe_action(g,action);
        break;
    case ACT_SPAR_PANEL: case ACT_SPAR_START:
    case ACT_MOVIE_PANEL: case ACT_MOVIE_START:
    case ACT_STASH_PANEL: case ACT_STASH_START: case ACT_STASH_CLAIM:
    case ACT_CRITIC_PANEL: case ACT_CRITIC_START: case ACT_CRITIC_CLAIM:
    case ACT_TUXEDO_PANEL: case ACT_TUXEDO_START: case ACT_TUXEDO_CLAIM:
    case ACT_WORK_PANEL: case ACT_WORK_START: case ACT_WORK_CLAIM:
        work_action(g,action);
        break;
    case ACT_OUTFIT_JOB: case ACT_OUTFIT_JOB_START: case ACT_OUTFIT_JOB_CLAIM:
        outfit_job_action(g,action);
        break;
    case ACT_BUILD_PAGE:
        if (g->panel == BUILD_PANEL && value >= 0 && value <= HOMES_PAGE) {
            g->build_page = value;
            g->gift_page[0] = g->gift_page[1] = 0;
            g->storage_page = 0;
            g->cue = CUE_TAP;
        }
        break;
    case ACT_STORAGE_PAGE:
        if (g->panel == BUILD_PANEL && g->build_page == STORAGE_PAGE &&
            value >= 0 && (size_t)value*STORED_PER_PAGE < storage_cards(g)) {
            g->storage_page = value;
            g->cue = CUE_TAP;
        }
        break;
    case ACT_PENNANT_MOVE: case ACT_PENNANT_STORE: case ACT_PENNANT_RESTORE:
        pennant_action(g,action);
        break;
    case ACT_STORE_DECOR: {
        if (g->tool != BROWSE || g->drag_food >= 0 || !can_store_decor(g,value)) return;
        int slot = value-PRIZE_OFFER;
        bool prize = slot >= 0;
        bool card = !prize && g->panel == BUILD_PANEL &&
                    (g->build_page == 2 || g->build_page == 4 || g->build_page == 5);
        int index = prize ? prize_index(d,&g->town,slot) : day_lot_index(d,value);
        if (!card && (g->panel != DECOR_PANEL || g->decor_index != index)) return;
        bool compact = !g->town.expanded_index_plus1;
        if (prize ? !prize_store(d,&g->town,slot) : !day_store_decor(d,&g->town,value)) return;
        int kind = prize ? d->prizes[slot].kind : lot_kinds[value];
        if (!card) g->panel = NO_PANEL;
        g->decor_index = g->selected = g->hovered = g->moving = -1;
        g->poster_flipped = false;
        g->find_left = 0;
        g->dirty = true;
        g->cue = CUE_STASH;
        story_layout_changed(g,compact && g->town.expanded_index_plus1 ? BOATING_SCHOOL : kind);
        if (!card) editor_message(g,TextFormat("%s stored. Find it in Build > Decor > Storage.",catalog[kind].name));
        break;
    }
    case ACT_RESTORE_DECOR: {
        if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0) return;
        bool listed = value >= PRIZE_OFFER && value < PRIZE_OFFER+PRIZE_LIMIT;
        Prize prize = listed ? d->prizes[value-PRIZE_OFFER] : (Prize){0};
        if (prize.kind ? prize.placed || !day_built(d,PINEAPPLE_LOT) : !day_stored(d,value)) return;
        if (g->panel == OUTING_PANEL && value == ROCKET_LOT) {
            g->build_page = STORAGE_PAGE;
            g->storage_page = 0;
        } else if (g->panel != BUILD_PANEL) return;
        preview(g,prize.kind ? prize.kind : lot_kinds[value],-1);
        g->restore_lot = value;
        g->preview_flipped = prize.kind ? prize.facing : day_lot_facing(d,value);
        editor_preview_at(g,g->pointer);
        break;
    }
    case ACT_QUEST_PAGE:
        if (g->panel == TASK_PANEL && ((value >= 0 && value <= 4+day_built(d,LAGOON_LOT)) ||
                                      (value == REQUEST_PAGE && requests_open(d)))) {
            g->quest_page = value;
            if (value == REQUEST_PAGE) g->request_offer = request_preview(d,request_guests(g),NULL);
            g->cue = CUE_TAP;
        }
        break;
    case ACT_REQUEST_NEXT:
    case ACT_REQUEST_ACCEPT:
    case ACT_REQUEST_CANCEL:
    case ACT_REQUEST_CLAIM: {
        if (g->panel != TASK_PANEL || g->quest_page != REQUEST_PAGE || g->tool != BROWSE ||
            g->drag_food >= 0 || !requests_open(d)) return;
        if (action.type == ACT_REQUEST_NEXT) {
            if (request_progress(d) >= 0) return;
            g->request_offer = request_preview(d,request_guests(g),&g->request_offer);
            g->cue = CUE_TAP;
            return;
        }
        if (action.type == ACT_REQUEST_ACCEPT) {
            if (!day_request_accept(d,request_guests(g),g->request_offer)) return;
            g->request_offer = (TownRequest){0};
            g->cue = CUE_OPEN;
        } else if (action.type == ACT_REQUEST_CANCEL) {
            if (!day_request_cancel(d)) return;
            g->request_offer = request_preview(d,request_guests(g),NULL);
            g->cue = CUE_CLOSE;
        } else {
            Payout reward;
            if (!day_request_claim(d,&reward)) return;
            pickup_reward(g,g->pointer,reward);
            editor_message(g,TextFormat("Lunch delivered!   +%d coins   +%d XP",reward.coins,reward.xp));
            g->request_offer = request_preview(d,request_guests(g),NULL);
            g->cue = CUE_COINS;
        }
        g->dirty = true;
        break;
    }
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
    case ACT_BRANCH_BUILD: case ACT_BRANCH_MOVE: case ACT_BRANCH_WELCOME: case ACT_GIFT_MOVE:
    case ACT_BRANCH_FINISH: case ACT_BRANCH_FIND: case ACT_BRANCH_BUILDER:
        if (action.type == ACT_BRANCH_FIND && g->panel == RECIPES_PANEL && !task_branch_target(g,value)) return;
        if (action.type == ACT_BRANCH_MOVE && g->panel == PRODUCTION_PANEL && !production_branch(g)) return;
        restaurant_action(g,action);
        break;
    case ACT_CITY: case ACT_CITY_TAB: case ACT_CITY_PAGE: case ACT_CITY_FILTER: case ACT_CITY_DISH:
    case ACT_FESTIVAL_ACCEPT: case ACT_FESTIVAL_LOG: case ACT_FESTIVAL_STOP:
    case ACT_FESTIVAL_CANCEL: case ACT_FESTIVAL_CLAIM: case ACT_FESTIVAL_STORAGE:
    case ACT_CITY_DINER: case ACT_CITY_HOME: case ACT_CITY_SHOP: case ACT_CITY_LOCATIONS:
    case ACT_GIFT_EXPANSION: case ACT_GIFT_PAGE:
        city_menu_action(g,action);
        break;
    case ACT_HOUSES: case ACT_HOUSE_SELECT: case ACT_HOUSE_BUILD: case ACT_HOUSE_PAGE:
    case ACT_HOUSE_RENT: case ACT_HOUSE_MOVE: case ACT_HOUSE_VIEW: case ACT_HOUSE_FOLLOW:
        house_tools(g,action);
        break;
    case ACT_SEASON: case ACT_SEASON_START: case ACT_SEASON_CLAIM: case ACT_SEASON_REWARD:
    case ACT_SEASON_PLACE: case ACT_SEASON_FIND: case ACT_SEASON_LAUNCH: case ACT_SEASON_STORAGE:
    case ACT_SNOW: case ACT_SNOW_START: case ACT_SNOW_CLAIM: case ACT_SNOW_PICK: case ACT_SNOW_FIGHT:
    case ACT_SNOW_PLACE: case ACT_FORT_STORE: case ACT_FORT_RENT:
    case ACT_STAN:
        season_action(g,action);
        break;
    case ACT_PASSPORT:
        if (g->mode != STORY || g->tool != BROWSE || g->panel != LEVEL_PANEL) return;
        g->passport_level = passport_next(d);
        g->panel = PASSPORT_PANEL;
        g->cue = CUE_OPEN;
        g->message_time = 0;
        break;
    case ACT_STAMP_SELECT: case ACT_STAMP_CLAIM: case ACT_STAMP_RECIPE: {
        if (g->mode != STORY || g->tool != BROWSE || g->panel != PASSPORT_PANEL ||
            !passport_goal(value)) return;
        if (action.type == ACT_STAMP_SELECT) {
            g->passport_level = value;
            g->cue = CUE_TAP;
        } else if (g->passport_level != value) return;
        else if (action.type == ACT_STAMP_RECIPE) {
            const Stamp *goal = passport_goal(value);
            if (goal->kind != STAMP_RECIPE && goal->kind != STAMP_STOCK && goal->kind != STAMP_GIFT) return;
            g->passport_book = true;
            g->panel = RECIPES_PANEL;
            pantry_action(g,(Action){ACT_BOOK_SELECT,recipes[goal->subject].did});
        } else {
            Payout prize;
            if (!passport_claim(d,value,&prize)) return;
            g->stamp_level = value;
            g->stamp_start = g->clock.ticks;
            pickup_reward(g,(Vector2){222+209*((value-PASSPORT_FIRST)%STAMPS_PER_PAGE),297},prize);
            g->cue = CUE_COLLECT;
            g->dirty = true;
            if (g->city && value == PASSPORT_LAST && day_housing_status(d) == HOUSING_READY) {
                house_list(g,PASSPORT_PANEL);
                g->cue = CUE_COLLECT;
                editor_message(g,"Full house! You earned 5 jelly.");
                return;
            }
        }
        g->message_time = 0;
        break;
    }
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
        // The Passport can lead to the first tree. City's shortcut appears
        // only after the town earns more space than the original orchard.
        if (action.type == ACT_BUILD && value == ORCHARD_PAGE && g->panel != PASSPORT_PANEL &&
            (g->panel != CITY_PANEL || g->overview.tab != CITY_GROWTH ||
             city_orchard_capacity(g->city,d) <= STORY_TREES)) return;
        g->passport_return = g->panel == PASSPORT_PANEL;
        g->parcel = action.type == ACT_PARCEL ? value : -1;
        g->move_page = 0;
        g->gift_page[0] = g->gift_page[1] = 0;
        g->build_page = g->quest_page = 0;
        if (action.type == ACT_BUILD && g->panel == MUSEUM_PANEL) g->build_page = HOMES_PAGE;
        if (action.type == ACT_BUILD && (g->panel == PASSPORT_PANEL || g->panel == TASK_PANEL) &&
            (unsigned)value <= HOMES_PAGE)
            g->build_page = value;
        if (action.type == ACT_BUILD && g->panel == CITY_PANEL && g->overview.tab == CITY_GROWTH &&
            (value == ORCHARD_PAGE || value == GIFT_PAGE))
            g->build_page = value;
        if (action.type == ACT_GUIDE && value == KELP_PAGE && day_kelp_ready(d))
            g->quest_page = KELP_PAGE;
        else if (action.type == ACT_GUIDE && request_progress(d) >= 0)
            g->quest_page = REQUEST_PAGE;
        g->cue = g->panel == LAND_PANEL ? CUE_TAP : CUE_OPEN;
        g->panel = action.type == ACT_GUIDE ? TASK_PANEL : action.type == ACT_LIST ? LIST_PANEL :
                   action.type == ACT_BUILD ? BUILD_PANEL : LAND_PANEL;
        if (g->panel == LAND_PANEL && g->city) {
            g->land_selected = false;
            if (action.type == ACT_PARCEL) select_land(g,(Cell){value%MAP_SIDE,value/MAP_SIDE});
            g->camera.zoom = ZOOM_MIN;
        }
        g->message_time = 0;
        break;
    case ACT_CITY_PICK:
        if (g->panel == LAND_PANEL && g->city && in_view(g->pointer))
            select_land(g,city_parcel(screen_cell(g->camera,g->pointer)));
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
        // Enter sends zero. A click belongs to the displayed shop, prize or pot.
        if (value && (g->branch_preview ? value != branch_confirm_value(g) :
                      g->preview.kind == FESTIVAL_PENNANTS ? value != pennant_key(g,g->pennant_moving) :
                      g->preview.kind != FLOWER_POT || g->moving >= 0 || value != g->pot_offer)) return;
        confirm_lot(g);
        break;
    case ACT_FIND:
        find_building(g, value);
        break;
    case ACT_FIND_POT:
        if (g->panel == PANTRY_PANEL && !g->selling && (value == SEA_FLOWER || value == CUP_CORAL))
            find_pot(g,value);
        break;
    case ACT_FOLLOW:
        if (g->panel != LEVEL_PANEL || g->tool != BROWSE || (unsigned)value >= RESIDENT_COUNT ||
            !day_present(d,value)) return;
        story_deselect(g);
        g->following = value+1;
        g->panel = NO_PANEL;
        g->find_left = g->message_time = 0;
        g->cue = CUE_TAP;
        story_follow_camera(g);
        break;
    case ACT_FIND_ADDRESS: {
        CityRecord address;
        if (g->panel != LIST_PANEL || value <= 0 || !city_get(g->city,(CityId)value,&address) ||
            address.type != CITY_BUILDING || address.building.placement != CITY_PLACED) return;
        Object o = address.building.object;
        story_show(g,town_at(&g->town,footprints,(Cell){o.x,o.y}));
        break;
    }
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
    case ACT_GARDEN_PAGE: {
        if (g->panel != PRODUCTION_PANEL || g->slot != -1 || !planting_selection(g)) return;
        GardenPage page = planting_page(g->station,day_slots(d,g->station),g->garden_page);
        if (value < 0 || value >= page.pages || value == page.index) return;
        g->garden_page = value;
        g->message_time = 0;
        g->cue = CUE_TAP;
        break;
    }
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
        int space = city_stock_limit(g->city,d,food)-stock;
        if (space < 0) space = 0;
        if (!city_harvest_tree(g->city,d,value)) {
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
            g->station != FRUIT || g->drag_food >= 0 ||
            value < 0 || value / MARKET_OFFERS != d->market.round) return;
        if (g->branch_selected ? !production_branch(g) :
            g->production_index < 0 || g->production_index != day_lot_index(d,MARKET_LOT)) return;
        int index = value % MARKET_OFFERS;
        MarketOffer offer = day_market_offer(d,index);
        if (!city_market_buy(g->city,d,index)) return;
        g->dirty = true;
        g->cue = CUE_STASH;
        editor_message(g,TextFormat("+1 %s   -%d coins   Pantry: %d / %d",recipes[offer.food].name,
                                    offer.price,k->stock[offer.food]+counter_held(g->city,offer.food),
                                    city_stock_limit(g->city,d,offer.food)));
        break;
    }
    case ACT_COLLECT: case ACT_COLLECT_ALL:
        collect_jobs(g,value,action.type == ACT_COLLECT_ALL,g->panel == NO_PANEL ? 0 : g->branch_selected);
        break;
    case ACT_BRANCH_PICKUP: {
        if (g->panel != NO_PANEL || value < 0) return;
        const CityBranch *b = city_branch(g->city,(size_t)value/BRANCH_JOB_COUNT);
        int local = value%BRANCH_JOB_COUNT;
        if (b && local < b->slots)
            collect_jobs(g,job_slot(b->station,local),g->batch_shift,b->id);
        break;
    }
    case ACT_SPEED:
        fields_speed_change(g);
        g->fast = !g->fast;
        g->cue = CUE_TAP;
        break;
    case ACT_PANTRY:
        g->branch_selected = 0;
        g->pantry_page = 0;
        g->selling = false;
        g->panel = PANTRY_PANEL;
        g->cue = CUE_OPEN;
        break;
    case ACT_RESIDENT:
        if (g->panel == NO_PANEL && value == SPONGEBOB && resident_available(g,value) &&
            !reacting(g,value)) g->speech |= SPEECH_SELECT;
        else if (value == MAN_RAY && g->tool == BROWSE && !g->panning && g->drag_food < 0 &&
                 meal_target(g,value) && !reacting(g,value) && g->speech == SPEECH_NONE)
            g->speech = SPEECH_RAY_SELECT;
        focus_resident(g, value);
        break;
    case ACT_GIFT_TRAY:
        if ((g->panel != NO_PANEL && g->panel != PRODUCTION_PANEL) || g->tool != BROWSE ||
            g->drag_food >= 0 || !day_built(d,FLOWER_LOT)) return;
        if (g->panel == PRODUCTION_PANEL) {
            if (!gift_shop_selected(g)) return;
            g->gift_focus = g->station == FLORIST ? BOUQUET : CAPSIZE;
            g->branch_selected = 0;
        }
        g->panel = NO_PANEL;
        g->gift_tray = value != 0;
        g->focus_left = g->message_time = 0;
        g->activity_open = false;
        g->cue = CUE_TAP;
        break;
    case ACT_GIFT_FIND: case ACT_GIFT_DRAG: {
        if (action.type == ACT_GIFT_FIND && g->panel == PASSPORT_PANEL && gift_item(value) &&
            gift_recipient(d,value) >= 0) {
            g->panel = NO_PANEL;
            g->gift_tray = true;
        }
        if (g->panel != NO_PANEL || g->tool != BROWSE || !showing_gifts(g) ||
            g->drag_food >= 0 || !gift_item(value)) return;
        int who = gift_recipient(d,value);
        if (who < 0) return;
        g->gift_focus = value;
        if (!gift_target(g,who,value)) {
            if (action.type == ACT_GIFT_FIND && day_away(d,who)) {
                focus_resident(g,who);
                g->gift_tray = true;
            } else editor_message(g,TextFormat("%s isn't ready for a gift yet.",resident_names[who]));
            return;
        }
        g->find_left = g->message_time = 0;
        g->activity_open = false;
        g->cue = CUE_TAP;
        if (action.type == ACT_GIFT_FIND) {
            center_resident(g,who);
            g->focus_who = who;
            g->focus_left = 4;
            editor_message(g,TextFormat("Drag %s to %s's pink heart.",recipes[value].name,resident_names[who]));
        } else if (k->stock[value]) {
            g->drag_food = value;
            g->gift_serial = d->gifts[value-BOUQUET].delivered;
        } else tray_hint(g,value);
        break;
    }
    case ACT_MEAL:
        if ((g->panel != NO_PANEL && !lagoon_tray(g)) || g->tool != BROWSE ||
            showing_gifts(g) || !wish_food(value) || !day_recipe(d,value)) return;
        if (k->stock[value]) {
            g->drag_food = value;
            g->drag_started = g->clock.ticks;
            g->drag_fish = g->drag_offer = 0;
            g->message_time = g->find_left = 0;
            g->cue = CUE_TAP;
        } else tray_hint(g,value);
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
