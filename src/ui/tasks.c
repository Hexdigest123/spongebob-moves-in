#include "ui/widgets.h"
#include "core/demand.h"
#include "core/level.h"
#include "core/quests.h"

#include <stdio.h>
#include <string.h>

typedef enum { MOVE_IN, PREP, NEIGHBOR, DELIVERY, BREAD, EXPAND, FIRST_CLEAR, INVITE, TOWN_LIFE } Chapter;

typedef struct {
    int speaker;
    const char *title, *request;
} Request;

static const Request requests[] = {
    [MOVE_IN] = {SPONGEBOB, "A home for SpongeBob", "I start at the Krusty Krab today! Where should I put my Pineapple?"},
    [PREP] = {KRABS, "Dave's welcome lunch", "Click the Seed Shop to plant all three plots, or click a single plot."},
    [NEIGHBOR] = {DAVE, "A place for Dave", "I can smell lunch from here! Can you find a spot for my house?"},
    [DELIVERY] = {DAVE, "Dave's first lunch", "Moving sure works up an appetite. One Krabby Patty, please!"},
    [BREAD] = {KRABS, "Fresh buns for the grill", "We're down to our starter buns! Let's open a bakery to make more."},
    [EXPAND] = {SPONGEBOB, "Room to grow", "Click View land, then pick a + next to our town!"},
    [FIRST_CLEAR] = {SPONGEBOB, "Plant, rock or shell", "Let's tidy up! Click one on your land, then press Clear."},
    [INVITE] = {SPONGEBOB, "New neighbors", "Who should move in first? Each new neighbor unlocks another plot and grill slot!"},
    [TOWN_LIFE] = {SPONGEBOB, "Go jellyfishing!", "Click me, Patrick or the Net Store to go jellyfishing!"}
};

static Chapter chapter(const FirstDay *d)
{
    if (!day_built(d, PINEAPPLE_LOT)) return MOVE_IN;
    if (!day_built(d, DAVE_LOT)) return day_placed(d,DAVE_LOT) || day_unlocked(d,DAVE_LOT) ? NEIGHBOR : PREP;
    if (!d->wishes[DAVE].served) return DELIVERY;
    if (!day_built(d, BAKERY_LOT)) return BREAD;
    if (!day_expansions(d)) return EXPAND;
    if (!day_has_cleared(d)) return FIRST_CLEAR;
    if (!requests_open(d)) return INVITE;
    return TOWN_LIFE;
}

static int chapter_site(const FirstDay *d, Chapter page)
{
    int lot;
    switch (page) {
    case MOVE_IN: lot = PINEAPPLE_LOT; break;
    case NEIGHBOR: lot = DAVE_LOT; break;
    case BREAD: lot = BAKERY_LOT; break;
    case INVITE:
        lot = d->construction[PATRICK_LOT] ? PATRICK_LOT : SQUIDWARD_LOT;
        if (d->construction[SQUIDWARD_LOT] && d->construction[SQUIDWARD_LOT] < d->construction[lot])
            lot = SQUIDWARD_LOT;
        break;
    case TOWN_LIFE: lot = NET_LOT; break;
    default: return -1;
    }
    return d->construction[lot] ? lot : -1;
}

static const char *site_name(int lot)
{
    return lot == SQUIDWARD_LOT ? "Squidward's House" : lot == NET_LOT ? "Net Store" : catalog[lot_kinds[lot]].name;
}

static const char *site_hint(const Game *g, int lot)
{
    return TextFormat("%s: %s left. Click the site to finish with jelly.",site_name(lot),ui_countdown(lot_eta(g,lot)));
}

static Request current_request(const FirstDay *d, Chapter page)
{
    int site = chapter_site(d,page);
    if (site >= 0)
        return (Request){requests[page].speaker,site_name(site),"Construction is underway! Wait or click the site to finish with jelly."};
    if (page == INVITE && day_built(d,PATRICK_LOT))
        return (Request){PATRICK,"Welcome Squidward","I saved a spot for Squidward! Can his house go next to my rock?"};
    if (page == INVITE && day_built(d,SQUIDWARD_LOT))
        return (Request){SQUIDWARD,"Welcome Patrick","Patrick needs a spot for his rock. Somewhere far from my window, please."};
    if (page == TOWN_LIFE && !day_built(d,NET_LOT))
        return (Request){SPONGEBOB,"Build the Net Store","Let's get reusable nets so Patrick and I can go jellyfishing!"};
    return requests[page];
}

static void speaker(Ui *ui, int who, float x, float y, float height)
{
    // The full figures are packed into narrow textures, especially Squidward (64x256).
    float aspect = who == DAVE || who == JUDY || who == HARRY || who == GENE || is_household(who) ? .5f :
                   who == SANDY || who == LARRY ? .97f : who == BILL ? .36f :
                   who == SQUIDWARD || who == SQUILLIAM ? .43f : who == PATRICK ? .84f : .8f;
    float width = height * aspect;
    ui_figure(ui,who,(Rectangle){x-width/2,y,width,height},WHITE);
}

// A later slot can be ready before an earlier one. Zero means collect, -1 means absent.
static int next_batch(const Game *g, int food, int *branch)
{
    if (branch) *branch = -1;
    int ticks = -1;
    for (int i = 0; i < JOB_COUNT; ++i) {
        Job job = g->day.kitchen.jobs[i];
        if (job.food == food && (ticks < 0 || job.ticks < ticks)) ticks = job.ticks;
    }
    if (ticks >= 0) ticks = day_production_eta(&g->day,food,ticks,g->fast);
    for (size_t i = 0; i < city_branch_count(g->city); ++i) {
        const CityBranch *b = city_branch(g->city,i);
        if (b->station != recipes[food].station || b->construction || b->opening || !branch_slots_valid(b)) continue;
        for (int j = 0; j < b->slots; ++j) {
            if (b->jobs[j].food != food) continue;
            int eta = production_eta(b->boost,b->jobs[j].ticks,g->fast);
            if (ticks >= 0 && eta >= ticks) continue;
            ticks = eta;
            if (branch) *branch = (int)i;
        }
    }
    return ticks < 0 ? -1 : (ui_job_eta(g,ticks)+SIM_HZ-1)/SIM_HZ;
}

static int remaining(const Game *g, int food)
{
    return next_batch(g,food,NULL);
}

// Follow the earliest batch, even if another address has an empty slot.
// With no matching batch, a suggested branch has room to start one.
Action ui_producer_target(const Game *g, int food, int *seconds)
{
    if (!g || (unsigned)food >= FOOD_COUNT) {
        if (seconds) *seconds = -1;
        return (Action){ACT_NONE,0};
    }
    int index;
    int sec = next_batch(g,food,&index);
    if (seconds) *seconds = sec;
    if (sec < 0) {
        const CityBranch *branch = city_suggest_branch(g->city,food);
        if (branch) index = (int)(branch-city_branch(g->city,0));
    }
    return index >= 0 ? (Action){ACT_BRANCH_FIND,index} : (Action){ACT_FIND,recipe_source(food)};
}

// A shop address alone can't identify the right page of a long menu.
Action ui_kitchen_link(const Game *g, int food)
{
    int rows[FOOD_COUNT];
    if (kitchen_recipes(&g->day,recipes[food].station,rows) > RECIPE_ROWS)
        return (Action){ACT_FIND_RECIPE,food};
    return ui_producer_target(g,food,NULL);
}

static int hungry(const FirstDay *d)
{
    int n = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) n += day_hungry(d, i);
    return n;
}

static const char *summary(const Game *g, Chapter page)
{
    const FirstDay *d = &g->day;
    int site = chapter_site(d,page);
    if (site >= 0) return TextFormat("Building   %s left",ui_countdown(lot_eta(g,site)));
    const Kitchen *k = &d->kitchen;
    int burger = remaining(g, BURGER);
    if (page == MOVE_IN) return "Place the Pineapple";
    if (page == PREP) {
        for (int i = 0; i < JOB_COUNT; ++i) {
            Job j = k->jobs[i];
            if (j.food >= 0 && !j.ticks) return TextFormat("Collect: %s", recipes[j.food].name);
        }
        int crops = !!(d->harvests & 1) + !!(d->harvests & 2);
        if ((!(d->harvests & 1) && remaining(g,LETTUCE) < 0) ||
            (!(d->harvests & 2) && remaining(g,TOMATO) < 0))
            return "Plant at the Seed Shop";
        int prep = burger >= 0 || k->stock[BURGER] ? 2 : !!k->stock[PATTY] + !!k->stock[KETCHUP];
        if (prep < 2) return TextFormat("Krusty Krab: prep %d/2",prep);
        if (crops < 2) return TextFormat("Garden: harvested %d/2",crops);
        return "Cook at the Krusty Krab";
    }
    if (page == DELIVERY) {
        if (k->stock[BURGER]) return "Drag a Krabby Patty to Dave";
        if (burger > 0) return TextFormat("Krabby Patty   %d:%02d", burger / 60, burger % 60);
        return burger == 0 ? "Collect at the Krusty Krab" : "Cook at the Krusty Krab";
    }
    if (page == FIRST_CLEAR) return "Click one, then press Clear";
    if (page == INVITE) {
        int arrived = day_built(d,PATRICK_LOT) + day_built(d,SQUIDWARD_LOT);
        int lot = day_built(d,PATRICK_LOT) ? SQUIDWARD_LOT : PATRICK_LOT;
        int shortfall = lot_prices[lot] - k->coins;
        if (arrived && day_slots(d,FARM) < city_plot_limit(g->city,d) && k->coins >= city_plot_price(g->city,d))
            return TextFormat("1/2    Plot %d: %d coins",day_slots(d,FARM)+1,city_plot_price(g->city,d));
        if (shortfall > 0) return TextFormat("%d/2    Need %d more coins",arrived,shortfall);
        return arrived ? "1/2    Place the next home" : "0/2    Choose a home";
    }
    if (page == TOWN_LIFE) {
        if (!day_built(d,NET_LOT)) {
            int shortfall = NET_PRICE-k->coins;
            return shortfall > 0 ? TextFormat("Need %d more coins",shortfall) :
                                   TextFormat("Choose a spot: %d coins",NET_PRICE);
        }
        return "Click the Net Store";
    }
    int price = page == NEIGHBOR ? DAVE_PRICE : page == BREAD ? BAKERY_PRICE : day_price(d);
    if (price > k->coins) return d->rent ? TextFormat("Need %d more coins", price - k->coins)
                                         : "Rent ready at the Pineapple";
    if (page == NEIGHBOR) return "Place Dave's house";
    return page == BREAD ? "Place the bakery" : "Choose your first parcel";
}

