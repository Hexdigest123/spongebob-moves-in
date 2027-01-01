/* HEX-791: the same order, ingredients and station buttons on every repeat. */
#include "ui/toy_menu.h"
#include "ui/widgets.h"
#include "core/level.h"

#include <limits.h>
#include <stdio.h>

static const char *const stations[TOY_STATIONS] = {
    "Elf Apartments", "Milk & Cookie Cafe", "Seed Store", "Bakery", "Krusty Krab",
    "Juice Bar", "Chestnut Tree", "Cranberry Bush"
};
static const int guests[] = {TOY_FRAN,3046,3047,3048,3050};
enum { SUGAR = 9107 };

static const char *guest(int unit)
{
    static const char *const names[] = {"Fran","Elf 1","Elf 2","Elf 3","Elf 4"};
    for (int i = 0; i < 5; ++i) if (unit == guests[i]) return names[i];
    return "Mr. Krabs";
}

typedef struct { ToyButton button; Vector2 anchor; } PanelHit;
typedef struct {
    Ui ui;
    const ToyQuests *q;
    const ToyWorld *w;
    ToyAccess order;
    ToyPendingOrders pending;
    PanelHit hit;
} PanelView;

static int count_bits(unsigned mask)
{
    int n = 0;
    for (; mask; mask &= mask-1) ++n;
    return n;
}

static bool waiting(const PanelView *p)
{
    return p->q->line || p->q->reading || p->w->priority || season_untold(p->w->day);
}

static ToyAccess current_order(const PanelView *p, int preferred)
{
    if (p->pending.recipient) return toy_orders(p->q,p->w,p->pending.recipient);
    ToyAccess a = toy_orders(p->q,p->w,preferred);
    for (int i = 0; i < 5 && !a.wish; ++i) a = toy_orders(p->q,p->w,guests[i]);
    return a.wish ? a : toy_orders(p->q,p->w,TOY_KRABS);
}

// A recipe to display even during a collection lesson or a busy guest's absence.
static int lesson(int goal)
{
    switch (goal) {
    case 2070: case 2072: case 2074: case 2076: case 2078: case 2082: return TOY_SNICKERDOODLES;
    case 2080: case 2080999: return TOY_ROASTED;
    case 2084: case 2086: return TOY_CHEER;
    case 2092111: return TOY_CRANBERRIES;
    default: return TOY_BRITTLE;
    }
}

static void box(const Ui *ui, Rectangle r)
{
    if (!ui->draw) return;
    float round = 24/r.height;
    DrawRectangleRounded((Rectangle){r.x,r.y+4,r.width,r.height},round,10,UI_BARK);
    DrawRectangleRounded(r,round,10,UI_SEA);
    DrawRectangleRoundedLinesEx(r,round,10,3,UI_BARK);
}

static void label(const Ui *ui, const char *s, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    ui_text(ui,f,s,(Vector2){x,y},ui_fit(f,s,size,width),ink);
}

static void bar(PanelView *p, UiImage image, Rectangle r, const char *text, ToyButton b, bool enabled)
{
    if (ui_bar_button(&p->ui,image,r,text,(Action){ACT_BLOCK,0},enabled) && enabled)
        p->hit = (PanelHit){b,{r.x,r.y}};
}

