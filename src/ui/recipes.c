#include "ui/widgets.h"
#include "core/counter.h"
#include "core/dishes.h"

#include <math.h>
#include <stddef.h>

static const Kind buildings[STATION_COUNT] = {
    [FARM] = SEED_SHOP, [GRILL] = KRUSTY_KRAB, [OVEN] = BAKERY,
    [HOME_KITCHEN] = PINEAPPLE, [FRUIT] = MARKET, [JUICER] = JUICE_BAR,
    [CHUM_MILL] = CHUMINATOR, [CHUM_GRILL] = CHUM_BUCKET, [SHAKE_BAR] = KELPSHAKE,
    [FREEZER] = ICE_CREAM, [POTS] = FLOWER_POT, [FLORIST] = FLOWER_SHOP, [PERFUMERY] = PERFUME_SHOP
};

Kind recipe_source(int food)
{
    if (food == LEMON) return LEMON_TREE;
    if (food == FOOD_LIME) return LIME_TREE;
    return buildings[recipes[food].station];
}

static int building_index(const Game *g, int kind)
{
    for (int i = 0; i < g->town.count; ++i)
        if (g->town.objects[i].kind == kind) return i;
    return -1;
}

// Branches use local ordinals. The original kitchen includes every plot.
static int free_slot(const FirstDay *d, Station station, const CityBranch *branch)
{
    int count = branch ? branch->slots : day_slots(d, station);
    for (int i = 0; i < count; ++i) {
        int slot = branch ? i : job_slot(station, i);
        const Job *job = branch ? &branch->jobs[slot] : &d->kitchen.jobs[slot];
        if (job->food < 0) return slot;
    }
    return -1;
}

// Locate follows an existing batch. To start another one, look for a
// vacancy independently, preferring the original when several are free.
static int start_slot(const Game *g, Station station, const CityBranch **shop)
{
    *shop = NULL;
    int slot = free_slot(&g->day,station,NULL);
    if (slot >= 0 || !branch_price(station)) return slot;
    for (int n = 2; n <= BRANCH_LIMIT; ++n) {
        const CityBranch *b = city_numbered(g->city,station,n);
        if (!b || b->construction || b->opening || !branch_slots_valid(b)) continue;
        slot = free_slot(&g->day,station,b);
        if (slot >= 0) {
            *shop = b;
            break;
        }
    }
    return slot;
}

bool ui_recipe_ready(const Game *g, int food)
{
    if (!g || (unsigned)food >= FOOD_COUNT || orchard_only(food) ||
        building_index(g,recipe_source(food)) < 0 || (g->city && city_story(g->city) != &g->day)) return false;
    const CityBranch *shop;
    int next = start_slot(g,recipes[food].station,&shop);
    return next >= 0 && (shop ? branch_can_start(g->city,shop->id,next,food) : day_can_start(&g->day,next,food));
}

// Name the first thing that's still missing before a neighbor shares this dish.
static const char *lesson_hint(const FirstDay *d, int food)
{
    int who = dish_teacher(food), next = day_lesson(d,who);
    const char *name = resident_names[who];
    if (!day_built(d,BAKERY_LOT)) return TextFormat("Build the Bakery. %s shares this over plain Toast.",name);
    if (!day_present(d,who)) return TextFormat("%s shares this recipe after moving in.",name);
    if (food == KRABBY_KLONE && !day_built(d,CHUMINATOR_LOT))
        return "Place the Chuminator from the Chum Bucket.";
    if (!day_slots(d,recipes[food].station))
        return TextFormat("Open the %s. Then %s shares this recipe.",catalog[recipe_source(food)].name,name);
    for (int i = 0; i < FOOD_COUNT; ++i)
        if (recipes[food].needs[i] && !day_recipe(d,i))
            return TextFormat("First select %s to see how to get it.",recipes[i].name);
    if (!day_recipe(d,SEA_SIR_SALAD)) return "Learn Croutons and Sea Sir Salad first.";
    if (d->shake_window[who]) return TextFormat("Finish %s's Kelp Shake tasting before the next lesson.",name);
    if (next >= 0 && next != food) return TextFormat("Learn %s from %s first.",recipes[next].name,name);
    return TextFormat("When %s wishes for Toast, serve it to learn this.",name);
}