void task_tracker(Ui *ui)
{
    Rectangle view = view_bounds();
    Rectangle box = {view.x+12,580-view.y,384,127};
    bool hover = ui_hover(ui, box);
    const FirstDay *d = &ui->game->day;
    int progress = request_progress(d);
    bool gift = progress < 0 && day_kelp_ready(d);
    if (hover) ui->act = (Action){ACT_GUIDE, gift ? KELP_PAGE : 0};
    if (!ui->draw) return;
    Chapter page = chapter(d);
    Request r = current_request(d,page);
    if (progress >= 0) {
        int next = request_pending(d,d->request.line[0].who) ? 0 : 1;
        RequestLine meal = d->request.line[next];
        r.speaker = meal.who;
        r.title = TextFormat("Town request   %d/2",progress);
        r.request = progress == 2 ? "Claim your bonus!" :
                    TextFormat("%s: %s",resident_names[meal.who],recipes[meal.food].name);
    }
    Font f = ui_font(&ui->art->title);
    ui_plank(ui, (Rectangle){box.x+3,box.y+5,376,114});
    Vector2 portrait = {box.x+59,box.y+62};
    DrawCircleV(portrait,44,UI_INK);
    DrawCircleV(portrait,41,hover ? UI_HONEY : UI_AQUA);
    speaker(ui,gift ? KRABS : r.speaker,portrait.x,portrait.y-40,80);
    ui_key_chip(ui,"Q",(Vector2){box.x+337,box.y+31},26);
    ui_text(ui,f,"Task journal",(Vector2){box.x+213,box.y+31},25,hover ? UI_AQUA : UI_HONEY);
    const char *garden = !gift && progress < 0 && page == TOWN_LIFE && day_built(d,NET_LOT) &&
                         day_slots(d,FARM) < PLOT_COUNT+CITY_PLOTS ? garden_goal(ui->game) : NULL;
    const char *title = gift ? "Best Frenemies" : garden ? "Grow the garden" : r.title;
    ui_text(ui,f,title,(Vector2){box.x+232,box.y+62},ui_fit(f,title,30,242),UI_CREAM);
    const char *hint = gift ? "Claim your gift!" : progress >= 0 ? r.request :
                       garden ? garden : summary(ui->game, page);
    ui_text(ui,f,hint,(Vector2){box.x+232,box.y+93},ui_fit(f,hint,24,242),UI_KELP);
}

static void line(Ui *ui, const char *s, float x, float y, float width, float size, Color ink)
{
    Font f = ui_font(&ui->art->body);
    size = ui_fit(f, s, size, width);
    DrawTextEx(f, s, (Vector2){x,y-size/2}, size, size*.02f, ink);
}

static void row(Ui *ui, int index, Texture2D icon, const char *title, const char *detail,
                bool done, const char *label, Action action)
{
    float y = 287 + index * 94;
    if (ui->draw) {
        Rectangle box = {150,y-41,980,82};
        DrawRectangleRounded(box,.3f,10,UI_PARCH);
        DrawRectangleRoundedLinesEx(box,.3f,10,3,UI_BARK);
        ui_image(ui,icon,(Rectangle){162,y-35,80,68},WHITE,true);
        if (done) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){212,y+1,36,36},WHITE,true);
        line(ui,title,260,y-16,606,30,UI_SEA);
        line(ui,detail,260,y+16,label ? 606 : 842,25,UI_BARK);
    }
    if (label) {
        bool locate = action.type == ACT_FIND || action.type == ACT_BRANCH_FIND ||
                      action.type == ACT_FIND_SCENERY || action.type == ACT_RESIDENT;
        ui_bar_button(ui,locate ? UI_BLUE : UI_GREEN,
                      (Rectangle){883,y-30,232,60},label,action,action.type != ACT_BLOCK);
    }
}

static void site_row(Ui *ui, int index, int lot)
{
    int kind = lot_kinds[lot];
    row(ui,index,ui->art->objects[kind],"Under construction",site_hint(ui->game,lot),
        false,"Find site",(Action){ACT_FIND,kind});
}

static void building(Ui *ui, int lot, int price, const char *title, const char *label)
{
    const FirstDay *d = &ui->game->day;
    if (d->construction[lot]) {
        site_row(ui,0,lot);
        return;
    }
    int shortfall = price - d->kitchen.coins;
    const char *detail = "Free! Click a clear spot on the map, then confirm.";
    if (shortfall > 0)
        detail = TextFormat("%d coins short. %s",shortfall,lot == DAVE_LOT ?
                            "Collect Pineapple rent." : "Serve meals or collect rent.");
    else if (price) detail = TextFormat("%d coins. Pick a spot on the map and confirm.",price);
    bool enabled = day_unlocked(d, lot) && shortfall <= 0;
    row(ui,0,ui->art->objects[lot_kinds[lot]],title,detail,false,label,
        (Action){enabled ? ACT_LOT : ACT_BLOCK,lot});
}

static bool original_has_space(const FirstDay *d, Station station)
{
    int count = day_slots(d,station);
    for (int i = 0; i < count; ++i)
        if (d->kitchen.jobs[job_slot(station,i)].food < 0) return true;
    return false;
}

static const char *status(const Game *g, int food, bool done)
{
    const FirstDay *d = &g->day;
    const Kitchen *k = &d->kitchen;
    if (done) return "done";
    int sec = remaining(g,food);
    if (sec == 0) return "collect!";
    if (sec > 0) return TextFormat("%d:%02d",sec/60,sec%60);
    const Recipe *r = &recipes[food];
    if (k->coins < r->price) return TextFormat("need %d coins",r->price);
    if (food == KETCHUP && k->stock[TOMATO] < r->needs[TOMATO]) return "need 2 tomatoes";
    if (!original_has_space(d,r->station) && !city_suggest_branch(g->city,food)) return "slots full";
    return r->station == FARM ? "plant" : "cook";
}

static void pair(Ui *ui, int index, const char *title, int a, bool first, int b, bool second)
{
    const char *left = status(ui->game,a,first);
    const char *right = status(ui->game,b,second);
    char detail[128];
    snprintf(detail,sizeof detail,"%s: %s     %s: %s",recipes[a].name,left,recipes[b].name,right);
    bool crops = recipes[a].station == FARM;
    row(ui,index,ui->art->food[first ? b : a],title,detail,first && second,
        crops && !(first && second) ? "Locate" : NULL,(Action){ACT_FIND,SEED_SHOP});
}

static void burger_row(Ui *ui, int index)
{
    const Kitchen *k = &ui->game->day.kitchen;
    int sec = remaining(ui->game,BURGER);
    const char *detail = "Click the Krusty Krab to cook.";
    char missing[128] = "";
    if (k->stock[BURGER]) detail = "Ready on the meal tray!";
    else if (sec == 0) detail = "Pop the Krabby Patty bubble to collect.";
    else if (sec > 0) detail = TextFormat("Cooking   %d:%02d",sec/60,sec%60);
    else {
        for (int i = 0; i < FOOD_COUNT; ++i) {
            if (k->stock[i] >= recipes[BURGER].needs[i]) continue;
            size_t n = strlen(missing);
            snprintf(missing+n,sizeof missing-n,"%s%s",n ? ", " : "Need: ",recipes[i].name);
        }
        if (*missing) detail = missing;
        else if (!original_has_space(&ui->game->day,GRILL) && !city_suggest_branch(ui->game->city,BURGER))
            detail = "Ingredients ready! Free a grill slot first.";
    }
    row(ui,index,ui->art->food[BURGER],"Krabby Patty at the Krusty Krab",detail,k->stock[BURGER] > 0,
        k->stock[BURGER] ? NULL : "Locate",(Action){ACT_FIND,KRUSTY_KRAB});
}

