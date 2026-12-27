#include "ui/widgets.h"
#include "core/dishes.h"
#include "core/level.h"

#include <math.h>
#include <stdio.h>

static const char *const verbs[STATION_COUNT] = {
    "Plant", "Cook", "Bake", "Make", "Buy", "Press", [CHUM_MILL]="Grind", [CHUM_GRILL]="Grill",
    [SHAKE_BAR]="Blend", [FREEZER]="Scoop", [POTS]="Plant", [FLORIST]="Arrange", [PERFUMERY]="Mix"
};

static int production_kind(const Game *g, const CityBranch *branch)
{
    if ((unsigned)g->station >= STATION_COUNT || (g->city && city_story(g->city) != &g->day)) return -1;
    if (g->branch_selected)
        return branch && branch->station == g->station && g->production_index == -1 &&
               !branch->construction && !branch->opening && branch_slots_valid(branch)
               ? chain_kind(branch->station) : -1;
    if (g->production_index < 0 || g->production_index >= g->town.count) return -1;
    int kind = g->town.objects[g->production_index].kind;
    return chain_kind(g->station) < 0 || kind == chain_kind(g->station) ? kind : -1;
}

// Each address has its own range of button values. Keep the original's
// values unchanged and bind mouse-down and release to the same shop.
static Action shop_action(const CityBranch *branch, ActionType type, int value)
{
    int address = branch ? branch_target(branch->station,branch->number) : 0;
    return (Action){type,address*JOB_COUNT+value};
}

static void production_icon(const Ui *ui, int kind, const CityBranch *branch, Rectangle dest)
{
    if (branch && branch->station == GRILL) ui_grill_image(ui,branch->number,branch->facing,false,dest);
    else if (!branch && kind == chain_kind(ui->game->station))
        ui_placed_image(ui,ui->game->production_index,dest,WHITE);
    else ui_facing_image(ui,kind,branch ? branch->facing : 0,dest,WHITE);
}

static void label(const Ui *ui, const char *text, float x, float y, float width, float size, Color ink)
{
    Font font = ui_font(&ui->art->title);
    size = ui_fit(font, text, size, width);
    Vector2 m = ui_measure(font, text, size);
    DrawTextEx(font, text, (Vector2){roundf(x - m.x / 2), roundf(y - m.y / 2)}, size, size * 0.02f, ink);
}

static void timer(const Ui *ui, float x, float y, int ticks)
{
    ui_image(ui, ui->art->ui[UI_TIMER], (Rectangle){x - 54, y - 18, 36, 36}, WHITE, false);
    label(ui, ui_countdown(ui_job_eta(ui->game,ticks)), x + 20, y, 72, 30, UI_SEA);
}

static void compact_job(Ui *ui, Action collect, Job job, int boost, Rectangle r, bool next, int number)
{
    bool stacked = r.width < 140;
    bool ready = job.food >= 0 && !job.ticks;
    bool full = ready && !city_batch_fits(ui->game->city,&ui->game->day,job.food);
    if (ready) ui_bar_button(ui, full ? UI_PLANK : UI_GREEN, r, "", collect, true);
    if (!ui->draw) return;

    float x = r.x + r.width / 2, y = r.y + r.height / 2;
    if (!ready) {
        DrawRectangleRounded(r, .3f, 8, job.food < 0 ? UI_SEA : UI_CREAM);
        DrawRectangleRoundedLinesEx(r, .3f, 8, 3, next ? UI_AQUA : UI_INK);
    }
    if (job.food < 0) {
        if (number && (stacked || ui->game->station == FARM)) {
            label(ui,TextFormat("%d",number),x,y-12,r.width-12,22,next ? UI_AQUA : UI_CREAM);
            label(ui,next ? "Next" : "Empty",x,y+11,r.width-12,21,next ? UI_AQUA : UI_CREAM);
            return;
        }
        const char *status = next ? "Next" : "Empty";
        if (number) status = TextFormat(next ? "Next: %d" : "Pot %d",number);
        label(ui, status, x, y, r.width - 16, 25, next ? UI_AQUA : UI_CREAM);
        return;
    }
    // Up to twelve numbered plots or pots per row. Keep the number
    // beside the crop, with a separate line for the timer or pickup.
    bool small = stacked && r.height < 70;
    bool narrow = r.width < 90;
    Rectangle icon = small ? (Rectangle){x - 12, r.y + (narrow ? 4 : 5), 24, 24} :
                      stacked ? (Rectangle){x - 18, y - 34, 36, 36} :
                                (Rectangle){x - 64, y - 22, 44, 44};
    if (number) {
        // Make space for three digits inside the card, including a full
        // twelve-column row. Keep the timer and pickup label in place.
        bool triple = number >= 100;
        float cx = stacked ? x-14 : triple ? x-50 : x-53;
        float width = triple ? 32 : 23;
        if (stacked) icon.x = x+(triple ? 5 : 1);
        const char *text = TextFormat("%d",number);
        float cy = stacked ? y-16 : y;
        if (ready) {
            Font font = ui_font(&ui->art->title);
            ui_text(ui,font,text,(Vector2){cx,cy},ui_fit(font,text,20,width),UI_CREAM);
        } else label(ui,text,cx,cy,width,20,UI_SEA);
        if (!stacked) {
            icon = triple ? (Rectangle){x-33,y-13,26,26} : (Rectangle){x-40,y-16,32,32};
            x += 8;
        }
    }
    ui_image(ui, ui->art->food[job.food], icon, WHITE, true);
    if (ready) {
        const char *action = full ? "Full" : ui->game->batch_shift ? (narrow ? "All" : "Take all") :
                             narrow ? "Pick" : "Collect";
        Font font = ui_font(&ui->art->title);
        float size = narrow ? ui_fit(font,action,21,r.width-16) : number ? ui_fit(font,action,22,72) : small ? 19 : 22;
        ui_text(ui, font, action,
                stacked ? (Vector2){x, y + (narrow ? 12 : small ? 10 : 17)} : (Vector2){x + 22, y - 1},
                size, full ? UI_HONEY : UI_CREAM);
    } else {
        int eta = production_eta(boost,job.ticks,ui->game->fast);
        float cx = stacked ? x : x + 23;
        float width = fminf(72,r.width-16);
        label(ui, ui_countdown(ui_job_eta(ui->game,eta)), cx, y + (narrow ? 10 : small ? 9 : stacked ? 15 : -6),
              width + 2, narrow ? 20 : small ? 19 : stacked ? 24 : 28, UI_SEA);
        Rectangle track = {cx - width/2, small ? r.y + r.height - 8 : y + (stacked ? 30 : 11),
                           width, small ? 4 : stacked ? 5 : 7};
        DrawRectangleRounded(track, 1, 6, UI_SEA);
        track.width *= 1 - (float)job.ticks / day_recipe_ticks(&ui->game->day, job.food);
        if (track.width > 0) DrawRectangleRounded(track, 1, 6, UI_KELP);
    }
}

static void job_card(Ui *ui, Action collect, const Job *job, int boost, Rectangle r, bool next, int pot)
{
    float x = r.x + r.width / 2;
    if (ui->draw) {
        DrawRectangleRounded(r, 0.3f, 8, job->food < 0 ? UI_SEA : UI_CREAM);
        DrawRectangleRoundedLinesEx(r, 0.3f, 8, 3, next ? UI_AQUA : UI_INK);
        if (job->food < 0) {
            const char *status = next ? "Empty - next" : "Empty";
            if (pot) status = TextFormat(next ? "Next: pot %d" : "Pot %d",pot);
            label(ui,status,x,202,r.width-24,30,next ? UI_AQUA : UI_CREAM);
            return;
        }
        Rectangle icon = pot ? (Rectangle){x-111,175,54,54} : (Rectangle){x-138,166,72,72};
        if (pot) label(ui,TextFormat("%d",pot),x-127,202,25,26,UI_SEA);
        ui_image(ui,ui->art->food[job->food],icon,WHITE,true);
        if (job->ticks > 0) {
            label(ui, recipes[job->food].name, x + 34, 184, r.width - 100, 26, UI_BARK);
            timer(ui, x + 34, 218, production_eta(boost,job->ticks,ui->game->fast));
        }
    }
    if (job->food >= 0 && job->ticks == 0) {
        bool batch = ui->game->batch_shift;
        bool full = !city_batch_fits(ui->game->city,&ui->game->day,job->food);
        if (batch && ui_hover(ui, r)) ui->act = collect;
        ui_bar_button(ui, full ? UI_PLANK : UI_GREEN, (Rectangle){x - 50, 172, 176, 60},
                      full ? "Pantry full" : batch ? "Collect all" : "Collect", collect, true);
    }
}