static const char *hint(const FirstDay *d, int food, bool built, int slot, bool ready)
{
    if (!day_recipe(d, food)) {
        if (dish_teacher(food) >= 0) return lesson_hint(d,food);
        switch (food) {
        case TOAST: return d->wishes[DAVE].served ? "Build the Bakery to make Toast."
                                                 : "Serve Dave his first lunch, then build the Bakery.";
        case CROUTONS: return day_built(d, BAKERY_LOT)
            ? "Serve Mr. Krabs plain Toast when he asks for it."
            : "Build the Bakery, then fill Mr. Krabs' Toast wish.";
        case SEA_SIR_SALAD:
            if (!day_recipe(d, CROUTONS)) return "Learn Croutons by filling Mr. Krabs' Toast wish.";
            if (!d->croutons_made) return "Collect Croutons, then fill SpongeBob's Toast wish.";
            return "Serve SpongeBob plain Toast when he asks for it.";
        case JELLIED_TOAST: return "Move in Patrick and Squidward, then build the Net Store.";
        case JELLY_PATTY: return "Collect Jellied Toast from the Pineapple to learn this.";
        case APPLE: case FOOD_ORANGE: case PAPRIKA: return "Build the Net Store, then open Barg'N-Mart.";
        case APPLE_JUICE: case ORANGE_JUICE: return "Open Barg'N-Mart, then build the Juice Bar.";
        case LEMONADE: return "Build the Juice Bar and plant a Lemon Tree.";
        case LIMEADE: return "Build the Juice Bar and plant a Lime Tree.";
        case ORANGE_NUT: return "Reach level 8, open the Juice Bar and plant an Orange Tree.";
        case CITRUS_SLURVEY: return "Open the Juice Bar and plant both Lemon and Lime Trees.";
        case FOOD_KELP: return "Open the Net Store, then plant kelp in a garden plot.";
        case SEA_SALT: return "Reach level 23 and open the Ice Cream Shop in Places.";
        case BANANA: return "Reach level 8 and open Barg'N-Mart to buy bananas.";
        case SPONGE_CAKE: return "Reach level 8 and open the Bakery.";
        case POTATO: return "Reach level 9 and open the Net Store to grow potatoes.";
        case SEA_FLOWER: return flower_learned(d) ? "Recipe earned! Open the Flower Shop at level 27." :
                                                   "Reach level 13 to learn the Flower recipe.";
        case CUP_CORAL: case BOUQUET: return "Level 27: open the Flower Shop in Build > Gifts.";
        case CAPSIZE: return "Level 30: a Flower Pot and Judy or Mrs. Puff unlock the Perfume Shop.";
        case KELP_FRIES: case BANANA_BREAD:
            if (!day_recipe(d,CROUTONS)) return "Serve Mr. Krabs plain Toast to learn Croutons first.";
            return food == KELP_FRIES ? "Reach level 9 and open the Net Store for potatoes and kelp." :
                                        "Reach level 8 and open Barg'N-Mart for bananas.";
        case BANANA_ICE: case SALTY_BANANA:
            return day_built(d,ICE_CREAM_LOT) ? "Open Barg'N-Mart to buy bananas." :
                   "Open Barg'N-Mart and the level 23 Ice Cream Shop.";
        case KELP_SHAKE:
            if (!d->kelp_harvests) return "Harvest kelp in the garden and open the Chum Bucket.";
            if (!day_built(d,CHUM_LOT)) return "Open the Chum Bucket in Places.";
            return "Build KelpShake in Services.";
        case CHUM_CHUNKS: case CHUM_PATTY: case CHUM_BURGER:
        case CHUM_SLURRY: case CHUM_GREASE: case CHUM_SHAKE: case CHUM_FRIES:
            if (food == CHUM_FRIES && day_built(d,CHUMINATOR_LOT))
                return !day_recipe(d,PAPRIKA) ? "Open Barg'N-Mart to order Paprika." :
                                               "Reach level 9 to grow potatoes in the garden.";
            return day_built(d, CHUM_LOT) ? "Place the Chuminator from the Chum Bucket."
                                         : "Open the Chum Bucket, then build the Chuminator.";
        }
    }
    if ((food == SEA_FLOWER || food == CUP_CORAL || food == BOUQUET) && !day_built(d,FIRST_POT))
        return "Open the Flower Shop and place a free pot to start growing.";
    if (!built) return food == BUN && !d->wishes[DAVE].served ? "Serve Dave his first lunch, then build the Bakery."
                                   : "Build this station to make more.";
    if (!day_built(d, PINEAPPLE_LOT)) return "Place SpongeBob's Pineapple to start production.";
    if (slot < 0) return "All slots are full. Collect a batch to free one up.";
    if (food == KELP_FRIES) return "Keep a serving in stock for Sandy or Pearl.";
    if (food == BANANA_BREAD) return "Stock a loaf for SpongeBob, Dave or Larry.";
    if (chum_meal(food) && ready)
        return day_built(d,WORKSHOP_LOT) ? "Keep one in stock for Plankton and the Toasterbots." :
                                           "Keep one in stock for Plankton.";
    if (food == SAILORS_SURPRISE) return "Only Mr. Krabs craves this, and only in his Navy Uniform.";
    if (food == BANANA_ICE && day_present(d,BILL)) return "Keep a spare serving in stock for Bill.";
    if (late_dish(food) && meal_stock_only(food)) return "Neighbors wish for this once there's a serving in stock.";
    int who = gift_recipient(d,food);
    if (who >= 0) return TextFormat("Gift for %s. Collect it and drag it from Gifts.",resident_names[who]);
    if (ready) return "Click the building in town to start a batch.";
    if (d->kitchen.coins < recipes[food].price) return "Fill wishes or collect rent to earn more coins.";
    if (d->jelly < recipe_jelly(food)) return "Go jellyfishing to collect more jelly.";
    return "Select a missing ingredient to see how to get it.";
}