static void header(PanelView *p)
{
    Ui *ui = &p->ui;
    const ToyQuests *q = p->q;
    const ToyKitchen *k = &q->kitchen;
    int unit = p->pending.recipient ? p->pending.recipient : p->order.unit;
    int dish = p->pending.delivery ? p->pending.delivery : p->order.wish;
    int stock = toy_stock(k,dish);
    bool retry = p->pending.delivery != 0;
    box(ui,(Rectangle){92,108,1096,108});
    if (ui->draw) {
        Texture2D picture = unit == TOY_KRABS ? ui_person(ui,KRABS) : ui->art->ui[UI_CLIPBOARD];
        ui_image(ui,picture,(Rectangle){104,117,80,87},WHITE,true);
        if (stock) ui_image(ui,ui->art->ui[retry ? UI_TIMER : UI_TICK],(Rectangle){145,167,42,42},WHITE,true);
        const char *title = "Holiday order";
        const char *detail = "No requests right now";
        if (unit) {
            title = TextFormat("Order for %s",guest(unit));
            detail = toy_recipe(dish)->name;
        } else if (waiting(p)) detail = "Conversation waiting";
        else if (!p->order.left) detail = "Orders paused";
        else switch (q->goal) {
        case 2070: detail = "Collect Cinnamon"; break;
        case 2072: detail = "Collect Snickerdoodles"; break;
        case 2078: detail = "Mr. Krabs is busy"; break;
        case 2080: detail = "Harvest Chestnuts"; break;
        case 2084: case 2086: detail = "Wait for the elves"; break;
        case 2088: detail = TextFormat("Collect Peanuts   %d / 2",q->count); break;
        case 2092111: detail = "Grow Cranberries"; break;
        case 2102: detail = p->pending.batches ? "Finish orders" : "All orders finished!"; break;
        }
        label(ui,title,350,137,320,25,UI_AQUA);
        label(ui,detail,350,177,320,33,UI_CREAM);
        DrawRectangle(773,123,2,78,ColorAlpha(UI_AQUA,.45f));
        int learned = count_bits(k->learned);
        label(ui,TextFormat("Recipes   %d / %d",learned,TOY_DISCOVERIES),981,132,370,30,UI_HONEY);
        for (int i = 0; i < TOY_DISCOVERIES; ++i) {
            Rectangle tick = {820+30*i,154,24,10};
            DrawRectangleRounded(tick,.8f,6,i < learned ? UI_KELP : UI_INK);
        }
        const char *guarantee = "Keep filling holiday orders";
        if (retry) guarantee = k->owed_recipe ? TextFormat("Unclaimed: %s",toy_recipe(k->owed_recipe)->name) :
                               "Unclaimed delivery reward";
        else if (k->learned == TOY_ALL) {
            ToyBatch extra = k->batch[TOY_SEED];
            guarantee = extra.did == TOY_PEANUTS ?
                (extra.ticks ? "Peanuts in Finish orders" : "Peanuts ready in Finish orders") :
                "All recipes learned!";
        } else if (q->goal == 2082 && !waiting(p))
            guarantee = TextFormat("Snickerdoodles served: %d / 5",q->count);
        else if (p->order.lesson && (q->goal == 2090 || q->goal == 2092))
            guarantee = k->misses == 2 ? "Guaranteed on the next delivery!" :
                        TextFormat("Guaranteed within %d deliveries",3-k->misses);
        label(ui,guarantee,981,188,380,23,UI_CREAM);
    }
    if (dish) {
        bar(p,UI_GREEN,(Rectangle){535,130,208,64},retry ? "Retry" : TextFormat("Serve (%d)",stock),
            (ToyButton){retry ? TM_RETRY : TM_SERVE,dish,unit},
            stock && p->order.unit == unit && p->order.wish == dish);
    } else if (waiting(p)) {
        bar(p,UI_GREEN,(Rectangle){535,130,208,64},"Listen",(ToyButton){TM_CLOSE,0,0},true);
    }
}

// Only Toast and Apple come out of ordinary inventory. Show the spare quantity;
// toy_offer and toy_cook remain authoritative for all spending.
static int spare(const ToyWorld *w, int food)
{
    int n = w->day->kitchen.stock[food], held = food == TOAST ? w->toast_held : w->apple_held;
    if (!day_recipe(w->day,food) || held < 0 || n <= held) return 0;
    n -= held;
    for (int i = 0; i < RESIDENT_COUNT && n; ++i)
        if (w->day->wishes[i].food == food && day_present(w->day,i)) --n;
    for (size_t i = 0; i < city_home_count(w->city) && n; ++i) {
        const CityHome *home = city_home(w->city,i);
        if (home->wish.offer && home->wish.food == food && !counter_assigned(w->city,home->fish)) --n;
    }
    return n;
}

static int available(const PanelView *p, int did)
{
    if (did == recipes[TOAST].did) return spare(p->w,TOAST);
    if (did == recipes[APPLE].did) return spare(p->w,APPLE);
    return toy_stock(&p->q->kitchen,did);
}

static int coins(const ToyWorld *w)
{
    int total = w->day->kitchen.coins;
    return w->coins_held >= 0 && w->coins_held < total ? total-w->coins_held : 0;
}

static const char *missing(const PanelView *p, const ToyRecipe *r)
{
    for (int i = 0; i < 6 && r->needs[i].did; ++i) {
        ToyInput item = r->needs[i];
        int need = item.amount-available(p,item.did);
        if (need <= 0) continue;
        const ToyRecipe *source = toy_recipe(item.did);
        const char *name = source ? source->name : item.did == recipes[TOAST].did ? "Toast" : "Apple";
        return TextFormat("Need: %s × %d",name,need);
    }
    return NULL;
}

static bool discovery(int did)
{
    return did == 9104 || did == 9105 || (did >= 9119 && did <= 9127);
}

static bool stored(const ToyQuests *q, ToyStation s)
{
    return s == TOY_CAFE && (q->built & ~q->placed & toy_site_bit(TOY_CAFE_SITE));
}

static const char *blocked(const PanelView *p, const ToyRecipe *r)
{
    const ToyKitchen *k = &p->q->kitchen;
    if (!p->order.left) return "Paused";
    if (discovery(r->did) && !toy_learned(k,r->did)) return "Unlearned";
    if (r->source == 9046 && !p->order.lesson) return "Later";
    if (!p->order.open[r->station]) return "Closed";
    if (r->did != TOY_BRITTLE && town_level(p->w->day->kitchen.xp).number < r->level)
        return TextFormat("Level %d",r->level);
    if (k->batch[r->station].did) return "Busy";
    if (toy_stock(k,r->did) == UINT8_MAX) return "Full";
    if (p->w->coins_held < 0 || p->w->coins_held > p->w->day->kitchen.coins) return "Check coins";
    if (coins(p->w) < r->price) return "Need coins";
    if (r->did == TOY_BRITTLE && toy_stock(k,r->did)) return "Next batch";
    return "Need ingredients";
}