static void lunch(Ui *ui, Chapter page)
{
    const FirstDay *d = &ui->game->day;
    const Kitchen *k = &d->kitchen;
    if (page == PREP) {
        // Starter stock isn't a harvest. Ingredients spent on the burger still count.
        bool started = k->stock[BURGER] || remaining(ui->game,BURGER) >= 0;
        pair(ui,0,"Seed Shop: harvest both crops",LETTUCE,d->harvests & 1,TOMATO,d->harvests & 2);
        pair(ui,1,"Prep at the Krusty Krab",PATTY,started || k->stock[PATTY],
             KETCHUP,started || k->stock[KETCHUP]);
        burger_row(ui,2);
        return;
    }
    if (page == NEIGHBOR)
        building(ui,DAVE_LOT,DAVE_PRICE,"Build Dave's house","Place house");
    else
        row(ui,0,ui->art->objects[DAVE_HOME],"Dave moved in!", "His first lunch unlocks the Bakery.",
            true,NULL,(Action){0});
    burger_row(ui,1);
    row(ui,2,ui->art->people[DAVE],"Serve Dave his first lunch",
        page == NEIGHBOR ? "Dave's wish will appear when he moves in." :
        "Drag a Krabby Patty from the left tray onto Dave or his wish.",
        false,page == NEIGHBOR ? NULL : "Find Dave",(Action){ACT_RESIDENT,DAVE});
}

static void neighborhood(Ui *ui, Chapter page)
{
    const FirstDay *d = &ui->game->day;
    const Kitchen *k = &d->kitchen;
    int parcels = day_expansions(d);
    if (page == BREAD) {
        building(ui,BAKERY_LOT,BAKERY_PRICE,"Open the bakery","Place bakery");
        row(ui,1,ui->art->food[BURGER],"Dave's first lunch","Served! Look for wishes above your neighbors.",
            true,NULL,(Action){0});
    } else {
        int price = day_price(d);
        const char *detail = parcels ? TextFormat("Next parcel: %d coins. Expand again whenever you like.",price) :
            price > k->coins ? TextFormat("%d coins short. Serve meals or collect rent.",price-k->coins) :
            TextFormat("%d coins for a parcel. First purchase: +10 coins, +25 XP.",price);
        // Quest 40040: clear one individual piece after expanding.
        if (page == FIRST_CLEAR)
            row(ui,0,ui->art->ui[UI_COINS],"Clear one plant, rock or shell",
                "First clear bonus: +25 coins, +25 XP.",false,"Locate",(Action){ACT_FIND_SCENERY,0});
        row(ui,page == FIRST_CLEAR ? 1 : 0,ui->art->ui[UI_BUILD],
            parcels ? TextFormat("Parcels purchased: %d",parcels) : "Buy your first parcel",detail,
            parcels > 0,"View land",(Action){ACT_LAND,0});
        if (page != FIRST_CLEAR) {
            int sec = remaining(ui->game,BUN);
            const char *oven = sec < 0 ? "Click the Bakery to bake more." : sec == 0 ? "Collect at the Bakery!" :
                               TextFormat("Baking   %d:%02d",sec/60,sec%60);
            row(ui,1,ui->art->food[BUN],"Keep buns in stock",TextFormat("Pantry: %d    %s",k->stock[BUN],oven),
                k->stock[BUN] > 0,"Locate",(Action){ACT_FIND,BAKERY});
        }
    }
    int n = hungry(d);
    row(ui,2,ui->art->food[SALAD],TextFormat("Hungry neighbors: %d",n),
        TextFormat("Meal tray:   Krabby Patty: %d     Salad: %d",k->stock[BURGER],k->stock[SALAD]),
        !n,NULL,(Action){0});
}

static void invite_row(Ui *ui, int index, int lot)
{
    const FirstDay *d = &ui->game->day;
    if (d->construction[lot]) {
        site_row(ui,index,lot);
        return;
    }
    int price = lot_prices[lot], shortfall = price - d->kitchen.coins;
    bool built = day_built(d,lot);
    bool ready = day_unlocked(d,lot) && shortfall <= 0;
    const char *name = resident_names[day_tenant(lot)];
    const char *title = built ? TextFormat("%s moved in!",name) : TextFormat("Welcome %s   +10 XP",name);
    const char *detail = built ? "A new garden plot and grill slot unlocked!" :
        shortfall > 0 ? TextFormat("%d coins. Earn %d more from wishes or rent.",price,shortfall) :
        TextFormat("%d coins. Move-in after %s of construction.",price,ui_countdown(build_ticks(lot)));
    row(ui,index,ui->art->objects[lot_kinds[lot]],title,detail,built,built ? NULL : "Place home",
        (Action){ready ? ACT_LOT : ACT_BLOCK,lot});
}

static void growth(Ui *ui, Chapter page)
{
    const FirstDay *d = &ui->game->day;
    const City *city = ui->game->city;
    int plots = day_slots(d,FARM), limit = city_plot_limit(city,d), price = city_plot_price(city,d);
    int next = day_next_plot_wishes(d);
    bool available = price > 0, affordable = price <= d->kitchen.coins;
    bool city_ready = city_story(city) == d && day_housing_status(d) == HOUSING_READY;
    bool city_goal = city_ready && !available && limit-day_plot_limit(d) < CITY_PLOTS;
    if (page == INVITE) {
        invite_row(ui,0,PATRICK_LOT);
        invite_row(ui,1,SQUIDWARD_LOT);
    } else {
        if (day_built(d,NET_LOT))
            row(ui,0,ui->art->objects[NET_STORE],"Net Store open",
                d->jelly_toast_made ? "Make Jelly Patties with jelly at the Krusty Krab." :
                d->kitchen.stock[TOAST] ? "Take Toast and one jelly to the Pineapple." :
                "Bake Toast at the Bakery, then add jelly at the Pineapple.",true,
                "Go fishing",(Action){ACT_FISH_PANEL,SPONGEBOB});
        else
            building(ui,NET_LOT,NET_PRICE,"Net Store for reusable nets","Place store");
        const char *goal = next ? TextFormat("%d / %d wishes since both moved in. Next: +1 garden plot.",
                                              d->growth_orders,next) :
                                  "All Story garden plots unlocked!";
        if (next && city_goal)
            goal = TextFormat("%d / %d Story wishes. Next: +1 garden plot for %d coins.",
                              d->growth_orders,next,day_plot_price(d));
        row(ui,1,ui->art->food[SALAD],TextFormat("%s wishes served: %d     Hungry: %d",
            city_ready ? "Story" : "Total",day_fulfilled(d),hungry(d)),
            goal,!next,NULL,(Action){0});
        if (ui->draw) {
            int story_limit = day_plot_limit(d);
            const char *upgrade = story_limit < 8 ? "At 55 wishes: +1 slot each." :
                                  story_limit < PLOT_COUNT ? "At 150 wishes: +1 slot each." : "All wish bonuses earned!";
            if (city_ready && story_limit == PLOT_COUNT) {
                int pots = city_pot_limit(city,d);
                const char *trees = day_built(d,MARKET_LOT) ?
                    TextFormat("Orchard: %d/%d trees",day_trees(d,-1),city_orchard_capacity(city,d)) :
                    "Open Barg'N-Mart";
                const char *gifts = pots ? TextFormat("Gifts: %d/%d pots",day_slots(d,POTS),pots) :
                                           "Open the Flower Shop";
                upgrade = TextFormat("%s     %s",trees,gifts);
            }
            line(ui,TextFormat("Grill: %d slots     Bakery: %d slots     %s",city_slots(city,d,GRILL),
                               city_slots(city,d,OVEN),upgrade),175,560,940,27,UI_INK);
        }
    }
    bool full = plots == PLOT_COUNT+CITY_PLOTS;
    const char *detail;
    if (full)
        detail = garden_goal(ui->game);
    else if (available)
        detail = affordable ? TextFormat("Plot %d costs %d coins. Pick a spot to plant.",plots+1,price) :
                 TextFormat("Plot %d costs %d coins. Need %d more.",plots+1,price,price-d->kitchen.coins);
    else if (page == INVITE)
        detail = limit == START_PLOTS ? "Welcome either neighbor to unlock plot 4." :
                                        "Welcome both to unlock plot 5 and a bakery slot.";
    else if (city_goal) {
        CityProgress p = city_progress(city), goal = city_milestone(p,0).goal;
        int gain = city_plot_allowance(goal)-city_plot_allowance(p);
        detail = TextFormat("+%d plots at %d occupied homes and %d civilian meals. %d coins each.",
                            gain,(int)goal.homes,(int)goal.meals,CITY_PLOT_PRICE);
    } else if (next)
        detail = TextFormat("Plot %d: %d coins after %d Story wishes.",plots+1,day_plot_price(d),next);
    else
        detail = "Claim Full house in the Town Passport to unlock City garden goals.";
    row(ui,2,ui->art->objects[GARDEN],TextFormat("Garden plots: %d placed / %d unlocked",plots,limit),
        detail,full,available ? "Place plot" : NULL,
        (Action){available && affordable ? ACT_LOT : ACT_BLOCK,PLOT_OFFER});
}

