#include "editor.h"
#include "city_menu.h"
#include "core/level.h"
#include "ui/widgets.h"
#include <limits.h>

int restaurant_ready_count(const City *city)
{
    int ready = 0;
    for (size_t i = 0; i < city_branch_count(city); ++i) {
        const CityBranch *b = city_branch(city,i);
        for (int j = 0; j < b->slots; ++j)
            if (b->jobs[j].food >= 0 && !b->jobs[j].ticks) ++ready;
    }
    return ready;
}

void restaurant_ready_cue(Game *g, int before)
{
    // The street step can finish several orders, but never collects one.
    if (g->cue == CUE_NONE && restaurant_ready_count(g->city) > before)
        g->cue = CUE_READY;
}

// Up to a complete Story town every finished order rings. In a large City
// something is always ready, so each further slot adds quiet after a call.
int restaurant_order_pause(const Game *g)
{
    enum { PER_SLOT = 3*SIM_HZ/10, LONGEST = 60*SIM_HZ };
    long long slots = 0;
    for (int s = 0; s < STATION_COUNT; ++s) slots += city_slots(g->city,&g->day,s);
    long long pause = (slots-STORY_JOBS)*PER_SLOT;
    return pause < 0 ? 0 : pause > LONGEST ? LONGEST : (int)pause;
}

void restaurant_order_call(Game *g, int ticks, bool always)
{
    g->order_quiet = g->order_quiet > ticks ? g->order_quiet-ticks : 0;
    if (g->cue != CUE_READY) return;
    if (g->order_quiet && !always) g->cue = CUE_NONE;
    else g->order_quiet = restaurant_order_pause(g);
}

void restaurant_queue_openings(Game *g, BranchSites before)
{
    // The second grill has its own persistent Grand Opening instead.
    branch_site_set(&before,GRILL,2,false);
    for (int i = 0; i < BRANCH_SITE_WORDS; ++i)
        g->pending_branch_open.words[i] |= before.words[i] & ~g->day.branch_sites.words[i];
}

const char *branch_capacity_label(Station station)
{
    static const char *const units[STATION_COUNT] = {
        [GRILL]="grill slots", [SHAKE_BAR]="blenders", [OVEN]="ovens",
        [FRUIT]="order slots", [JUICER]="presses", [FREEZER]="freezer",
        [FLORIST]="slot", [PERFUMERY]="slot"
    };
    int slots = branch_slots(station);
    return slots ? TextFormat("%d %s",slots,units[station]) : "";
}

void restaurant_open_notice(Game *g)
{
    if (!branch_sites_any(g->pending_branch_open) || g->message_time > 0 || g->level_ticks || g->discovery_ticks ||
        g->panel == TALK_PANEL || g->pending_talk || g->cake.preview || cake_airborne(g)) return;
    for (int n = 2; n <= BRANCH_LIMIT; ++n)
        for (int s = 0; s < STATION_COUNT; ++s) {
            if (!branch_site_has(g->pending_branch_open,s,n)) continue;
            editor_message(g,TextFormat("%s %d is open with %s!",chain_name(s),n,branch_capacity_label(s)));
            branch_site_set(&g->pending_branch_open,s,n,false);
            return;
        }
}

static void center(Game *g, Station station, Cell at, int facing)
{
    Footprint f = oriented(footprints[chain_kind(station)],facing);
    g->camera.center = project(at.x+(f.w-1)*.5f,at.y+(f.h-1)*.5f);
    g->camera.center.y -= 52;
}

static void pin(Game *g, Cell at, int facing)
{
    g->preview.x = at.x;
    g->preview.y = at.y;
    g->preview_flipped = facing;
    g->pinned = true;
    center(g,g->branch_station,at,facing);
}

static bool suggest_site(Game *g, Cell anchor, int facing, int gap)
{
    Footprint f = oriented(footprints[g->preview.kind],facing);
    for (int side = 0; side < 4; ++side) {
        int64_t x = anchor.x, y = anchor.y;
        if (side < 2) x += (side ? -1 : 1)*(f.w+gap);
        else y += (side == 2 ? 1 : -1)*(f.h+gap);
        if (x <= INT_MIN || x >= INT_MAX || y <= INT_MIN || y >= INT_MAX) continue;
        Cell at = {(int)x,(int)y};
        if (city_branch_check(g->city,&g->town,g->branch_station,at,facing,0) != PLACE_OK) continue;
        pin(g,at,facing);
        return true;
    }
    return false;
}