static void action(PanelView *p, const ToyRecipe *r, Rectangle rect, bool extra)
{
    const ToyQuests *q = p->q;
    ToyBatch job = q->kitchen.batch[r->station];
    int did = r->did;
    if (stored(q,r->station)) {
        bar(p,UI_BLUE,rect,"Restore",(ToyButton){TM_RESTORE,TOY_CAFE_SITE,0},p->order.left > 0);
    } else if (job.did == did) {
        bool ready = !job.ticks, plant = r->station >= TOY_TREE;
        bar(p,ready ? UI_GREEN : UI_RED,rect,ready ? "Collect" : plant ? "Growing" : "Cancel",
            (ToyButton){ready ? TM_COLLECT : TM_CANCEL,did,0},p->order.open[r->station] && (ready || !plant));
    } else if (r->station >= TOY_TREE) {
        bool goal = q->goal == (did == TOY_CHESTNUTS ? 2080 : 2092111);
        bool afford = coins(p->w) >= r->price;
        bar(p,UI_BLUE,rect,!goal ? "Later" : afford ? "Place" : "Need coins",
            (ToyButton){TM_PLANT,did,0},goal && afford && p->order.left);
    } else {
        bool start = toy_offer(q,p->w,did);
        bar(p,extra ? UI_BLUE : UI_GREEN,rect,start ? "Start" : blocked(p,r),(ToyButton){TM_START,did,0},start);
    }
}

static const char *time_cost(const PanelView *p, const ToyRecipe *r)
{
    ToyBatch job = p->q->kitchen.batch[r->station];
    bool here = job.did == r->did;
    if (here && !job.ticks) return "Ready!";
    const char *time = ui_countdown(here ? job.ticks : toy_ticks(r->did));
    if (here) return TextFormat("%s left",time);
    if (r->price) return TextFormat("%d %s   %s",r->price,r->price == 1 ? "coin" : "coins",time);
    return time;
}

static void timing(const PanelView *p, const ToyRecipe *r, float x, float y, float size)
{
    const Ui *ui = &p->ui;
    ToyBatch job = p->q->kitchen.batch[r->station];
    bool here = job.did == r->did;
    if (r->price && !here) {
        ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){x-88,y-15,30,30},WHITE,true);
        label(ui,TextFormat("%d",r->price),x-34,y,44,size,UI_HONEY);
        x += 50;
    }
    if (!here || job.ticks) {
        float offset = here ? 78 : 49;
        ui_image(ui,ui->art->ui[UI_TIMER],(Rectangle){x-offset,y-14,28,28},WHITE,true);
        label(ui,here ? time_cost(p,r) : ui_countdown(toy_ticks(r->did)),x+17,y,
              here ? 128 : 76,size,UI_CREAM);
    } else label(ui,"Ready!",x,y,180,size,UI_KELP);
}

static void ingredient(PanelView *p, ToyInput item, Rectangle row)
{
    Ui *ui = &p->ui;
    const ToyRecipe *r = toy_recipe(item.did);
    int food = item.did == recipes[TOAST].did ? TOAST : APPLE;
    bool small = row.width < 400;
    float x = row.x, y = row.y, right = x+row.width;
    box(ui,row);
    int have = available(p,item.did);
    if (ui->draw) {
        const char *name = r ? r->name : recipes[food].name;
        const char *site = r ? stations[r->station] : food == TOAST ? "Bakery" : "Barg'N-Mart";
        float at = x+(small ? 105 : 185), width = small ? 186 : 260;
        label(ui,site,at,y+17,width,small ? 19 : 21,UI_AQUA);
        label(ui,name,at,y+46,width,small ? 23 : 29,UI_CREAM);
        label(ui,TextFormat(r ? "Have %d   Use %d" : "%d free   Use %d",have,item.amount),at,y+75,width,
              small ? 19 : 22,have >= item.amount ? UI_KELP : UI_HONEY);
        if (!r) ui_image(ui,ui->art->food[food],(Rectangle){x+8,y+28,44,40},WHITE,true);
        if (!small && r && (r->station == TOY_SEED || r->station == TOY_BAKERY))
            ui_image(ui,ui->art->objects[r->station == TOY_SEED ? SEED_SHOP : BAKERY],
                     (Rectangle){x+14,y+11,88,68},WHITE,true);
        if (small || !r) {
            const char *info = r ? time_cost(p,r) : day_recipe(p->w->day,food) ? "Town pantry" : "Locked";
            label(ui,info,right-73,y+21,130,18,UI_CREAM);
        } else timing(p,r,right-294,y+46,26);
    }
    Rectangle button = small ? (Rectangle){right-144,y+39,136,46} : (Rectangle){right-182,y+16,168,60};
    if (r) action(p,r,button,have >= item.amount);
    else bar(p,UI_BLUE,button,"Find",(ToyButton){TM_FIND,item.did,0},day_recipe(p->w->day,food) && p->order.left);
}

