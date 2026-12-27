#include "city_menu.h"
#include "core/counter.h"
#include "core/level.h"
#include "editor.h"

#include <limits.h>

static const Station shops[] = {GRILL,SHAKE_BAR,OVEN,JUICER,FREEZER,FRUIT,FLORIST,PERFUMERY};
enum { SHOP_COUNT = sizeof shops/sizeof shops[0] };

static size_t paginate(CityPage *v, size_t page, size_t total)
{
    v->pages = total ? (total-1)/CITY_ROWS+1 : 1;
    v->page = page < v->pages ? page : v->pages-1;
    size_t offset = v->page*CITY_ROWS;
    v->count = total-offset > CITY_ROWS ? CITY_ROWS : (int)(total-offset);
    return offset;
}

int city_menu_offer(const Game *g, Station station, CityProgress progress)
{
    if (!branch_price(station) || !chain_open(&g->day,station) ||
        day_housing_status(&g->day) != HOUSING_READY) return 0;
    // A paid site reserves its number even before construction ends.
    int number = city_locations(g->city,station,true)+1;
    return number >= 2 && number <= BRANCH_LIMIT && city_allowance(progress,station) >= (uint64_t)number ?
           number : 0;
}

// Size each column independently, including its next offer. Keep the second
// shop's preview even before the original opens or its goal is met.
GiftPage gift_page(const Game *g, Station station, CityProgress progress)
{
    int offer = city_menu_offer(g,station,progress);
    int last = offer ? offer : city_locations(g->city,station,true);
    if (last < 2) last = 2;
    if (last <= 7) return (GiftPage){0,1,2,last,offer};
    int pages = 1+(last-2)/GIFT_ROWS, index = g->gift_page[station == PERFUMERY];
    if (index < 0) index = 0;
    if (index >= pages) index = pages-1;
    int first = 2+index*GIFT_ROWS;
    if (last-first >= GIFT_ROWS) last = first+GIFT_ROWS-1;
    return (GiftPage){index,pages,first,last,offer};
}

static void location_row(CityPage *v, size_t row, int key)
{
    if (row/CITY_ROWS != v->page) return;
    v->items[row%CITY_ROWS] = key;
    ++v->count;
}

static void locations(const City *city, CityPage *v, size_t page, Station focus)
{
    _Static_assert(BRANCH_LIMIT-1 <= (INT_MAX-STATION_COUNT+1)/SHOP_COUNT,
                   "Location keys must fit in CityPage.items");
    size_t branches = city_branch_count(city), extras[STATION_COUNT] = {0};
    for (size_t i = 0; i < branches; ++i) ++extras[city_branch(city,i)->station];

    // Pad only before a chain that won't fit. Its last page can still
    // accommodate the next chain, even if the first spans several pages.
    size_t first[STATION_COUNT] = {0}, rows = 0;
    for (int i = 0; i < SHOP_COUNT; ++i) {
        Station s = shops[i];
        size_t count = 1+extras[s], used = rows%CITY_ROWS;
        if (used && count > CITY_ROWS-used) rows += CITY_ROWS-used;
        first[s] = rows;
        if (s == focus) page = rows/CITY_ROWS;
        rows += count;
    }

    paginate(v,page,rows);
    v->count = 0; // Count only real rows on this page, excluding padding.
    for (int i = 0; i < SHOP_COUNT; ++i) location_row(v,first[shops[i]],(int)shops[i]);
    for (size_t i = 0; i < branches; ++i) {
        const CityBranch *b = city_branch(city,i);
        // Numbers are consecutive within a chain; keys retain the purchase index.
        location_row(v,first[b->station]+(size_t)(b->number-1),STATION_COUNT+(int)i);
    }
}

static bool projects_page(const Game *g, CityPage *v)
{
    const Festival *active = festival_active(g->city);
    if (active) v->festival = *active;
    else if (!festival_preview(g->city,&v->festival)) {
        v->pages = 1;
        return true;
    }
    if (g->overview.project == PROJECT_LOG) {
        size_t first = paginate(v,g->overview.page,v->festival.count);
        for (int i = 0; i < v->count; ++i) v->items[i] = (int)first+i;
        return true;
    }
    if (g->overview.project == PROJECT_CANCEL) {
        v->pages = 1;
        return true;
    }
    if (g->overview.dish >= 0) return false;

    // Keep the accepted menu in a stable order even when wishes change
    // between pressing a row and releasing it. Always show the special first.
    city_demand(g->city,&g->day,DEMAND_CIVILIANS,&v->demand);
    int menu[FOOD_COUNT] = {v->festival.featured}, n = 1;
    for (int food = 0; food < FOOD_COUNT; ++food)
        if (food != menu[0] && (v->festival.eligible & (UINT64_C(1)<<food))) menu[n++] = food;
    size_t first = paginate(v,g->overview.page,n);
    for (int i = 0; i < v->count; ++i) v->items[i] = menu[first+i];
    return true;
}

