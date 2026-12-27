#include "city_menu.h"
#include "core/counter.h"
#include "core/level.h"
#include "render/civilian.h"
#include "ui/widgets.h"

#include <inttypes.h>

static void label(const Ui *ui, const char *s, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    ui_text(ui,f,s,(Vector2){x,y},ui_fit(f,s,size,width),ink);
}

static void strip(const Ui *ui, float top, float height, bool hot)
{
    if (!ui->draw) return;
    Rectangle box = {118,top,1044,height};
    DrawRectangleRounded(box,.28f,12,hot ? (Color){24,85,113,255} : UI_SEA);
    DrawRectangleRoundedLinesEx(box,.28f,12,3,hot ? UI_AQUA : UI_BARK);
}

static void meter(const Ui *ui, float x, uint64_t have, uint64_t want, const char *name)
{
    Color ink = have >= want ? UI_KELP : UI_HONEY;
    label(ui,TextFormat("%s   %" PRIu64 " / %" PRIu64,name,have,want),x,187,296,26,ink);
    Rectangle bar = {x-139,207,278,13};
    DrawRectangleRounded(bar,1,12,ColorAlpha(WHITE,.23f));
    if (have < want) bar.width *= (float)have/want;
    if (bar.width > 0) DrawRectangleRounded(bar,1,12,ink);
}

// The next purchase can still be a Story plot even after the last City goal.
// The tracker and Town progress use the same price and remaining goals.
const char *garden_goal(const Game *g)
{
    const FirstDay *d = &g->day;
    int plots = day_slots(d,FARM), price = city_plot_price(g->city,d);
    if (price) return TextFormat("Plot %d: %d coins",plots+1,price);
    if (plots == PLOT_COUNT+CITY_PLOTS) return TextFormat("All %d plots placed!",plots);
    int next = day_next_plot_wishes(d);
    if (next) return TextFormat("Plot %d: %d/%d wishes",plots+1,d->growth_orders,next);
    if (city_story(g->city) != d || day_housing_status(d) != HOUSING_READY) return NULL;
    CityProgress p = city_progress(g->city), goal = city_milestone(p,0).goal;
    int gain = city_plot_allowance(goal)-city_plot_allowance(p);
    return gain ? TextFormat("+%d plots: %d homes, %d meals",gain,(int)goal.homes,(int)goal.meals) : NULL;
}

static const char *goal_name(CityMilestone m)
{
    if (m.locations > BRANCH_LIMIT) return TextFormat("%" PRIu64 " of each shop (preview)",m.locations);
    if (m.station == STATION_COUNT) return TextFormat("%" PRIu64 " of each shop",m.locations);
    return TextFormat("%s 2",chain_name(m.station));
}

static const char *goal_gains(CityMilestone m, CityProgress from)
{
    int plots = city_plot_allowance(m.goal)-city_plot_allowance(from);
    int trees = city_tree_allowance(m.goal)-city_tree_allowance(from);
    int pots = city_pot_allowance(m.goal)-city_pot_allowance(from);
    if (!plots && !trees && !pots) return "Choose any eligible chain";
    if (!trees && !pots) return TextFormat("+%d plots",plots);
    return TextFormat("+%d plots, +%d trees, +%d pots",plots,trees,pots);
}

static void milestones(const Ui *ui, CityProgress p)
{
    if (!ui->draw) return;
    CityMilestone next = city_milestone(p,0), later = city_milestone(p,1);
    strip(ui,166,68,false);
    if (next.locations <= BRANCH_LIMIT) {
        label(ui,TextFormat("Next: %s",goal_name(next)),311,183,336,25,UI_AQUA);
        label(ui,goal_gains(next,p),311,215,345,28,UI_CREAM);
    } else {
        label(ui,"Future expansion",311,183,336,25,UI_AQUA);
        label(ui,goal_name(next),311,215,345,28,UI_CREAM);
    }
    meter(ui,661,p.homes,next.goal.homes,"Occupied homes");
    meter(ui,990,p.meals,next.goal.meals,"Civilian meals");
    bool preview = later.locations > BRANCH_LIMIT;
    label(ui,TextFormat("Then: %s",goal_name(later)),377,preview ? 257 : 247,506,22,UI_CREAM);
    if (!preview) label(ui,goal_gains(later,next.goal),377,270,506,22,UI_CREAM);
    label(ui,TextFormat("%" PRIu64 " occupied homes   /   %" PRIu64 " civilian meals",
          later.goal.homes,later.goal.meals),377,preview ? 283 : 293,506,22,UI_CREAM);
    const Game *g = ui->game;
    int plots = day_slots(&g->day,FARM), story = day_plot_limit(&g->day), extra = city_plot_allowance(p);
    int price = city_plot_price(g->city,&g->day), wishes = day_next_plot_wishes(&g->day);
    const char *hint = price ? TextFormat("Plot %d: %d coins",plots+1,price) :
                       plots == PLOT_COUNT+CITY_PLOTS ? TextFormat("All %d plots placed!",plots) :
                       wishes ? TextFormat("+1 at %d Story wishes",wishes) :
                       TextFormat("%d coins per City plot",CITY_PLOT_PRICE);
    label(ui,TextFormat("Plots: %d Story + %d City  /  %s",story,extra,hint),903,247,506,22,UI_CREAM);
    int trees = city_tree_allowance(p);
    const char *orchard = day_built(&g->day,MARKET_LOT) ?
        TextFormat("Trees: %d Story + %d City  /  %d of %d planted",STORY_TREES,trees,
                   day_trees(&g->day,-1),STORY_TREES+trees) :
        TextFormat("Open Barg'N-Mart for up to %d trees",STORY_TREES+trees);
    label(ui,orchard,903,270,506,22,UI_CREAM);
    int paid = city_pot_allowance(p), pots = day_slots(&g->day,POTS);
    const char *gifts;
    if (!day_built(&g->day,FLOWER_LOT))
        gifts = TextFormat("%s the Flower Shop for up to %d pots",
                           day_placed(&g->day,FLOWER_LOT) ? "Finish" : "Open",POT_COUNT+paid);
    else if (paid)
        gifts = TextFormat("Pots: %d free + %d at %d coins  /  %d of %d placed",
                           POT_COUNT,paid,CITY_POT_PRICE,pots,POT_COUNT+paid);
    else gifts = TextFormat("Pots: %d of %d free pots placed",pots,POT_COUNT);
    label(ui,gifts,903,293,506,22,UI_CREAM);
}