enum { CHAINS_PER_PAGE = 3, BAKERY_PAGE = 1 + QUEST_CHAINS / CHAINS_PER_PAGE, LAGOON_PAGE };

static bool page_ready(const FirstDay *d, int page)
{
    if (page == LAGOON_PAGE) return day_larry_ready(d) && day_can_credit(d,larry_gift);
    if (page == BAKERY_PAGE) {
        int step = bakery_current(d);
        return step >= 0 && bakery_ready(d,step) && day_can_credit(d,bakery_rewards[step]);
    }
    for (int i = 0; i < CHAINS_PER_PAGE; ++i) {
        int chain = (page-1)*CHAINS_PER_PAGE+i;
        int id = quest_current(d,chain);
        if (id >= 0 && quest_progress(d,id) >= quest_chains[chain].steps[id%QUEST_STEPS].target &&
            day_can_credit(d,quest_rewards[id%QUEST_STEPS]))
            return true;
    }
    return false;
}

static void quest_row(Ui *ui, int index, int chain)
{
    const FirstDay *d = &ui->game->day;
    const QuestChain *story = &quest_chains[chain];
    Texture2D portrait = ui_person(ui,story->speaker);
    int id = quest_current(d,chain);
    if (id < 0) {
        static const char *const endings[QUEST_CHAINS] = {
            "I can find my lunch spot from anywhere now!",
            "I counted every penny. Twice. All right, three times.",
            "A full stomach, a hammock and five minutes of silence.",
            "I found the Fields! Can somebody find my net?",
            "Even the toast was dancing!",
            "Five catches and a whole notebook full of observations!",
            "Two meals in and this place already feels like home.",
            "Looks like there's room for me at the table, too.",
            "A glass of fresh juice sure beats squeezing fruit in a helmet!"
        };
        row(ui,index,portrait,TextFormat("%s: %s",resident_names[story->speaker],story->title),
            endings[chain],true,"Complete",(Action){ACT_BLOCK,0});
        return;
    }
    int step = id % QUEST_STEPS;
    const QuestStep *q = &story->steps[step];
    Payout reward = quest_rewards[step];
    int count = quest_progress(d,id);
    const char *label = "Claim";
    Action action = {ACT_QUEST_CLAIM,id};
    const char *detail = q->request;
    if (count < q->target) {
        if (q->target > 1) detail = TextFormat("%s    %d/%d",q->request,count,q->target);
        label = "Town tasks";
        action = (Action){ACT_QUEST_PAGE,0};
        int site = -1;
        switch (q->goal) {
        case QUEST_BUILD:
            if (d->construction[q->subject]) site = q->subject;
            else if (day_unlocked(d,q->subject)) {
                int cost = lot_prices[q->subject];
                label = TextFormat("Place: %d coins",cost);
                action = (Action){d->kitchen.coins >= cost ? ACT_LOT : ACT_BLOCK,q->subject};
            } else if (q->subject == SANDY_LOT || q->subject == JUDY_LOT || q->subject == HARRY_LOT ||
                       q->subject == MARKET_LOT) {
                label = "Need Net Store";
                if (d->construction[NET_LOT]) site = NET_LOT;
                if (day_built(d,NET_LOT)) {
                    label = q->subject == HARRY_LOT ? "Need level 5" : "Town progress";
                    action = (Action){ACT_LEVEL,0};
                }
            }
            break;
        case QUEST_WISH: {
            int home = day_home_lot(q->subject);
            if (home >= 0 && d->construction[home]) site = home;
            else if (day_present(d,q->subject)) {
                label = TextFormat("Find %s",resident_names[q->subject]);
                action = (Action){ACT_RESIDENT,q->subject};
            } else if (q->subject == SANDY) {
                label = "Build Treedome";
                action = (Action){ACT_BUILD,HOMES_PAGE};
            }
            break;
        }
        case QUEST_WORK:
            if (q->subject == KRABS || day_built(d,NET_LOT)) {
                label = "View activity";
                action = (Action){ACT_WORK_PANEL,q->subject};
            }
            break;
        case QUEST_TRIP:
            label = "Go fishing";
            action = (Action){ACT_FISH_PANEL,SPONGEBOB};
            break;
        case QUEST_TOAST:
            if (day_built(d,NET_LOT)) {
                bool toast = d->kitchen.stock[TOAST] > 0;
                label = toast ? "Find Pineapple" : "Find Bakery";
                action = toast ? (Action){ACT_FIND,PINEAPPLE} : ui_producer_target(ui->game,TOAST,NULL);
            } else if (d->construction[NET_LOT]) site = NET_LOT;
            else label = "Need Net Store";
            break;
        case QUEST_LAND:
            label = "View land";
            action = (Action){ACT_LAND,0};
            break;
        case QUEST_LEVEL:
        case QUEST_POPULATION:
            label = "Town progress";
            action = (Action){ACT_LEVEL,0};
            break;
        }
        if (site >= 0) {
            detail = site_hint(ui->game,site);
            label = "Find site";
            action = (Action){ACT_FIND,lot_kinds[site]};
        }
    } else if (!day_can_credit(d,reward)) {
        label = "Balance full";
        action = (Action){ACT_BLOCK,0};
    }
    const char *title = TextFormat("%s: %s   %d/%d   +%d coins   +%d XP%s",
                                   resident_names[story->speaker],story->title,step+1,QUEST_STEPS,
                                   reward.coins,reward.xp,reward.jelly ? "   +1 jelly" : "");
    row(ui,index,portrait,title,detail,false,label,action);
}

typedef struct {
    const char *hint, *label;
    Action action;
} BakeryGuide;

static BakeryGuide make_food(const Game *g, int food)
{
    const FirstDay *d = &g->day;
    const Recipe *r = &recipes[food];
    int sec;
    Action locate = ui_producer_target(g,food,&sec);
    const CityBranch *branch = locate.type == ACT_BRANCH_FIND ? city_branch(g->city,locate.value) : NULL;
    const char *source = catalog[recipe_source(food)].name;
    if (city_second(g->city,r->station) && !orchard_only(food))
        source = TextFormat("%s %d",source,branch ? branch->number : 1);
    const char *hint;
    if (!sec) hint = TextFormat("%s: Pop the %s bubble to collect.",source,r->name);
    else if (sec > 0) hint = TextFormat("%s: %s ready in %d:%02d.",source,r->name,sec/60,sec%60);
    else if (d->kitchen.coins < r->price)
        hint = TextFormat("Earn %d more coins from rent or wishes for %s.",r->price-d->kitchen.coins,r->name);
    else if (!branch && !original_has_space(d,r->station))
        hint = TextFormat("Collect a finished job to make room for %s.",r->name);
    else if (food == TOAST) hint = TextFormat("Bake plain Toast at the %s. Jellied Toast won't work.",source);
    else if (food == LETTUCE) hint = "Plant Lettuce at the Seed Shop and collect it from your plots.";
    else if (food == CROUTONS) hint = TextFormat("Bake Croutons at the %s, then pop the bubble to collect.",source);
    else if (food == SEA_SIR_SALAD) hint = TextFormat("Cook Sea Sir Salad at the %s, then pop its bubble.",source);
    else hint = TextFormat("%s: Make %s for the current wish. Plain Toast comes next.",source,r->name);
    return (BakeryGuide){hint,"Locate",locate};
}

static BakeryGuide bakery_guide(const Game *g, int step)
{
    const FirstDay *d = &g->day;
    const Kitchen *k = &d->kitchen;
    if (bakery_ready(d,step)) {
        if (!day_can_credit(d,bakery_rewards[step]))
            return (BakeryGuide){"Make room for this reward first.","Balance full",{ACT_BLOCK,0}};
        return (BakeryGuide){"That's done! Claim your reward here.","Claim",{ACT_QUEST_CLAIM,BAKERY_FIRST+step}};
    }
    if (!step) {
        int site = d->construction[DAVE_LOT] ? DAVE_LOT : BAKERY_LOT;
        if (d->construction[site])
            return (BakeryGuide){site_hint(g,site),"Find site",{ACT_FIND,lot_kinds[site]}};
        if (!d->wishes[DAVE].served) {
            if (k->stock[BURGER] && day_hungry(d,DAVE) && resident_available(g,DAVE))
                return (BakeryGuide){"Drag a Krabby Patty from the tray onto Dave.","Find Dave",{ACT_RESIDENT,DAVE}};
            return (BakeryGuide){"Follow Town tasks to move Dave in and serve his first Krabby Patty.",
                                 "Town tasks",{ACT_QUEST_PAGE,0}};
        }
        if (k->coins < BAKERY_PRICE)
            return (BakeryGuide){TextFormat("Earn %d more coins from rent or wishes to open the Bakery.",
                                            BAKERY_PRICE-k->coins),"Town tasks",{ACT_QUEST_PAGE,0}};
        return (BakeryGuide){TextFormat("Pick a spot for the Bakery and confirm for %d coins.",BAKERY_PRICE),"Place Bakery",
                             {ACT_LOT,BAKERY_LOT}};
    }
    if (step == 1 || step == 3) {
        int who = step == 1 ? KRABS : SPONGEBOB;
        Wish wish = d->wishes[who];
        const char *name = resident_names[who];
        const char *meal = wish.food == TOAST ? "plain Toast" : recipes[wish.food].name;
        if (!k->stock[wish.food]) return make_food(g,wish.food);
        if (wish.wait) {
            int sec = (wish.wait+SIM_HZ-1)/SIM_HZ;
            return (BakeryGuide){TextFormat("%s will want %s in %d:%02d.",name,meal,sec/60,sec%60),
                                 "Waiting",{ACT_BLOCK,0}};
        }
        if (!resident_available(g,who) || !day_hungry(d,who))
            return (BakeryGuide){TextFormat("Serve %s when %s returns.",meal,name),"Away",{ACT_BLOCK,0}};
        const char *hint = wish.food == TOAST ? TextFormat("Drag plain Toast onto %s. Skip the jelly!",name) :
                           TextFormat("Serve %s to %s first. Plain Toast is next.",meal,name);
        return (BakeryGuide){hint,who == KRABS ? "Find Mr. Krabs" : "Find SpongeBob",{ACT_RESIDENT,who}};
    }
    if (step == 4) {
        if (remaining(g,SEA_SIR_SALAD) >= 0) return make_food(g,SEA_SIR_SALAD);
        if (k->stock[LETTUCE] < recipes[SEA_SIR_SALAD].needs[LETTUCE]) return make_food(g,LETTUCE);
        if (k->stock[CROUTONS] >= recipes[SEA_SIR_SALAD].needs[CROUTONS]) return make_food(g,SEA_SIR_SALAD);
    }
    return make_food(g,k->stock[TOAST] || remaining(g,CROUTONS) >= 0 ? CROUTONS : TOAST);
}