void city_menu_page(const Game *g, CityPage *v)
{
    *v = (CityPage){0};
    int dish = g->overview.dish;
    if (g->overview.tab == CITY_SHOPS) {
        locations(g->city,v,g->overview.page,STATION_COUNT);
        return;
    }
    if (g->overview.tab == CITY_GROWTH) {
        size_t first = paginate(v,g->overview.page,SHOP_COUNT);
        for (int i = 0; i < v->count; ++i) v->items[i] = shops[first+i];
        return;
    }

    bool projects = g->overview.tab == CITY_PROJECTS;
    if (projects && projects_page(g,v)) return;
    DemandFilter filter = projects ? DEMAND_CIVILIANS : g->overview.filter;
    city_demand(g->city,&g->day,filter,&v->demand);
    if ((unsigned)dish < FOOD_COUNT) {
        const DishDemand *d = &v->demand.dish[dish];
        size_t skip = paginate(v,g->overview.page,d->story+d->civilians);
        city_diners(g->city,&g->day,filter,dish,skip,v->diners,CITY_ROWS);
        return;
    }
    int foods[FOOD_COUNT], n = 0;
    for (int i = 0; i < FOOD_COUNT; ++i) {
        const DishDemand *d = &v->demand.dish[i];
        if (d->story || d->civilians) foods[n++] = i;
    }
    size_t first = paginate(v,g->overview.page,n);
    for (int i = 0; i < v->count; ++i) v->items[i] = foods[first+i];
}

static void locate_diner(Game *g, const Diner *d, bool home)
{
    if (d->resident >= 0) {
        if (home || !day_hungry(&g->day,d->resident)) return;
        g->panel = LEVEL_PANEL;
        story_action(g,(Action){ACT_FOLLOW,d->resident});
        tray_reveal(g,d->food);
        return;
    }
    const CityHome *h = city_address(g->city,d->fish);
    if (!civilian_hungry(h) || h->wish.offer != d->offer || h->wish.food != d->food) return;
    g->panel = NO_PANEL;
    story_house_select(g,h->id,false);
    story_action(g,(Action){home ? ACT_HOUSE_VIEW : ACT_HOUSE_FOLLOW,0});
}

static void project_refresh(Game *g)
{
    g->overview.project_serial = g->overview.project_serial == INT_MAX ? 1 : g->overview.project_serial+1;
    g->overview.project = PROJECT_MENU;
    g->overview.dish = -1;
    g->overview.page = g->overview.dish_page = 0;
}

// A pickup can happen while a panel is open. Report the latest goal when
// the payout becomes visible, and retire old notices when changing rounds.
const char *festival_notice(const City *city)
{
    const Festival *f = festival_active(city);
    if (!f || !f->count) return "";
    FestivalProgress p = festival_progress(f);
    if (p.complete) return "   Claim prize: City > Projects";
    if (p.meals < FESTIVAL_MEALS) return TextFormat("   Festival: %d/%d meals",p.meals,FESTIVAL_MEALS);
    if (p.diners < FESTIVAL_DINERS) return TextFormat("   Festival: %d/%d diners",p.diners,FESTIVAL_DINERS);
    return TextFormat("   Festival: %d/%d dishes",p.dishes,f->dish_goal);
}