// Leave each range and its activity visible while another page is open.
static void garden_tabs(Ui *ui, GardenPage page, int slots, int boost)
{
    _Static_assert(PLOT_COUNT+CITY_PLOTS <= 6*PLOTS_PER_PAGE && POT_LIMIT <= 3*PLOTS_PER_PAGE,
                   "Allow room for another planting tab");
    const Game *g = ui->game;
    float step = 1060.0f/page.pages;
    bool compact = page.pages > 2;
    bool stacked = page.pages >= 4;
    bool narrow = page.pages >= 5;
    float title = page.pages == 6 ? 80 : stacked ? 88 : compact ? 96 : 180;
    for (int p = 0; p < page.pages; ++p) {
        Rectangle tab = {116+step*p,160,step-12,46};
        bool selected = page.index == p;
        if (!selected)
            ui_bar_button(ui,UI_BLUE,tab,NULL,(Action){ACT_GARDEN_PAGE,p},true);
        if (!ui->draw) continue;

        float x = tab.x+title/2+5, y = tab.y+tab.height/2;
        if (selected) {
            Rectangle face = {tab.x+4,tab.y+2,tab.width-8,tab.height-4};
            DrawRectangleRounded(face,.55f,8,UI_SEA);
            DrawRectangleRoundedLinesEx(face,.55f,8,3,UI_HONEY);
            DrawTriangle((Vector2){x-11,y+21},(Vector2){x,y+26},(Vector2){x+11,y+21},UI_HONEY);
        }
        GardenPage span = planting_page(g->station,slots,p);
        int first = span.first+1, last = span.end;
        const char *range = first == last ? TextFormat(g->station == POTS ? "Pot %d" : "Plot %d",first) :
                            compact ? TextFormat("%d-%d",first,last) :
                            TextFormat(g->station == POTS ? "Pots %d-%d" : "Plots %d-%d",first,last);
        if (!selected && !compact) range = TextFormat(p ? "%s  >" : "<  %s",range);
        Font f = ui_font(&ui->art->title);
        ui_text(ui,f,range,(Vector2){x,y-(stacked ? 9 : 1)},ui_fit(f,range,stacked ? 21 : 26,title-20),
                selected ? UI_HONEY : UI_CREAM);

        GardenStatus s = garden_status(g,p);
        // With four or more tabs, put the vacancy count under the range so the
        // ready and full counts can still be read at the minimum window size.
        if (stacked) {
            const char *empty = TextFormat("%d empty",s.empty);
            ui_text(ui,f,empty,(Vector2){x,y+9},ui_fit(f,empty,17,title-20),s.empty ? UI_AQUA : UI_CREAM);
        }
        float left = tab.x+title, w = tab.width-title-18;
        DrawRectangleRounded((Rectangle){left,y-16,w,32},.7f,8,UI_SEA);
        if (!s.ready && !s.full && s.next_ticks) {
            int eta = production_eta(boost,s.next_ticks,g->fast);
            if (!stacked)
                label(ui,s.empty ? TextFormat("%d empty",s.empty) : "Growing",left+.23f*w,y,.4f*w,22,UI_AQUA);
            const char *time = ui_countdown(ui_job_eta(g,eta));
            if (page.pages == 6) {
                label(ui,"Next",left+.5f*w,y-8,w-8,17,UI_CREAM);
                label(ui,time,left+.5f*w,y+8,w-8,17,UI_CREAM);
            } else {
                label(ui,TextFormat(compact ? "Next %s" : "Next in %s",time),
                      left+(stacked ? .5f : .70f)*w,y,(stacked ? .9f : .51f)*w,22,UI_CREAM);
            }
        } else if (narrow) {
            label(ui,TextFormat("%d ready",s.ready),left+.5f*w,y-8,w-8,17,s.ready ? UI_KELP : UI_CREAM);
            label(ui,TextFormat("%d full",s.full),left+.5f*w,y+8,w-8,17,s.full ? UI_HONEY : UI_CREAM);
        } else if (stacked) {
            label(ui,TextFormat("%d ready",s.ready),left+.29f*w,y,.48f*w,21,s.ready ? UI_KELP : UI_CREAM);
            label(ui,TextFormat("%d full",s.full),left+.76f*w,y,.38f*w,21,s.full ? UI_HONEY : UI_CREAM);
        } else {
            label(ui,TextFormat("%d ready",s.ready),left+.19f*w,y,.31f*w,22,s.ready ? UI_KELP : UI_CREAM);
            label(ui,TextFormat("%d full",s.full),left+.49f*w,y,.26f*w,22,s.full ? UI_HONEY : UI_CREAM);
            label(ui,TextFormat("%d empty",s.empty),left+.80f*w,y,.34f*w,22,s.empty ? UI_AQUA : UI_CREAM);
        }
    }
}

enum { MAX_POT_COLUMNS = 12, TWO_ROW_POTS = 2*MAX_POT_COLUMNS };
_Static_assert(UNPAGED_POTS <= 3*MAX_POT_COLUMNS && (int)PLOTS_PER_PAGE <= TWO_ROW_POTS,
               "Allow room for more pot cards");

// The start check uses local ordinals at a branch. Collect and discard
// carry a job_slot within the selected address's action range.
static int jobs(Ui *ui, const CityBranch *branch, int boost, int count, bool single_plot, GardenPage page)
{
    const Game *g = ui->game;
    int free_slot = available_slot(g);
    bool paged = page.pages > 1;
    if (paged) {
        garden_tabs(ui,page,count,boost);
        count = page.end-page.first;
    }
    bool three_rows = g->station == POTS && count > TWO_ROW_POTS;
    int columns = count > 7 ? (count + 1) / 2 : count;
    // Keep pots 25–30 in their original ten-column grid. Widen only as needed.
    if (three_rows) columns = count <= 30 ? 10 : (count + 2) / 3;
    float step = 936.0f / columns;
    if (paged) step = fminf(step,300);
    float gap = columns > 9 ? 6 : 12;
    float height = count > 7 ? (paged || columns > 6 ? 60 : 56) : paged ? 92 : 80;
    float left = paged ? 698-step*columns/2 : 230;
    float top = paged ? (count > 7 ? 214 : 232) : 162;
    int used = 0;
    for (int i = 0; i < count; ++i) {
        int slot = single_plot ? g->slot : job_slot(g->station, page.first+i);
        const Job *job = branch ? &branch->jobs[i] : &g->day.kitchen.jobs[slot];
        if (job->food >= 0) ++used;
        bool next = (branch ? i : slot) == free_slot;
        Rectangle r = {left + gap/2 + (i % columns) * step, top + (i / columns) * 68,
                       step - gap, height};
        Action collect = shop_action(branch,g->batch_shift ? ACT_COLLECT_ALL : ACT_COLLECT,slot);
        int number = paged || (!single_plot && g->station == POTS) ? page.first+i+1 : 0;
        if (paged || count > 3) compact_job(ui,collect,*job,boost,r,next,number);
        else job_card(ui,collect,job,boost,r,(count > 1 || number) && next,number);
    }
    if (ui->draw) {
        char text[32];
        if (paged) snprintf(text,sizeof text,"%d / %d",page.index+1,page.pages);
        else snprintf(text, sizeof text, "%d / %d", used, count);
        float y = paged ? 278 : three_rows ? 260 : count > 7 ? 224 : 202;
        Font font = ui_font(&ui->art->title);
        ui_text(ui, font, paged ? "Page" : "Jobs", (Vector2){174, y - 19}, 30, UI_CREAM);
        ui_text(ui, font, text, (Vector2){174, y + 17}, ui_fit(font,text,30,104), UI_HONEY);
    }
    return free_slot;
}

typedef struct {
    float name_y, name_size, stock_y, stock_size;
    float icon_size, icon_bottom, cost_y, cost_size;
    float hint_y, hint_size, button_y, button_height;
} RowLayout;

static RowLayout row_layout(float height)
{
    if (height < 60) // Six or seven grill recipes on a page
        return (RowLayout){-11,24,12,19, 25,3,13,18, -15,18,-5,29};
    if (height < 80)
        return (RowLayout){-13,27,14,22, 34,7,18,21, -19,21,-7,37};
    return (RowLayout){-17,32,18,26, 48,7,24,26, -26,25,-11,50};
}