static void moods(PanelView *p)
{
    Ui *ui = &p->ui;
    box(ui,(Rectangle){506,232,682,308});
    label(ui,"Who needs Holiday Cheer?",847,265,622,30,UI_CREAM);
    for (int i = 0; i < 5; ++i) {
        int unit = guests[i];
        bool needs = toy_irritable(&p->q->kitchen,unit);
        bool chosen = p->order.unit == unit;
        Rectangle r = {523+(i%2)*330,300+(i/2)*76,318,60};
        const char *s = TextFormat("%s: %s",guest(unit),needs ? "Irritable" : "Cheerful");
        bar(p,chosen ? UI_GREEN : UI_BLUE,r,s,(ToyButton){TM_GUEST,0,unit},
            toy_orders(p->q,p->w,unit).wish == TOY_CHEER);
    }
}

static void recipe(PanelView *p, const ToyRecipe *r, bool compact)
{
    Ui *ui = &p->ui;
    const ToyKitchen *k = &p->q->kitchen;
    ToyBatch job = k->batch[r->station];
    box(ui,(Rectangle){92,232,400,compact ? 288 : 308});
    if (ui->draw) {
        label(ui,stations[r->station],292,264,370,26,UI_AQUA);
        label(ui,r->name,292,308,370,38,UI_CREAM);
        label(ui,TextFormat("In stock: %d",toy_stock(k,r->did)),292,350,370,25,UI_HONEY);
        timing(p,r,292,390,29);
        const char *need = missing(p,r);
        const char *tip = need ? need : "Ready to start";
        if (stored(p->q,r->station)) tip = "In storage";
        else if (job.did == r->did) tip = job.ticks ? "In progress" : "Collect your batch!";
        else if (job.did && !need) tip = TextFormat("Busy: %s",toy_recipe(job.did)->name);
        else if (r->did == TOY_BRITTLE && !p->order.lesson && p->order.left)
            tip = "Finish the Peanuts lesson first";
        else if (discovery(r->did) && !toy_learned(k,r->did))
            tip = p->order.lesson ? "Learn by serving Peanut Brittle" : "Learn later in the kitchen";
        else if (r->station >= TOY_TREE) tip = "Plant in town";
        else if (!p->order.left) tip = "Orders paused";
        else if (!p->order.open[r->station]) tip = "Station closed";
        else if (r->did == TOY_BRITTLE && p->order.wish == r->did && toy_stock(k,r->did) && need)
            tip = p->pending.delivery ? "Portion saved for delivery" : "Serve from stock above";
        else if (compact && !job.did && !k->batch[TOY_SEED].did && !toy_stock(k,TOY_PEANUTS) &&
                 !toy_stock(k,TOY_SALT) && !toy_stock(k,SUGAR))
            tip = "Start Peanuts for quick steps";
        else if (!need && !toy_offer(p->q,p->w,r->did)) tip = blocked(p,r);
        label(ui,tip,292,432,370,24,UI_AQUA);
    }
    action(p,r,(Rectangle){160,compact ? 451 : 460,264,compact ? 60 : 64},false);
    int n = 0;
    while (n < 6 && r->needs[n].did) ++n;
    for (int i = 0; i < n; ++i) {
        int j = r->did == TOY_BRITTLE ? (i+2)%3 : i; // Start the longer peanut batches first.
        bool small = n > 3;
        int row = small ? i/2 : i;
        ingredient(p,r->needs[j],(Rectangle){506+(small ? 348*(i%2) : 0),232+(compact ? 98 : 108)*row,
                                             small ? 334 : 682,92});
    }
    if (r->did == TOY_CHEER) moods(p);
    else if (n <= 2) {
        float top = 232+108*n, middle = (540+top)/2;
        box(ui,(Rectangle){506,top,682,540-top});
        label(ui,r->station >= TOY_TREE ? "Harvest again every 30 minutes." :
              "Use the collected ingredients above.",847,middle-18,630,27,UI_CREAM);
        label(ui,r->station >= TOY_TREE ? "Pick the fruit to start the next harvest." :
              "Only finished pickups count as stock.",847,middle+18,630,23,UI_AQUA);
    }
}