static int shop_index(const Game *g, int kind)
{
    for (int i = 0; i < g->town.count; ++i)
        if (g->town.objects[i].kind == kind) return i;
    return -1;
}

static const char *build_tab(Station s)
{
    switch (s) {
    case JUICER: case FREEZER: case FRUIT: return "Places";
    case SHAKE_BAR: return "Services";
    case FLORIST: case PERFUMERY: return "Gifts";
    default: return "Build";
    }
}

static const char *ordinal(int n)
{
    const char *suffix = "th";
    if (n%100 < 11 || n%100 > 13) {
        if (n%10 == 1) suffix = "st";
        if (n%10 == 2) suffix = "nd";
        if (n%10 == 3) suffix = "rd";
    }
    return TextFormat("%d%s",n,suffix);
}

static void growth_row(Ui *ui, Station s, CityProgress p, float y)
{
    const Game *g = ui->game;
    int kind = chain_kind(s);
    int open = city_locations(g->city,s,false), built = city_locations(g->city,s,true);
    uint64_t allowed = city_allowance(p,s);
    CityProgress target = chain_goal(s,allowed+1);
    int price = branch_price(s);
    int offer = city_menu_offer(g,s,p);
    bool busy = offer && !city_work_slots(g->city,&g->day);
    bool afford = g->day.kitchen.coins >= price;
    strip(ui,y-32,64,false);
    if (ui->draw) {
        if (offer && s == GRILL) ui_grill_image(ui,offer,0,false,(Rectangle){134,y-27,69,54});
        else ui_image(ui,ui->art->objects[kind],(Rectangle){134,y-27,69,54},WHITE,true);
        label(ui,offer ? TextFormat("%s %d",chain_name(s),offer) : chain_name(s),314,y,211,27,UI_CREAM);
        if (built > open) {
            label(ui,TextFormat("%d open",open),505,y-12,158,22,UI_KELP);
            label(ui,TextFormat("%d building",built-open),505,y+12,158,21,UI_HONEY);
        } else label(ui,open ? TextFormat("%d open",open) : "Original needed",505,y,158,23,
                     open ? UI_KELP : UI_HONEY);
        bool future = allowed > BRANCH_LIMIT;
        label(ui,TextFormat("%d allowed",future ? BRANCH_LIMIT : (int)allowed),
              662,y-(future ? 12 : 0),142,24,allowed > 1 ? UI_HONEY : UI_CREAM);
        if (future) label(ui,TextFormat("%d+ preview",BRANCH_LIMIT+1),662,y+13,142,20,UI_AQUA);
        if (offer) {
            Footprint f = footprints[kind];
            label(ui,TextFormat("%d coins / %s",price,branch_capacity_label(s)),
                  858,y-13,222,22,UI_HONEY);
            label(ui,TextFormat("%dx%d   /   %s",f.w,f.h,ui_countdown(ui_job_eta(g,branch_duration(s)))),
                  858,y+12,222,21,UI_CREAM);
        } else if (!open && allowed >= 2) {
            const char *step = s == PERFUMERY && !day_built(&g->day,FIRST_POT) ?
                               "Place a free pot first" : "Open the original first";
            label(ui,step,858,y-13,222,21,UI_HONEY);
            label(ui,built ? "Finish construction" : TextFormat("Use the %s tab",build_tab(s)),
                  858,y+12,222,21,UI_CREAM);
        } else if (allowed < BRANCH_LIMIT) {
            label(ui,TextFormat("%s: %" PRIu64 "/%" PRIu64 " homes",ordinal((int)allowed+1),p.homes,target.homes),
                  858,y-13,222,21,UI_AQUA);
            label(ui,TextFormat("%" PRIu64 "/%" PRIu64 " meals",p.meals,target.meals),858,y+12,222,21,UI_CREAM);
        } else {
            label(ui,TextFormat("Preview: %" PRIu64 " homes",target.homes),858,y-13,222,21,UI_AQUA);
            label(ui,TextFormat("%" PRIu64 " meals",target.meals),858,y+12,222,21,UI_CREAM);
        }
    }
    if (offer)
        ui_bar_button(ui,UI_GREEN,(Rectangle){981,y-27,165,54},
                      busy ? "2 jobs busy" : !afford ? "Need coins" : TextFormat("Build %s",ordinal(offer)),
                      (Action){ACT_BRANCH_BUILD,branch_offer_key(s,offer)},afford && !busy);
    else ui_bar_button(ui,UI_BLUE,(Rectangle){981,y-27,165,54},
                       built > 1 ? "Locations" : built ? (open ? "Locate" : "Find site") :
                       build_tab(s),
                       (Action){built > 1 ? ACT_CITY_LOCATIONS : ACT_CITY_SHOP,s},true);
}