static void place_restaurant(Game *g, Station station, int number, const CityBranch *b)
{
    int kind = chain_kind(station), original = 0;
    if (!b) {
        while (original < g->town.count && g->town.objects[original].kind != kind) ++original;
        if (original == g->town.count) return;
    }
    g->tool = PLACE;
    g->branch_preview = true;
    g->branch_station = station;
    g->branch_number = number;
    g->branch_moving = b ? b->id : 0;
    g->preview.kind = kind;
    g->house_moving = g->restore_lot = 0;
    g->following = 0;
    g->house_follow = 0;
    g->selected = g->hovered = g->moving = -1;
    g->panel = NO_PANEL;
    g->message_time = g->find_left = g->house_highlight = 0;
    g->cue = CUE_TAP;
    if (b) {
        pin(g,b->at,b->facing);
        return;
    }

    // Try the previous address first, matching its orientation. Prefer a
    // tile of space beside either shop before trying adjacent footprints.
    const CityBranch *previous = number > 2 ? city_numbered(g->city,station,number-1) : NULL;
    Object first = g->town.objects[original];
    int facing = g->town.flipped[original];
    for (int gap = 1; gap >= 0; --gap) {
        if (previous && suggest_site(g,previous->at,previous->facing,gap)) return;
        if (suggest_site(g,(Cell){first.x,first.y},facing,gap)) return;
    }
    g->preview_flipped = facing;
    g->pinned = false;
    editor_preview_at(g,(Vector2){VIEW_W*.5f,VIEW_H*.5f});
}

void restaurant_confirm(Game *g)
{
    if (!branch_preview_current(g) || !g->pinned ||
        g->mode != STORY || g->tool != PLACE || g->panel != NO_PANEL) return;
    Station station = g->branch_station;
    int number = g->branch_number;
    Cell at = {g->preview.x,g->preview.y};
    CityId moving = g->branch_moving;
    bool ok = moving ? city_branch_move(g->city,&g->town,moving,at,g->preview_flipped) :
                       city_branch_buy(g->city,&g->town,station,number,at,g->preview_flipped) != 0;
    if (!ok) {
        editor_message(g,"Check your coins, workers and building site.");
        return;
    }
    g->dirty = true;
    g->tool = BROWSE;
    g->branch_moving = g->branch_selected = g->house_hover = 0;
    g->branch_number = 0;
    g->pinned = g->branch_preview = false;
    g->preview_flipped = 0;
    g->cue = CUE_PLACE;
    story_layout_changed(g,chain_kind(station));
    editor_message(g,TextFormat(moving ? "%s %d moved for free." : "%s %d started! Find it in City > Locations.",
                                chain_name(station),number));
}

void restaurant_select(Game *g, CityId id)
{
    const CityBranch *b = city_location(g->city,id);
    if (!b || g->mode != STORY || g->panel != NO_PANEL || g->drag_food >= 0 ||
        (g->tool != BROWSE && g->tool != RELOCATE)) return;
    g->branch_selected = id;
    g->following = 0;
    g->house_follow = 0;
    g->house_selected = id;
    g->house_highlight = g->message_time = g->find_left = 0;
    story_deselect(g);
    if (g->tool == RELOCATE) {
        place_restaurant(g,b->station,b->number,b);
        return;
    }
    g->production_index = g->slot = -1;
    g->station = b->station;
    g->panel = b->construction || b->opening ? RESTAURANT_PANEL : PRODUCTION_PANEL;
    g->cue = b->station == GRILL && !b->construction ? CUE_KK_SELECT : CUE_OPEN;
}