static void book(PanelView *p)
{
    // Both harvests and the four story dishes, then table 103 in recipe order.
    static const int staples[] = {TOY_SNICKERDOODLES,TOY_ROASTED,TOY_CHEER,TOY_BRITTLE,
                                  TOY_CHESTNUTS,TOY_CRANBERRIES};
    int n = 0;
    for (int i = -6; i < TOY_PRODUCTS; ++i) {
        int did = i < 0 ? staples[i+6] : toy_recipes[i].did;
        if (i >= 0 && !discovery(did)) continue;
        bool known = i < 0 || toy_learned(&p->q->kitchen,did);
        Rectangle b = {90+370*(n/6),230+53*(n%6),360,50};
        bar(p,i < 0 ? UI_BLUE : known ? UI_GREEN : UI_PLANK,b,NULL,(ToyButton){TM_RECIPE,did,0},true);
        if (p->ui.draw) {
            if (i >= 0) ui_image(&p->ui,p->ui.art->ui[known ? UI_TICK : UI_MYSTERY],
                                 (Rectangle){b.x+19,b.y+8,34,32},WHITE,true);
            label(&p->ui,toy_recipe(did)->name,b.x+(i < 0 ? 180 : 198),b.y+24,262,25,UI_CREAM);
        }
        ++n;
    }
}

static void finish(PanelView *p)
{
    Ui *ui = &p->ui;
    for (int s = 0; s < TOY_TREE; ++s) {
        Rectangle row = {92+556*(s%2),232+108*(s/2),540,92};
        box(ui,row);
        label(ui,stations[s],row.x+180,row.y+19,334,22,UI_AQUA);
        if (!(p->pending.batches & (1u << s))) {
            label(ui,"No orders",row.x+180,row.y+57,330,24,UI_CREAM);
            continue;
        }
        ToyBatch job = p->q->kitchen.batch[s];
        const ToyRecipe *r = toy_recipe(job.did);
        label(ui,r->name,row.x+180,row.y+46,330,27,UI_CREAM);
        const char *state = p->pending.stored & (1u << s) ? "Stored   " : "";
        label(ui,TextFormat("%s%s",state,time_cost(p,r)),row.x+180,row.y+73,330,21,UI_HONEY);
        action(p,r,(Rectangle){row.x+358,row.y+16,168,60},false);
    }
}

static const char *notice(const PanelView *p, const ToyMenu *m)
{
    const ToyQuests *q = p->q;
    if (q->phase == TOY_TIMEOUT || q->phase == TOY_PAUSED) return "Orders paused until next winter. Return to town.";
    if (waiting(p) && (!*m->receipt || p->pending.delivery))
        return "A conversation is waiting. Return to town to continue.";
    if (p->pending.recipient == TOY_KRABS && !day_idle(p->w->day,KRABS))
        return "Mr. Krabs is busy. You can retry when he returns.";
    if (m->refund) {
        const ToyRecipe *r = toy_recipe(m->refund);
        ToyBatch job = q->kitchen.batch[r->station];
        if (job.did == r->did && !job.ticks)
            return TextFormat("Ready to collect: %s. Finished orders can't be canceled.",r->name);
        if (job.did == r->did && r->price && p->w->day->kitchen.coins > INT_MAX-r->price)
            return TextFormat("No room for a full refund. Canceling %s returns %d coins.",r->name,r->price);
    }
    if (p->pending.delivery && p->w->day->kitchen.xp == INT_MAX && p->pending.delivery != TOY_CHEER)
        return *m->receipt ? TextFormat("%s XP limit reached.",m->receipt) :
               "XP limit reached. The portion is in stock and the delivery is unpaid.";
    if (*m->receipt) return m->receipt;
    if (p->pending.delivery) return "Your portion is saved. You can retry when the full reward will fit.";
    if (m->page == TM_FINISH)
        return p->pending.stored ? "Restore the cafe in town for free to resume its order." :
               p->pending.batches ? "Collect ready orders or cancel a running batch for a full refund." :
               "All orders finished! You can return to town.";
    if (m->page == TM_BOOK) return "Green recipes are learned. Select one to check its requirements.";
    if (q->goal == 2092 || q->goal == 2090) return "Keep serving Peanut Brittle to learn recipes.";
    if (q->goal == 2088) {
        ToyBatch job = q->kitchen.batch[TOY_SEED];
        const char *which = q->count ? "second" : "first";
        if (!job.did) return TextFormat("Start the %s batch of Peanuts at the Seed Store.",which);
        if (!job.ticks) return TextFormat("Collect the %s batch of Peanuts.",which);
        return TextFormat("The %s batch of Peanuts is growing. Collect it when ready.",which);
    }
    return "Holiday orders take the same time at both town speeds.";
}

// A step is one pickup and up to two starts, or a pickup and service. The
// control identifies the exact sequence shown on press. No queue survives it.
typedef struct { int number, start, also; } Step;
static const Step steps[] = {
    [TM_PREPARE]      = {1,TOY_PEANUTS,TOY_SALT},
    [TM_START_SUGAR]  = {2,SUGAR,0},
    [TM_TAKE_SUGAR]   = {3,0,0},
    [TM_BRITTLE]      = {4,TOY_BRITTLE,0},
    [TM_BRITTLE_NEXT] = {4,TOY_BRITTLE,TOY_PEANUTS},
    [TM_DELIVER]      = {5,0,0}
};