static void project_action(Game *g, const CityPage *v, Action a)
{
    if (g->overview.tab != CITY_PROJECTS || g->overview.dish >= 0 ||
        g->overview.project_serial != a.value || city_story(g->city) != &g->day) return;
    const Festival *active = festival_active(g->city);
    bool complete = active && festival_progress(active).complete;
    bool menu = g->overview.project == PROJECT_MENU;
    if (a.type == ACT_FESTIVAL_STOP || a.type == ACT_FESTIVAL_LOG) {
        if (!menu || !active || (a.type == ACT_FESTIVAL_STOP ? complete : !active->count)) return;
        g->overview.project = a.type == ACT_FESTIVAL_STOP ? PROJECT_CANCEL : PROJECT_LOG;
        g->overview.dish_page = v->page;
        g->overview.page = 0;
        g->cue = CUE_TAP;
        g->message_time = 0;
        return;
    }
    if (a.type == ACT_FESTIVAL_STORAGE || a.type == ACT_FESTIVAL_CLAIM) {
        if (!menu) return;
        if (a.type == ACT_FESTIVAL_CLAIM) {
            if (!complete) return;
            if (!festival_claim(g->city)) {
                editor_message(g,"Couldn't store your pennants. Your prize is still here.");
                return;
            }
            g->dirty = true;
            g->cue = CUE_COLLECT;
            g->message_time = 0;
        } else {
            if (decoration_count(g) == (size_t)day_storage_count(&g->day)) return;
            g->message_time = 0;
            g->cue = CUE_OPEN;
        }
        g->panel = BUILD_PANEL;
        g->build_page = STORAGE_PAGE;
        g->storage_page = (int)((decoration_count(g)-1)/STORED_PER_PAGE);
    } else if (a.type == ACT_FESTIVAL_ACCEPT) {
        if (!menu || active || !v->festival.eligible || !festival_accept(g->city,&v->festival)) return;
        g->dirty = true;
        g->cue = CUE_OPEN;
        g->message_time = 0;
    } else if (a.type == ACT_FESTIVAL_CANCEL) {
        if (g->overview.project != PROJECT_CANCEL || !active || complete || !festival_cancel(g->city)) return;
        g->dirty = true;
        g->cue = CUE_CLOSE;
        editor_message(g,"Festival canceled. All your meal rewards and city progress are safe.");
    } else return;
    if (a.type != ACT_FESTIVAL_STORAGE) g->counter_festival = false;
    project_refresh(g);
}