int selected_counter(const Game *g)
{
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
        !g->city || city_story(g->city) != &g->day) return 0;
    const CityBranch *branch = city_location(g->city,g->branch_selected);
    if (g->branch_selected && (!branch || branch->station != g->station || g->production_index != -1)) return 0;
    int index = counter_index(g->station,branch ? branch->number : 1);
    if (!index) return 0;
    CityId id = counter_location(g->city,index);
    if (!id || (branch && branch->id != id)) return 0;
    if (!branch) {
        int i = g->production_index;
        if (i < 0 || i >= g->town.count) return 0;
        Object o = g->town.objects[i];
        if (o.kind != chain_kind(g->station) || city_at(g->city,(Cell){o.x,o.y}) != id) return 0;
    }
    if (g->panel == PRODUCTION_PANEL) return index;
    if ((g->panel == COUNTER_PANEL || g->panel == COUNTER_EDIT_PANEL) &&
        g->counter.index == index && g->counter.location == id) return index;
    return 0;
}

bool counter_over_limit(const Game *g, int food)
{
    // Older towns can have a pantry stack above today's limit. Moving a
    // portion to the counter would still count it against that same limit.
    return (unsigned)food >= FOOD_COUNT ||
           g->day.kitchen.stock[food] > city_stock_limit(g->city,&g->day,food)-counter_held(g->city,food);
}

static uint64_t story_orders(const FirstDay *day, int food)
{
    uint64_t wishes = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (day->wishes[i].food == food && day_present(day,i)) wishes |= resident_bit(i);
    return wishes;
}

static int next_review(int serial)
{
    return serial == INT_MAX ? 1 : serial+1;
}

static void review_counter(Game *g, int index, int food, bool withdraw)
{
    if (!counter_accepts(&g->day,index,food) || counter_over_limit(g,food)) return;
    const City *city = g->city;
    CounterReview q = {
        .location=g->counter.location, .index=index, .serial=next_review(g->counter.serial),
        .food=food, .count=1, .withdraw=withdraw, .pantry=g->day.kitchen.stock[food],
        .available=counter_available(city,food), .story_wishes=story_orders(&g->day,food),
        .stocked=counter_count(city,index,food), .claimed=counter_claimed(city,index,food),
        .total=counter_count(city,index,-1), .customers=counter_claimed(city,index,-1)
    };
    q.maximum = withdraw ? q.stocked : COUNTER_SIZE-q.total;
    if (!withdraw && q.maximum > q.available) q.maximum = q.available;
    if (q.maximum <= 0) return;

    // Stocking never interrupts pickups, so a new customer alone cannot
    // invalidate its quote. Only withdrawals need to identify the diners.
    int found = 0;
    for (size_t i = 0; withdraw && found < q.customers && i < city_home_count(city); ++i) {
        const CityHome *h = city_home(city,i);
        if (counter_assigned(city,h->fish) == index)
            q.orders[found++] = (CounterPortion){h->wish.food,h->fish,h->wish.offer};
    }
    if (withdraw && found != q.customers) return;
    g->counter = q;
    g->message_time = 0;
    g->panel = COUNTER_EDIT_PANEL;
    g->cue = CUE_OPEN;
}

bool counter_review_current(const Game *g)
{
    const CounterReview *q = &g->counter;
    const City *city = g->city;
    int index = selected_counter(g), food = q->food;
    if (!index || g->panel != COUNTER_EDIT_PANEL || !counter_accepts(&g->day,index,food) ||
        q->count < 1 || q->count > q->maximum || counter_over_limit(g,food) ||
        q->pantry != g->day.kitchen.stock[food] || q->available != counter_available(city,food) ||
        q->story_wishes != story_orders(&g->day,food) ||
        q->stocked != counter_count(city,index,food) || q->total != counter_count(city,index,-1)) return false;
    if (!q->withdraw) return true;
    if (q->claimed != counter_claimed(city,index,food) || q->customers != counter_claimed(city,index,-1))
        return false;
    for (int i = 0; i < q->customers; ++i) {
        CounterPortion p = q->orders[i];
        const CityHome *h = city_address(city,p.fish);
        if (!h || h->wish.food != p.food || h->wish.offer != p.offer ||
            counter_assigned(city,p.fish) != index) return false;
    }
    return true;
}

int counter_dishes(const FirstDay *day, int index, int foods[FOOD_COUNT])
{
    int count = 0;
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (counter_accepts(day,index,food)) foods[count++] = food;
    return count;
}