static ToyButton suggestion(const PanelView *p)
{
    const ToyKitchen *k = &p->q->kitchen;
    ToyButton b = {.unit=p->order.unit};
    if (p->q->goal != 2092 || p->order.wish != TOY_BRITTLE || p->pending.delivery ||
        !p->order.open[TOY_CAFE] || !p->order.open[TOY_SEED] || toy_stock(k,TOY_BRITTLE)) return b;
    int seed = k->batch[TOY_SEED].did, cafe = k->batch[TOY_CAFE].did;
    int nuts = toy_stock(k,TOY_PEANUTS), salt = toy_stock(k,TOY_SALT), sugar = toy_stock(k,SUGAR);
    if (cafe == TOY_BRITTLE) return (ToyButton){TM_DELIVER,cafe,b.unit};
    if (!cafe && !salt && !sugar && nuts+!!seed == 1)
        return (ToyButton){TM_PREPARE,seed,b.unit}; // The player may have picked it up already.
    if (nuts != 1 || !seed) return b;
    if (cafe == TOY_SALT && !sugar) return (ToyButton){TM_START_SUGAR,cafe,b.unit};
    if (cafe == SUGAR && salt) return (ToyButton){TM_TAKE_SUGAR,cafe,b.unit};
    if (!cafe && salt && sugar) {
        bool last = count_bits(k->learned) == TOY_DISCOVERIES-1 && k->misses == 2;
        return (ToyButton){last ? TM_BRITTLE : TM_BRITTLE_NEXT,seed,b.unit};
    }
    return b;
}

static const char *short_name(int did)
{
    if (did == TOY_SALT) return "Salt";
    if (did == TOY_BRITTLE) return "Brittle";
    return toy_recipe(did)->name;
}

static void shortcut(PanelView *p, const ToyMenu *m, ToyButton b)
{
    Ui *ui = &p->ui;
    Step step = steps[b.control];
    bool choice = b.control == TM_BRITTLE_NEXT;
    bool deliver = b.control == TM_DELIVER;
    int ticks = b.did ? p->q->kitchen.batch[toy_recipe(b.did)->station].ticks : 0;
    int price = (step.start ? toy_recipe(step.start)->price : 0)+(step.also ? toy_recipe(step.also)->price : 0);
    bool afford = coins(p->w) >= price;
    box(ui,(Rectangle){92,531,1096,70});
    if (ui->draw) {
        char pickup[40] = "";
        if (b.did) snprintf(pickup,sizeof pickup,"Collect %s.",short_name(b.did));
        const char *extra = choice ? ". Start next Peanuts?" :
                            step.also ? TextFormat(" + %s.",short_name(step.also)) : ".";
        const char *next = step.start ? TextFormat("Start %s%s",short_name(step.start),extra) :
                           deliver ? TextFormat("Serve %s.",guest(b.unit)) : "";
        const char *cost = choice ? "" : TextFormat("    %d coins",price);
        const char *summary = TextFormat("%d/5    %s %s%s",step.number,pickup,next,cost);
        float width = choice ? 608 : 824;
        float center = deliver ? 760 : 108+width/2;
        label(ui,summary,center,551,width,25,UI_HONEY);
        const char *help = *m->receipt ? notice(p,m) :
                           !afford ? "You can still use the individual controls above." :
                           "Confirm this step or use the controls above.";
        if (choice && ticks) help = TextFormat("Wait %s.   %s",ui_countdown(ticks),help);
        label(ui,help,center,582,width,22,UI_CREAM);
    }
    if (choice) {
        int alone = toy_recipe(step.start)->price;
        bar(p,UI_BLUE,(Rectangle){726,536,214,60},TextFormat("No: %d coins",alone),
            (ToyButton){TM_BRITTLE,b.did,b.unit},!ticks && coins(p->w) >= alone);
    }
    // A second click on delivery must never buy the next batch.
    const char *text = choice ? TextFormat("Yes: %d coins",price) : ticks ? TextFormat("Wait %s",ui_countdown(ticks)) :
                       !afford ? "Need coins" : deliver ? "Collect & serve" : "Confirm";
    bar(p,UI_GREEN,(Rectangle){deliver ? 102 : 942,536,236,60},text,b,!ticks && afford);
}