static Action lunch_target(const Game *g, RequestLine meal)
{
    if (!request_pending(&g->day,meal.who)) return (Action){ACT_NONE,0};
    if (g->day.kitchen.stock[meal.food]) return (Action){ACT_RESIDENT,meal.who};
    return ui_kitchen_link(g,meal.food);
}

static bool targets_branch(const Game *g, int food, int index)
{
    Action target = ui_producer_target(g,food,NULL);
    return target.type == ACT_BRANCH_FIND && target.value == index;
}

// Recheck the visible card on activation. A sale, pickup or page change
// may have removed the link since it was drawn.
static bool kitchen_link_visible(const Game *g, Action link)
{
    const FirstDay *d = &g->day;
    if (g->panel == PANTRY_PANEL && !g->selling) {
        int items[PANTRY_ITEMS], count = pantry_items(d,items);
        bool paged = count > PANTRY_CAPACITY;
        if (paged && (unsigned)g->pantry_page > (unsigned)(count-1)/PRODUCTS_PER_PAGE) return false;
        int start = paged ? g->pantry_page*PRODUCTS_PER_PAGE : 0;
        for (int i = start; i < count && (!paged || i < start+PRODUCTS_PER_PAGE); ++i)
            if (link.type == ACT_FIND_RECIPE ? items[i] == link.value : targets_branch(g,items[i],link.value))
                return true;
    }
    if (g->panel == TASK_PANEL && g->quest_page == REQUEST_PAGE && requests_open(d) && request_progress(d) >= 0) {
        for (int i = 0; i < 2; ++i) {
            RequestLine meal = d->request.line[i];
            if (!request_pending(d,meal.who) || d->kitchen.stock[meal.food]) continue;
            if (link.type == ACT_FIND_RECIPE ? meal.food == link.value : targets_branch(g,meal.food,link.value))
                return true;
        }
    }
    return false;
}

bool task_recipe_target(const Game *g, int food)
{
    return (unsigned)food < FOOD_COUNT && kitchen_link_visible(g,(Action){ACT_FIND_RECIPE,food}) &&
           ui_kitchen_link(g,food).type == ACT_FIND_RECIPE;
}

bool task_branch_target(const Game *g, int index)
{
    if (index < 0) return false;
    const FirstDay *d = &g->day;
    if (g->panel == RECIPES_PANEL) {
        for (int i = 0; i < FOOD_COUNT; ++i)
            if (recipes[i].did == g->book_product) return targets_branch(g,i,index);
        return false;
    }
    if (g->panel == PANTRY_PANEL || (g->panel == TASK_PANEL && g->quest_page == REQUEST_PAGE))
        return kitchen_link_visible(g,(Action){ACT_BRANCH_FIND,index});
    if (g->panel != TASK_PANEL) return false;
    if (g->quest_page > 0 && g->quest_page < BAKERY_PAGE && day_built(d,NET_LOT) &&
        !d->kitchen.stock[TOAST]) {
        for (int i = 0; i < CHAINS_PER_PAGE; ++i) {
            int chain = (g->quest_page-1)*CHAINS_PER_PAGE+i;
            int id = quest_current(d,chain);
            if (id < 0) continue;
            const QuestStep *step = &quest_chains[chain].steps[id%QUEST_STEPS];
            if (step->goal == QUEST_TOAST && quest_progress(d,id) < step->target)
                return targets_branch(g,TOAST,index);
        }
    }
    if (g->quest_page == BAKERY_PAGE) {
        int step = bakery_current(d);
        if (step < 0) return false;
        Action action = bakery_guide(g,step).action;
        return action.type == ACT_BRANCH_FIND && action.value == index;
    }
    if (g->quest_page == KELP_PAGE && day_built(d,NET_LOT) &&
        day_built(d,CHUM_LOT) && day_built(d,KELPSHAKE_LOT))
        return targets_branch(g,KELP_SHAKE,index);
    return false;
}

static void journal_header(Ui *ui, Request r)
{
    DrawRectangleRounded((Rectangle){150,169,980,66},.4f,12,UI_SEA);
    speaker(ui,r.speaker,199,168,66);
    line(ui,TextFormat("%s:  %s",resident_names[r.speaker],r.title),249,185,855,26,UI_HONEY);
    line(ui,r.request,249,216,855,24,UI_CREAM);
}

static void bakery_panel(Ui *ui)
{
    static const char *const titles[BAKERY_STEPS] = {
        "Serve Dave's first wish and build the Bakery", "Learn Croutons from Mr. Krabs",
        "Bake and collect Croutons", "Learn Sea Sir Salad from SpongeBob", "Cook and collect Sea Sir Salad"
    };
    const FirstDay *d = &ui->game->day;
    int current = bakery_current(d);
    Texture2D icons[BAKERY_STEPS] = {
        ui->art->objects[BAKERY],ui_person(ui,KRABS),ui->art->food[CROUTONS],
        ui_person(ui,SPONGEBOB),ui->art->food[SEA_SIR_SALAD]
    };
    BakeryGuide guide = current < 0 ? (BakeryGuide){"Now that's a salad with crunch!",NULL,{0}} :
                                      bakery_guide(ui->game,current);
    if (ui->draw) {
        int who = current == 0 ? DAVE : current == 1 || current == 2 ? KRABS : SPONGEBOB;
        const char *title = current < 0 ? "Bakery complete!" : TextFormat("Step %d/%d",current+1,BAKERY_STEPS);
        journal_header(ui,(Request){who,title,guide.hint});
        line(ui,"Discover recipes anytime. Past progress counts. Claim rewards in order.",175,625,940,25,UI_INK);
    }
    for (int i = 0; i < BAKERY_STEPS; ++i) {
        float y = 277 + i*72;
        bool claimed = current < 0 || i < current;
        if (ui->draw) {
            bool done = bakery_goal_met(d,i);
            Rectangle box = {150,y-32,980,64};
            DrawRectangleRounded(box,.3f,10,UI_PARCH);
            DrawRectangleRoundedLinesEx(box,.3f,10,3,i == current ? UI_SEA : UI_BARK);
            ui_image(ui,icons[i],(Rectangle){162,y-28,64,56},WHITE,true);
            if (done) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){202,y,30,30},WHITE,true);
            const char *detail = "Serve plain Toast, not Jellied Toast.";
            if (!i) detail = TextFormat("Dave: %s     Bakery: %s",d->wishes[DAVE].served ? "served" : "not served",
                                        d->construction[BAKERY_LOT] ? "under construction" :
                                        day_built(d,BAKERY_LOT) ? "open" : "not built");
            if (i == 2) detail = "Bakery: 1 Toast makes 8 Croutons.";
            if (i == 4) detail = done || remaining(ui->game,SEA_SIR_SALAD) >= 0 ?
                "Krusty Krab: 12 Lettuce + 12 Croutons." :
                TextFormat("Krusty Krab: %d/12 Lettuce + %d/12 Croutons",d->kitchen.stock[LETTUCE],d->kitchen.stock[CROUTONS]);
            line(ui,TextFormat("%d. %s",i+1,titles[i]),245,y-13,480,25,UI_SEA);
            line(ui,detail,245,y+13,480,22,UI_BARK);
            Payout reward = bakery_rewards[i];
            line(ui,TextFormat("+%d coins",reward.coins),740,y-13,132,22,UI_SEA);
            line(ui,reward.jelly ? TextFormat("+%d XP  +%d jelly",reward.xp,reward.jelly) :
                 TextFormat("+%d XP",reward.xp),740,y+13,132,22,UI_BARK);
            if (i != current)
                line(ui,claimed ? "Claimed" : done ? "Goal met" : "Up next",923,y,180,24,UI_BARK);
        }
        if (i == current) {
            bool locate = guide.action.type == ACT_FIND || guide.action.type == ACT_BRANCH_FIND ||
                          guide.action.type == ACT_RESIDENT;
            ui_bar_button(ui,locate ? UI_BLUE : UI_GREEN,(Rectangle){883,y-26,232,52},
                          guide.label,guide.action,guide.action.type != ACT_BLOCK);
        }
    }
}