/* Each cost gets a column, including coins. Keep the six-part burger on one line. */
static const char *costs(const Ui *ui, int food, float y, RowLayout layout)
{
    const FirstDay *d = &ui->game->day;
    const Kitchen *k = &d->kitchen;
    const Recipe *recipe = &recipes[food];
    int jelly = recipe_jelly(food);
    int count = (recipe->price > 0) + (jelly > 0);
    for (int i = 0; i < FOOD_COUNT; ++i)
        if (recipe->needs[i] > 0) ++count;
    if (!count) {
        label(ui, "Free", 756, y, 180, 30, UI_CREAM);
        return NULL;
    }
    const char *missing = NULL;
    bool inline_cost = recipe->station == FARM || recipe->station == FRUIT ||
                       (recipe->station == JUICER && layout.icon_size < 40);
    float step = fminf(food == SALTY_BANANA || gift_item(food) ? 192 : inline_cost ? 134 : 92, 408.0f / count);
    float x = 756 - (count - 1) * step / 2;
    for (int i = -1; i <= FOOD_COUNT; ++i) {
        bool jar = i == FOOD_COUNT;
        int need = jar ? jelly : i < 0 ? recipe->price : recipe->needs[i];
        if (need <= 0) continue;
        int have = jar ? d->jelly : i < 0 ? k->coins : k->stock[i];
        Texture2D icon = jar ? ui->art->ui[UI_JELLY] : i < 0 ? ui->art->ui[UI_COINS] : ui->art->food[i];
        char text[32];
        snprintf(text, sizeof text, "%d/%d", have, need);
        float size = layout.icon_size;
        float width = count == 1 ? 156 : 76;
        if (inline_cost) width = fminf(width,ui_measure(ui_font(&ui->art->title),text,25).x);
        Rectangle box = inline_cost ? (Rectangle){x-width/2-19,y-21,42,42} :
                                      (Rectangle){x-size/2,y-size+layout.icon_bottom,size,size};
        if (recipe->station == FRUIT && layout.icon_size < 30)
            box = (Rectangle){x-width/2-13,y-16,32,32};
        Color ink = have < need ? UI_CORAL : UI_KELP;
        if (food == SALTY_BANANA || gift_item(food)) {
            // Both scoop illustrations are yellow cups at tray size.
            ui_image(ui,icon,(Rectangle){x-88,y-29,58,58},WHITE,true);
            const char *name = gift_item(food) ? recipes[i].name : i == SEA_SALT ? "Sea Salt" : "Banana";
            label(ui,name,x+22,y-14,115,23,UI_CREAM);
            label(ui,text,x+22,y+14,115,25,ink);
        } else {
            ui_image(ui,icon,box,WHITE,true);
            label(ui,text,inline_cost ? x+26 : x,inline_cost ? y : y+layout.cost_y,
                  inline_cost ? width : step-4,inline_cost ? 25 : layout.cost_size,ink);
        }
        if (have < need && !missing) {
            if (i == BANANA || i == PAPRIKA) missing = "Buy at Barg'N-Mart";
            else if (i == CHUM_SLURRY || i == CHUM_GREASE) missing = "Use Chuminator";
            else if (i == SEA_FLOWER || i == CUP_CORAL) missing = "Grow in a pot";
            else if (i == POTATO) missing = "Harvest potatoes";
            else if (i == SPONGE_CAKE) missing = "Bake Sponge Cake";
            else if (i == SEA_SALT) missing = "Scoop Sea Salt";
            else if (i == BANANA_ICE) missing = "Scoop Banana";
            else if (i == APPLE)
                missing = day_trees(d,APPLE_TREE) ? "Pick or buy apples" : "Buy at Barg'N-Mart";
            else if (i == FOOD_ORANGE)
                missing = day_trees(d,ORANGE_TREE) ? "Pick or buy oranges" : "Buy at Barg'N-Mart";
            else if (orchard_only(i))
                missing = i == LEMON ? "Harvest lemons" : "Harvest limes";
            else if (i == FOOD_KELP)
                missing = "Harvest kelp";
            else if (!jar && i >= 0 && recipe_drink(i))
                missing = TextFormat("Make %s",recipes[i].name);
            else
                missing = TextFormat("Need %s", jar ? "jelly" : i < 0 ? "coins" : recipes[i].name);
        }
        x += step;
    }
    return missing;
}

const char *ui_planting_caption(const Game *g, int number, int quantity)
{
    if (g->batch_shift) {
        if (!review_planting(g)) return "Fill slots";
        return number && quantity ? TextFormat("Review x%d",quantity) : "Review cost";
    }
    // The individual plot title and paged Seed Shop cards show plot numbers.
    bool numbered = g->station == FARM && (g->slot >= 0 || day_slots(&g->day,FARM) > PLOTS_PER_PAGE);
    return numbered && number && quantity ? TextFormat("Plant on %d",number) : "Plant";
}

// Plots and pots only cost coins. Show the same affordable quantity as the
// review, with the harvest separate from the destination number.
static const char *planting_costs(const Ui *ui, int food, int slot, float y)
{
    const Game *g = ui->game;
    const Recipe *recipe = &recipes[food];
    const Kitchen *k = &g->day.kitchen;
    bool pots = recipe->station == POTS;
    int number = 0, empty = 0, pending = 0, slots = day_slots(&g->day,recipe->station);
    for (int i = 0; i < slots; ++i) {
        int job = job_slot(recipe->station,i);
        if (job == slot) number = i+1;
        if (k->jobs[job].food < 0) ++empty;
        if (k->jobs[job].food == food) pending += recipe->yield;
    }
    int quantity = g->batch_shift ? empty : 1;
    if (recipe->price > 0 && k->coins/recipe->price < quantity) quantity = k->coins/recipe->price;
    int cost = quantity ? quantity*recipe->price : recipe->price;
    ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){568,y-20,40,40},WHITE,true);
    label(ui,TextFormat("%d / %d",k->coins,cost),692,y,158,24,k->coins < cost ? UI_CORAL : UI_KELP);
    int room = planting_room(g,food), harvest = quantity*recipe->yield;
    if (number && quantity && room < harvest) {
        // Both lines count harvested items, even for crops that yield two per plot.
        label(ui,TextFormat("Growing + ripe: %d",pending),867,y-11,176,20,UI_CREAM);
        label(ui,TextFormat("Fits %d of %d more",room,harvest),867,y+10,176,22,UI_CORAL);
    } else {
        const char *unavailable = !pots ? "No empty plot here" : !empty ? "No free pot" :
                                  g->slot >= 0 ? "This pot is busy" : "No empty pot here";
        const char *hint = !number ? unavailable : !quantity ? "Need coins" : TextFormat("Harvest: %d",harvest);
        label(ui,hint,867,y,176,23,number && quantity ? UI_CREAM : UI_CORAL);
    }
    if (pots) {
        const char *target = g->batch_shift ? TextFormat("%d empty",empty) :
                             number ? TextFormat("Pot %d",number) : "Occupied";
        label(ui,target,1064,y-26,176,25,UI_SEA);
    }
    return ui_planting_caption(g,number,quantity);
}