static PanelHit panel(const ToyMenu *m, const ToyQuests *q, const ToyWorld *w,
                      const Game *g, const Art *art, bool draw)
{
    PanelView p = {.ui={.art=art,.game=g,.draw=draw,.live=!w->covered},.q=q,.w=w};
    Ui *ui = &p.ui;
    bool done = toy_orders_finished(q,&p.pending);
    p.order = current_order(&p,m->guest);
    if (!m->open) {
        bool recover = !done && (q->goal == 2102 || p.pending.delivery || p.pending.stored || m->page == TM_FINISH);
        if (p.order.left && (q->built & toy_site_bit(TOY_CAFE_SITE)))
            bar(&p,UI_BLUE,(Rectangle){488,620,304,68},recover ? "Finish orders" : "Holiday kitchen",
                (ToyButton){recover ? TM_FINISH : TM_ORDER,0,0},true);
        return p.hit;
    }
    ui_dim(ui);
    ui_panel(ui,(Rectangle){62,52,1156,632});
    ui_plank(ui,(Rectangle){356,16,568,82});
    if (draw) {
        ui_image(ui,art->ui[UI_SNOW_LIGHTS],(Rectangle){372,-2,536,60},WHITE,false);
        label(ui,m->page == TM_FINISH ? "Finish orders" : m->page == TM_BOOK ? "Recipe book" :
              "Holiday kitchen",640,62,520,36,UI_CREAM);
        ui_image(ui,art->ui[UI_COINS],(Rectangle){104,59,40,40},WHITE,true);
        label(ui,TextFormat("%d available",coins(w)),244,79,190,25,UI_CREAM);
        label(ui,TextFormat("Town %d×   Orders 1×",g->fast ? 20 : 1),1034,79,208,24,UI_CREAM);
    }
    Vector2 close = {1192,68};
    if (ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,close,76,NULL,(Action){ACT_BLOCK,0},true))
        p.hit = (PanelHit){{TM_CLOSE,0,0},close};
    header(&p);
    if (m->page == TM_FINISH) finish(&p);
    else if (m->page == TM_BOOK) book(&p);
    else recipe(&p,toy_recipe(m->page == TM_RECIPE ? m->recipe : lesson(q->goal)),
                m->page == TM_ORDER && q->goal == 2092);
    ToyButton next = m->page == TM_ORDER ? suggestion(&p) : (ToyButton){0};
    if (next.control) shortcut(&p,m,next);
    else if (draw) {
        box(ui,(Rectangle){92,555,1096,46});
        label(ui,notice(&p,m),640,578,1062,23,waiting(&p) || p.pending.delivery ? UI_HONEY : UI_CREAM);
    }
    int count = count_bits(p.pending.batches)+!!p.pending.delivery;
    bar(&p,m->page == TM_ORDER ? UI_PLANK : UI_BLUE,(Rectangle){88,611,264,56},"Current order",
        (ToyButton){TM_ORDER,0,0},true);
    bar(&p,m->page == TM_BOOK ? UI_PLANK : UI_BLUE,(Rectangle){362,611,248,56},"Recipe book",
        (ToyButton){TM_BOOK,0,0},true);
    bar(&p,m->page == TM_FINISH ? UI_PLANK : UI_BLUE,(Rectangle){620,611,330,56},
        TextFormat("Finish orders (%d)",count),(ToyButton){TM_FINISH,0,0},true);
    bar(&p,UI_BLUE,(Rectangle){960,611,232,56},"To town",(ToyButton){TM_CLOSE,0,0},true);
    return p.hit;
}

ToyButton toy_menu_panel(const ToyMenu *m, const ToyQuests *q, const ToyWorld *w,
                         const Game *g, const Art *art, bool draw)
{
    return panel(m,q,w,g,art,draw).button;
}

static void release(ToyMenu *m, Game *g)
{
    m->held = (ToyButton){0};
    m->ticket = (ToyPress){0};
    g->pressed = false;
}

void toy_menu_interrupt(ToyMenu *m, ToyQuests *q, Game *g)
{
    release(m,g);
    toy_interrupt(q);
}

static void served(ToyMenu *m, ToyButton b, ToyResult result, int collected, bool fifth)
{
    const char *learned = result.learned ? TextFormat("New recipe: %s!   ",toy_recipe(result.learned)->name) : "";
    const char *coins = result.paid.coins ? TextFormat("+%d coins   ",result.paid.coins) : "";
    int total = collected+result.paid.xp;
    const char *xp = total ? TextFormat("+%d XP   ",total) : "";
    const char *jelly = result.paid.jelly ? TextFormat("+%d jelly",result.paid.jelly) : "";
    snprintf(m->receipt,sizeof m->receipt,"%s%s%s!   %s%s%s%s",learned,
             collected ? "Collected Brittle. Served " : "Served ",guest(b.unit),coins,xp,jelly,
             fifth ? "   Snickerdoodles served: 5 / 5" : "");
}