static void larry_meal(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    Wish wish = d->wishes[LARRY];
    bool hungry = day_hungry(d,LARRY);
    bool find = !wish.served && hungry && resident_available(g,LARRY);
    const char *detail;
    if (wish.served) detail = "Larry's first wish served!";
    else if (!day_built(d,GYM_LOT)) detail = "Larry moves to town when the Gym opens.";
    else if (wish.wait) detail = TextFormat("Larry will be hungry in %s.",ui_countdown(wish.wait));
    else if (!find) detail = "Serve Larry when he returns to town.";
    else if (!d->kitchen.stock[wish.food]) detail = TextFormat("Make %s for Larry's first wish.",recipes[wish.food].name);
    else detail = TextFormat("Drag %s from the meal tray onto Larry.",recipes[wish.food].name);
    row(ui,1,hungry && !wish.served ? ui->art->food[wish.food] : ui->art->people[LARRY],
        "Serve Larry his first meal",detail,wish.served,find ? "Find Larry" : NULL,(Action){ACT_RESIDENT,LARRY});
}

static const char *larry_activity(const FirstDay *d)
{
    IndoorJob gym = d->work[LARRY];
    BeachJob beach = d->beach;
    if (!day_built(d,GYM_LOT)) return "Open the Gym to unlock Larry's activities.";
    if (gym.phase == WORK_GOING) return "Larry is walking to the Gym.";
    if (gym.phase == WORK_INSIDE) return TextFormat("Pump iron: %s left at the Gym.",ui_countdown(gym.ticks));
    if (gym.phase == WORK_READY) return "Pump iron is ready to collect at the Gym!";
    if (beach.kind) {
        const char *name = beach.kind == LIFEGUARD ? "Lifeguard shift" : "Weightlifting contest";
        if (beach.travel == BEACH_APPROACH) return TextFormat("%s: Walking to sign.",name);
        if (beach.travel) return TextFormat("%s: arriving in %s.",name,ui_countdown(beach.travel));
        if (beach.ticks) return TextFormat("%s: %s left at Goo Lagoon.",name,ui_countdown(beach.ticks));
        return TextFormat("%s ready! Collect at Goo Lagoon.",name);
    }
    if (day_larry_trained(d)) return d->work_done[LARRY] ? "Gym workout collected!" :
                                    d->beach.done[LIFEGUARD-1] ? "Lifeguard shift collected!" : "Contest collected!";
    return "Choose Pump iron, a lifeguard shift or a contest with Sandy.";
}

static void lagoon_panel(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    bool built = day_built(d,GYM_LOT);
    if (ui->draw) {
        const char *hint = !d->larry_met ? "Come meet me at Goo Lagoon!" :
                           d->larry_reward ? "Thanks for the warm welcome! See you at the beach." :
                           "A place to train, a good meal and a little exercise. That's my kind of town!";
        journal_header(ui,(Request){LARRY,"Life at Goo Lagoon",hint});
        line(ui,TextFormat("%s   +%d coins   +%d XP   +%d jelly",d->larry_reward ? "Claimed" : "Welcome gift",
                           larry_gift.coins,larry_gift.xp,larry_gift.jelly),175,613,680,27,UI_INK);
    }
    if (!d->larry_met) {
        row(ui,0,ui->art->objects[GOO_SIGN],"Meet Larry the Lobster",
            "Click the Goo Lagoon sign in town to visit the beach.",false,"Find sign",(Action){ACT_FIND,GOO_SIGN});
        return;
    }
    if (built)
        row(ui,0,ui->art->objects[GYM],"Build the Gym in town","The Gym is open! Larry has moved in.",
            true,"Locate",(Action){ACT_FIND,GYM});
    else if (day_placed(d,GYM_LOT)) site_row(ui,0,GYM_LOT);
    else building(ui,GYM_LOT,GYM_PRICE,"Build the Gym in town","Place Gym");
    larry_meal(ui);
    row(ui,2,ui->art->objects[LIFEGUARD_TOWER],"Collect a Gym or beach activity",
        larry_activity(d),day_larry_trained(d),NULL,(Action){0});
    ui_bar_button(ui,UI_BLUE,(Rectangle){150,525,480,55},"Pump iron at the Gym",
                  (Action){ACT_WORK_PANEL,LARRY},built && !beach_busy(d,LARRY));
    ui_bar_button(ui,UI_BLUE,(Rectangle){650,525,480,55},"Beach activities",(Action){ACT_BEACH_PANEL,0},true);
    if (day_larry_ready(d)) {
        bool room = day_can_credit(d,larry_gift);
        ui_bar_button(ui,UI_GREEN,(Rectangle){883,588,232,55},room ? "Claim gift" : "Balance full",
                      (Action){ACT_LARRY_CLAIM,0},room);
    }
}

typedef struct {
    const char *krabs, *plankton;
    int face;
} KelpExchange;

static KelpExchange kelp_exchange(const FirstDay *d)
{
    if (d->kelp_reward)
        return (KelpExchange){"Our first comb sale! We'll split the profits. I'll take the heads.",
                               "You sawed a penny in half?! I demand a recount!",FACE_ANNOYED};
    if (d->kelp_recovered)
        return (KelpExchange){"Dave's smooth again! What'll we do with all these combs?",
                               "Sell them together. Quick, before the next customer sheds!",FACE_HAPPY};
    if (d->kelp_furry)
        return (KelpExchange){"Dave's grown green fur! Where's his face?",
                               "I found his part. Hand me a comb and a map.",FACE_CURIOUS};
    if (d->shake_window[DAVE])
        return (KelpExchange){"Dave had one shake. Any side effects?",
                               "He ordered lunch. I've never seen that happen at my restaurant.",FACE_CURIOUS};
    if (d->shakes_made >= 2)
        return (KelpExchange){"Two samples! Dave's volunteered to be our taste tester.",
                               "He insisted on a lunch break between sips. A professional!",FACE_HAPPY};
    if (d->shakes_made)
        return (KelpExchange){"One shake! Shall we split it?",
                               "Your straw is a garden hose. Make another.",FACE_ANNOYED};
    if (day_built(d,KELPSHAKE_LOT))
        return (KelpExchange){"You take notes, I'll work the blender. What's this button?",
                               "Puree. For the record, that WAS my notebook.",FACE_ANNOYED};
    if (d->kelp_harvests)
        return (KelpExchange){"That kelp trail leads to a shake stand! Truce till we crack the recipe?",
                               "Agreed. For once, we're stealing somebody ELSE'S recipe.",FACE_HAPPY};
    return (KelpExchange){"Me lunch rush is gone! All they left was a trail of green straws.",
                           "Mine too! I had a guy halfway through the door! Wait... is that kelp?",FACE_CURIOUS};
}

static void kelp_shop(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    int lot = day_built(d,CHUM_LOT) ? KELPSHAKE_LOT : CHUM_LOT;
    if (d->construction[lot]) {
        site_row(ui,2,lot);
        return;
    }
    if (!day_built(d,lot)) {
        bool unlocked = day_unlocked(d,lot);
        int cost = lot_prices[lot];
        const char *detail = !unlocked ? (lot == CHUM_LOT ? "Collect a Krabby Patty at the Krusty Krab." :
                                         "Harvest Kelp to unlock the stand.") :
                             cost > d->kitchen.coins ? TextFormat("Earn %d more coins from rent or wishes.",cost-d->kitchen.coins) :
                             "Pick a spot on the map and confirm.";
        row(ui,2,ui->art->objects[lot_kinds[lot]],lot == CHUM_LOT ? "Open the Chum Bucket" : "Build the KelpShake stand",
            detail,false,TextFormat("Place: %d coins",cost),
            (Action){unlocked && d->kitchen.coins >= cost ? ACT_LOT : ACT_BLOCK,lot});
        return;
    }
    int sec;
    Action target = ui_producer_target(ui->game,KELP_SHAKE,&sec);
    const CityBranch *b = target.type == ACT_BRANCH_FIND ? city_branch(ui->game->city,target.value) : NULL;
    const char *label = city_second(ui->game->city,SHAKE_BAR) ?
                        TextFormat("Find stand %d",b ? b->number : 1) : "Find stand";
    const char *hint = !sec ? "Pop the Kelp Shake bubble to collect!" :
                       sec > 0 ? TextFormat("Next shake in %d:%02d. Collect it on the map.",sec/60,sec%60) :
                       TextFormat("2 kelp per shake. Shakes in pantry: %d",d->kitchen.stock[KELP_SHAKE]);
    row(ui,2,ui->art->objects[KELPSHAKE],TextFormat("KelpShake: collect 2 batches   (%d made)",d->shakes_made),
        hint,d->shakes_made >= 2,label,target);
}

