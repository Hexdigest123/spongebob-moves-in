#include "ui/widgets.h"
#include "core/level.h"

#include <math.h>

typedef struct {
    const char *hint, *button;
    Action action;
} Route;

static Route build(const FirstDay *d, int lot, int page)
{
    const char *name = catalog[lot_kinds[lot]].name;
    if (d->construction[lot])
        return (Route){TextFormat("%s is under construction.",name),"Find site",{ACT_FIND,lot_kinds[lot]}};
    int price = lot_prices[lot];
    const char *hint = price > d->kitchen.coins ?
        TextFormat("Earn %d more coins from rent or wishes for %s.",price-d->kitchen.coins,name) :
        price ? TextFormat("Build %s for %d coins.",name,price) : TextFormat("Place %s for free.",name);
    return (Route){hint,page == 1 ? "Places" : page == HOMES_PAGE || page == MORE_HOMES_PAGE ? "Homes" : page == 6 ? "Services" :
                        page == GIFT_PAGE ? "Gifts" : "Build",
                   {ACT_BUILD,page}};
}

static Route neighbors(const FirstDay *d)
{
    if (!day_built(d,BAKERY_LOT))
        return d->wishes[DAVE].served ? build(d,BAKERY_LOT,0) :
               (Route){"Follow the journal through Dave's first delivery to open the Bakery.","Journal",{ACT_GUIDE,0}};
    if (!day_expansions(d))
        return (Route){"Buy a neighboring parcel, then clear a plant, rock or shell.","Land",{ACT_LAND,0}};
    if (!day_has_cleared(d))
        return (Route){"Use Locate in Town tasks to find a plant, rock or shell to clear.","Journal",{ACT_GUIDE,0}};
    if (!day_built(d,PATRICK_LOT)) return build(d,PATRICK_LOT,0);
    if (!day_built(d,SQUIDWARD_LOT)) return build(d,SQUIDWARD_LOT,0);
    if (day_unlocked(d,NET_LOT) || d->construction[NET_LOT]) return build(d,NET_LOT,0);
    return (Route){"Follow the journal to welcome Patrick and Squidward, then open the Net Store.",
                   "Journal",{ACT_GUIDE,0}};
}

static Route museum(const FirstDay *d, bool invite)
{
    if (!day_built(d,SCHOOL_LOT)) return build(d,SCHOOL_LOT,6);
    if (!day_built(d,PUFF_LOT)) return build(d,PUFF_LOT,6);
    if (!day_built(d,MUSEUM_LOT)) return build(d,MUSEUM_LOT,6);
    if (invite && !day_present(d,NEPTUNE) && !day_neptune_ready(d))
        return (Route){"Collect a finished Krabby Patty at the Krusty Krab.","Find grill",{ACT_FIND,KRUSTY_KRAB}};
    const char *hint = !invite ? "Send Judy from the Museum and collect when she returns." :
                       !day_present(d,NEPTUNE) ? "Choose Welcome Neptune at the Fry Cook Museum." :
                       "Use Grill contest at the Museum. The regular grill stays open.";
    return (Route){hint,"Museum",{ACT_MUSEUM,NEPTUNE}};
}