static void shop_row(Ui *ui, int item, float y)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const CityBranch *b = item < STATION_COUNT ? NULL : city_branch(g->city,item-STATION_COUNT);
    Station s = b ? b->station : (Station)item;
    int kind = chain_kind(s), index = shop_index(g,kind);
    bool open = b ? !b->construction && !b->opening : chain_open(d,s);
    strip(ui,y-43,86,false);
    if (ui->draw) {
        int number = b ? b->number : 1;
        int counter = counter_index(s,number);
        Rectangle image = {132,y-36,92,72};
        if (b && s == GRILL) ui_grill_image(ui,number,b->facing,b->opening,image);
        else ui_facing_image(ui,kind,b ? b->facing : 0,image,WHITE);
        label(ui,counter ? counter_title(g->city,counter) :
              city_second(g->city,s) ? TextFormat("%s %d",chain_name(s),number) : chain_name(s),
              344,y-15,230,27,UI_HONEY);
        if (b || index >= 0) {
            Object o = b ? (Object){kind,b->at.x,b->at.y} : g->town.objects[index];
            label(ui,TextFormat("Tile %d, %d",o.x+1,o.y+1),344,y+16,230,22,UI_AQUA);
        } else label(ui,"Original needed",344,y+16,220,23,UI_AQUA);
        if (open) {
            int slots = b ? b->slots : day_slots(d,s);
            int boost = b ? b->boost : d->boost[s];
            for (int i = 0; i < slots; ++i) {
                Job j = b ? b->jobs[i] : d->kitchen.jobs[job_slot(s,i)];
                float x = 651+(i-(slots-1)*.5f)*51;
                DrawCircleV((Vector2){x,y-9},21,ColorAlpha(WHITE,.17f));
                if (j.food < 0) continue;
                ui_image(ui,ui->art->food[j.food],(Rectangle){x-19,y-28,38,38},WHITE,false);
                bool full = !j.ticks && !city_batch_fits(g->city,d,j.food);
                int eta = production_eta(boost,j.ticks,g->fast);
                label(ui,j.ticks ? ui_countdown(ui_job_eta(g,eta)) : full ? "Full" : "Ready",
                      x,y+24,46,19,j.ticks ? UI_CREAM : full ? UI_CORAL : UI_KELP);
            }
            bool serving = counter && counter_location(g->city,counter);
            const char *unit = s == FREEZER ? (slots == 1 ? "freezer" : "freezers") :
                               s == JUICER ? "presses" : s == OVEN ? "ovens" :
                               s == SHAKE_BAR ? "blenders" : slots == 1 ? "slot" : "slots";
            label(ui,TextFormat("%d %s",slots,unit),906,y-(serving ? 25 : 15),128,24,UI_CREAM);
            label(ui,boost ? TextFormat("2x  %s",ui_countdown(boost)) : "No boost",
                  906,y+(serving ? 0 : 15),133,22,boost ? UI_KELP : UI_AQUA);
            if (serving) {
                int stocked = counter_count(g->city,counter,-1);
                label(ui,TextFormat("Stocked %d/%d",stocked,COUNTER_SIZE),906,y+25,133,21,UI_HONEY);
            }
        } else {
            int left = b ? site_eta(g,b->construction,branch_target(s,number)) : 0;
            label(ui,b && b->opening ? "Grand Opening! Click the restaurant to start." :
                  b && city_work_queued(g->city,d,&b->construction) ? "Waiting for a worker" :
                  b ? TextFormat("Building   /   %s left",ui_countdown(left)) :
                  index >= 0 ? "Under construction" : TextFormat("Open the original in %s.",build_tab(s)),
                  721,y,461,24,UI_CREAM);
        }
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){981,y-28,165,56},
                  b || index >= 0 ? "Locate" : build_tab(s),
                  b ? (Action){ACT_BRANCH_FIND,item-STATION_COUNT} : (Action){ACT_CITY_SHOP,s},true);
}