static void recipe_row(Ui *ui, const CityBranch *branch, int food, int slot, int boost, float y, float height)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const Recipe *recipe = &recipes[food];
    bool enabled = slot >= 0 && (g->branch_selected ? branch_can_start(g->city,g->branch_selected,slot,food)
                                                    : day_can_start(d,slot,food));
    bool batch = ui->game->batch_shift;
    Action start = shop_action(branch,batch ? ACT_START_ALL : ACT_START_JOB,food);
    RowLayout layout = row_layout(height);
    bool fits = city_batch_fits(g->city,d,food);
    bool market = recipe->station == FRUIT;
    bool compact = market || ((recipe->station == JUICER || recipe->station == GRILL ||
                               recipe->station == CHUM_GRILL) && height < 80 && enabled && fits);
    if (compact || recipe->station == FARM) {
        layout.button_height = fminf(44,height);
        layout.button_y = -layout.button_height/2;
    }
    Rectangle row = {116, y - height / 2, 1048, height};
    bool hot = batch && enabled && ui_hover(ui, row);
    if (hot) ui->act = start;
    if (ui->draw) {
        DrawRectangleRounded(row, 0.26f, 8, UI_PARCH);
        DrawRectangleRoundedLinesEx(row, 0.26f, 8, 3, hot ? UI_AQUA : UI_TEAK);
        Rectangle stage = market ? (Rectangle){122,row.y+3,56,height-6} :
                                   (Rectangle){122,row.y+5,96,height-10};
        DrawRectangleRounded(stage, 0.25f, 8, (Color){184, 232, 236, 255});
        ui_image(ui, ui->art->food[food], stage, WHITE, true);
        if (market) label(ui,recipe->name,237,y,110,26,UI_SEA);
        else label(ui, recipe->name, 320, y + layout.name_y, 194, layout.name_size, UI_SEA);
        char text[64];
        int held = counter_held(g->city,food);
        if (held) snprintf(text,sizeof text,"%d free, %d held",d->kitchen.stock[food],held);
        else snprintf(text,sizeof text,market ? "%d / %d" : "Stock: %d / %d",
                      d->kitchen.stock[food],city_stock_limit(g->city,d,food));
        label(ui, text, market ? 355 : 320, market ? y : y + layout.stock_y,
              market ? 114 : 190, market ? 24 : layout.stock_size,
              fits ? UI_BARK : (Color){162,43,24,255});
        timer(ui, 482, y, production_eta(boost,day_recipe_ticks(d,food),g->fast));
        DrawRectangleRounded((Rectangle){548, row.y + 3, 416, height - 6}, 0.22f, 8, UI_SEA);
    }
    Rectangle button = {976, y + layout.button_y, 176, layout.button_height};
    if (recipe->station == FARM || recipe->station == POTS) {
        const char *caption = ui->draw ? planting_costs(ui,food,slot,y) : NULL;
        ui_bar_button(ui,UI_GREEN,button,caption,start,enabled);
        return;
    }
    if (ui->draw) {
        char text[64];
        const char *missing = costs(ui, food, y, layout);
        if (slot < 0)
            snprintf(text, sizeof text, "No free slot");
        else if (missing)
            snprintf(text, sizeof text, "%s", missing);
        else if (!fits)
            snprintf(text, sizeof text, "Needs room for %d",recipe->yield);
        else
            snprintf(text, sizeof text, recipe->station == FRUIT ? "Get %d" : "Makes %d", recipe->yield);
        if (!compact)
            label(ui, text, 1064, y + layout.hint_y, 184, layout.hint_size,
                  enabled && fits ? UI_SEA : (Color){162, 43, 24, 255});
    }
    const char *verb = food == CHUM_FRIES ? "Fry" : food == CHUM_SHAKE ||
                       food == ORANGE_NUT || food == CITRUS_SLURVEY || food == SALTY_BANANA || food == WANNANANA ?
                       "Blend" : verbs[recipe->station];
    const char *action = market && !enabled ? (slot < 0 ? "No free slot" : "Need coins") :
                         batch && review_planting(g) ? "Review cost" :
                         batch ? "Fill slots" : compact ? TextFormat("%s %d",verb,recipe->yield) : verb;
    ui_bar_button(ui, UI_GREEN, button, action, start, enabled);
}

static const char *home_hint(const FirstDay *day)
{
    if (day_slots(day,HOME_KITCHEN) == HOME_COUNT)
        return day->jelly_toast_made ? "All slots open. Get jelly from fishing or a trap in the Fields."
                                     : "Collect Jellied Toast to unlock the Jelly Patty.";
    if (!day->jelly_toast_made)
        return "Collect your first Jellied Toast to unlock another slot and the Jelly Patty.";
    bool neighbor = day_population(day) < RESIDENT_COUNT;
    int left = HOME_WISHES - day->growth_orders;
    if (left > 0)
        return TextFormat("%sServe %d more %s for another slot.",
                          neighbor ? "Each new neighbor adds a slot.  " : "",
                          left, left == 1 ? "wish" : "wishes");
    if (neighbor) return "Each new neighbor adds a kitchen slot.";
    return "Bake Toast at the Bakery and catch jelly on a fishing trip.";
}

void full_panel(Ui *ui)
{
    const Game *g = ui->game;
    const Kitchen *k = &g->day.kitchen;
    int food = g->full_food, slot = g->full_slot % JOB_COUNT;
    if (food < 0 || food >= FOOD_COUNT || g->full_slot < 0) return;
    // A map pickup need not match the last kitchen panel the player visited.
    Station station = recipes[food].station;
    bool shared = city_second(g->city,station) != NULL;
    const CityBranch *branch = city_location(g->city,g->branch_selected);
    Action collect = shop_action(branch,ACT_COLLECT,slot);
    const Job *job = NULL;
    int ordinal;
    if (collect.value == g->full_slot && job_address(slot,&ordinal) == station) {
        if (!g->branch_selected) job = &k->jobs[slot];
        else if (branch && branch->station == station && !branch->construction && !branch->opening &&
                 ordinal < branch->slots && ordinal < BRANCH_JOB_COUNT)
            job = &branch->jobs[ordinal];
    }
    int number = branch ? branch->number : 1;
    int held = counter_held(g->city,food);
    int limit = city_stock_limit(g->city,&g->day,food), have = k->stock[food]+held, quantity = recipes[food].yield;
    bool ready = job && job->food == food && !job->ticks;
    bool fits = city_batch_fits(g->city,&g->day,food);
    // Completing a new home can expand production while this panel is open.
    if (ready && fits) {
        ui_panel(ui,(Rectangle){292,205,696,310});
        if (ui->draw) {
            const char *title = shared ? TextFormat("%s %d: Room available!",chain_name(station),number) : "Room available!";
            ui_text(ui,ui->art->title,title,(Vector2){640,275},ui_fit(ui->art->title,title,44,612),UI_HONEY);
            ui_text(ui,ui->art->title,TextFormat("%s   %d / %d",recipes[food].name,have,limit),
                    (Vector2){640,342},29,UI_CREAM);
        }
        ui_bar_button(ui,UI_BLUE,(Rectangle){366,397,234,64},"Wait",(Action){ACT_CLOSE,0},true);
        ui_bar_button(ui,UI_GREEN,(Rectangle){612,397,302,64},"Collect",collect,true);
        return;
    }
    ui_panel(ui,(Rectangle){262,110,756,552});
    if (ui->draw) {
        Font f = ui_font(&ui->art->title);
        const char *title = ready ? "Not enough room" : "Batch changed";
        if (shared && ready) title = TextFormat("%s %d: %s",chain_name(station),number,title);
        ui_text(ui,f,title,(Vector2){640,164},ui_fit(f,title,46,666),UI_HONEY);
        Rectangle card = {307,212,666,184};
        DrawRectangleRounded(card,.17f,10,UI_PARCH);
        DrawRectangleRoundedLinesEx(card,.17f,10,3,UI_TEAK);
        ui_image(ui,ui->art->food[food],(Rectangle){338,230,152,145},WHITE,true);
        label(ui,recipes[food].name,726,250,425,36,UI_SEA);
        label(ui,held ? TextFormat("Storage: %d / %d   (%d held)",have,limit,held) :
                       TextFormat("In pantry: %d / %d",have,limit),726,305,425,30,UI_BARK);
        label(ui,ready ? TextFormat("Ready: %d     Free up: %d",quantity,have-(limit-quantity))
                         : "Check the slot again.",
              726,351,425,26,(Color){162,43,24,255});
        const char *hint = g->day.wishes[DAVE].served ? "Use or sell some stock, then collect this batch."
                                                     : "Use some stock, then collect this batch.";
        ui_text(ui,f,hint,(Vector2){640,443},ui_fit(f,hint,29,650),UI_CREAM);
        ui_text(ui,f,"The batch stays ready until you collect or discard it.",
                (Vector2){640,484},25,UI_CREAM);
        ui_text(ui,f,"Discard frees this slot and leaves your pantry untouched.",
                (Vector2){640,526},24,UI_HONEY);
    }
    // Both map bubbles and station pickups end above y=566. Keep the
    // destructive target below them so a double-click can never discard.
    ui_bar_button(ui,UI_BLUE,(Rectangle){298,573,206,62},"Wait",(Action){ACT_CLOSE,0},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){510,573,205,62},"Pantry",(Action){ACT_PANTRY,0},true);
    ui_bar_button(ui,UI_RED,(Rectangle){721,573,261,62},"Discard batch",(Action){ACT_DISCARD_BATCH,g->full_slot},ready);
}