static void label(const Ui *ui, const char *text, float x, float y, float width, float size, Color ink)
{
    Font font = ui_font(&ui->art->title);
    size = ui_fit(font, text, size, width);
    Vector2 m = ui_measure(font, text, size);
    DrawTextEx(font, text, (Vector2){roundf(x - m.x / 2), roundf(y - m.y / 2)}, size, size * .02f, ink);
}

static void entry(Ui *ui, int index, int food, bool selected, bool learned, bool ready)
{
    Rectangle r = {88 + 246 * (index % 2), 114 + 43 * (index / 2), 236, 36};
    bool hover = ui_hover(ui, r);
    if (hover) ui->act = (Action){ACT_BOOK_SELECT, recipes[food].did};
    if (!ui->draw) return;

    DrawRectangleRounded(r, .4f, 8, selected ? UI_SEA : hover ? UI_CREAM : UI_PARCH);
    DrawRectangleRoundedLinesEx(r, .4f, 8, 3, hover ? UI_AQUA : selected ? UI_HONEY : UI_TEAK);
    ui_image(ui, ui->art->food[food], (Rectangle){r.x + 6, r.y + 1, 42, 34}, WHITE, true);
    label(ui, recipes[food].name, r.x + 138, r.y + 10, 178, 20, selected ? UI_CREAM : UI_SEA);
    Color ink = selected ? (ready ? UI_KELP : UI_HONEY) :
                ready ? (Color){24, 111, 58, 255} : learned ? UI_TEAK : (Color){161, 52, 33, 255};
    bool full = learned && !story_product_fits(ui->game,food);
    const char *status = !learned ? "Locked" : full ? "Make room" : ready ? "Ready" :
                         orchard_only(food) ? "Planted" : "Learned";
    label(ui, status, r.x + 138, r.y + 27, 170, 16,
          full ? (selected ? UI_HONEY : (Color){161,52,33,255}) : ink);
}