static Route household(const FirstDay *d, int who)
{
    int lot = day_home_lot(who);
    if (who == MAN_RAY) return build(d,JAIL_LOT,6);
    if (who == GENE && day_built(d,CINEMA_LOT))
        return (Route){"Choose Welcome the critic at the Reef Cinema.","Find cinema",{ACT_FIND,CINEMA}};
    if (who == NEPTUNE || who == PUFF) return museum(d,true);
    if (who == OFFICER_TALL || who == PLANKTON || is_bot(who)) {
        if (who == OFFICER_TALL) return build(d,POLICE_LOT,6);
        if (!day_built(d,CHUM_LOT)) {
            if (!day_placed(d,CHUM_LOT) && !day_unlocked(d,CHUM_LOT))
                return (Route){"Collect a Krabby Patty before placing the Chum Bucket.","Find grill",{ACT_FIND,KRUSTY_KRAB}};
            return build(d,CHUM_LOT,1);
        }
        if (!day_built(d,CHUMINATOR_LOT)) return build(d,CHUMINATOR_LOT,6);
        if (!day_placed(d,WORKSHOP_LOT) && !day_unlocked(d,WORKSHOP_LOT))
            return (Route){"Check the Workshop goals in Services for Plankton's next task.","Services",{ACT_BUILD,6}};
        return build(d,WORKSHOP_LOT,6);
    }
    if (who == LARRY) {
        if (!day_built(d,LAGOON_LOT)) return build(d,LAGOON_LOT,1);
        if (!d->larry_met) return (Route){"Visit Goo Lagoon and click Larry.","Find sign",{ACT_FIND,GOO_SIGN}};
        return build(d,GYM_LOT,0);
    }
    if (who == SANDY && day_expansions(d) < 2)
        return (Route){"Buy one more parcel to unlock Sandy's Treedome.","Land",{ACT_LAND,0}};
    if (who == HARRY && day_population(d) < 6) return build(d,JUDY_LOT,HOMES_PAGE);
    int before = who == FRANK ? HARRY : who == JOHN ? TOMMY : who-1;
    if ((is_household(who) || who == LENNY) && !day_present(d,before)) return household(d,before);
    return build(d,lot,who == GENE ? 1 : who >= KEVIN ? MORE_HOMES_PAGE : HOMES_PAGE);
}

static Route orchard(const FirstDay *d, int kind)
{
    if (!day_built(d,MARKET_LOT)) return build(d,MARKET_LOT,1);
    return (Route){TextFormat("Plant one %s for %d coins.",catalog[kind].name,tree_defs[kind-APPLE_TREE].price),
                   "Orchard",{ACT_BUILD,7}};
}

static Route route(const FirstDay *d, int level, const Stamp *goal)
{
    int id = goal->subject;
    if (!day_built(d,PINEAPPLE_LOT)) return build(d,PINEAPPLE_LOT,0);
    // The late shops can open even in towns that skipped the Net Store.
    if (goal->kind == STAMP_BUILD && (id == ICE_CREAM_LOT || id == FLOWER_LOT))
        return build(d,id,id == ICE_CREAM_LOT ? 1 : GIFT_PAGE);
    if (goal->kind == STAMP_GIFT || (goal->kind == STAMP_BUILD && (id == FIRST_POT || id == PERFUME_LOT))) {
        if (!day_built(d,FLOWER_LOT)) return build(d,FLOWER_LOT,GIFT_PAGE);
        if (!day_built(d,FIRST_POT)) return build(d,FIRST_POT,GIFT_PAGE);
        if ((id == PERFUME_LOT || id == CAPSIZE) && !day_built(d,PERFUME_LOT)) {
            if (!day_present(d,JUDY) && !day_present(d,PUFF)) {
                if (!day_built(d,BAKERY_LOT)) return neighbors(d);
                if (d->construction[PUFF_LOT] || !day_built(d,NET_LOT)) return museum(d,true);
                return household(d,JUDY);
            }
            return build(d,PERFUME_LOT,GIFT_PAGE);
        }
        if (goal->kind == STAMP_GIFT && d->kitchen.stock[id])
            return (Route){"Drag the gift from Gifts to its recipient's pink heart.","Find recipient",
                           {ACT_GIFT_FIND,id}};
        return (Route){"Grow ingredients in pots, then use the recipe to find the shop.","View recipe",
                       {ACT_STAMP_RECIPE,level}};
    }
    if (!day_built(d,BAKERY_LOT)) return neighbors(d);
    if (goal->kind == STAMP_CONTEST || (goal->kind == STAMP_RESIDENT && (id == PUFF || id == NEPTUNE)))
        return museum(d,true);
    if (goal->kind == STAMP_STASH) {
        if (!day_built(d,ICE_CREAM_LOT)) return build(d,ICE_CREAM_LOT,1);
        if (!day_present(d,PATRICK)) return neighbors(d);
        return (Route){"Choose Secret ice cream, then collect at Patrick's rock.","Secret ice cream",{ACT_STASH_PANEL,PATRICK}};
    }
    if (!day_built(d,NET_LOT)) return neighbors(d);
    if (goal->kind == STAMP_RESIDENT) return household(d,id);
    if (goal->kind == STAMP_TREE) return orchard(d,id);
    if (goal->kind == STAMP_POPULATION) {
        // Squilliam waits for a quest. The others are enough for the stamp.
        const int homes[] = {BILL,JUDY,HARRY,FRANK,MARTHA,TOMMY,JOHN,SUSIE,TYLER,SOPHIE,LENNY,BOB,
                             SANDY,OFFICER_TALL,PEARL,GENE,PLANKTON,PUFF,LARRY,NEPTUNE,BOT_RED,MAN_RAY};
        for (int i = 0; i < (int)(sizeof homes/sizeof homes[0]); ++i) {
            int who = homes[i];
            if (day_present(d,who)) continue;
            // Keep the original route to 17 until the player starts John's
            // house. Then offer the next home if it's within reach.
            if (who >= JOHN && who <= BOB) {
                if (!day_placed(d,JOHN_LOT)) continue;
                int lot = day_home_lot(who);
                if (!d->construction[lot] && (!day_unlocked(d,lot) || lot_prices[lot] > d->kitchen.coins)) continue;
            }
            return household(d,who);
        }
    }
    if (goal->kind == STAMP_VISIT) return !day_present(d,JUDY) ? household(d,JUDY) : museum(d,false);
    if (goal->kind == STAMP_BUILD) return id == WORKSHOP_LOT ? household(d,BOT_RED) : build(d,id,1);
    if (id == JELLY_PATTY)
        return (Route){"Use one Toast and one jelly at the Pineapple.","Find home",{ACT_FIND,PINEAPPLE}};
    if (!day_built(d,MARKET_LOT)) return build(d,MARKET_LOT,1);
    if (id == SALTY_BANANA) {
        if (!day_built(d,ICE_CREAM_LOT)) return build(d,ICE_CREAM_LOT,1);
    } else {
        if (!day_built(d,JUICE_LOT)) return build(d,JUICE_LOT,1);
        if (id != APPLE_JUICE && !day_trees(d,LEMON_TREE)) return orchard(d,LEMON_TREE);
        if (id == CITRUS_SLURVEY && !day_trees(d,LIME_TREE)) return orchard(d,LIME_TREE);
    }
    return (Route){"Keep one in your Pantry until you stamp it. You keep the drink.","View recipe",
                   {ACT_STAMP_RECIPE,level}};
}