static void locations(Ui *ui, const CityPage *v)
{
    const City *city = ui->game->city;
    const int last = v->count ? v->items[v->count-1] : -1;
    const CityBranch *b = last >= STATION_COUNT ? city_branch(city,last-STATION_COUNT) : NULL;
    bool more = b && city_numbered(city,b->station,b->number+1);
    label(ui,"Locate a shop, then click it on the map to manage its jobs.",
          more ? 477 : 640,190,more ? 705 : 1018,26,UI_CREAM);
    if (more)
        ui_bar_button(ui,UI_BLUE,(Rectangle){849,163,305,48},
                      TextFormat("Next: %s %d  >",chain_name(b->station),b->number+1),
                      (Action){ACT_CITY_PAGE,1},true);
    for (int i = 0; i < v->count; ++i) shop_row(ui,v->items[i],258+94*i);
}

static void demand_figures(const Ui *ui, bool counters, const DishDemand *d, float y)
{
    if (!ui->draw) return;
    const DishDemand empty = {0};
    bool header = !d;
    if (header) d = &empty;
    int pantry = counters ? 708 : 604, spare = counters ? 777 : 706;
    const struct { const char *name; size_t value; int x; Color ink; } columns[] = {
        {counters ? "Waiting" : "Wanted",d->wanted,counters ? 470 : 486,UI_CREAM},
        {"Assigned",d->assigned,counters ? 562 : 0,UI_HONEY},
        {"Held",d->held,counters ? 640 : 0,UI_HONEY},
        {"Pantry",d->stock,pantry,UI_CREAM},
        {"Free",d->spare,spare,UI_KELP},
        {"Collect",d->ready,counters ? 853 : 817,UI_HONEY},
        {"Cooking",d->cooking,counters ? 947 : 928,UI_AQUA},
        {"To make",d->make,1040,d->make ? UI_CORAL : UI_CREAM}
    };
    for (size_t i = 0; i < sizeof columns/sizeof columns[0]; ++i) {
        if (!columns[i].x) continue;
        bool split = d->reserved && (columns[i].x == pantry || columns[i].x == spare);
        label(ui,header ? columns[i].name : TextFormat("%zu",columns[i].value),
              columns[i].x,y-(split ? 10 : 0),counters ? 80 : 96,
              header ? 23 : 30,header ? UI_CREAM : columns[i].ink);
    }
    if (d->reserved)
        label(ui,TextFormat(d->reserved > d->stock ? "%d for Story" : "%d reserved",d->reserved),
              (pantry+spare)/2,y+16,134,20,UI_HONEY);
}

static void demand_row(Ui *ui, int food, const DishDemand *d, float y, bool counters)
{
    Rectangle box = {118,y-34,1044,68};
    bool hot = ui_hover(ui,box);
    if (hot) ui->act = (Action){ACT_CITY_DISH,food};
    strip(ui,box.y,box.height,hot);
    if (!ui->draw) return;
    ui_image(ui,ui->art->food[food],(Rectangle){136,y-27,60,54},WHITE,true);
    label(ui,recipes[food].name,312,y-12,225,26,UI_CREAM);
    label(ui,catalog[recipe_source(food)].name,312,y+15,224,20,UI_AQUA);
    demand_figures(ui,counters,d,y);
    label(ui,">",1115,y,32,31,UI_HONEY);
}

static void diner_row(Ui *ui, const Diner *d, float y)
{
    const Game *g = ui->game;
    const CityHome *h = d->fish ? city_address(g->city,d->fish) : NULL;
    if (!h && (unsigned)d->resident >= RESIDENT_COUNT) return;
    int key = h ? (int)d->address : -1-d->resident;
    strip(ui,y-29,58,false);
    if (ui->draw) {
        if (h) draw_civilian_portrait(ui->art,h,g->clock,(Vector2){171,y-.5f},58,53);
        else ui_image(ui,ui_person(ui,d->resident),(Rectangle){145,y-25,52,50},WHITE,true);
        const Festival *f = g->overview.tab == CITY_PROJECTS ? festival_active(g->city) : NULL;
        if (f && festival_progress(f).diners >= FESTIVAL_DINERS) f = NULL;
        bool seen = false;
        if (f) for (int i = 0; i < f->count; ++i) seen |= f->log[i].fish == d->fish;
        label(ui,h ? city_first_name(h->name) : resident_names[d->resident],326,y-(f ? 11 : 0),239,28,UI_CREAM);
        if (f) label(ui,seen ? "Already served" : "New diner",326,y+13,228,20,seen ? UI_AQUA : UI_KELP);
        label(ui,h ? TextFormat("House %zu",d->address) : "Story",535,y-(d->counter ? 12 : 0),159,24,UI_AQUA);
        if (d->counter) label(ui,counter_title(g->city,d->counter),535,y+12,167,21,UI_KELP);
        label(ui,d->ticks < 0 ? "No timer" : ui_countdown(d->ticks),702,y,141,25,
              d->ticks >= 0 && d->ticks <= 30*SIM_HZ ? UI_CORAL : UI_HONEY);
    }
    if (h) ui_bar_button(ui,UI_BLUE,(Rectangle){789,y-25,168,50},"Find home",(Action){ACT_CITY_HOME,key},true);
    ui_bar_button(ui,UI_GREEN,(Rectangle){965,y-25,178,50},"Follow",(Action){ACT_CITY_DINER,key},true);
}