static void ingredients(Ui *ui, int food)
{
    const FirstDay *d = &ui->game->day;
    const Recipe *r = &recipes[food];
    int jelly = recipe_jelly(food);
    int count = (r->price > 0) + (jelly > 0);
    for (int i = 0; i < FOOD_COUNT; ++i) count += r->needs[i] > 0;

    // Two full-height cards for simple recipes, three pairs for the six-part patty.
    bool compact = count > 2;
    int n = 0;
    for (int i = -1; i <= FOOD_COUNT; ++i) {
        bool jar = i == FOOD_COUNT, coins = i < 0;
        int need = jar ? jelly : coins ? r->price : r->needs[i];
        if (!need) continue;
        Rectangle box = {count == 1 ? 754 : 608 + 292 * (n % 2), 280 + 78 * (n / 2),
                         274, compact ? 68 : 224};
        ++n;
        bool link = !coins && (!jar || building_index(ui->game,NET_STORE) >= 0);
        bool hover = link && ui_hover(ui, box);
        if (hover) ui->act = jar ? (Action){ACT_FIND, NET_STORE}
                                 : (Action){BOOK_PAGED ? ACT_BOOK_LINK : ACT_BOOK_SELECT,
                                            recipes[i].did};
        if (!ui->draw) continue;

        int have = jar ? d->jelly : coins ? d->kitchen.coins : d->kitchen.stock[i];
        Texture2D icon = jar ? ui->art->ui[UI_JELLY] : coins ? ui->art->ui[UI_COINS] : ui->art->food[i];
        const char *name = jar ? "Jelly" : coins ? "Coins" : recipes[i].name;
        const char *source = jar ? (link ? "Find Net Store" : "Build the Net Store") :
                             coins ? (d->wishes[DAVE].served ? "Wishes, rent and sales" : "Wishes and rent") :
                             i == APPLE ? "Barg'N-Mart or Apple Tree" :
                             i == FOOD_ORANGE ? "Barg'N-Mart or Orange Tree" :
                             catalog[recipe_source(i)].name;
        if (!coins && !jar && !orchard_only(i) && city_second(ui->game->city,recipes[i].station)) {
            Action target = ui_producer_target(ui->game,i,NULL);
            const CityBranch *b = target.type == ACT_BRANCH_FIND ? city_branch(ui->game->city,target.value) : NULL;
            source = TextFormat("%s %d%s",chain_name(recipes[i].station),b ? b->number : 1,
                                i == APPLE ? " or Apple Tree" : i == FOOD_ORANGE ? " or Orange Tree" : "");
        }
        Color ink = have < need ? UI_CORAL : UI_KELP;
        bool full = !jar && !coins && !story_product_fits(ui->game,i);
        int held = jar || coins ? 0 : counter_held(ui->game->city,i);
        const char *stock = jar || coins ? NULL : held ? TextFormat("%d available, %d held",have,held) :
            TextFormat("Stock: %d/%d",have,city_stock_limit(ui->game->city,d,i));
        DrawRectangleRounded(box, compact ? .34f : .16f, 8, UI_SEA);
        if (hover) DrawRectangleRoundedLinesEx(box, compact ? .34f : .16f, 8, 4, UI_HONEY);
        float x = box.x + 137, y = box.y;
        if (compact) {
            ui_image(ui, icon, (Rectangle){box.x + 8, y + 6, 56, 56}, WHITE, true);
            label(ui, name, x - 21, y + 20, 100, 23, UI_CREAM);
            label(ui, TextFormat("%d / %d", have, need), x + 82, y + 20, 96, 23, ink);
            label(ui, source, x - 21, y + 48, 100, 20, UI_AQUA);
            if (stock) label(ui, stock, x + 82, y + 48, 96, 19, full ? UI_CORAL : UI_CREAM);
        } else {
            float offset = stock ? 26 : 0;
            ui_image(ui, icon, (Rectangle){x - 55, y + 10, 110, 96 - offset}, WHITE, true);
            label(ui, name, x, y + 126 - offset, 250, 30, UI_CREAM);
            label(ui, TextFormat("%d / %d", have, need), x, y + 162 - offset, 250, 34, ink);
            if (stock) label(ui, stock, x, y + 169, 250, 23, full ? UI_CORAL : UI_CREAM);
            label(ui, source, x, y + 199, 250, 23, UI_AQUA);
        }
    }
}

static void tree_details(Ui *ui, Kind kind, bool full)
{
    const FirstDay *d = &ui->game->day;
    const TreeDef *tree = &tree_defs[kind - APPLE_TREE];
    int count = day_trees(d,kind), limit = city_tree_limit(ui->game->city,d,kind);
    label(ui, ui_countdown(ui_job_eta(ui->game,tree->seconds * SIM_HZ)), 808, 205, 72, 26, UI_BARK);
    label(ui, "Regrowth", 922, 205, 128, 26, UI_BARK);
    label(ui, "Build > Orchard", 891, 253, 540, 27, UI_TEAK);
    DrawRectangleRounded((Rectangle){608,280,566,224},.16f,8,UI_SEA);
    ui_image(ui,ui->art->objects[kind],(Rectangle){626,295,192,194},WHITE,true);
    label(ui,catalog[kind].name,990,324,326,36,UI_CREAM);
    label(ui,TextFormat("Level %d   /   %d coins",tree->level,tree->price),990,373,326,27,UI_HONEY);
    label(ui,limit ? TextFormat("Trees planted: %d / %d",count,limit) : "Tree locked",
          990,419,326,26,UI_AQUA);
    label(ui,"2 to 6 fruit per harvest",990,461,326,24,UI_CREAM);
    const char *help = !day_built(d,MARKET_LOT) ? "Open Barg'N-Mart to unlock the orchard." :
                       !limit ? TextFormat("Reach level %d to plant this tree.",tree->level) :
                       !count ? "Plant this tree from Build > Orchard." :
                       full ? "Use or sell fruit to make room for the harvest." :
                       "Click a ripe tree in town to harvest its fruit.";
    label(ui,help,891,534,566,24,UI_BARK);
}