static void label(const Ui *ui, const char *s, float x, float y, int width, int size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    ui_text(ui,f,s,(Vector2){x,y},ui_fit(f,s,size,width),ink);
}

static void picture(const Ui *ui, const Stamp *goal, float x, float y)
{
    const Art *art = ui->art;
    int id = goal->subject;
    Texture2D image;
    switch (goal->kind) {
    case STAMP_RESIDENT: image = ui_person(ui,id); break;
    case STAMP_TREE: image = art->objects[id]; break;
    case STAMP_BUILD: image = art->objects[lot_kinds[id]]; break;
    case STAMP_STASH: image = ui_person(ui,PATRICK); break;
    case STAMP_VISIT: image = art->objects[MUSEUM]; break;
    case STAMP_CONTEST: image = art->objects[KRUSTY_KRAB]; break;
    case STAMP_POPULATION: image = ui_person(ui,SPONGEBOB); break;
    default: image = art->food[id]; break;
    }
    ui_image(ui,image,(Rectangle){x-62,y-58,124,112},WHITE,true);
    if (goal->kind == STAMP_VISIT || goal->kind == STAMP_CONTEST || goal->kind == STAMP_POPULATION) {
        int who = goal->kind == STAMP_POPULATION ? PATRICK : id;
        ui_image(ui,ui_person(ui,who),(Rectangle){x-61,y-22,61,75},WHITE,true);
    } else if (goal->kind == STAMP_STASH)
        ui_image(ui,art->food[SEA_SALT],(Rectangle){x+12,y-6,64,64},WHITE,true);
}