static void supplier_button(Ui *ui, int food, Rectangle box)
{
    const City *city = ui->game->city;
    Action target = ui_producer_target(ui->game,food,NULL);
    const CityBranch *b = target.type == ACT_BRANCH_FIND ? city_branch(city,target.value) : NULL;
    const char *name = catalog[recipe_source(food)].name;
    bool numbered = !orchard_only(food) && city_second(city,recipes[food].station);
    ui_bar_button(ui,UI_BLUE,box,numbered ? TextFormat("Find %s %d",name,b ? b->number : 1) :
                  TextFormat("Find %s",name),target,true);
}

static void dish_header(Ui *ui, int food, const DishDemand *d)
{
    strip(ui,226,88,false);
    if (ui->draw) {
        ui_image(ui,ui->art->food[food],(Rectangle){133,238,75,64},WHITE,true);
        label(ui,recipes[food].name,349,252,268,28,UI_HONEY);
        label(ui,d->assigned ? TextFormat("%zu waiting   /   %zu assigned",d->wanted,d->assigned) :
              TextFormat("%zu wanted   /   %zu short",d->wanted,d->missing),349,287,267,22,UI_CREAM);
        label(ui,d->assigned ? TextFormat("%zu short   /   %zu to make   /   %d of %d slots busy",
                                         d->missing,d->make,d->active,d->slots) :
              TextFormat("%zu to make    /    %d of %d slots busy",d->make,d->active,d->slots),
              697,d->reserved ? 244 : 252,404,24,UI_CREAM);
        if (d->reserved)
            label(ui,TextFormat(d->reserved > d->stock ? "Pantry: %d   /   Story needs %d   /   %d free" :
                                "Pantry: %d   /   %d reserved for Story   /   %d free",d->stock,d->reserved,d->spare),
                  697,270,404,21,UI_HONEY);
        const char *hint = !d->wanted && d->assigned ?
            (d->reserved ? TextFormat("%d held at counters",d->held) :
                           TextFormat("%d held at counters   /   %d free",d->held,d->spare)) :
            !d->wanted ? "No matching orders" :
            d->shortage && (unsigned)d->ingredient < FOOD_COUNT ?
            TextFormat("%s: need %zu more",recipes[d->ingredient].name,d->shortage) :
            d->ready ? TextFormat("%d ready for collection",d->ready) :
            d->make ? "Ingredients in stock" : d->missing ? "Already cooking" : "In the pantry";
        label(ui,hint,697,d->reserved ? 295 : 286,404,23,d->shortage ? UI_CORAL : UI_KELP);
    }
    int source = recipe_source(food);
    // Include pickups across all diner pages, even when the original has none.
    if (d->assigned && !d->wanted) {
        const City *city = ui->game->city;
        Station station = recipes[food].station;
        Rectangle box = {923,242,224,56};
        int pickup = 0;
        for (int n = 1; n <= BRANCH_LIMIT; ++n) {
            int index = counter_index(station,n);
            if (!counter_claimed(city,index,food) || !counter_location(city,index)) continue;
            if (pickup) {
                ui_bar_button(ui,UI_BLUE,box,city_numbered(city,station,3) ? "Locations" : "Both locations",
                              (Action){ACT_CITY_LOCATIONS,station},true);
                return;
            }
            pickup = index;
        }
        if (!pickup) return;
        const CityBranch *branch = city_location(city,counter_location(city,pickup));
        ui_bar_button(ui,UI_BLUE,box,TextFormat("Find %s",counter_title(city,pickup)),
                      branch ? (Action){ACT_BRANCH_FIND,(int)(branch-city_branch(city,0))} :
                               (Action){ACT_FIND,source},true);
        return;
    }
    int supplier = d->shortage && (unsigned)d->ingredient < FOOD_COUNT ? (int)recipe_source(d->ingredient) : source;
    Rectangle locate = supplier == source ? (Rectangle){923,242,224,56} : (Rectangle){923,232,224,38};
    supplier_button(ui,food,locate);
    if (supplier != source)
        supplier_button(ui,d->ingredient,(Rectangle){923,271,224,38});
}

static void show_diners(Ui *ui, const CityPage *v)
{
    int dish = ui->game->overview.dish;
    dish_header(ui,dish,&v->demand.dish[dish]);
    for (int i = 0; i < v->count; ++i) diner_row(ui,v->diners+i,356+66*i);
}