void city_menu_action(Game *g, Action a)
{
    if (!g->city || g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
        day_housing_status(&g->day) != HOUSING_READY) return;
    if (a.type == ACT_CITY || a.type == ACT_GIFT_EXPANSION || a.type == ACT_GIFT_PAGE) {
        if (g->panel != BUILD_PANEL && g->panel != LEVEL_PANEL) return;
        size_t page = 0;
        if (a.type != ACT_CITY) {
            if ((unsigned)a.value >= (BRANCH_LIMIT-1)*STATION_COUNT) return;
            Station station = a.value%STATION_COUNT;
            int number = 2+a.value/STATION_COUNT;
            if (g->panel != BUILD_PANEL || g->build_page != GIFT_PAGE ||
                city_story(g->city) != &g->day || (station != FLORIST && station != PERFUMERY)) return;
            GiftPage v = gift_page(g,station,city_progress(g->city));
            if (a.type == ACT_GIFT_PAGE) {
                // Name the shop just past this edge so a stale Next cannot act as Back.
                if (number == v.first-1 && v.index) --v.index;
                else if (number == v.last+1 && v.index+1 < v.pages) ++v.index;
                else return;
                g->gift_page[station == PERFUMERY] = v.index;
                g->cue = CUE_TAP;
                g->message_time = 0;
                return;
            }
            if (number < v.first || number > v.last || city_numbered(g->city,station,number) ||
                (number > 2 && v.offer != number)) return;
            // Use the same shop order as Expansion so Back returns to Gifts
            // even if the shop rows are rearranged.
            size_t row = 0;
            while (row < SHOP_COUNT && shops[row] != station) ++row;
            if (row == SHOP_COUNT) return;
            page = row/CITY_ROWS;
        }
        g->overview.parent = g->panel;
        g->overview.tab = CITY_GROWTH;
        project_refresh(g);
        g->overview.page = page;
        g->overview.filter = DEMAND_ALL;
        g->panel = CITY_PANEL;
        g->cue = CUE_OPEN;
        g->message_time = 0;
        return;
    }
    if (g->panel != CITY_PANEL) return;
    CityPage v;
    city_menu_page(g,&v);
    int value = a.value;
    bool projects = g->overview.tab == CITY_PROJECTS;
    // A home can open or a diner can collect a meal between press and release.
    // Once Build replaces Locate or Locations, discard the old shortcut.
    if (g->overview.tab == CITY_GROWTH && (a.type == ACT_CITY_SHOP || a.type == ACT_CITY_LOCATIONS)) {
        if ((unsigned)value >= STATION_COUNT || v.page != g->overview.page ||
            city_menu_offer(g,value,city_progress(g->city))) return;
        ActionType current = city_second(g->city,value) ? ACT_CITY_LOCATIONS : ACT_CITY_SHOP;
        if (a.type != current) return;
    }
    switch (a.type) {
    case ACT_FESTIVAL_ACCEPT: case ACT_FESTIVAL_LOG: case ACT_FESTIVAL_STOP:
    case ACT_FESTIVAL_CANCEL: case ACT_FESTIVAL_CLAIM: case ACT_FESTIVAL_STORAGE:
        project_action(g,&v,a);
        return;
    case ACT_CITY_PAGE:
        if (value == -1 && v.page) g->overview.page = v.page-1;
        else if (value == 1 && v.page+1 < v.pages) g->overview.page = v.page+1;
        else return;
        break;
    case ACT_CITY_TAB:
        if ((unsigned)value >= CITY_TABS) return;
        g->overview.tab = value;
        project_refresh(g);
        break;
    case ACT_CITY_LOCATIONS: {
        if ((unsigned)value >= STATION_COUNT || !city_second(g->city,value)) return;
        if (g->overview.tab == CITY_GROWTH) {
            int row = 0;
            while (row < v.count && v.items[row] != value) ++row;
            if (row == v.count) return;
        } else if ((!projects && g->overview.tab != CITY_DEMAND) || (unsigned)g->overview.dish >= FOOD_COUNT ||
                   recipes[g->overview.dish].station != (Station)value) return;
        locations(g->city,&v,0,value);
        g->overview.tab = CITY_SHOPS;
        g->overview.page = v.page;
        g->overview.dish_page = 0;
        g->overview.dish = -1;
        break;
    }
    case ACT_CITY_FILTER:
        if (g->overview.tab != CITY_DEMAND || (unsigned)value >= DEMAND_FILTERS ||
            (value == DEMAND_ASSIGNED && !counter_open(g->city))) return;
        g->overview.filter = value;
        g->overview.page = g->overview.dish_page = 0;
        break;
    case ACT_CITY_DISH:
        if ((projects ? g->overview.project != PROJECT_MENU : g->overview.tab != CITY_DEMAND) ||
            g->overview.dish >= 0) return;
        for (int i = 0; i < v.count; ++i) {
            if (v.items[i] != value) continue;
            g->overview.dish = value;
            g->overview.dish_page = v.page;
            g->overview.page = 0;
            turn_to_recipe(g,value);
            g->cue = CUE_TAP;
            return;
        }
        return;
    case ACT_CITY_DINER: case ACT_CITY_HOME:
        if ((!projects && g->overview.tab != CITY_DEMAND) || g->overview.dish < 0) return;
        for (int i = 0; i < v.count; ++i) {
            const Diner *d = v.diners+i;
            // Mouse-down and release must identify the same person even if
            // someone earlier in the list has just left or changed orders.
            if (value == (d->resident >= 0 ? -1-d->resident : (int)d->address)) {
                locate_diner(g,d,a.type == ACT_CITY_HOME);
                return;
            }
        }
        return;
    case ACT_CITY_SHOP: {
        if (projects || g->overview.tab == CITY_DEMAND || (unsigned)value >= STATION_COUNT ||
            chain_kind(value) < 0) return;
        for (int i = 0; i < v.count; ++i) {
            if (v.items[i] != value) continue;
            int kind = chain_kind(value);
            for (int j = 0; j < g->town.count; ++j) {
                if (g->town.objects[j].kind != kind) continue;
                story_action(g,(Action){ACT_FIND,kind});
                return;
            }
            story_action(g,(Action){ACT_BUILD,0});
            switch (value) {
            case JUICER: case FREEZER: case FRUIT: g->build_page = 1; break; // Places
            case SHAKE_BAR: g->build_page = 6; break; // Services
            case FLORIST: case PERFUMERY: g->build_page = GIFT_PAGE; break;
            default: break; // Bakery is on the main Build tab.
            }
            return;
        }
        return;
    }
    default: return;
    }
    g->message_time = 0;
    g->cue = CUE_TAP;
}