static void batch_details(Ui *ui, int food, bool built, bool ready, bool full,
                          const CityBranch *target, int pot, int seconds)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const Recipe *r = &recipes[food];
    const CityBranch *start;
    int slot = start_slot(g,r->station,&start);
    const CityBranch *shop = slot >= 0 ? start : target;
    int boost = shop ? shop->boost : d->boost[r->station];
    int eta = day_recipe(d,food) ? production_eta(boost,day_recipe_ticks(d,food),g->fast)
                                : r->seconds * SIM_HZ;
    label(ui, ui_countdown(ui_job_eta(g,eta)), 808, 205, 72, 26, UI_BARK);
    label(ui, TextFormat("Makes %d", r->yield), 922, 205, 128, 26, UI_BARK);
    label(ui, "Ingredients  (have / need)", 891, 253, 540, 27, UI_TEAK);
    int site = construction_site(g,buildings[r->station]);
    if (r->station == CHUM_MILL || r->station == CHUM_GRILL) {
        if (d->construction[CHUM_LOT]) site = CHUM_LOT;
        if (d->construction[CHUMINATOR_LOT]) site = CHUMINATOR_LOT;
    }
    if (d->construction[PINEAPPLE_LOT]) site = PINEAPPLE_LOT;
    const char *help = site >= 0 ? TextFormat("Building %s   %s",catalog[lot_kinds[site]].name,
                                               ui_countdown(lot_eta(g,site))) :
                                  hint(d,food,built,slot,ready);
    if (pot >= 0 && !full) {
        Job job = d->kitchen.jobs[job_slot(POTS,pot)];
        if (job.food == food)
            help = job.ticks ? "This pot is growing your ingredient." : "Collect your ingredient from this pot.";
    }
    if (!full && seconds >= 0 && city_second(g->city,r->station)) {
        int who = gift_recipient(d,food);
        help = seconds ? TextFormat("Next batch here in %d:%02d.",seconds/60,seconds%60) :
               who >= 0 ? TextFormat("Collect the gift for %s here.",resident_names[who]) : "Collect a batch here.";
        if (ready && start != target)
            help = TextFormat("%s Start another at %s %d.",help,chain_name(r->station),start ? start->number : 1);
    }
    if (full) {
        int excess = d->kitchen.stock[food]+counter_held(g->city,food)-(city_stock_limit(g->city,d,food)-r->yield);
        const char *action = d->wishes[DAVE].served ? "Use or sell" : "Use";
        label(ui, TextFormat("%s %d to make room for a batch of %d.",action,excess,r->yield),
              891, 519, 566, 23, (Color){161,52,33,255});
        help = counter_held(g->city,food) ? "Withdraw held servings before using or selling them." :
                                          "Finished batches can wait at the station or be discarded.";
    }
    label(ui, help, 891, full ? 546 : 534, 566, 24, UI_BARK);
}