void counter_action(Game *g, Action action)
{
    int index = selected_counter(g);
    if (!index) return;
    CounterReview *q = &g->counter;
    if (g->panel == PRODUCTION_PANEL) {
        if (action.type != ACT_COUNTER || action.value != index) return;
        q->index = index;
        q->location = counter_location(g->city,index);
        g->counter_page = 0;
        g->message_time = 0;
        g->panel = COUNTER_PANEL;
        g->cue = CUE_OPEN;
    } else if (g->panel == COUNTER_PANEL) {
        if (action.type == ACT_COUNTER_STOCK || action.type == ACT_COUNTER_WITHDRAW)
            review_counter(g,index,action.value,action.type == ACT_COUNTER_WITHDRAW);
        if (action.type == ACT_DISH_PAGE) {
            int foods[FOOD_COUNT];
            DishPage page = dish_page(counter_dishes(&g->day,index,foods),COUNTER_ROWS,g->counter_page);
            if (action.value < 0 || action.value >= page.pages || action.value == page.index) return;
            g->counter_page = action.value;
            g->message_time = 0;
            g->cue = CUE_TAP;
        }
    } else if (counter_review_current(g)) {
        if (action.type == ACT_COUNTER_DELTA && (action.value == -1 || action.value == 1)) {
            int count = q->count+action.value;
            if (count < 1 || count > q->maximum) return;
            q->count = count;
            q->serial = next_review(q->serial);
            g->cue = CUE_TAP;
        } else if (action.type == ACT_COUNTER_CONFIRM && action.value == q->serial) {
            if (!counter_change(g->city,index,q->food,q->withdraw ? -q->count : q->count)) {
                editor_message(g,"Check the counter again. No meals moved.");
            } else {
                g->dirty = true;
                g->cue = CUE_TAP;
                editor_message(g,TextFormat("%s: %d x %s",q->withdraw ? "Returned to pantry" : "Stocked",
                                            q->count,recipes[q->food].name));
            }
            g->panel = COUNTER_PANEL;
        }
    }
}

static bool visible_shop(const Game *g, int item)
{
    CityPage page;
    city_menu_page(g,&page);
    if (g->overview.page != page.page) return false;
    for (int i = 0; i < page.count; ++i)
        if (page.items[i] == item) return true;
    return false;
}

static int finish_quote(const CityBranch *b, int cost)
{
    return cost*(BRANCH_LIMIT-1)*STATION_COUNT+branch_offer_key(b->station,b->number);
}

static bool gift_shop_target(const Game *g, const CityBranch *b, int index)
{
    if (!showing_gifts(g) || (b->station != FLORIST && b->station != PERFUMERY)) return false;
    int food = b->station == FLORIST ? BOUQUET : CAPSIZE;
    if (g->day.kitchen.stock[food] || gift_recipient(&g->day,food) < 0) return false;
    Action target = ui_producer_target(g,food,NULL);
    return target.type == ACT_BRANCH_FIND && target.value == index;
}