static bool shorter_job(Job job, int next_tier)
{
    int before = job.ticks;
    job_apply_upgrade(&job,next_tier);
    return job.ticks < before;
}

static const char *linked_preview(const Game *g, int tier)
{
    if (tier == UPGRADE_LIMIT) return "All locations have the maximum permanent upgrade.";
    int changed = 0;
    for (int i = 0; i < day_slots(&g->day,g->station); ++i)
        changed += shorter_job(g->day.kitchen.jobs[job_slot(g->station,i)],tier+1);
    const char *text = TextFormat("Jobs shortened by this upgrade:   #1: %d",changed);
    for (int n = 2; n <= BRANCH_LIMIT; ++n) {
        const CityBranch *b = city_numbered(g->city,g->station,n);
        if (!b) continue;
        changed = 0;
        for (int i = 0; i < b->slots; ++i) changed += shorter_job(b->jobs[i],tier+1);
        text = TextFormat("%s     #%d: %d",text,n,changed);
    }
    return text;
}

void upgrade_panel(Ui *ui)
{
    const Game *g = ui->game;
    bool shared = city_second(g->city,g->station) != NULL;
    const CityBranch *branch = city_location(g->city,g->branch_selected);
    int kind = production_kind(g,branch);
    if (kind < 0) return;
    if (g->station == FARM) kind = SEED_SHOP;
    if (g->station == POTS) kind = FLOWER_POT;
    int tier = g->day.upgrades[g->station];
    int cost = day_upgrade_cost(&g->day, g->station);
    int balance = g->day.jelly;
    bool maxed = tier == UPGRADE_LIMIT;
    bool afford = cost > 0 && balance >= cost;

    int boost = branch ? branch->boost : g->day.boost[g->station];
    ui_panel(ui, (Rectangle){224, 36, 832, 650});
    if (ui->draw) {
        Font f = ui_font(&ui->art->title);
        production_icon(ui,kind,branch,(Rectangle){266,54,114,88});
        int number = branch ? branch->number : 1;
        const char *name = shared ? TextFormat("%s %d",catalog[kind].name,number) : catalog[kind].name;
        ui_text(ui, f, name, (Vector2){550, 81}, ui_fit(f,name,43,325), UI_CREAM);
        ui_text(ui, f, "Upgrades & boosts", (Vector2){550, 121}, 26, UI_HONEY);
        DrawRectangleRounded((Rectangle){735, 66, 251, 70}, 1, 12, UI_SEA);
        ui_image(ui, ui->art->ui[UI_JELLY], (Rectangle){735, 60, 78, 80}, WHITE, true);
        label(ui, "Jelly balance", 885, 86, 158, 22, UI_AQUA);
        label(ui, TextFormat("%d", balance), 885, 116, 154, 34, UI_CREAM);

        Rectangle card = {264, 158, 752, 253};
        DrawRectangleRounded(card, .12f, 8, UI_PARCH);
        DrawRectangleRoundedLinesEx(card, .12f, 8, 3, UI_TEAK);
        label(ui, shared ? "Permanent upgrades for all locations" : "Permanent upgrades",
              640, 189, 686, 34, UI_SEA);
        for (int i = 1; i <= UPGRADE_LIMIT; ++i) {
            bool next = i == tier + 1;
            float x = 402 + (i - 1) * 238;
            Rectangle step = {x - 111, 217, 222, 107};
            DrawRectangleRounded(step, .24f, 8, next ? UI_SEA : UI_CREAM);
            if (next) DrawRectangleRoundedLinesEx(step, .24f, 8, 3, UI_HONEY);
            label(ui, TextFormat(next ? "Next: Tier %d" : "Tier %d", i), x, 238, 198, 23,
                  next ? UI_AQUA : UI_TEAK);
            label(ui, TextFormat("%d%% less time", i * 10), x, 270, 198, 29, next ? UI_CREAM : UI_SEA);
            label(ui, i <= tier ? "Unlocked" : TextFormat("%d jelly", upgrade_price(i)),
                  x, 302, 198, 24, next ? UI_HONEY : UI_TEAK);
        }
        const char *status = maxed ? "All tiers unlocked" :
            afford ? TextFormat("Jelly after upgrade: %d", balance - cost) :
                     TextFormat("Need %d more jelly", cost - balance);
        label(ui, status, 460, 367, 320, 25, maxed || afford ? UI_TEAK : (Color){162, 43, 24, 255});
        Rectangle quick = {264,427,752,165};
        DrawRectangleRounded(quick,.16f,10,UI_SEA);
        DrawRectangleRoundedLinesEx(quick,.16f,10,3,UI_AQUA);
        label(ui, shared ? TextFormat("Temporary boost: 2x at %s %d only",catalog[kind].name,number)
                         : "Temporary boost: 2x production",640,456,705,33,UI_HONEY);
        label(ui,"Town speed won't shorten the boost.",640,489,700,22,UI_CREAM);
        if (boost) {
            ui_image(ui,ui->art->ui[UI_TIMER],(Rectangle){460,516,55,55},WHITE,true);
            label(ui,TextFormat("Boost active   %s left",ui_countdown(boost)),683,544,320,31,UI_KELP);
        }
        const char *hint = shared ? linked_preview(g,tier) :
                           g->station == FARM ? "Applies to all plots, including crops already growing." :
                           g->station == POTS ? "Applies to all pots, including Flowers and Cup Coral already growing." :
                           "Applies to current and future batches at this building.";
        ui_text(ui,f,hint,(Vector2){640,628},ui_fit(f,hint,24,746),UI_CREAM);
    }
    // Keep spending controls away from the recipe start buttons underneath.
    ui_bar_button(ui, UI_GREEN, (Rectangle){628,335,327,65},
                  maxed ? "Max tier" : TextFormat("Upgrade: %d jelly",cost),
                  shop_action(branch,ACT_UPGRADE,g->station+(shared ? tier*STATION_COUNT : 0)), !maxed && afford);
    if (!boost) {
        for (int i = 0; i < 2; ++i) {
            int minutes = i ? 10 : 5, price = boost_price(minutes);
            ui_bar_button(ui,UI_BLUE,(Rectangle){318+329*i,510,315,66},
                          TextFormat("%d min  /  %d jelly",minutes,price),
                          shop_action(branch,i ? ACT_BOOST_10 : ACT_BOOST_5,g->station),balance >= price);
        }
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1026,52},74,NULL,(Action){ACT_CLOSE,0},true);
}

static void lab_button(Ui *ui)
{
    const Game *g = ui->game;
    int ticks = g->day.lab_ticks;
    const char *text = ticks < 0 ? "Lab reward ready!" : ticks > 0 ?
        TextFormat("Karen's lab  %s",ui_countdown(g->fast ? (ticks+19)/20 : ticks)) : "Karen's lab";
    ui_bar_button(ui,ticks < 0 ? UI_GREEN : UI_BLUE,(Rectangle){895,582,266,64},
                  text,(Action){ACT_LAB_PANEL,0},true);
}

static void bucket_locked(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    bool placed = day_placed(d,CHUMINATOR_LOT);
    int price = CHUMINATOR_PRICE;
    bool afford = d->kitchen.coins >= price;
    ui_panel(ui,(Rectangle){80,128,1120,556});
    if (ui->draw) {
        Font f = ui->art->title;
        ui_plank(ui,(Rectangle){420,86,440,83});
        ui_text(ui,f,"Chum Bucket",(Vector2){640,126},47,UI_CREAM);
        Rectangle stage = {132,196,1016,348};
        DrawRectangleRounded(stage,.12f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(stage,.12f,12,4,UI_BARK);
        ui_image(ui,ui->art->objects[CHUMINATOR],(Rectangle){158,235,310,264},WHITE,true);
        ui_image(ui,ui->art->people[PLANKTON],(Rectangle){401,377,119,134},WHITE,true);
        ui_text(ui,f,"The grill needs chum!",(Vector2){812,265},40,UI_CREAM);
        label(ui,"Grind Chum Chunks at the Chuminator.",812,330,566,30,UI_AQUA);
        label(ui,"Turn them into patties and burgers here.",812,368,566,30,UI_CREAM);
        const char *status = placed ? TextFormat("Chuminator opens in %s",ui_countdown(lot_eta(g,CHUMINATOR_LOT))) :
                             TextFormat("Chuminator: %d coins   /   You have %d",price,d->kitchen.coins);
        label(ui,status,812,453,544,28,UI_HONEY);
    }
    // Keep the site and lab targets separate, even as construction completes.
    ui_bar_button(ui,placed ? UI_BLUE : UI_GREEN,(Rectangle){290,582,390,64},
                  placed ? "Find Chuminator" : afford ? "Place Chuminator" :
                  TextFormat("Need %d more coins",price-d->kitchen.coins),
                  placed ? (Action){ACT_FIND,CHUMINATOR} : (Action){ACT_LOT,CHUMINATOR_LOT},
                  placed || (afford && day_unlocked(d,CHUMINATOR_LOT)));
    lab_button(ui);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1170,151},74,NULL,(Action){ACT_CLOSE,0},true);
}