static void demand(Ui *ui, const CityPage *v)
{
    const Game *g = ui->game;
    int dish = g->overview.dish;
    static const char *const filters[] = {"All","Story","Civilians","Ready to serve","Assigned"};
    bool counters = counter_open(g->city);
    int count = counters ? DEMAND_FILTERS : DEMAND_ASSIGNED;
    int step = 1000/count;
    for (int i = 0; i < count; ++i)
        ui_bar_button(ui,i == g->overview.filter ? UI_GREEN : UI_PLANK,
                      (Rectangle){142+step*i,162,step-6,53},filters[i],(Action){ACT_CITY_FILTER,i},true);
    if (dish < 0) {
        label(ui,"Choose a dish",271,248,260,26,UI_CREAM);
        demand_figures(ui,counters,NULL,248);
        for (int i = 0; i < v->count; ++i)
            demand_row(ui,v->items[i],&v->demand.dish[v->items[i]],305+i*79,counters);
    } else show_diners(ui,v);
    if (!v->count)
        label(ui,g->overview.filter == DEMAND_READY ? "No current wishes match your available food." :
              g->overview.filter == DEMAND_ASSIGNED && dish >= 0 ? "No counter pickups for this dish." :
              g->overview.filter == DEMAND_ASSIGNED ? "No diners are assigned to a counter." :
              "No current wishes here.",640,430,955,33,UI_CREAM);
}

static void festival_goal(const Ui *ui, const char *name, int have, int need, float y)
{
    if (!ui->draw) return;
    Color color = have >= need ? UI_KELP : UI_HONEY;
    label(ui,name,247,y,202,26,UI_CREAM);
    label(ui,TextFormat("%d / %d",have,need),437,y,115,28,color);
    Rectangle r = {156,y+21,333,10};
    DrawRectangleRounded(r,1,8,ColorAlpha(WHITE,.24f));
    if (have < need) r.width *= (float)have/need;
    if (r.width > 0) DrawRectangleRounded(r,1,8,color);
}

static void festival_dish(Ui *ui, int food, const DishDemand *d, bool counted, bool featured, float y)
{
    Rectangle box = {540,y-32,623,64};
    bool hot = ui_hover(ui,box);
    if (hot) ui->act = (Action){ACT_CITY_DISH,food};
    if (!ui->draw) return;
    DrawRectangleRounded(box,.27f,10,hot ? (Color){24,85,113,255} : UI_SEA);
    DrawRectangleRoundedLinesEx(box,.27f,10,3,hot ? UI_AQUA : counted ? UI_KELP : UI_BARK);
    ui_image(ui,ui->art->food[food],(Rectangle){551,y-25,58,50},WHITE,true);
    bool extra = counted || featured;
    label(ui,recipes[food].name,720,y-(extra ? 11 : 0),207,25,UI_CREAM);
    if (extra) label(ui,counted ? "Served" : "Suggested",720,y+14,203,20,counted ? UI_KELP : UI_HONEY);
    label(ui,TextFormat("%zu",d->civilians),884,y,78,27,d->civilians ? UI_HONEY : UI_CREAM);
    bool reserved = civilian_reserved(&ui->game->day,food);
    label(ui,reserved ? "Reserved" : TextFormat("%d",d->stock),982,y,93,26,reserved ? UI_CORAL : UI_KELP);
    label(ui,TextFormat("%d",d->held),1083,y,78,26,UI_AQUA);
    label(ui,">",1138,y,27,30,UI_CREAM);
}

static void festival_log(Ui *ui, const CityPage *v)
{
    if (!ui->draw) return;
    label(ui,"Festival servings",640,193,977,34,UI_CREAM);
    for (int i = 0; i < v->count; ++i) {
        int index = v->items[i];
        FestivalMeal meal = v->festival.log[index];
        const CityHome *h = city_address(ui->game->city,meal.fish);
        if (!h) continue;
        float y = 266+90*i;
        strip(ui,y-40,80,false);
        label(ui,TextFormat("#%d",index+1),173,y,80,27,UI_HONEY);
        draw_civilian_portrait(ui->art,h,ui->game->clock,(Vector2){254,y},75,70);
        label(ui,city_first_name(h->name),421,y,229,29,UI_CREAM);
        label(ui,TextFormat("House %zu",(size_t)(h-city_home(ui->game->city,0))+1),659,y,205,24,UI_AQUA);
        ui_image(ui,ui->art->food[meal.food],(Rectangle){796,y-31,68,62},WHITE,true);
        label(ui,recipes[meal.food].name,1006,y,259,27,UI_KELP);
    }
}

static void festival_locked(const Ui *ui)
{
    if (!ui->draw) return;
    CityProgress progress = city_progress(ui->game->city);
    strip(ui,189,369,false);
    ui_image(ui,ui->art->objects[FESTIVAL_PENNANTS],(Rectangle){175,220,237,292},WHITE,true);
    label(ui,"Neighborhood Food Festival",791,244,684,42,UI_HONEY);
    label(ui,"Serve civilian wishes to earn Festival Pennants.",791,300,685,27,UI_CREAM);
    label(ui,TextFormat("%" PRIu64 " / %d occupied homes",progress.homes,FESTIVAL_HOMES),
          791,369,678,32,progress.homes >= FESTIVAL_HOMES ? UI_KELP : UI_AQUA);
    label(ui,TextFormat("%" PRIu64 " / %d civilian meals",progress.meals,FESTIVAL_SERVED),
          791,415,678,32,progress.meals >= FESTIVAL_SERVED ? UI_KELP : UI_AQUA);
    label(ui,"Optional   /   Free to host   /   No deadline",791,495,671,25,UI_CREAM);
}