void restaurant_action(Game *g, Action action)
{
    if (g->mode != STORY || city_story(g->city) != &g->day || g->tool != BROWSE || g->drag_food >= 0) return;
    if (action.type == ACT_BRANCH_BUILD) {
        if (g->panel != CITY_PANEL || g->overview.tab != CITY_GROWTH ||
            (unsigned)action.value >= (BRANCH_LIMIT-1)*STATION_COUNT) return;
        Station station = action.value%STATION_COUNT;
        int number = 2+action.value/STATION_COUNT;
        if (!visible_shop(g,station) || g->day.kitchen.coins < branch_price(station) ||
            !city_work_slots(g->city,&g->day) || city_menu_offer(g,station,city_progress(g->city)) != number) return;
        place_restaurant(g,station,number,NULL);
        return;
    }
    if (action.type == ACT_BRANCH_FIND || action.type == ACT_GIFT_MOVE) {
        if (action.value < 0) return;
        const CityBranch *b = city_branch(g->city,(size_t)action.value);
        if (!b) return;
        bool gift_card = g->panel == BUILD_PANEL && g->build_page == GIFT_PAGE &&
            (b->station == FLORIST || b->station == PERFUMERY) && city_numbered(g->city,b->station,b->number) == b &&
            day_housing_status(&g->day) == HOUSING_READY;
        if (gift_card) {
            GiftPage page = gift_page(g,b->station,city_progress(g->city));
            gift_card = b->number >= page.first && b->number <= page.last;
        }
        if (action.type == ACT_GIFT_MOVE) {
            if (gift_card) place_restaurant(g,b->station,b->number,b);
            return;
        }
        int builder = branch_target(b->station,b->number);
        bool assigned = b->construction && (g->day.builder == builder || g->day.builder == -builder);
        bool listed = g->panel == CITY_PANEL &&
            ((g->overview.tab == CITY_SHOPS && visible_shop(g,STATION_COUNT+action.value)) ||
             ((g->overview.tab == CITY_DEMAND || g->overview.tab == CITY_PROJECTS) &&
              (unsigned)g->overview.dish < FOOD_COUNT));
        if (!gift_card && !listed && g->panel != RECIPES_PANEL && !task_branch_target(g,action.value) &&
            !(g->panel == NO_PANEL && (assigned || gift_shop_target(g,b,action.value)))) return;
        story_deselect(g);
        g->panel = NO_PANEL;
        g->branch_selected = 0;
        g->following = 0;
        g->house_follow = 0;
        g->house_selected = b->id;
        g->house_highlight = 5;
        g->message_time = g->find_left = 0;
        g->cue = CUE_TAP;
        center(g,b->station,b->at,b->facing);
        return;
    }
    const CityBranch *b = city_location(g->city,g->branch_selected);
    if (!b || b->station != g->station || g->production_index != -1 ||
        (g->panel != RESTAURANT_PANEL && g->panel != PRODUCTION_PANEL)) return;
    // Send and Recall share a button. Bind the click to both the site and the operation.
    int builder = branch_target(b->station,b->number);
    if (!builder) return;
    if (action.type == ACT_BRANCH_MOVE) {
        if (action.value != builder) return;
        place_restaurant(g,b->station,b->number,b);
        return;
    }
    if (g->panel != RESTAURANT_PANEL) return;
    if (action.type == ACT_BRANCH_BUILDER && b->construction) {
        bool recall = g->day.builder == builder || g->day.builder == -builder;
        if (action.value != (recall ? -builder : builder)) return;
        if (recall) {
            g->day.builder = 0;
            editor_message(g,"Patrick is off duty. Construction continues.");
        } else {
            if (!resident_available(g,PATRICK) || enjoying_meal(g,PATRICK) ||
                !city_send_builder(g->city,b->id)) return;
            editor_message(g,TextFormat("Patrick is on his way to %s %d!",chain_name(b->station),b->number));
        }
        g->panel = NO_PANEL;
        g->branch_selected = 0;
        g->dirty = true;
        g->cue = CUE_TAP;
    } else if (action.type == ACT_BRANCH_FINISH) {
        int cost = branch_skip_cost(b);
        if (!cost || action.value != finish_quote(b,cost) ||
            !city_branch_finish(g->city,b->id,cost)) return;
        if (!b->opening) branch_site_set(&g->pending_branch_open,b->station,b->number,true);
        g->dirty = true;
        g->cue = CUE_PLACE;
    } else if (action.type == ACT_BRANCH_WELCOME && action.value == builder && !b->construction) {
        // Auto-opening locations may finish while this panel is on screen.
        if (b->opening) {
            if (!city_branch_welcome(g->city,b->id)) return;
            g->dirty = true;
        }
        g->panel = PRODUCTION_PANEL;
        g->cue = CUE_OPEN;
    }
}