void recipes_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    int items[FOOD_COUNT], count = book_items(d,items);
    int food = BURGER, learned = 0;
    for (int i = 0; i < count; ++i)
        if (recipes[items[i]].did == g->book_product) food = items[i];

    ui_panel(ui, (Rectangle){52, 22, 1176, 676});
    int first = g->book_page * PRODUCTS_PER_PAGE;
    int capacity = BOOK_PAGED ? PRODUCTS_PER_PAGE : count;
    if (BOOK_PAGED) {
        product_pages(ui,ACT_BOOK_PAGE,g->book_page,count,88,627);
        ui_bar_button(ui,UI_BLUE,(Rectangle){426,627,144,46},"Back",
                      (Action){ACT_BOOK_BACK,0},g->book_depth > 0);
    }
    int seconds;
    Action target = ui_producer_target(g,food,&seconds);
    const CityBranch *branch = target.type == ACT_BRANCH_FIND ? city_branch(g->city,target.value) : NULL;
    bool ready = false;
    for (int index = 0; index < count; ++index) {
        int i = items[index];
        bool known = i == SEA_FLOWER ? flower_learned(d) : day_recipe(d,i);
        learned += known;
        bool visible = index >= first && index < first + capacity;
        if (!visible && i != food) continue;
        bool available = ui->draw && ui_recipe_ready(g,i);
        if (i == food) ready = available;
        if (visible) entry(ui,index-first,i,food == i,known,available);
    }
    const Recipe *r = &recipes[food];
    Station s = r->station;
    Kind kind = recipe_source(food);
    bool tree = orchard_only(food);
    int original = building_index(g,kind);
    bool located = original >= 0;
    if (ui->draw) {
        Font title = ui_font(&ui->art->title);
        ui_text(ui, title, "Recipe book", (Vector2){230, 69}, 48, UI_CREAM);
        ui_text(ui, title, TextFormat("%d / %d learned", learned, count),
                (Vector2){470, 71}, 27, UI_HONEY);
        Rectangle page = {590, 115, 602, 550};
        DrawRectangleRounded(page, .08f, 8, UI_PARCH);
        DrawRectangleRoundedLinesEx(page, .08f, 8, 3, UI_TEAK);
        DrawCircle(662, 179, 54, UI_CREAM);
        ui_image(ui, ui->art->food[food], (Rectangle){612, 129, 100, 100}, WHITE, true);
        label(ui, r->name, 867, 156, 292, 40, UI_SEA);
        DrawRectangleRounded((Rectangle){1022, 134, 152, 44}, 1, 12, UI_SEA);
        bool known = food == SEA_FLOWER ? flower_learned(d) : day_recipe(d,food);
        bool full = known && !story_product_fits(g,food);
        int pot = s == POTS ? story_pot_target(g,food) : -1;
        label(ui, full ? "Make room" : ready ? "Ready" : !known ? "Locked" : tree ? "Planted" : "Learned",
              1098, 156, 140, 27, full ? UI_CORAL : ready ? UI_KELP : known ? UI_HONEY : UI_CORAL);
        ui_image(ui, ui->art->ui[UI_TIMER], (Rectangle){727, 187, 36, 36}, WHITE, false);
        int have = d->kitchen.stock[food], limit = city_stock_limit(g->city,d,food);
        Color warning = {161, 52, 33, 255};
        int held = counter_held(g->city,food);
        label(ui,held ? TextFormat("%d free, %d held",have,held) : TextFormat("Stock: %d/%d",have,limit),
              1084,205,176,26,full ? warning : UI_BARK);
        if (tree) tree_details(ui,kind,full);
        else batch_details(ui,food,located,ready,full,branch,pot,seconds);
        DrawRectangleRounded((Rectangle){608, 562, 566, 86}, .34f, 8, UI_CREAM);
        Rectangle image = {617,567,104,76};
        if (branch && s == GRILL) ui_grill_image(ui,branch->number,branch->facing,branch->opening,image);
        else if (!branch && located && !tree && chain_kind(s) >= 0) ui_placed_image(ui,original,image,WHITE);
        else ui_facing_image(ui,kind,branch ? branch->facing : 0,image,WHITE);
        int number = branch ? branch->number : 1;
        int counter = counter_index(s,number);
        const char *name = pot >= 0 ? TextFormat("Flower Pot %d",pot+1) :
                           counter ? counter_title(g->city,counter) :
                           !tree && city_second(g->city,s) ? TextFormat("%s %d",catalog[kind].name,number) :
                           catalog[kind].name;
        label(ui, name, 844, 605, 224, 32, UI_SEA);
    }
    if (!tree) ingredients(ui, food);
    bool find_bucket = s == CHUM_MILL && !located && building_index(g,CHUM_BUCKET) >= 0;
    ui_bar_button(ui, UI_GREEN, (Rectangle){964, 574, 194, 62},
                  find_bucket ? "Find Bucket" : located ? "Locate" : tree ? "Not planted" : "Not built",
                  find_bucket ? (Action){ACT_FIND,CHUM_BUCKET} : target, located || find_bucket);
    ui_bar_button(ui, UI_BLUE, (Rectangle){646, 41, 236, 58}, "Task journal", (Action){ACT_GUIDE, 0}, true);
    ui_bar_button(ui, UI_BLUE, (Rectangle){904, 41, 222, 58}, g->passport_book ? "Town Passport" : "Back to pantry",
                  (Action){ACT_CLOSE, 0}, true);
    ui_icon_button(ui, UI_CANCEL, GLYPH_NONE, (Vector2){1180, 62}, 74, NULL, (Action){ACT_CLOSE, 0}, true);
}