static void market_shelf(Ui *ui, const CityBranch *branch)
{
    const FirstDay *day = &ui->game->day;
    if (ui->draw) {
        DrawRectangleRounded((Rectangle){116, 482, 1048, 46}, .55f, 8, UI_SEA);
        label(ui, "Specials", 216, 505, 174, 34, UI_HONEY);
        label(ui, city_locations(ui->game->city,FRUIT,false) > 1 ?
                  "Shared by all markets, one per click" : "Straight to your pantry, one per click",
              560, 505, 486, 24, UI_CREAM);
        ui_image(ui, ui->art->ui[UI_TIMER], (Rectangle){852, 487, 36, 36}, WHITE, false);
        label(ui, "Refresh in", 966, 505, 138, 25, UI_AQUA);
        label(ui, ui_countdown(MARKET_TICKS - day->market.elapsed), 1090, 505, 106, 31, UI_CREAM);
    }
    for (int i = 0; i < MARKET_OFFERS; ++i) {
        MarketOffer offer = day_market_offer(day, i);
        if (offer.food < 0 || offer.food >= FOOD_COUNT) continue;
        int have = day->kitchen.stock[offer.food]+counter_held(ui->game->city,offer.food);
        int limit = city_stock_limit(ui->game->city,day,offer.food);
        bool afford = day->kitchen.coins >= offer.price;
        const char *reason = offer.left <= 0 ? "Sold out" : have >= limit ? "Pantry full" :
                             !afford ? "Need coins" : NULL;
        float x = 116 + 354 * i;
        if (ui->draw) {
            Rectangle card = {x, 538, 340, 112};
            DrawRectangleRounded(card, .2f, 8, UI_PARCH);
            DrawRectangleRoundedLinesEx(card, .2f, 8, 3, UI_TEAK);
            DrawCircleV((Vector2){x + 44, 574}, 31, UI_CREAM);
            ui_image(ui, ui->art->food[offer.food], (Rectangle){x + 16, 546, 56, 56}, WHITE, true);
            label(ui, recipes[offer.food].name, x + 152, 560, 148, 27, UI_SEA);
            label(ui, TextFormat("%d left", offer.left), x + 152, 588, 148, 22, UI_TEAK);
            DrawRectangleRounded((Rectangle){x + 234, 551, 96, 44}, 1, 8, UI_SEA);
            ui_image(ui, ui->art->ui[UI_COINS], (Rectangle){x + 236, 553, 40, 40}, WHITE, false);
            label(ui, TextFormat("%d", offer.price), x + 299, 573, 50, 27, afford ? UI_KELP : UI_CORAL);
            label(ui, TextFormat("Stock: %d / %d", have, limit), x + 84, 624, 152, 22, UI_BARK);
        }
        // A refresh between press and release must invalidate the old price and item.
        Action buy = shop_action(branch,ACT_MARKET_BUY,day->market.round*MARKET_OFFERS+i);
        ui_bar_button(ui, UI_GREEN, (Rectangle){x + 164, 601, 170, 45}, reason ? reason : "Buy 1",
                      buy, !reason);
    }
}

static void bucket_footer(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    if (ui->draw) {
        bool asking = d->wishes[PLANKTON].food == CHUM_BURGER && day_hungry(d,PLANKTON);
        bool klone = day_recipe(d,KRABBY_KLONE);
        const char *hint = !klone && d->wishes[PLANKTON].food == TOAST && day_lesson(d,PLANKTON) == KRABBY_KLONE ?
                           "Serve Plankton plain Toast to learn the Krabby Klone." :
                           day_built(d,WORKSHOP_LOT) ? "Only Plankton and the Toasterbots order stocked chum meals." :
                           d->chum_served ? "See Build > Services for Plankton's Workshop goals." :
                           !d->chum_made ? "Collect a Chum Burger for Plankton's next wish." :
                           !d->kitchen.stock[CHUM_BURGER] ? "Keep a Chum Burger in stock for Plankton." :
                           asking ? "Plankton wants his Chum Burger now!" :
                           "Plankton will ask for a Chum Burger on his next eligible wish.";
        DrawRectangleRounded((Rectangle){116,580,758,68},.4f,8,UI_SEA);
        const char *guide = !d->chum_served ? "1 Chum Chunk from the Chuminator  >  Chum Patty + Bun  >  Chum Burger" :
                            !day_recipe(d,PAPRIKA) ? "Open Barg'N-Mart for Paprika to season Chum Fries." :
                            !day_recipe(d,POTATO) ? "Reach level 9 for potatoes to make Chum Fries." :
                            "Get Slurry and Grease at the Chuminator and Paprika at Barg'N-Mart.";
        label(ui,guide,
              495,599,725,24,UI_HONEY);
        label(ui,hint,495,629,725,22,d->chum_served ? UI_KELP : UI_CREAM);
    }
    lab_button(ui);
}

static void add_pot_button(Ui *ui, Rectangle button, int pots)
{
    const Game *g = ui->game;
    int limit = city_pot_limit(g->city,&g->day);
    int lot = pot_lot(pots);
    bool available = lot >= 0 && city_pot_available(g->city,&g->day,lot);
    int price = lot >= 0 ? lot_prices[lot] : 0;
    const char *text = !available ? TextFormat("%d/%d pots placed",pots,limit) :
                       price ? TextFormat("Pot %d/%d: %d coins",pots+1,limit,price) :
                               TextFormat("Free pot %d/%d",pots+1,limit);
    ui_bar_button(ui,UI_GREEN,button,text,(Action){ACT_LOT,lot},available && g->day.kitchen.coins >= price);
}

static void gifts_footer(Ui *ui, const CityBranch *branch, int food, int slots)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    int who = gift_recipient(d,food);
    if (who < 0) return;
    int pots = day_slots(d,POTS);
    int rest = d->gifts[food-BOUQUET].cooldown;
    Payout reward = gift_reward(food);
    // Keep View gifts on the original lower button when a City tier is full.
    bool add = food == BOUQUET && (pots <= POT_COUNT || pots < city_pot_limit(g->city,d));
    bool shared = city_second(g->city,g->station) != NULL;
    if (ui->draw) {
        DrawRectangleRounded((Rectangle){116,442,1048,112},.3f,10,UI_SEA);
        ui_image(ui,ui_person(ui,who),(Rectangle){138,450,98,94},WHITE,true);
        const char *title = TextFormat("%s for %s   +%d coins   +%d XP",shared ? "Shared gift" : "Gift",
                                       resident_names[who],reward.coins,reward.xp);
        label(ui,title,514,475,540,31,UI_HONEY);
        const char *hint = !pots ? "Place a free Flower Pot to start." :
                           rest ? TextFormat("Next gift in %s",ui_countdown(ui_job_eta(g,rest))) :
                           d->kitchen.stock[food] ? "Drag the gift to the pink heart in town." :
                           "Grow Flowers and Cup Coral in Manage pots.";
        label(ui,hint,514,520,540,24,UI_CREAM);
        ui_image(ui,ui->art->ui[UI_JELLY],(Rectangle){120,571,54,54},WHITE,true);
        label(ui,TextFormat("%d jelly",d->jelly),248,599,147,26,UI_SEA);
        label(ui,TextFormat("%d / %d slots%s",slots,GIFT_SLOTS,shared ? " here" : ""),445,599,220,27,UI_SEA);
    }
    if (pots)
        ui_bar_button(ui,UI_BLUE,(Rectangle){817,449,315,48},TextFormat("Manage pots  (%d)",pots),
                      shop_action(branch,ACT_FLOWER_STATION,POTS),true);
    Rectangle button = {817,pots ? 500 : 468,315,pots ? 48 : 60};
    if (add) add_pot_button(ui,button,pots);
    else ui_bar_button(ui,UI_GREEN,button,"View gifts",shop_action(branch,ACT_GIFT_TRAY,1),true);
    if (add && pots)
        ui_bar_button(ui,UI_GREEN,(Rectangle){569,569,196,60},"View gifts",shop_action(branch,ACT_GIFT_TRAY,1),true);
    int next = job_slot(g->station,slots);
    bool more = slots < GIFT_SLOTS;
    ui_bar_button(ui,UI_BLUE,(Rectangle){777,569,370,60},
                  more ? TextFormat("Add slot: %d jelly",GIFT_SLOT_PRICE) : "All slots open",
                  shop_action(branch,ACT_GIFT_SLOT,next),more && d->jelly >= GIFT_SLOT_PRICE);
}