void restaurant_panel(Ui *ui)
{
    const Game *g = ui->game;
    const CityBranch *b = city_location(g->city,g->branch_selected);
    if (!b) return;
    bool site = b->construction > 0;
    int cost = branch_skip_cost(b);
    bool afford = g->day.jelly >= cost;
    int builder = branch_target(b->station,b->number);
    bool helping = g->day.builder == builder, walking = g->day.builder == -builder;
    bool recall = helping || walking;
    bool queued = site && city_work_queued(g->city,&g->day,&b->construction);
    ui_panel(ui,(Rectangle){198,132,884,468});
    ui_plank(ui,(Rectangle){376,90,528,88});
    if (ui->draw) {
        Font f = ui->art->title;
        ui_text(ui,f,TextFormat("%s %d",chain_name(b->station),b->number),(Vector2){640,131},48,UI_CREAM);
        Rectangle box = {249,202,782,249};
        DrawRectangleRounded(box,.15f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(box,.15f,12,3,UI_BARK);
        Rectangle image = {280,231,236,191};
        if (b->station == GRILL) ui_grill_image(ui,b->number,b->facing,b->opening,image);
        else ui_facing_image(ui,chain_kind(b->station),b->facing,image,WHITE);
        const char *status = queued ? "Waiting for a worker" : site ? "Under construction" :
                             b->opening ? "Grand Opening!" : "Open for business";
        ui_text(ui,f,status,(Vector2){771,251},41,UI_HONEY);
        if (site) {
            Rectangle meter = {567,295,404,21};
            DrawRectangleRounded(meter,1,12,UI_INK);
            meter.width *= 1.f-b->construction/(float)branch_duration(b->station);
            if (meter.width > 0) DrawRectangleRounded(meter,1,12,UI_KELP);
            int left = site_eta(g,b->construction,builder);
            const char *pace = queued ? "Starts automatically" : helping ? "Patrick building at 2x" : walking ? "Patrick on the way" :
                               g->fast ? "Town speed 20x" : "Town speed 1x";
            ui_text(ui,f,TextFormat("%s left   /   %s",ui_countdown(left),pace),
                    (Vector2){771,353},28,UI_CREAM);
            const char *price = TextFormat("%d jelly   /   1 per 30 sec of base work",g->day.jelly);
            ui_text(ui,f,price,(Vector2){771,400},ui_fit(f,price,24,461),afford ? UI_AQUA : UI_CORAL);
        } else {
            ui_text(ui,f,TextFormat("%s %s ready!",branch_capacity_label(b->station),
                    b->slots == 1 ? "is" : "are"),(Vector2){771,316},31,UI_CREAM);
            bool gifts = b->station == FLORIST || b->station == PERFUMERY;
            ui_text(ui,f,b->station == FRUIT ? "Markets share specials and stock." :
                        gifts ? "Shops serve the same gift recipient." :
                        "Shops share recipes and stock.",(Vector2){771,363},25,UI_AQUA);
            ui_text(ui,f,b->station == FREEZER ? "Extra freezers stay at this shop." :
                        gifts ? "Buy extra slots here for 25 jelly each." :
                        "Jobs and boosts stay here.",(Vector2){771,401},25,UI_AQUA);
        }
    }
    ui_bar_button(ui,UI_PLANK,(Rectangle){252,488,135,65},site ? "Wait" : "Later",(Action){ACT_CLOSE,0},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){394,488,site ? 135 : 275,65},site ? "Move" : "Move for free",
                  (Action){ACT_BRANCH_MOVE,builder},true);
    if (site)
        ui_bar_button(ui,UI_BLUE,(Rectangle){534,488,235,65},recall ? "Recall Patrick" : "Send Patrick",
                      (Action){ACT_BRANCH_BUILDER,recall ? -builder : builder},recall ||
                      (ui_activity_available(g,PATRICK) && !queued));
    ui_bar_button(ui,UI_GREEN,(Rectangle){site ? 774 : 689,488,site ? 254 : 339,65},
                  site ? TextFormat("Finish: %d jelly",cost) : b->station == FRUIT ? "Open market" :
                  b->station == OVEN ? "Open bakery" : b->station == JUICER ? "Open juice bar" :
                  b->station == GRILL || b->station == SHAKE_BAR ? "Open kitchen" : "Open shop",
                  site ? (Action){ACT_BRANCH_FINISH,finish_quote(b,cost)} :
                         (Action){ACT_BRANCH_WELCOME,builder},!site || afford);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1058,151},78,NULL,(Action){ACT_CLOSE,0},true);
}