static ToyReply cook(ToyMenu *m, ToyQuests *q, const ToyWorld *w, ToyPress ticket, ToyButton b)
{
    ToyReply reply = {.button=b};
    ToyButton list[3] = {b};
    int n = 1;
    bool quick = b.control >= TM_PREPARE;
    if (quick) {
        Step step = steps[b.control];
        n = 0;
        if (b.did) list[n++] = (ToyButton){TM_COLLECT,b.did,0};
        if (step.start) list[n++] = (ToyButton){TM_START,step.start,0};
        if (step.also) list[n++] = (ToyButton){TM_START,step.also,0};
        if (b.control == TM_DELIVER) list[n++] = (ToyButton){TM_SERVE,TOY_BRITTLE,b.unit};
    }
    int pickup_xp = 0;
    const char *progress = "";
    for (int i = 0; i < n; ++i) {
        ToyButton a = list[i];
        ToyVerb verb = a.control == TM_START ? TOY_START : a.control == TM_COLLECT ? TOY_COLLECT :
                       a.control == TM_CANCEL ? TOY_CANCEL : TOY_SERVE;
        bool fifth = q->goal == 2082 && q->count == 4;
        // Only a successful action authorizes a fresh ticket for the next
        // specified action in this same release. Never retry a refused step.
        if (i) ticket = toy_press(q,w);
        reply.cooking = toy_cook(q,w,ticket,(ToyAction){verb,a.did,a.unit,ticket.serial});
        if (reply.cooking.status == TOY_OWED) {
            if (pickup_xp) progress = TextFormat("%s Delivery unpaid. Your portion is saved.",progress);
            break;
        }
        const ToyRecipe *r = toy_recipe(a.did);
        if (reply.cooking.status == TOY_REFUSED) {
            if (verb == TOY_CANCEL) {
                m->refund = a.did;
                progress = "Cancellation failed. There wasn't room for the full refund.";
            } else if (verb == TOY_COLLECT) {
                const char *why = w->day->kitchen.xp > INT_MAX-r->xp ? "XP limit reached." : "Check reward and stock space.";
                progress = TextFormat("%s Batch still ready: %s.",why,r->name);
            } else if (verb == TOY_START) progress = TextFormat("%s %s was not started.",progress,r->name);
            else progress = TextFormat("%s Delivery refused. Check the current order.",progress);
            break;
        }
        ++reply.completed;
        if (verb == TOY_CANCEL) progress = "Order canceled. Full refund received.";
        else if (verb == TOY_START) {
            reply.spent += r->price;
            if (quick) progress = TextFormat("%s%sStarted %s (%d coins).",progress,*progress ? " " : "",
                                             short_name(a.did),r->price);
        } else if (verb == TOY_COLLECT) {
            pickup_xp = reply.cooking.paid.xp;
            progress = TextFormat("Collected: %s × %d   +%d XP.",r->name,reply.cooking.count,pickup_xp);
        } else {
            served(m,a,reply.cooking,pickup_xp,fifth);
            return reply;
        }
    }
    snprintf(m->receipt,sizeof m->receipt,"%s",progress);
    return reply;
}

ToyReply toy_menu_update(ToyMenu *m, ToyQuests *q, const ToyWorld *w,
                         Game *g, const Art *art, ToyMenuInput input)
{
    toy_sync(q,w);
    if (w->covered || input.escape) {
        toy_menu_interrupt(m,q,g);
        if (!w->covered && m->open) *m = (ToyMenu){0};
        return (ToyReply){0};
    }
    PanelHit target = panel(m,q,w,g,art,false);
    ToyButton hit = target.button;
    if (input.press) {
        m->held = hit;
        m->anchor = target.anchor;
        m->ticket = hit.control ? toy_press(q,w) : (ToyPress){0};
        m->revision = q->revision;
        m->coins = w->day->kitchen.coins;
        m->reserved = w->coins_held;
        m->xp = w->day->kitchen.xp;
        m->jelly = w->day->jelly;
        g->pressed = hit.control != TM_NONE;
    }
    ToyButton b = m->held;
    ToyPress ticket = m->ticket;
    // Drop a withdrawn control immediately, even if it returns before release.
    // Local navigation (e.g. Listen) can be available without a cooking ticket.
    bool changed = b.control != hit.control || b.did != hit.did || b.unit != hit.unit ||
                   m->anchor.x != target.anchor.x || m->anchor.y != target.anchor.y;
    bool stale = ticket.revision && (ticket.readiness != q->readiness || ticket.serial != q->kitchen.serial);
    if (b.control >= TM_PREPARE && (m->coins != w->day->kitchen.coins || m->reserved != w->coins_held ||
        m->xp != w->day->kitchen.xp || m->jelly != w->day->jelly)) stale = true;
    if (b.control && (changed || stale || m->revision != q->revision)) {
        release(m,g);
        return (ToyReply){0};
    }
    if (!input.release || !b.control) return (ToyReply){0};
    release(m,g);

    m->refund = 0;
    if ((b.control >= TM_START && b.control <= TM_RETRY) || b.control >= TM_PREPARE)
        return cook(m,q,w,ticket,b);
    toy_interrupt(q);
    m->receipt[0] = '\0';
    if (b.control == TM_GUEST) m->guest = b.unit;
    else if (b.control == TM_CLOSE || b.control == TM_RESTORE || b.control == TM_PLANT || b.control == TM_FIND) {
        *m = (ToyMenu){.page=b.control == TM_RESTORE ? TM_FINISH : TM_NONE};
    } else {
        m->open = true;
        m->page = b.control;
        m->recipe = b.did;
    }
    return (ToyReply){.button=b};
}