static void plant_panel(Ui *ui)
{
    const Game *g = ui->game;
    int food = g->planting.food, count = g->planting.count;
    if ((unsigned)food >= FOOD_COUNT || count <= 0) return;
    bool pots = recipes[food].station == POTS;
    if (!pots && recipes[food].station != FARM) return;
    int cost = count * recipes[food].price;
    bool current = planting_current(g) && g->day.kitchen.coins >= cost;
    ui_panel(ui,(Rectangle){228,166,824,388});
    ui_plank(ui,(Rectangle){414,119,452,88});
    if (ui->draw) {
        label(ui,TextFormat("Plant %s",recipes[food].name),640,161,392,44,UI_CREAM);
        DrawRectangleRounded((Rectangle){252,221,776,132},.2f,10,UI_SEA);
        ui_image(ui,ui->art->food[food],(Rectangle){278,234,105,105},WHITE,true);
        label(ui,TextFormat("%d / %d %s",count,g->planting.maximum,pots ? "pots" : "plots"),691,265,321,38,UI_CREAM);
        label(ui,TextFormat("%d x %d coins   =   %d coins total",count,recipes[food].price,cost),
              692,321,610,28,UI_HONEY);
        int harvest = count*recipes[food].yield, room = planting_room(g,food);
        const char *summary = !current ? "The planting order changed. Cancel and review again." :
            room < harvest ? TextFormat("After growing and ripe crops: room for %d of %d     Coins left: %d",
                                        room,harvest,g->planting.balance-cost) :
                             TextFormat("Harvest: %d     Coins left after planting: %d",
                                        harvest,g->planting.balance-cost);
        label(ui,summary,640,395,748,27,current && room >= harvest ? UI_SEA : (Color){128,34,19,255});
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){425,234,85,62},"-",(Action){ACT_PLANT_DELTA,-1},current && count > 1);
    ui_bar_button(ui,UI_BLUE,(Rectangle){872,234,85,62},"+",(Action){ACT_PLANT_DELTA,1},
                  current && count < g->planting.maximum);
    ui_bar_button(ui,UI_BLUE,(Rectangle){281,449,288,70},"Cancel",(Action){ACT_CLOSE,0},true);
    ui_bar_button(ui,UI_GREEN,(Rectangle){586,449,414,70},TextFormat("Plant for %d coins",cost),
                  (Action){ACT_PLANT_CONFIRM,g->planting.serial},current);
}