static const char *restock_shake(const Game *g)
{
    const FirstDay *d = &g->day;
    int shake = remaining(g,KELP_SHAKE);
    if (shake == 0) return "Use Find stand to collect Dave's Kelp Shake.";
    if (shake > 0) return "Wait for the blender, then collect Dave's shake.";
    if (ui_recipe_ready(g,KELP_SHAKE)) return "Use Find stand to blend a Kelp Shake for Dave.";

    int kelp = remaining(g,FOOD_KELP);
    if (kelp == 0) return "Harvest the Kelp for Dave's shake.";
    if (kelp > 0) return "Wait for the Kelp to grow, then harvest it.";
    if (d->kitchen.coins < recipes[FOOD_KELP].price)
        return TextFormat("Save up %d coins to plant Kelp for Dave.",recipes[FOOD_KELP].price);
    if (!original_has_space(d,FARM)) return "Free a garden plot, then plant Kelp.";
    return "Use Find Seed Shop to plant Kelp for Dave's shake.";
}

static const char *shake_wish_hint(const Game *g)
{
    const FirstDay *d = &g->day;
    if (!d->kitchen.stock[KELP_SHAKE]) return restock_shake(g);
    bool beach = lagoon_busy(d,DAVE) && d->lagoon.phase == LAGOON_STROLL;
    if (!beach && !resident_available(g,DAVE)) {
        if (d->movie && day_job(d,DAVE).phase == WORK_INSIDE) return "Wait for Dave to leave the cinema.";
        if (school_busy(d,DAVE)) return "Wait for Dave to return from his field trip.";
        if (lagoon_busy(d,DAVE))
            return d->lagoon.phase == LAGOON_ARRIVING ? "Wait for Dave to reach Goo Lagoon." :
                                                       "Wait for Dave to return from Goo Lagoon.";
        if (d->visits[DAVE] > 0) return "Dave's at home. Wait for him to come outside.";
        return "Wait for Dave to come outside, then use Find Dave.";
    }
    if (g->receiving[DAVE].left) return "Wait for Dave to finish enjoying his gift.";
    // Before the first transformation only Dave can order a shake. Check
    // Story readiness (including the bonus), even for his last reserved drink.
    if (!city_diners(NULL,d,DEMAND_READY,KELP_SHAKE,0,NULL,0))
        return "Make room for Dave's reward before serving.";
    if (beach) return "Use Find Dave, then click the Goo Lagoon sign.";
    return "Drag a Kelp Shake from the Wishes tray onto Dave.";
}

const char *ui_tasting_hint(const Game *g)
{
    const FirstDay *d = &g->day;
    if (d->kelp_furry) {
        int served = d->shakes_served;
        for (size_t i = 0; i < city_home_count(g->city); ++i)
            served += city_home(g->city,i)->wish.shakes;
        return TextFormat("Town shakes served: %d. Fur lasts 90 active seconds.",served);
    }

    Wish wish = d->wishes[DAVE];
    int window = d->shake_window[DAVE];
    int wait = ui_job_eta(g,wish.wait);
    if (!window && d->shakes_served)
        return wait ? TextFormat("Full for %s. Next shake starts a new pair.",ui_countdown(wait)) :
                      "Time's up. Dave's next shake starts a new pair.";

    // A missed offer can leave only a fallback meal. Count its longest
    // possible wait separately from any fullness Dave already has.
    int meal = wish.food == KELP_SHAKE ? 0 : meal_fullness(wish.food)+3*SIM_HZ;
    int next = ui_job_eta(g,meal);
    if (window && wait+next >= window) {
        const char *tip = !g->fast && (wish.wait+19)/20+(meal+19)/20 < window ?
                          "Switch to 20x or retry." : "You may need to retry.";
        if (wait) return TextFormat("Dave is full for %s. %s",ui_countdown(wait),tip);
        return TextFormat("%s fills Dave for up to %s. %s",recipes[wish.food].name,ui_countdown(next),tip);
    }
    if (wait) return TextFormat("Dave is full for %s. Next: %s.",ui_countdown(wait),recipes[wish.food].name);
    if (wish.food == KELP_SHAKE) return shake_wish_hint(g);
    if (window) return TextFormat("Serve his %s between shakes. Keep a shake in stock!",recipes[wish.food].name);
    return "Keep shakes in stock. Serve one normal meal between them.";
}

static void kelp_panel(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    KelpExchange talk = kelp_exchange(d);
    bool rivals = day_built(d,CHUM_LOT);
    if (ui->draw) {
        journal_header(ui,(Request){KRABS,"Best Frenemies",rivals ? talk.krabs :
            "Me regulars left a trail of green straws! Has anyone heard from Plankton?"});
        line(ui,TextFormat("%s   +%d coins   +%d XP   +%d jelly",d->kelp_reward ? "Claimed" : "Partners' gift",
                           kelp_gift.coins,kelp_gift.xp,kelp_gift.jelly),175,634,685,26,UI_INK);
    }
    if (rivals)
        row(ui,0,ui->art->expressions[PLANKTON][talk.face-1],"Plankton",talk.plankton,false,
            "Find Bucket",(Action){ACT_FIND,CHUM_BUCKET});
    else
        row(ui,0,ui->art->objects[CHUM_BUCKET],"A missing rival",
            "Open the Chum Bucket to hear Plankton's side of the story.",false,NULL,(Action){ACT_BLOCK,0});
    row(ui,1,ui->art->food[FOOD_KELP],"Trace the straws: harvest Kelp",
        TextFormat("Plant at the Seed Shop. Harvests: %d    Kelp: %d",d->kelp_harvests,d->kitchen.stock[FOOD_KELP]),
        d->kelp_harvests > 0,"Find Seed Shop",(Action){ACT_FIND,SEED_SHOP});
    kelp_shop(ui);
    int window = d->shake_window[DAVE];
    const char *title = d->kelp_recovered ? "Dave recovered!" :
                        d->kelp_furry ? TextFormat("Green fur! Recovery in %s",ui_countdown(d->fur_ticks[DAVE])) :
                        window ? TextFormat("Dave: 1/2 shakes   %s left",ui_countdown(window)) :
                        "Dave: 2 shakes within 20 active minutes";
    row(ui,3,ui->art->people[DAVE],title,ui_tasting_hint(ui->game),d->kelp_recovered,
        "Find Dave",(Action){ACT_RESIDENT,DAVE});
    if (day_kelp_ready(d)) {
        bool room = day_can_credit(d,kelp_gift);
        ui_bar_button(ui,UI_GREEN,(Rectangle){883,612,232,44},room ? "Claim gift" : "Balance full",
                      (Action){ACT_KELP_CLAIM,0},room);
    }
}

static void lunch_card(Ui *ui, RequestLine meal, int index, bool active)
{
    const Game *g = ui->game;
    int who = meal.who, food = meal.food;
    Action action = active ? lunch_target(g,meal) : (Action){ACT_NONE,0};
    bool served = active && action.type == ACT_NONE;
    int stock = g->day.kitchen.stock[food];
    bool here = resident_available(g,who);
    float x = 390+500*index;
    if (ui->draw) {
        Font f = ui->art->title;
        Rectangle sheet = {x-240,244,480,247};
        DrawRectangleRounded(sheet,.18f,12,UI_PARCH);
        DrawRectangleRoundedLinesEx(sheet,.18f,12,4,served ? UI_KELP : UI_BARK);
        DrawCircleV((Vector2){x-151,365},74,UI_SEA);
        DrawCircleV((Vector2){x-151,365},70,UI_AQUA);
        speaker(ui,who,x-151,302,126);
        ui_text(ui,f,resident_names[who],(Vector2){x+71,271},32,UI_HONEY);
        ui_image(ui,ui->art->food[food],(Rectangle){x+8,289,126,82},WHITE,true);
        const char *dish = TextFormat("1 x %s",recipes[food].name);
        ui_text(ui,f,dish,(Vector2){x+71,384},ui_fit(f,dish,28,296),UI_CREAM);
        const char *status = served ? "Delivered" : TextFormat("In pantry: %d",stock);
        line(ui,status,x+71-ui_measure(ui->art->body,status,23).x/2,412,276,23,UI_BARK);
        if (served) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x-134,396,63,63},WHITE,true);
        if (!active || served)
            ui_text(ui,f,served ? "Thank you!" : TextFormat("Wish: +%d coins",meal_coins(food)),
                    (Vector2){x+71,454},25,served ? UI_KELP : UI_HONEY);
    }
    if (active && !served) {
        const char *label = !stock ? "Find kitchen" : !here ? "Away" : TextFormat("Find %s",resident_mention(who));
        ui_bar_button(ui,UI_BLUE,(Rectangle){x-65,429,272,52},label,action,!stock || here);
    }
}

