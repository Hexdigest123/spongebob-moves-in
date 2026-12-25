#include "city_menu.h"
#include "core/counter.h"
#include "core/level.h"
#include "editor.h"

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

// Keep a whole chain on one page, regardless of purchase order. A shortcut
// can request the page containing a particular chain.
static void locations(const City *city, CityPage *v, size_t page, Station focus)
{
    _Static_assert((int)BRANCH_LIMIT <= CITY_ROWS,"A chain must fit on one page");
    int rows[BRANCH_LIMIT*SHOP_COUNT], start[SHOP_COUNT+1] = {0}, count = 0;
    v->pages = 1;
    for (int i = 0; i < SHOP_COUNT; ++i) {
        Station s = shops[i];
        int first = count;
        rows[count++] = s;
        for (int n = 2; n <= BRANCH_LIMIT; ++n) {
            const CityBranch *b = city_numbered(city,s,n);
            if (b) rows[count++] = STATION_COUNT+(int)(b-city_branch(city,0));
        }
        if (count-start[v->pages-1] > CITY_ROWS) start[v->pages++] = first;
        if (s == focus) page = v->pages-1;
    }
    start[v->pages] = count;
    v->page = page < v->pages ? page : v->pages-1;
    v->count = start[v->page+1]-start[v->page];
    for (int i = 0; i < v->count; ++i) v->items[i] = rows[start[v->page]+i];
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

    DemandFilter filter = g->overview.filter;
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

void city_menu_action(Game *g, Action a)
{
    if (!g->city || g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 ||
        day_housing_status(&g->day) != HOUSING_READY) return;
    if (a.type == ACT_CITY || a.type == ACT_GIFT_EXPANSION) {
        if (g->panel != BUILD_PANEL && g->panel != LEVEL_PANEL) return;
        size_t page = 0;
        if (a.type == ACT_GIFT_EXPANSION) {
            if ((unsigned)a.value >= (BRANCH_LIMIT-1)*STATION_COUNT) return;
            Station station = a.value%STATION_COUNT;
            int number = 2+a.value/STATION_COUNT;
            if (g->panel != BUILD_PANEL || g->build_page != GIFT_PAGE ||
                city_story(g->city) != &g->day || (station != FLORIST && station != PERFUMERY) ||
                city_numbered(g->city,station,number) ||
                (number > 2 && city_menu_offer(g,station,city_progress(g->city)) != number)) return;
            // Use the same shop order as Expansion so Back returns to Gifts
            // even if the shop rows are rearranged.
            size_t row = 0;
            while (row < SHOP_COUNT && shops[row] != station) ++row;
            if (row == SHOP_COUNT) return;
            page = row/CITY_ROWS;
        }
        g->overview.parent = g->panel;
        g->overview.tab = CITY_GROWTH;
        g->overview.page = page;
        g->overview.dish_page = 0;
        g->overview.dish = -1;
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
    // A home can open or a diner can collect a meal between press and release.
    // Once Build replaces Locate or Locations, discard the old shortcut.
    if (g->overview.tab == CITY_GROWTH && (a.type == ACT_CITY_SHOP || a.type == ACT_CITY_LOCATIONS)) {
        if ((unsigned)value >= STATION_COUNT || v.page != g->overview.page ||
            city_menu_offer(g,value,city_progress(g->city))) return;
        ActionType current = city_second(g->city,value) ? ACT_CITY_LOCATIONS : ACT_CITY_SHOP;
        if (a.type != current) return;
    }
    switch (a.type) {
    case ACT_CITY_PAGE:
        if (value == -1 && v.page) g->overview.page = v.page-1;
        else if (value == 1 && v.page+1 < v.pages) g->overview.page = v.page+1;
        else return;
        break;
    case ACT_CITY_TAB:
        if ((unsigned)value >= CITY_TABS) return;
        g->overview.tab = value;
        g->overview.page = g->overview.dish_page = 0;
        g->overview.dish = -1;
        break;
    case ACT_CITY_LOCATIONS: {
        if ((unsigned)value >= STATION_COUNT || !city_second(g->city,value)) return;
        if (g->overview.tab == CITY_GROWTH) {
            int row = 0;
            while (row < v.count && v.items[row] != value) ++row;
            if (row == v.count) return;
        } else if (g->overview.tab != CITY_DEMAND || (unsigned)g->overview.dish >= FOOD_COUNT ||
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
        if (g->overview.tab != CITY_DEMAND || g->overview.dish >= 0) return;
        for (int i = 0; i < v.count; ++i) {
            if (v.items[i] != value) continue;
            g->overview.dish = value;
            g->overview.dish_page = v.page;
            g->overview.page = 0;
            g->cue = CUE_TAP;
            return;
        }
        return;
    case ACT_CITY_DINER: case ACT_CITY_HOME:
        if (g->overview.tab != CITY_DEMAND || g->overview.dish < 0) return;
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
        if (g->overview.tab == CITY_DEMAND || (unsigned)value >= STATION_COUNT ||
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