void production_panel(Ui *ui)
{
    const Game *g = ui->game;
    if (g->panel == PLANT_PANEL) {
        plant_panel(ui);
        return;
    }
    bool shared = city_second(g->city,g->station) != NULL;
    const CityBranch *branch = city_location(g->city,g->branch_selected);
    int kind = production_kind(g,branch);
    if (kind < 0) return;
    bool bucket = g->station == CHUM_GRILL;
    if (bucket && (!day_built(&g->day,CHUM_LOT) || !day_built(&g->day,CHUMINATOR_LOT))) {
        bucket_locked(ui);
        return;
    }
    int foods[FOOD_COUNT], count = kitchen_recipes(&g->day,g->station,foods);
    if (!count) return;
    DishPage menu = dish_page(count,RECIPE_ROWS,g->recipe_page);
    bool single = kind == GARDEN || kind == FLOWER_POT;
    if (single && job_station(g->slot) != g->station) return;
    int slots = branch ? branch->slots : single ? 1 : day_slots(&g->day, g->station);
    if (!slots) return;
    int boost = branch ? branch->boost : g->day.boost[g->station];
    bool market = g->station == FRUIT;
    GardenPage page = planting_page(g->station,slots,g->garden_page);
    bool paged = page.pages > 1;
    float extra = paged ? 96 : slots > 7 ? 44 : 0;
    // Keep at least 48 px of content in even the busiest grill.
    float recipe_space = paged ? 396 : menu.rows == 7 ? 398 : g->station == FARM && count >= 4 ? 384 :
                         bucket ? 288 : 368; // Leave room for the Bucket footer.
    // Leave room for the shop and purchase buttons at y=585.
    if (g->station == POTS && extra) {
        if (!paged && slots > TWO_ROW_POTS) extra += 68;
        recipe_space = slots > TWO_ROW_POTS ? 292 : 276;
    }
    bool freezer = g->station == FREEZER;
    bool shakes = g->station == SHAKE_BAR && city_home_count(g->city);
    float step = market ? 188.f/count : freezer ? fminf(98,316.f/count) : fminf(144,(recipe_space-extra)/menu.rows);
    bool home = g->station == HOME_KITCHEN;
    int tier = g->day.upgrades[g->station];
    bool gifts = g->station == FLORIST || g->station == PERFUMERY;
    bool contest = !branch && g->station == GRILL && day_present(&g->day,NEPTUNE);
    bool allowance = !branch && g->station == GRILL && day_present(&g->day,PEARL) && !g->day.pearl_line;
    int counter = selected_counter(g);
    ui_panel(ui, (Rectangle){80, 70, 1120, gifts ? 590 : g->station == POTS ? 604 : bucket || market ? 614 :
                            242 + extra + menu.rows * step + (home ? 84 : freezer ? 74 : shakes ? 90 : 0)});
    if (ui->draw) {
        Font f = ui_font(&ui->art->title);
        if (g->message_time <= 0) {
            DrawRectangleRounded((Rectangle){298, 14, 684, 42}, 1, 12, UI_SEA);
            label(ui, shared ? "Shift-click: fill free slots or collect ready jobs at this location" :
                      g->station == FARM && day_slots(&g->day,FARM) > PLOTS_PER_PAGE ?
                      "Shift-click: review planting costs or harvest across the whole garden" :
                      g->station == POTS && review_planting(g) ?
                      "Shift-click: review costs for empty pots or harvest all ready pots" :
                      review_planting(g) ? "Shift-click: review planting costs or collect all ready jobs" :
                      g->station == POTS ? "Shift-click: fill empty pots or harvest all ready pots" :
                      g->station == FARM ? "Shift-click: fill free plots with one crop or harvest all ripe crops"
                                         : "Shift-click: fill free slots with one recipe or collect all ready jobs",
                  640, 35, 650, 22, g->batch_shift ? UI_HONEY : UI_CREAM);
        }
        bool all_pots = g->station == POTS && !single;
        production_icon(ui,all_pots ? FLOWER_POT : kind,branch,(Rectangle){116,80,108,76});
        const char *name = all_pots ? "Flower Pots" : catalog[kind].name;
        if (counter) name = counter_title(g->city,counter);
        else if (kind == GARDEN) name = TextFormat("Garden plot %d",garden_number(g,g->production_index));
        else if (kind == FLOWER_POT) name = TextFormat("Flower Pot %d",pot_number(g,g->production_index));
        else if (shared) name = TextFormat("%s %d",name,branch ? branch->number : 1);
        bool has_button = branch || contest || allowance;
        float size = ui_fit(f, name, has_button ? 34 : kind == SEED_SHOP ? 38 : 48, 278);
        ui_text(ui, f, name, (Vector2){236 + ui_measure(f, name, size).x / 2,
                                      has_button ? 96 : kind == SEED_SHOP ? 105 : 122}, size, UI_CREAM);
        if (kind == SEED_SHOP) {
            int limit = city_plot_limit(g->city,&g->day);
            int price = city_plot_price(g->city,&g->day);
            const char *plots = price ? TextFormat("%d/%d plots - Build: %d coins",slots,limit,price) :
                                limit < PLOT_COUNT+CITY_PLOTS && day_housing_status(&g->day) == HOUSING_READY ?
                                TextFormat("%d/%d - Esc, then Q for goals",slots,limit) :
                                TextFormat("%d/%d plots placed",slots,limit);
            ui_text(ui, f, plots, (Vector2){370, 140}, ui_fit(f, plots, 23, 276), UI_HONEY);
        }
        const char *rate = boost ? TextFormat("2x boost   %s",ui_countdown(boost)) :
                           tier ? TextFormat("Tier %d: %d%% less time",tier,tier*10) : "Standard time";
        ui_text(ui, f, rate, (Vector2){626,97}, 21, boost ? UI_KELP : UI_HONEY);
        char coins[24];
        snprintf(coins, sizeof coins, "%d", g->day.kitchen.coins);
        DrawRectangleRounded((Rectangle){740, 98, 168, 48}, 1, 12, UI_BARK);
        ui_image(ui, ui->art->ui[UI_COINS], (Rectangle){738, 94, 56, 56}, WHITE, true);
        label(ui, coins, 846, 122, 102, 32, UI_CREAM);
        ui_text(ui, f, "Recipe", (Vector2){market ? 221 : 268, 266 + extra}, 28, UI_CREAM);
        if (market) ui_text(ui,f,"Stock",(Vector2){355,266},28,UI_CREAM);
        ui_text(ui, f, "Time", (Vector2){482, 266 + extra}, 28, UI_CREAM);
        ui_text(ui, f, "Cost (have / need)", (Vector2){756, 266 + extra}, 28, UI_CREAM);
    }
    ui_bar_button(ui, UI_GREEN, (Rectangle){523, 110, 206, 44}, "Upgrade & boost",
                  shop_action(branch,ACT_UPGRADE_PANEL,g->station), true);
    ui_bar_button(ui, UI_BLUE, (Rectangle){930, 92, 190, 60}, g->fast ? "Speed 20x" : "Speed 1x",
                  (Action){ACT_SPEED, 0}, true);
    ui_icon_button(ui, UI_CANCEL, GLYPH_NONE, (Vector2){1170, 106}, 74, NULL, (Action){ACT_CLOSE, 0}, true);

    if (counter)
        ui_bar_button(ui,UI_GREEN,(Rectangle){1022,9,184,52},
                      TextFormat("Counter %d/%d",counter_count(g->city,counter,-1),COUNTER_SIZE),
                      (Action){ACT_COUNTER,counter},true);
    if (branch)
        ui_bar_button(ui,UI_BLUE,(Rectangle){234,113,216,44},"Move",
                      (Action){ACT_BRANCH_MOVE,branch_target(branch->station,branch->number)},true);
    if (contest)
        ui_bar_button(ui,UI_GREEN,(Rectangle){234,113,allowance ? 144 : 216,44},"Grill contest",(Action){ACT_COOKOFF,NEPTUNE},true);
    if (allowance)
        ui_bar_button(ui,UI_BLUE,(Rectangle){contest ? 379 : 234,113,contest ? 140 : 216,44},
                      "Allowance",(Action){ACT_ALLOWANCE,PEARL},true);
    int slot = jobs(ui,branch,boost,slots,single,page);
    if ((single || paged) && g->batch_shift && slot < 0) {
        int plots = day_slots(&g->day,g->station);
        for (int i = 0; i < plots && slot < 0; ++i) {
            int other = job_slot(g->station,i);
            if (g->day.kitchen.jobs[other].food < 0) slot = other;
        }
    }
    if (menu.pages > 1) ui_pages(ui,ACT_DISH_PAGE,menu.index,menu.pages,(Rectangle){880,245+extra,284,42});
    float y = 286 + extra + step / 2;
    for (int i = menu.first; i < menu.end; ++i) {
        recipe_row(ui, branch, foods[i], slot, boost, y, step - 8);
        y += step;
    }
    if (market) market_shelf(ui,branch);
    if (gifts) gifts_footer(ui,branch,foods[0],slots);
    if (shakes && ui->draw) {
        const FirstDay *d = &g->day;
        DrawRectangleRounded((Rectangle){116,440,1048,78},.3f,10,UI_SEA);
        const char *title = d->kelp_furry ? "Civilian shake wishes" :
                            counter_open(g->city) ? "Turn Dave green to open the shake counters" :
                            "Best Frenemies: Dave tastes first";
        const char *hint = d->kelp_furry ?
            "Serve the same fish twice within 20 active minutes for 90 seconds of green fur." :
            d->shake_window[DAVE] ? "Serve Dave his meal, then a second shake before his tasting timer runs out." :
            "Keep two shakes in stock. Give Dave both within 20 active minutes, with a meal in between.";
        label(ui,title,640,461,1000,27,UI_HONEY);
        label(ui,hint,640,495,1000,23,UI_CREAM);
    }
    if (g->station == POTS) {
        int n = day_slots(&g->day,POTS);
        Station shop = kind == PERFUME_SHOP ? PERFUMERY : FLORIST;
        const CityBranch *other = single ? NULL : city_location(g->city,g->house_selected);
        const char *back = shop == FLORIST ? "Bouquets" : "Perfume";
        if (city_second(g->city,shop)) back = TextFormat("%s %d",chain_name(shop),other ? other->number : 1);
        if (ui->draw) {
            int limit = city_pot_limit(g->city,&g->day);
            const char *status = single ? TextFormat("Pot %d of %d",pot_number(g,g->production_index),n) :
                                          TextFormat("%d / %d pots placed",n,limit);
            label(ui,status,402,598,563,26,UI_SEA);
            const char *hint = shop == PERFUMERY ? "Capsize For Her takes 2 Flowers and 2 Cup Coral." :
                                                   "Five Flowers make a Friendly Flower Bouquet.";
            if (n == limit && limit < POT_LIMIT) {
                CityProgress goal = chain_goal(FLORIST,2+(limit-POT_COUNT)/CITY_POT_STEP);
                hint = day_housing_status(&g->day) == HOUSING_READY ?
                       TextFormat("For %d pots: %d occupied homes and %d civilian meals.",
                                  limit+CITY_POT_STEP,(int)goal.homes,(int)goal.meals) :
                       TextFormat("More pots: Full house, %d occupied homes, %d civilian meals.",
                                  (int)goal.homes,(int)goal.meals);
            } else if (n >= POT_COUNT && n < limit && g->day.kitchen.coins < CITY_POT_PRICE)
                hint = TextFormat("Need %d more coins for another pot.",CITY_POT_PRICE-g->day.kitchen.coins);
            label(ui,hint,402,630,563,23,UI_SEA);
        }
        ui_bar_button(ui,UI_BLUE,(Rectangle){698,585,218,58},back,shop_action(other,ACT_FLOWER_STATION,shop),true);
        add_pot_button(ui,(Rectangle){924,585,235,58},n);
    }
    if (freezer) {
        float row = y-step/2+34;
        if (ui->draw) {
            ui_image(ui,ui->art->ui[UI_JELLY],(Rectangle){121,row-26,52,52},WHITE,true);
            label(ui,TextFormat("%d jelly",g->day.jelly),246,row,144,26,UI_SEA);
            label(ui,TextFormat("%d / %d freezers%s",slots,FREEZER_COUNT,shared ? " here" : ""),
                  566,count == 1 ? row-14 : row,466,28,UI_SEA);
            if (count == 1) label(ui,"Open Barg'N-Mart for banana recipes",566,row+15,466,22,UI_SEA);
        }
        bool more = slots < FREEZER_COUNT;
        ui_bar_button(ui,UI_BLUE,(Rectangle){828,row-28,336,56},
                      more ? TextFormat("Add freezer: %d jelly",FREEZER_SLOT_PRICE) : "All freezers open",
                      shop_action(branch,ACT_ADD_FREEZER,slots),more && g->day.jelly >= FREEZER_SLOT_PRICE);
    }
    if (bucket) bucket_footer(ui);
    if (home) {
        int ticks = day_rent_left(&g->day, SPONGEBOB);
        int seconds = (ticks + SIM_HZ - 1) / SIM_HZ;
        const char *rent = ticks ? TextFormat("Rent in %d:%02d", seconds / 60, seconds % 60) : "Collect rent";
        ui_bar_button(ui, UI_GREEN, (Rectangle){908, 444, 252, 60}, rent,
                      (Action){ACT_RENT, PINEAPPLE_LOT}, ticks == 0);
        if (ui->draw) {
            label(ui, TextFormat("Kitchen slots unlocked: %d / %d", slots, HOME_COUNT),
                  508, 458, 750, 27, UI_HONEY);
            label(ui, home_hint(&g->day), 508, 490, 750, 24, UI_CREAM);
        }
    }
}