static void projects(Ui *ui, const CityPage *v)
{
    const Game *g = ui->game;
    const Festival *f = &v->festival;
    if (!f->eligible) {
        festival_locked(ui);
        return;
    }
    if (g->overview.dish >= 0) {
        label(ui,"Festival menu   /   Civilian wishes",640,191,940,32,UI_CREAM);
        show_diners(ui,v);
        if (!v->count)
            label(ui,"No one is asking for this dish right now.",640,429,934,29,UI_CREAM);
        return;
    }
    if (g->overview.project == PROJECT_LOG) {
        festival_log(ui,v);
        return;
    }
    int serial = g->overview.project_serial;
    bool active = festival_active(g->city) != NULL;
    FestivalProgress p = festival_progress(f);
    if (g->overview.project == PROJECT_CANCEL) {
        strip(ui,198,347,false);
        label(ui,p.complete ? "Festival complete!" : "End this festival early?",640,265,916,43,UI_HONEY);
        label(ui,p.complete ? "A counter finished the last order. Your prize is ready!" :
              "Your festival goals will reset. You can start again for free.",640,335,942,29,UI_CREAM);
        label(ui,"You keep all meal rewards and city progress.",640,382,918,28,UI_AQUA);
        ui_bar_button(ui,UI_GREEN,(Rectangle){p.complete ? 479 : 288,434,322,71},p.complete ? "View prize" : "Keep hosting",
                      (Action){ACT_CLOSE,0},true);
        if (!p.complete) ui_bar_button(ui,UI_RED,(Rectangle){670,434,322,71},"End festival",
                                       (Action){ACT_FESTIVAL_CANCEL,serial},true);
        return;
    }
    strip(ui,170,98,false);
    if (ui->draw) {
        ui_image(ui,ui->art->objects[FESTIVAL_PENNANTS],(Rectangle){141,175,84,86},WHITE,true);
        label(ui,p.complete ? "Festival complete!" : "Neighborhood Food Festival",517,201,562,36,UI_HONEY);
        label(ui,p.complete ? "Your Festival Pennants are ready for storage." :
              "Earn Festival Pennants   /   Free   /   No deadline",517,241,563,24,UI_CREAM);
    }
    if (!active || p.complete)
        ui_bar_button(ui,UI_GREEN,(Rectangle){836,185,305,68},active ? "Claim pennants" : "Host festival",
                      (Action){active ? ACT_FESTIVAL_CLAIM : ACT_FESTIVAL_ACCEPT,serial},true);
    else ui_bar_button(ui,UI_BLUE,(Rectangle){836,185,305,68},"Servings",
                       (Action){ACT_FESTIVAL_LOG,serial},f->count > 0);

    if (ui->draw) {
        Rectangle box = {118,284,406,297};
        DrawRectangleRounded(box,.08f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(box,.08f,12,3,UI_BARK);
        festival_goal(ui,"Meals",p.meals,FESTIVAL_MEALS,315);
        festival_goal(ui,"Different diners",p.diners,FESTIVAL_DINERS,377);
        festival_goal(ui,"Different dishes",p.dishes,f->dish_goal,439);
        bool counters = counter_open(g->city);
        label(ui,counters ? "Hand deliveries and pickups count." : "Serve civilian wishes by hand.",
              321,499,367,22,UI_AQUA);
        if (!active) label(ui,TextFormat("Serve at least %d different dishes.",f->dish_goal),
                           321,538,369,22,UI_CREAM);
        label(ui,"Choose a dish",681,300,251,26,UI_CREAM);
        label(ui,"Diners",884,300,91,23,UI_CREAM);
        label(ui,"Pantry",982,300,91,23,UI_CREAM);
        label(ui,"Held",1083,300,93,23,UI_CREAM);
    }
    if (active) ui_bar_button(ui,p.complete ? UI_BLUE : UI_PLANK,(Rectangle){166,521,313,51},
                              p.complete ? "Servings" : "Cancel festival",
                              (Action){p.complete ? ACT_FESTIVAL_LOG : ACT_FESTIVAL_STOP,serial},true);
    for (int i = 0; i < v->count; ++i) {
        int food = v->items[i];
        festival_dish(ui,food,&v->demand.dish[food],(p.foods & (UINT64_C(1)<<food)) != 0,
                      food == f->featured,350+68*i);
    }
}

void city_panel(Ui *ui)
{
    const Game *g = ui->game;
    CityPage v;
    city_menu_page(g,&v);
    int tab = g->overview.tab;
    ui_panel(ui,(Rectangle){77,51,1126,630});
    ui_plank(ui,(Rectangle){438,17,404,82});
    label(ui,"City",640,tab == CITY_GROWTH ? 43 : 56,340,tab == CITY_GROWTH ? 38 : 46,UI_CREAM);
    if (tab == CITY_GROWTH) {
        label(ui,TextFormat("%d Story residents",day_population(&g->day)),640,77,340,23,UI_CREAM);
        int plots = day_slots(&g->day,FARM), capacity = city_plot_limit(g->city,&g->day);
        int limit = city_pot_limit(g->city,&g->day);
        bool pots = limit > POT_COUNT;
        if (pots)
            ui_bar_button(ui,UI_GREEN,(Rectangle){284,61,146,41},
                          TextFormat("Pots %d/%d",day_slots(&g->day,POTS),limit),(Action){ACT_BUILD,GIFT_PAGE},true);
        if (plots < capacity && city_plot_price(g->city,&g->day))
            ui_bar_button(ui,UI_GREEN,(Rectangle){128,61,pots ? 155 : 282,41},
                          TextFormat(pots ? "Plots %d/%d" : "Build plots   %d / %d",plots,capacity),
                          (Action){ACT_BUILD,0},true);
        else label(ui,TextFormat(pots ? "Plots %d/%d" : "Garden plots   %d / %d",plots,capacity),
                   pots ? 205 : 261,83,pots ? 153 : 292,26,UI_CREAM);
    } else if (tab == CITY_PROJECTS) {
        uint64_t homes = city_progress(g->city).homes;
        label(ui,TextFormat("%" PRIu64 " civilian home%s",homes,homes == 1 ? "" : "s"),261,83,292,26,UI_CREAM);
    } else if (tab == CITY_DEMAND && (unsigned)g->overview.dish < FOOD_COUNT) {
        int food = g->overview.dish;
        ShopDemand total = shop_demand(&v.demand,food);
        label(ui,TextFormat("%s   /   All dishes",catalog[recipe_source(food)].name),270,66,300,23,UI_HONEY);
        label(ui,TextFormat("%zu waiting   /   %zu assigned",total.waiting,total.assigned),270,90,300,22,UI_CREAM);
    } else label(ui,TextFormat("%d Story residents",day_population(&g->day)),261,83,292,26,UI_CREAM);
    bool orchard = tab == CITY_GROWTH && city_orchard_capacity(g->city,&g->day) > STORY_TREES;
    if (orchard)
        ui_bar_button(ui,UI_GREEN,(Rectangle){848,61,132,41},"Orchard",(Action){ACT_BUILD,ORCHARD_PAGE},true);
    label(ui,TextFormat("%d coins",g->day.kitchen.coins),orchard ? 1060 : 995,83,orchard ? 148 : 261,27,UI_HONEY);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1182,67},82,NULL,(Action){ACT_CLOSE,0},true);
    static const char *const tabs[] = {"Expansion","Live wishes","Locations","Projects"};
    const Festival *round = festival_active(g->city);
    const char *projects_tab = tabs[CITY_PROJECTS];
    if (festival_progress(round).complete) projects_tab = "Projects  !";
    else if (ui->draw && tab != CITY_PROJECTS && !round && !city_pennant_count(g->city)) {
        CityProgress p = city_progress(g->city);
        if (p.homes >= FESTIVAL_HOMES && p.meals >= FESTIVAL_SERVED) projects_tab = "Projects: Festival";
    }
    for (int i = 0; i < CITY_TABS; ++i)
        ui_bar_button(ui,i == tab ? UI_GREEN : UI_BLUE,(Rectangle){120+262*i,104,254,54},
                      i == CITY_PROJECTS ? projects_tab : tabs[i],
                      (Action){ACT_CITY_TAB,i},true);
    if (tab == CITY_GROWTH) {
        CityProgress p = city_progress(g->city);
        milestones(ui,p);
        for (int i = 0; i < v.count; ++i) growth_row(ui,v.items[i],p,340+72*i);
    } else if (tab == CITY_SHOPS) locations(ui,&v);
    else if (tab == CITY_PROJECTS) projects(ui,&v);
    else demand(ui,&v);
    bool project = tab == CITY_PROJECTS;
    bool detail = project && (g->overview.project != PROJECT_MENU || g->overview.dish >= 0);
    ui_bar_button(ui,UI_PLANK,(Rectangle){130,598,235,58},detail ? "Festival" : g->overview.dish >= 0 ? "All dishes" : "Back",
                  (Action){ACT_CLOSE,0},true);
    if (v.pages > 1) {
        ui_bar_button(ui,UI_BLUE,(Rectangle){456,598,85,58},"<",(Action){ACT_CITY_PAGE,-1},v.page>0);
        label(ui,TextFormat("%zu / %zu",v.page+1,v.pages),640,626,188,26,UI_CREAM);
        ui_bar_button(ui,UI_BLUE,(Rectangle){739,598,85,58},">",(Action){ACT_CITY_PAGE,1},v.page+1<v.pages);
    }
    if (project && !detail && stored_pennants(g))
        ui_bar_button(ui,UI_BLUE,(Rectangle){910,598,240,58},"Storage",(Action){ACT_FESTIVAL_STORAGE,g->overview.project_serial},true);
    else ui_bar_button(ui,UI_BLUE,(Rectangle){910,598,240,58},"Civilian homes",(Action){ACT_HOUSES,0},true);
}