static void requests_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    Font title = ui->art->title;
    int progress = request_progress(d);
    bool active = progress >= 0, ready = progress == 2;
    TownRequest pair = active ? d->request : g->request_offer;
    unsigned outside = request_guests(g);
    if (!pair.line[0].target) {
        if (ui->draw) {
            DrawRectangleRounded((Rectangle){150,185,980,338},.15f,12,UI_SEA);
            ui_image(ui,ui->art->food[BURGER],(Rectangle){447,212,182,144},WHITE,true);
            ui_image(ui,ui->art->food[SALAD],(Rectangle){651,212,182,144},WHITE,true);
            ui_text(ui,title,"No lunch pair yet",(Vector2){640,382},37,UI_HONEY);
            ui_text(ui,title,"Stock the meals shown in two neighbors' wish clouds.",
                    (Vector2){640,433},27,UI_CREAM);
            ui_text(ui,title,"Check again when both are outside. Two matching wishes need two servings.",
                    (Vector2){640,473},24,UI_AQUA);
        }
        ui_bar_button(ui,UI_BLUE,(Rectangle){327,554,300,65},"Find a wish",(Action){ACT_RESIDENT,-1},true);
        ui_bar_button(ui,UI_GREEN,(Rectangle){653,554,300,65},"Check again",(Action){ACT_REQUEST_NEXT,0},true);
        return;
    }
    bool current = active || request_available(d,outside,pair);
    Payout reward = request_reward(pair);
    if (ui->draw) {
        const char *heading = ready ? "Lunch delivered!" : active ? TextFormat("Lunch for two   %d/2",progress) :
                              current ? "Lunch for two" : "This pair is unavailable";
        const char *hint = ready ? "Both neighbors have eaten. Your extra reward is ready." :
                           active ? "Find each neighbor and drag the meal onto their wish marked Q." :
                           current ? "Accept to hold both wishes. Deliver in either order, with no time limit." :
                                     "A wish changed or a neighbor stepped inside. Check again for a new pair.";
        journal_header(ui,(Request){pair.line[0].who,heading,hint});
        DrawRectangleRounded((Rectangle){150,504,980,65},.6f,12,UI_SEA);
        ui_text(ui,title,"Bonus for both",(Vector2){360,536},29,UI_CREAM);
        ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){550,511,54,50},WHITE,true);
        ui_text(ui,title,TextFormat("+%d coins",reward.coins),(Vector2){687,536},29,UI_HONEY);
        ui_image(ui,ui->art->ui[UI_XP],(Rectangle){821,509,56,54},WHITE,true);
        ui_text(ui,title,TextFormat("+%d XP",reward.xp),(Vector2){944,536},29,UI_AQUA);
    }
    for (int i = 0; i < 2; ++i) lunch_card(ui,pair.line[i],i,active);
    if (ready) {
        bool room = day_can_credit(d,reward);
        ui_bar_button(ui,UI_GREEN,(Rectangle){470,583,340,65},room ? "Claim bonus" : "Balance full",
                      (Action){ACT_REQUEST_CLAIM,0},room);
    } else if (active) {
        ui_bar_button(ui,UI_PLANK,(Rectangle){172,585,290,58},"Cancel request",(Action){ACT_REQUEST_CANCEL,0},true);
        ui_bar_button(ui,UI_GREEN,(Rectangle){818,585,290,58},"Back to town",(Action){ACT_CLOSE,0},true);
    } else {
        TownRequest next = request_preview(d,outside,&pair);
        bool more = next.line[0].who != pair.line[0].who || next.line[1].who != pair.line[1].who;
        // Keep both targets clear of Claim bonus, even with just one pair.
        ui_bar_button(ui,UI_BLUE,(Rectangle){150,583,310,65},current ? "Another pair" : "Check again",
                      (Action){ACT_REQUEST_NEXT,0},more || !current);
        ui_bar_button(ui,UI_GREEN,(Rectangle){820,583,310,65},
                      "Accept request",(Action){ACT_REQUEST_ACCEPT,0},current);
    }
}

void task_panel(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    Chapter page = chapter(d);
    Request r = current_request(d,page);
    ui_panel(ui,(Rectangle){100,64,1080,ui->game->quest_page == KELP_PAGE ? 618 : 606});
    ui_plank(ui,(Rectangle){423,27,434,78});
    ui_text(ui,ui->art->title,"Task journal",(Vector2){640,64},44,UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1160,82},82,NULL,(Action){ACT_CLOSE,0},true);
    int tab = ui->game->quest_page;
    int last = day_built(d,LAGOON_LOT) ? LAGOON_PAGE : BAKERY_PAGE;
    // Keep the chapter beside the title so all six regular tabs retain their hit boxes.
    bool kelp = day_built(d,NET_LOT);
    bool orders = requests_open(d);
    if (tab < 0 || (tab > last && !(kelp && tab == KELP_PAGE) && !(orders && tab == REQUEST_PAGE))) tab = 0;
    if (orders) {
        int progress = request_progress(d);
        const char *label = progress == 2 ? "Claim bonus!" : progress >= 0 ?
                            TextFormat("Requests  %d/2",progress) : "Requests";
        ui_bar_button(ui,tab == REQUEST_PAGE ? UI_BLUE : progress == 2 ? UI_GREEN : UI_PLANK,
                      (Rectangle){871,47,238,55},label,
                      (Action){tab == REQUEST_PAGE ? ACT_BLOCK : ACT_QUEST_PAGE,REQUEST_PAGE},true);
    }
    if (kelp) {
        bool ready = day_kelp_ready(d) && day_can_credit(d,kelp_gift);
        ui_bar_button(ui,tab == KELP_PAGE ? UI_BLUE : ready ? UI_GREEN : UI_PLANK,
                      (Rectangle){150,47,260,55},ready ? "Best Frenemies!" : "Best Frenemies",
                      (Action){tab == KELP_PAGE ? ACT_BLOCK : ACT_QUEST_PAGE,KELP_PAGE},true);
    }
    static const char *const tabs[] = {"Town tasks","Local life","Jellyfish","New neighbors","Bakery","Goo Lagoon"};
    for (int i = 0; i <= last; ++i) {
        bool ready = i && page_ready(d,i);
        ui_journal_tab(ui,i,tabs[i],i == tab,ready);
    }
    if (tab == REQUEST_PAGE) {
        requests_panel(ui);
        return;
    }
    if (tab == KELP_PAGE) {
        kelp_panel(ui);
        return;
    }
    if (tab == LAGOON_PAGE) {
        lagoon_panel(ui);
        return;
    }
    if (tab == BAKERY_PAGE) {
        bakery_panel(ui);
        return;
    }
    if (tab) {
        static const Request intros[] = {
            {DAVE,"Lunch break","A sign would help me find my way back to the Krusty Krab."},
            {PATRICK,"Jellyfish trail","Let's catch one in town first. Then we can put up a sign for the Fields!"},
            {JUDY,"Moving day","Harry wants to know how many neighbors we'll have. Check the XP star!"}
        };
        r = intros[tab-1];
    }
    if (ui->draw) journal_header(ui,r);
    if (tab) {
        for (int i = 0; i < CHAINS_PER_PAGE; ++i)
            quest_row(ui,i,(tab-1)*CHAINS_PER_PAGE+i);
        if (ui->draw) {
            line(ui,"Past progress counts. Claim each reward to see the next step.",175,560,940,27,UI_INK);
            line(ui,TextFormat("%d coins     %d XP     %d jelly      B: Places and Decor",
                               d->kitchen.coins,d->kitchen.xp,d->jelly),175,614,940,26,UI_INK);
        }
        return;
    }
    if (page == MOVE_IN) {
        building(ui,PINEAPPLE_LOT,0,"Find a home for SpongeBob","Place Pineapple");
        row(ui,1,ui->art->food[LETTUCE],"After moving in: plant a garden",
            "Click the Seed Shop to plant lettuce and tomatoes. Pop bubbles to harvest.",false,NULL,(Action){0});
        row(ui,2,ui->art->food[BURGER],"While the crops grow: start lunch",
            "Click the Krusty Krab to make a patty and ketchup.",false,NULL,(Action){0});
        if (ui->draw) line(ui,"In town, press B to build, L to buy land or Q for this journal.",278,578,820,27,UI_INK);
        return;
    }
    if (page <= DELIVERY) lunch(ui,page);
    else if (page <= FIRST_CLEAR) neighborhood(ui,page);
    else growth(ui,page);
    if (ui->draw) {
        if (page == PREP)
            line(ui,"Harvest both crops and start a Krabby Patty to unlock Dave's house.",175,560,940,27,UI_INK);
        else if (page == INVITE)
            line(ui,TextFormat("Wishes served: %d     Grill: %d slots     Bakery: %d slots",day_fulfilled(d),
                               city_slots(ui->game->city,d,GRILL),city_slots(ui->game->city,d,OVEN)),175,560,940,27,UI_INK);
        else if (page >= BREAD && page < INVITE)
            line(ui,"Drag a meal from the left tray onto a hungry neighbor or their wish.",175,560,940,27,UI_INK);
        int sec = (d->rent + SIM_HZ - 1) / SIM_HZ;
        const char *rent = sec ? TextFormat("Pineapple rent in %d:%02d",sec/60,sec%60)
                               : "Click the coin bubble over the Pineapple for rent!";
        DrawRectangleRounded((Rectangle){150,599,980,45},1,12,UI_BARK);
        ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){166,600,44,42},WHITE,false);
        line(ui,TextFormat("%d coins",d->kitchen.coins),220,621,226,25,UI_HONEY);
        line(ui,rent,466,621,640,25,UI_CREAM);
    }
}