static void card(Ui *ui, int level, int column)
{
    const Game *g = ui->game;
    float x = 222+209*column;
    bool selected = g->passport_level == level;
    Rectangle box = {x-96,197,192,226};
    bool hot = ui_hover(ui,box);
    if (hot) ui->act = (Action){ACT_STAMP_SELECT,level};
    if (!ui->draw) return;
    const Stamp *goal = passport_goal(level);
    StampState state = passport_state(&g->day,level);
    bool taken = state == STAMP_TAKEN, ready = state == STAMP_READY;
    Color edge = selected ? UI_HONEY : hot ? WHITE : taken ? UI_KELP : UI_BARK;
    DrawRectangleRounded((Rectangle){box.x,box.y+5,box.width,box.height},.18f,12,UI_BARK);
    DrawRectangleRounded(box,.18f,12,UI_SEA);
    DrawRectangleRoundedLinesEx(box,.18f,12,selected ? 6 : 3,edge);
    if (selected) DrawRectangleRoundedLinesEx((Rectangle){box.x-5,box.y-5,202,236},.2f,12,2,UI_TEAK);
    label(ui,TextFormat("Level %d",level),x,219,165,25,selected ? UI_HONEY : UI_CREAM);
    Vector2 center = {x,297};
    DrawCircleV(center,62,(Color){53,173,201,255});
    DrawRing(center,59,62,0,360,56,UI_AQUA);
    DrawRing(center,52,55,195,245,16,ColorAlpha(WHITE,.7f));
    picture(ui,goal,x,297);
    if (taken) {
        // The seal lands on the card, independently of the 20x production clock.
        float age = level == g->stamp_level ?
            (g->clock.ticks-g->stamp_start+(float)g->clock.remainder)/SIM_HZ : 1;
        float size = 54;
        if (age < .6f) {
            size += 44*fmaxf(0,1-age*6) + 10*sinf(36*age)*expf(-5*age);
            float t = fmaxf(0,(age-.12f)/.48f);
            for (int i = 0; i < 10; ++i) {
                float a = i*PI/5;
                Vector2 p = {x+55+(23+38*t)*cosf(a),336+(23+38*t)*sinf(a)};
                DrawCircleV(p,5*(1-t),i%2 ? UI_HONEY : UI_CREAM);
            }
        }
        ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x+55-size/2,336-size/2,size,size},WHITE,true);
    }
    if (ready) {
        float r = 19+2*sinf((g->clock.ticks % 120)*PI/15);
        ui_image(ui,ui->art->ui[UI_JELLY],(Rectangle){x+53-r,336-r,2*r,2*r},WHITE,true);
    }
    label(ui,goal->name,x,375,178,24,UI_CREAM);
    const char *state_text = taken ? "Stamped" : ready ? "Stamp ready!" :
                             state == STAMP_LOCKED ? TextFormat("%d XP",passport_xp(level)) : "In progress";
    label(ui,state_text,x,403,167,22,taken ? UI_KELP : ready ? UI_HONEY : UI_AQUA);
}

static void details(Ui *ui, int level, int done)
{
    const FirstDay *d = &ui->game->day;
    const Stamp *goal = passport_goal(level);
    StampState state = passport_state(d,level);
    Payout prize = passport_prize(level);
    Route r;
    if (state == STAMP_LOCKED)
        r = (Route){TextFormat("%d more XP to level %d. Fill wishes and collect finished jobs.",
                    passport_xp(level)-d->kitchen.xp,level),"Journal",{ACT_GUIDE,0}};
    else if (state == STAMP_READY) {
        bool room = day_can_credit(d,prize);
        r = (Route){goal->kind == STAMP_STOCK ? "Stamp before serving or selling. You keep the drink." :
                    "Goal reached! Collect your stamp and jelly.",room ? "Stamp it!" : "Balance full",
                    {room ? ACT_STAMP_CLAIM : ACT_BLOCK,level}};
    } else if (state == STAMP_TAKEN) {
        r = (Route){done == STAMP_COUNT ? "All 25 stamps collected! Your Town Passport is complete." :
                    "Stamped! Your jelly has been added to the jar.","Next goal",{ACT_STAMP_SELECT,passport_next(d)}};
        if (done == STAMP_COUNT) r = (Route){r.hint,"Town progress",{ACT_CLOSE,0}};
    } else r = route(d,level,goal);
    if (goal->kind == STAMP_POPULATION) {
        HousingStatus housing = day_housing_status(d);
        if (housing == HOUSING_READY)
            r = (Route){done == STAMP_COUNT ? "All 25 stamps collected! Add homes whenever you like." :
                        "Each civilian house welcomes one new neighbor.","Civilian homes",{ACT_HOUSES,0}};
        else if (housing == HOUSING_NEEDS_STAMP && state == STAMP_READY && r.action.type != ACT_BLOCK)
            r.hint = "Stamp Full house for 5 jelly and unlock civilian homes.";
        else if (housing == HOUSING_NEEDS_RESIDENTS) {
            int left = FULL_TOWN-day_population(d);
            r.hint = TextFormat("Welcome %d more Story %s. Civilian homes count separately.",
                                left,left == 1 ? "resident" : "residents");
        }
    }

    if (ui->draw) {
        Rectangle box = {125,449,1030,172};
        DrawRectangleRounded(box,.22f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(box,.22f,12,4,UI_BARK);
        const char *title = TextFormat("Level %d   /   %s",level,goal->name);
        if (level == FLOWER_RECIPE_LEVEL)
            title = TextFormat("%s   +   Flower recipe %s",title,flower_learned(d) ? "learned" : "at level 13");
        label(ui,title,501,481,685,30,UI_HONEY);
        label(ui,goal->task,501,521,697,26,UI_CREAM);
        label(ui,r.hint,501,558,695,23,UI_AQUA);
        int total = goal->kind == STAMP_POPULATION ? day_population(d) : done;
        int limit = goal->kind == STAMP_POPULATION ? FULL_TOWN : STAMP_COUNT;
        int filled = total < limit ? total : limit;
        DrawRectangleRounded((Rectangle){183,589,406,11},1,8,UI_INK);
        if (filled) DrawRectangleRounded((Rectangle){183,589,406.f*filled/limit,11},1,8,UI_KELP);
        const char *count = total > limit ? TextFormat("%d residents",total) :
            TextFormat("%d / %d %s",total,limit,goal->kind == STAMP_POPULATION ? "residents" : "stamps");
        label(ui,count,718,593,222,22,UI_CREAM);
        DrawRectangle(866,469,2,132,ColorAlpha(UI_AQUA,.4f));
        ui_image(ui,ui->art->ui[UI_JELLY],(Rectangle){914,469,53,53},WHITE,true);
        label(ui,state == STAMP_TAKEN ? TextFormat("Jar: %d",d->jelly) : TextFormat("+%d jelly",prize.jelly),
              1041,494,132,31,UI_HONEY);
    }
    ui_bar_button(ui,state == STAMP_READY ? UI_GREEN : UI_BLUE,(Rectangle){885,533,252,67},
                  r.button,r.action,r.action.type != ACT_BLOCK);
}

void passport_panel(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    int level = ui->game->passport_level;
    if (!passport_goal(level)) level = passport_next(d);
    int page = (level-PASSPORT_FIRST)/STAMPS_PER_PAGE;
    int done = passport_count(d,STAMP_TAKEN);
    ui_panel(ui,(Rectangle){82,61,1116,601});
    ui_plank(ui,(Rectangle){388,25,504,85});
    label(ui,"Town Passport",640,65,461,45,UI_CREAM);
    label(ui,TextFormat("Town level %d",town_level(d->kitchen.xp).number),250,96,226,28,UI_CREAM);
    label(ui,TextFormat("%d / %d stamps",done,STAMP_COUNT),1006,96,228,27,UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1172,78},80,NULL,(Action){ACT_CLOSE,0},true);
    for (int i = 0; i < STAMP_COUNT/STAMPS_PER_PAGE; ++i) {
        int first = PASSPORT_FIRST+i*STAMPS_PER_PAGE;
        int target = first;
        for (int j = first+STAMPS_PER_PAGE-1; j >= first; --j)
            if (passport_state(d,j) != STAMP_TAKEN) target = j;
        const char *title = TextFormat("Levels %d-%d",first,first+STAMPS_PER_PAGE-1);
        ui_bar_button(ui,i == page ? UI_GREEN : UI_BLUE,(Rectangle){121+i*209,125,202,54},title,
                      (Action){ACT_STAMP_SELECT,target},true);
        card(ui,PASSPORT_FIRST+page*STAMPS_PER_PAGE+i,i);
    }
    details(ui,level,done);
}
