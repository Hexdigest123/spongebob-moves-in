#include "ui/widgets.h"
#include "city_menu.h"
#include "editor.h"
#include "core/boardwalk.h"
#include "core/level.h"
#include "core/prizes.h"

#include <inttypes.h>
#include <math.h>
#include <stddef.h>

static void caption(const Ui *ui, const char *s, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->body;
    size = ui_fit(f, s, size, width);
    Vector2 m = ui_measure(f, s, size);
    DrawTextEx(f, s, (Vector2){roundf(x-m.x/2), roundf(y-m.y/2)}, size, size*.02f, ink);
}

static void inset(const Ui *ui, Rectangle r, Color bg, Color edge)
{
    if (!ui->draw) return;
    DrawRectangleRounded(r, .16f, 10, bg);
    DrawRectangleRoundedLinesEx(r, .16f, 10, 3, edge);
}

static bool decor_page(int page)
{
    return page == 2 || page == 4 || page == 5 || page == STORAGE_PAGE;
}

static bool places_page(int page)
{
    return page == 1 || page == HOMES_PAGE || page == MORE_HOMES_PAGE || page == RIDES_PAGE;
}

static const char *original_name(const Game *g, int kind)
{
    if (kind != FLOWER_SHOP && kind != PERFUME_SHOP) return catalog[kind].name;
    Station s = kind == FLOWER_SHOP ? FLORIST : PERFUMERY;
    return city_second(g->city,s) ? TextFormat("%s 1",catalog[kind].name) : catalog[kind].name;
}

static void planner(Ui *ui)
{
    bool decor = ui->game->panel == BUILD_PANEL && decor_page(ui->game->build_page);
    bool places = ui->game->panel == BUILD_PANEL && places_page(ui->game->build_page);
    bool city = ui->game->panel == BUILD_PANEL && ui->game->city &&
                day_housing_status(&ui->game->day) == HOUSING_READY;
    ui_panel(ui, (Rectangle){90,66,1100,decor || places ? 628 : 602});
    ui_plank(ui, city ? (Rectangle){476,30,371,76} : (Rectangle){433,30,414,76});
    int busy = TOWN_WORK_LIMIT-city_work_slots(ui->game->city,&ui->game->day);
    float center = city ? 662 : 640;
    ui_text(ui, ui->art->title, "Town planning", (Vector2){center,53}, 33, UI_CREAM);
    ui_text(ui, ui->art->title, TextFormat("Build & clear: %d / %d busy",busy,TOWN_WORK_LIMIT),
            (Vector2){center,84}, 20, busy == TOWN_WORK_LIMIT ? UI_HONEY : UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1175,85},82,NULL,(Action){ACT_CLOSE,0},true);
    static const struct { const char *label; Panel panel; int page; ActionType open; } tabs[] = {
        {"Build", BUILD_PANEL, 0, ACT_BUILD}, {"Move", LIST_PANEL, 0, ACT_LIST},
        {"Land", LAND_PANEL, 0, ACT_LAND}, {"Places", BUILD_PANEL, 1, ACT_BUILD_PAGE},
        {"Services", BUILD_PANEL, 6, ACT_BUILD_PAGE}, {"Orchard", BUILD_PANEL, ORCHARD_PAGE, ACT_BUILD_PAGE},
        {"Decor", BUILD_PANEL, 2, ACT_BUILD_PAGE},
        {"Lights", BUILD_PANEL, 3, ACT_BUILD_PAGE}
    };
    bool build = ui->game->panel == BUILD_PANEL;
    int count = build ? (int)(sizeof tabs / sizeof tabs[0]) : 3;
    for (int i = 0; i < count; ++i) {
        int page = tabs[i].page;
        bool active = ui->game->panel == tabs[i].panel && (!build || ui->game->build_page == page);
        bool selected = active || (page == 2 && decor) || (page == 1 && places);
        ActionType open = build && i == 0 ? ACT_BUILD_PAGE : tabs[i].open;
        ui_bar_button(ui,selected ? UI_BLUE : UI_PLANK,(Rectangle){128+129*i,118,121,60},
                      tabs[i].label,(Action){active ? ACT_BLOCK : open,page},true);
    }
    if (build) {
        ui_bar_button(ui,ui->game->build_page == GIFT_PAGE ? UI_BLUE : UI_PLANK,
                      (Rectangle){850,47,121,57},"Gifts",(Action){ACT_BUILD_PAGE,GIFT_PAGE},true);
        ui_bar_button(ui,UI_BLUE,(Rectangle){974,47,150,57},"Asphalt (R)",(Action){ACT_ROADS,0},
                      day_built(&ui->game->day,PINEAPPLE_LOT));
    }
    bool housing = build && town_level(ui->game->day.kitchen.xp).number >= PASSPORT_FIRST;
    float wallet = housing ? 103 : 153;
    inset(ui,(Rectangle){wallet,55,housing ? 166 : 198,52},UI_BARK,UI_HONEY);
    ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){wallet-12,47,64,64},WHITE,true);
    if (ui->draw) {
        const char *coins = TextFormat("%d", ui->game->day.kitchen.coins);
        ui_text(ui,ui->art->title,coins,(Vector2){wallet+(housing ? 104 : 115),80},
                ui_fit(ui->art->title,coins,33,housing ? 105 : 134),UI_CREAM);
    }
    if (housing)
        ui_bar_button(ui,UI_BLUE,(Rectangle){271,47,city ? 112 : 155,57},"Houses",(Action){ACT_HOUSES,0},true);
    if (city) {
        bool prize = festival_progress(festival_active(ui->game->city)).complete;
        ui_bar_button(ui,UI_GREEN,(Rectangle){384,47,90,57},prize ? "City !" : "City",(Action){ACT_CITY,0},true);
    }
}

// The next pot goal follows the town's allowance, even if neither gift
// chain has bought an additional location.
static int next_gift_tier(int paid)
{
    return 2+paid/CITY_POT_STEP;
}

static const char *card_hint(const Game *g, int lot, bool unlocked)
{
    const FirstDay *d = &g->day;
    if (lot >= LIGHT_OFFER) {
        if (!day_built(d,PINEAPPLE_LOT)) return "Finish the Pineapple";
        return TextFormat("Lights up at night   %d/%d",day_lights(d),LIGHT_LIMIT);
    }
    if (lot == PLOT_OFFER) {
        int next = day_next_plot_wishes(d);
        if (unlocked) return TextFormat("Raises each crop limit to %d",
                                        stock_limit(TOMATO,day_slots(d,FARM)+1));
        if (next) return TextFormat("Story wishes: %d / %d",d->growth_orders,next);
        if (day_plot_limit(d) == PLOT_COUNT) {
            const char *goal = garden_goal(g);
            return goal ? goal : "Claim the Full house stamp";
        }
        if (day_built(d,PATRICK_LOT)) return "Welcome Squidward";
        if (day_built(d,SQUIDWARD_LOT)) return "Welcome Patrick";
        return "Welcome Patrick or Squidward";
    }
    if (lot_kinds[lot] == FLOWER_POT) {
        int n = day_slots(d,POTS);
        if (n == POT_LIMIT) return TextFormat("All %d pots placed!",n);
        if (d->construction[FLOWER_LOT]) return "Finish the Flower Shop";
        if (!day_built(d,FLOWER_LOT)) return "Open the Flower Shop";
        if (unlocked) return "Grow Flowers and Cup Coral";
        if (day_housing_status(d) != HOUSING_READY) return "Claim the Full house stamp";
        int limit = city_pot_limit(g->city,d);
        if (n < limit) return "Pot unavailable";
        CityProgress goal = chain_goal(FLORIST,next_gift_tier(limit-POT_COUNT));
        return TextFormat("%d homes, %d civilian meals",(int)goal.homes,(int)goal.meals);
    }
    if (!unlocked) {
        if (lot == FIELDS_LOT) return "Collect a jellyfishing trip";
        if (lot == LAGOON_LOT) return "Open the Net Store";
        if (lot == TICKI_LOT) return "Place Jellyfish Fields sign";
        if (lot == GYM_LOT) return "Meet Larry at Goo Lagoon";
        if (lot == SANDY_LOT) return "Net Store + 2 expansions";
        if (lot == JUDY_LOT) return "Net Store, level 4, 5 residents";
        if (lot == HARRY_LOT) return "Net Store, level 5, 6 residents";
        if (lot == FRANK_LOT) return TextFormat("Level %d + Harry's house",FRANK_LEVEL);
        if (lot == MARTHA_LOT) return TextFormat("Level %d + Frank's house",MARTHA_LEVEL);
        if (lot == TOMMY_LOT) return TextFormat("Level %d + Martha's house",TOMMY_LEVEL);
        if (lot == BILL_LOT) return "Open the Bakery";
        if (lot == SQUILLIAM_LOT) return "Finish Squidward's quest";
        if (lot == KEVIN_LOT) return TextFormat("%d of %d catches",d->fishing_done,KEVIN_CATCHES);
        if (lot == REG_LOT) return TextFormat("Level %d + Bakery",REG_LEVEL);
        if (lot == JOHN_LOT) return TextFormat("Level %d + Tommy's house",JOHN_LEVEL);
        if (lot == SUSIE_LOT) return TextFormat("Level %d + John's house",SUSIE_LEVEL);
        if (lot == TYLER_LOT) return TextFormat("Level %d + Susie's house",TYLER_LEVEL);
        if (lot == SOPHIE_LOT) return TextFormat("Level %d + Tyler's house",SOPHIE_LEVEL);
        if (lot == LENNY_LOT) return TextFormat("Level %d + Sophie's house",LENNY_LEVEL);
        if (lot == BOB_LOT) return TextFormat("Level %d + Lenny's house",BOB_LEVEL);
        if (lot == MARKET_LOT) return "Open the Net Store";
        if (lot == JUICE_LOT) return "Open Barg'N-Mart";
        if (lot == ICE_CREAM_LOT) return "Level 23 + Pineapple";
        if (lot == FLOWER_LOT) return "Level 27 + Pineapple";
        if (lot == PERFUME_LOT)
            return !day_built(d,FIRST_POT) ? "Level 30 + Flower Pot" : "Level 30 + Judy or Mrs. Puff";
        if (lot == ANCHOR_LOT || lot == CINEMA_LOT || lot == SCHOOL_LOT) return "Level 5 + Bakery";
        if (lot == POLICE_LOT) return "Level 4 + Bakery";
        if (lot == JAIL_LOT) return "Level 18 + Bakery";
        if (lot == PUFF_LOT) return "Open the Boating School";
        if (lot == MUSEUM_LOT) return "Finish Mrs. Puff's house";
        if (lot == CHUMINATOR_LOT) return "Open the Chum Bucket";
        if (lot == KELPSHAKE_LOT) {
            if (!day_built(d,NET_LOT)) return "Open the Net Store";
            if (!d->kelp_harvests) return "Harvest kelp in the garden";
            return "Open the Chum Bucket";
        }
        if (lot == WORKSHOP_LOT) {
            if (!day_built(d,CHUM_LOT)) return "Open the Chum Bucket";
            if (!day_built(d,CHUMINATOR_LOT)) return "Open the Chuminator";
            if (!d->chum_served) return "Serve Plankton a Chum Burger";
            if (!d->lab_done) return "Claim Karen's experiment";
            return "Claim Drum up business";
        }
        if (lot == CHUM_LOT) {
            if (d->harvests & 32) return "Open the Net Store";
            return day_built(d,NET_LOT) ? "Collect a Krabby Patty" : "Net Store + collect a Krabby Patty";
        }
        if (lot >= POSTER_LOT) return "Finish the Pineapple";
        if (lot == NET_LOT) {
            if (day_built(d,PATRICK_LOT)) return "Welcome Squidward";
            if (day_built(d,SQUIDWARD_LOT)) return "Welcome Patrick";
            return "Needs Patrick & Squidward";
        }
        if (lot == DAVE_LOT) return "Harvest both crops & start a burger";
        if (lot == BAKERY_LOT) return "Serve Dave his first order";
        if (lot == PATRICK_LOT || lot == SQUIDWARD_LOT) {
            if (!day_built(d,BAKERY_LOT)) return "Open the Bakery";
            if (day_expansions(d)) return "Clear one piece of scenery";
        }
        return "Expand and clear one piece";
    }
    if (lot == FIELDS_LOT) return "Jellyfish traps and trips";
    if (lot == LAGOON_LOT) return "Build your own beach";
    if (lot == TICKI_LOT) return "Meet the singing Tikis";
    if (lot == GYM_LOT) return "Larry's home and workout";
    if (lot == MARKET_LOT) {
        if (city_story(g->city) == d && day_housing_status(d) == HOUSING_READY)
            return TextFormat("Up to %d trees",STORY_TREES+city_tree_allowance(city_progress(g->city)));
        return "Fruit & Orchard";
    }
    if (lot == JUICE_LOT) return "Press fruit into fresh juice";
    if (lot == ICE_CREAM_LOT) return "Scoops and shakes";
    if (lot == FLOWER_LOT) {
        if (city_story(g->city) == d && day_housing_status(d) == HOUSING_READY) {
            int paid = city_pot_allowance(city_progress(g->city));
            if (paid) return TextFormat("Up to %d shared pots",POT_COUNT+paid);
        }
        return TextFormat("Place %d free pots",POT_COUNT);
    }
    if (lot == PERFUME_LOT) return "Blend Capsize For Her";
    if (lot == CINEMA_LOT) return "The critic and movie nights";
    if (lot == ROCKET_LOT) return "Pretend trip to Mars";
    if (lot == SCHOOL_LOT) return "Includes a driving course";
    if (lot == PUFF_LOT) return "Welcome Mrs. Puff";
    if (lot == ANCHOR_LOT) return "Welcome Pearl   +10 XP";
    if (lot == MUSEUM_LOT) return "Judy, Neptune & class trips";
    if (lot == CHUMINATOR_LOT) return "Make Chum Chunks";
    if (lot == KELPSHAKE_LOT) return "Blend kelp shakes   +10 XP";
    if (lot == WORKSHOP_LOT) return "Welcome three robots   +10 XP";
    if (lot == POLICE_LOT) return "Welcome two officers   +10 XP";
    if (lot == JAIL_LOT) return "Welcome Man Ray";
    if (lot == CHUM_LOT) return "Welcome Plankton";
    if (lot >= FRANK_LOT && lot < FIRST_CITY_POT)
        return TextFormat("Welcome %s   +%d XP",resident_names[day_tenant(lot)],lot == BILL_LOT ? 25 : 10);
    if (lot >= POSTER_LOT) return "Town decoration";
    if (lot == NET_LOT) return "Reusable jellyfish nets";
    if (lot == PATRICK_LOT || lot == SQUIDWARD_LOT) return "Move-in   +10 XP";
    if (lot == BAKERY_LOT) return "Bake buns for the grill";
    int tenant = day_tenant(lot);
    return tenant < 0 ? "" : TextFormat("Welcome %s",resident_names[tenant]);
}

static void building_card(Ui *ui, int lot, Rectangle box)
{
    const FirstDay *d = &ui->game->day;
    bool plot = lot == PLOT_OFFER, light = lot >= LIGHT_OFFER;
    int kind = light ? light_kinds[lot-LIGHT_OFFER] : plot ? GARDEN : lot_kinds[lot];
    bool pot = kind == FLOWER_POT;
    int pots = pot ? day_slots(d,POTS) : 0;
    int index = plot || light || pot ? -1 : day_lot_index(d,lot);
    bool placed = index >= 0, stored = day_stored(d,lot);
    int left = placed ? lot_eta(ui->game,lot) : 0;
    int plots = day_slots(d,FARM);
    bool full = light ? day_lights(d) >= LIGHT_LIMIT : pot ? pots == POT_LIMIT :
                plot && plots == PLOT_COUNT+CITY_PLOTS;
    int price = light ? light_prices[lot-LIGHT_OFFER] : plot ? city_plot_price(ui->game->city,d) : lot_prices[lot];
    bool unlocked = light ? !full && day_built(d,PINEAPPLE_LOT) : plot ? price > 0 :
                    pot ? city_pot_available(ui->game->city,d,lot) : day_unlocked(d,lot);
    bool busy = !placed && !stored && !plot && !light && unlocked && build_ticks(lot) &&
                !city_work_slots(ui->game->city,d);
    bool can_place = placed || stored || (!busy && unlocked && d->kitchen.coins >= price);
    Action click = placed ? (Action){ACT_MOVE,index} :
                   (Action){stored ? ACT_RESTORE_DECOR : ACT_LOT,lot};
    float x = box.x+box.width/2, y = box.y;
    bool hot = can_place && ui_hover(ui,box);
    if (hot) ui->act = click;
    inset(ui,box,hot ? UI_CREAM : UI_PARCH,hot ? UI_AQUA : UI_TEAK);
    bool compact = box.height < 200;
    float icon = compact ? fminf(84,box.width*.26f) : box.width*.35f;
    if (ui->draw) {
        float text_x = x+icon/2+4, width = box.width-icon-36;
        inset(ui,(Rectangle){box.x+13,y+13,icon,94},(Color){184,231,236,255},UI_SEA);
        Rectangle picture = {box.x+18,y+17,icon-10,83};
        if (placed) ui_placed_image(ui,index,picture,WHITE);
        else if (stored) ui_facing_image(ui,kind,day_lot_facing(d,lot),picture,WHITE);
        else ui_image(ui,ui->art->objects[kind],picture,WHITE,true);
        const char *name = plot ? (full ? "Garden plots" : TextFormat("Garden plot %d",plots+1)) :
                            pot ? (full ? "Flower Pots" : TextFormat("Flower Pot %d",pots+1)) :
                            lot == SQUIDWARD_LOT ? "Squidward's House" :
                            lot == NET_LOT ? "Net Store" : original_name(ui->game,kind);
        Font f = ui->art->title;
        ui_text(ui,f,name,(Vector2){text_x,y+(compact ? 21 : 29)},ui_fit(f,name,30,width),UI_CREAM);
        int duration = plot || light ? 0 : build_ticks(lot);
        int shown = plot && !unlocked ? day_plot_price(d) : price;
        if (plot && !shown && !full) shown = CITY_PLOT_PRICE;
        const char *cost = placed ? "In town" : stored ? "In storage" : (pot || plot) && full ? "Complete" :
                           pot ? (price ? TextFormat("%d coins   +5 XP",price) : "Free   +5 XP") :
                           shown ? TextFormat("%d coins",shown) : "Free";
        if (left) cost = city_work_queued(NULL,d,&d->construction[lot]) ? "Waiting for a worker" :
                         TextFormat("Building   %s",ui_countdown(left));
        else if (!placed && duration) cost = TextFormat("%s   %s",cost,ui_countdown(duration));
        caption(ui,cost,text_x,y+(compact ? 49 : 62),width,26,UI_SEA);
        Footprint size = placed ? town_footprint(&ui->game->town,footprints,index) :
                         stored ? oriented(footprints[kind],day_lot_facing(d,lot)) : footprints[kind];
        if (lot == SCHOOL_LOT && !placed) size = (Footprint){CAMPUS_SIZE,CAMPUS_SIZE};
        Vector2 chip = compact ? (Vector2){box.x+13+icon/2,y+116} : (Vector2){text_x,y+93};
        ui_key_chip(ui,TextFormat("%dx%d",size.w,size.h),chip,25);
        const char *hint = left ? "Click site to finish with jelly" : stored ? "Already yours" :
                           placed ? "Move for free" : card_hint(ui->game,lot,unlocked);
        caption(ui,hint,compact ? text_x : x,
                y+(compact ? 76 : 128),compact ? width : box.width-22,23,UI_BARK);
    }
    const char *label = placed ? "Move" : stored ? "Place for free" :
                        full ? (light ? "Max lights" : pot ? "Max pots" : "Max plots") : !unlocked ? "Locked" :
                        busy ? "2 / 2 jobs busy" : can_place ? "Choose spot" :
                        TextFormat("Need %d more coins",price-d->kitchen.coins);
    Rectangle button = compact ? (Rectangle){box.x+icon+22,y+92,box.width-icon-32,42} :
                                 (Rectangle){box.x+12,y+146,box.width-24,52};
    if (placed && lot >= POSTER_LOT && lot <= JUKEBOX_LOT) {
        bool store = can_store_decor(ui->game,lot);
        float width = (button.width-6)*.46f;
        Rectangle shelf = {button.x+width+6,button.y,button.width-width-6,button.height};
        ui_bar_button(ui,UI_PLANK,shelf,store ? "Put away" : "In use",(Action){ACT_STORE_DECOR,lot},store);
        button.width = width;
    } else if (left || (placed && (lot == KELPSHAKE_LOT || lot == TICKI_LOT || lot == ICE_CREAM_LOT ||
                                   lot == FLOWER_LOT || lot == PERFUME_LOT || lot == ANCHOR_LOT ||
                                   lot == CINEMA_LOT || lot == JAIL_LOT))) {
        Rectangle find = button;
        find.width = button.width*.54f;
        ui_bar_button(ui,UI_BLUE,find,left ? "Find site" : "Find",(Action){ACT_FIND,kind},true);
        button.x += find.width+4;
        button.width -= find.width+4;
    }
    ui_bar_button(ui,placed ? UI_BLUE : UI_GREEN,button,label,click,can_place);
}

static void storage_card(Ui *ui, int i, int count, int kind, int facing, const char *note, Action restore, bool ready)
{
    int cols = count-(i/3)*3;
    if (cols > 3) cols = 3;
    float x = 640+(i%3-(cols-1)*.5f)*340, y = count <= 3 ? 269 : 247+185*(i/3);
    Rectangle box = {x-161,y,322,170};
    bool hot = ready && ui_hover(ui,box);
    if (hot) ui->act = restore;
    if (ui->draw) {
        Font title = ui->art->title;
        inset(ui,box,hot ? UI_CREAM : UI_PARCH,hot ? UI_AQUA : UI_TEAK);
        inset(ui,(Rectangle){x-149,y+12,115,146},(Color){184,231,236,255},UI_SEA);
        ui_facing_image(ui,kind,facing,(Rectangle){x-141,y+21,99,124},WHITE);
        const char *name = catalog[kind].name;
        ui_text(ui,title,name,(Vector2){x+59,y+37},ui_fit(title,name,28,173),UI_CREAM);
        Footprint size = oriented(footprints[kind],facing);
        const char *detail = TextFormat(note ? "%d x %d   /   %s" : "%d x %d",size.w,size.h,note);
        caption(ui,detail,x+59,y+76,152,24,UI_BARK);
    }
    ui_bar_button(ui,UI_GREEN,(Rectangle){x-26,y+102,176,54},ready ? "Place for free" : "Finish the Pineapple",
                  restore,ready);
}

static void storage(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    Font title = ui->art->title;
    size_t count = storage_cards(g);
    if (!count) {
        if (!ui->draw) return;
        inset(ui,(Rectangle){204,219,872,360},UI_SEA,UI_BARK);
        const int kinds[] = {HAMMOCK,WISHING_WELL,GLOVE_BALLOON};
        for (int i = 0; i < 3; ++i)
            ui_image(ui,ui->art->objects[kinds[i]],(Rectangle){366+190*i,247,168,158},WHITE,true);
        ui_text(ui,title,"Storage is empty",(Vector2){640,458},40,UI_HONEY);
        ui_text(ui,title,"Select a decoration and choose Put away.",(Vector2){640,509},28,UI_CREAM);
        return;
    }

    int last = (int)((count-1)/STORED_PER_PAGE);
    int page = g->storage_page > last ? last : g->storage_page;
    size_t first = (size_t)page*STORED_PER_PAGE, n = 0;
    int visible = count-first < STORED_PER_PAGE ? (int)(count-first) : STORED_PER_PAGE;
    if (last) {
        ui_bar_button(ui,UI_BLUE,(Rectangle){138,189,198,49},"Previous",
                      (Action){ACT_STORAGE_PAGE,page-1},page > 0);
        ui_bar_button(ui,UI_BLUE,(Rectangle){944,189,198,49},"Next",
                      (Action){ACT_STORAGE_PAGE,page+1},page < last);
    }
    if (ui->draw) {
        const char *heading = last ? TextFormat("Decoration storage    %d / %d",page+1,last+1) :
                                     "Decoration storage";
        ui_text(ui,title,heading,(Vector2){640,211},32,UI_CREAM);
    }
    if (visible <= 3 && ui->draw) {
        inset(ui,(Rectangle){203,473,874,92},UI_SEA,UI_BARK);
        ui_text(ui,title,"Your decorations keep their facing.",(Vector2){640,502},27,UI_HONEY);
        ui_text(ui,title,"Pick a spot and confirm, or press Esc to keep the item here.",
                (Vector2){640,538},24,UI_CREAM);
    }
    for (int lot = POSTER_LOT; lot <= JUKEBOX_LOT; ++lot) {
        if (!day_stored(d,lot)) continue;
        if (n >= first && n-first < STORED_PER_PAGE)
            storage_card(ui,(int)(n-first),visible,lot_kinds[lot],day_lot_facing(d,lot),NULL,
                         (Action){ACT_RESTORE_DECOR,lot},true);
        ++n;
    }
    int slots[PRIZE_LIMIT], cards = prize_cards(d,slots);
    for (int i = 0; i < cards && n < first+visible; ++i, ++n) {
        if (n < first) continue;
        Prize next = d->prizes[slots[i]];
        // A prize can arrive before the town may place any decoration.
        storage_card(ui,(int)(n-first),visible,next.kind,next.facing,TextFormat("%d left",prizes_stored(d,next.kind)),
                     (Action){ACT_RESTORE_DECOR,PRIZE_OFFER+slots[i]},day_built(d,PINEAPPLE_LOT));
    }
    for (size_t j = 0; j < city_pennant_count(g->city) && n < first+visible; ++j) {
        const CityPennant *p = city_pennant(g->city,j);
        if (p->placed) continue;
        if (n >= first)
            storage_card(ui,(int)(n-first),visible,FESTIVAL_PENNANTS,p->facing,TextFormat("#%d",(int)(j+1)),
                         (Action){ACT_PENNANT_RESTORE,(int)(j+1)},true);
        ++n;
    }
}

static void decor_cards(Ui *ui)
{
    static const struct { int page, tab, first, last; } groups[] = {
        {2,DECOR_TAB,POSTER_LOT,HAMMOCK_LOT},
        {4,LANDMARKS_TAB,WISHING_LOT,HIVE_LOT},
        {5,BEACH_TAB,TOWER_LOT,JUKEBOX_LOT}
    };
    bool shelf = ui->game->build_page == STORAGE_PAGE;
    ui_bar_button(ui,shelf ? UI_BLUE : UI_PLANK,(Rectangle){901,625,238,50},
                  TextFormat("Storage (%zu)",decoration_count(ui->game)),
                  (Action){shelf ? ACT_BLOCK : ACT_BUILD_PAGE,STORAGE_PAGE},true);
    if (shelf) storage(ui);
    for (int i = 0; i < 3; ++i) {
        bool active = ui->game->build_page == groups[i].page;
        ui_bar_button(ui,active ? UI_BLUE : UI_PLANK,(Rectangle){157+248*i,625,238,50},
                      i ? tab_names[groups[i].tab] : "Classics",
                      (Action){active ? ACT_BLOCK : ACT_BUILD_PAGE,groups[i].page},true);
        if (!active) continue;
        int count = groups[i].last-groups[i].first+1;
        for (int j = 0; j < count; ++j) {
            bool bottom = j >= count/2;
            int columns = bottom ? count-count/2 : count/2;
            int col = bottom ? j-count/2 : j;
            int step = columns == 2 ? 418 : columns == 3 ? 341 : 254;
            int width = columns == 2 ? 394 : columns == 3 ? 320 : 240;
            float x = 640-width*.5f+(col-(columns-1)*.5f)*step;
            building_card(ui,groups[i].first+j,(Rectangle){x,bottom ? 408 : 188,width,208});
        }
    }
}

// Three wide cards or four narrow ones fill a row, as under Lights.
static void card_row(Ui *ui, const int *lots, int count, int columns, float y, float height)
{
    float step = columns == 3 ? 341 : 254, width = columns == 3 ? 320 : 240;
    for (int i = 0; i < count && i < columns; ++i)
        building_card(ui,lots[i],(Rectangle){139+step*i,y,width,height});
}

// Rides wait for the first section without debris. Show the one closest to that.
static const char *section_goal(const City *city)
{
    int next = 0;
    for (int i = 1; i <= BOARDWALK_SECTIONS; ++i) {
        int left = boardwalk_left(city,i);
        if (left > 0 && (!next || left < boardwalk_left(city,next))) next = i;
    }
    if (!next) return "Buy a boardwalk section under Land first";
    int left = boardwalk_left(city,next);
    return TextFormat("Boardwalk %d of %d: clear %d more piece%s",next,BOARDWALK_SECTIONS,left,left == 1 ? "" : "s");
}

static void ride_card(Ui *ui, RideKind kind, Rectangle box)
{
    const Game *g = ui->game;
    const Ride *own = city_ride_kind(g->city,kind);
    const int price = ride_price(kind), coins = g->day.kitchen.coins;
    const bool finished = ride_section_ready(g->city);
    const bool enabled = own ? !ride_taken(own) : finished && coins >= price;
    const Action click = {own ? ACT_RIDE_MOVE : ACT_RIDE_BUY,(int)kind};
    const bool hot = enabled && ui_hover(ui,box);
    if (hot) ui->act = click;
    inset(ui,box,hot ? UI_CREAM : UI_PARCH,hot ? UI_AQUA : UI_TEAK);
    inset(ui,(Rectangle){box.x+15,box.y+15,214,302},(Color){184,231,236,255},UI_SEA);
    ride_picture(ui,kind,own ? own->facing : 0,(Rectangle){box.x+24,box.y+23,196,286});
    if (ui->draw) {
        const float x = box.x+360, width = 236;
        const char *name = ride_name(kind);
        const Footprint lot = ride_size(kind,own ? own->facing : 0);
        ui_text(ui,ui->art->title,name,(Vector2){x,box.y+45},ui_fit(ui->art->title,name,34,width),UI_CREAM);
        caption(ui,own ? "In town" : TextFormat("%d coins   +1 XP",price),x,box.y+93,width,26,UI_SEA);
        ui_key_chip(ui,TextFormat("%dx%d",lot.w,lot.h),(Vector2){x,box.y+138},27);
        caption(ui,"One visitor at a time",x,box.y+197,width,24,UI_BARK);
        caption(ui,TextFormat("%s per ride",ui_countdown(RIDE_TICKS)),x,box.y+230,width,24,UI_BARK);
        caption(ui,TextFormat("+%d coins   +%d XP",ride_pay.coins,ride_pay.xp),x,box.y+263,width,24,UI_BARK);
        const char *hint = !own ? finished ? "Only on finished boardwalk sections" : section_goal(g->city) :
                           ride_taken(own) ? TextFormat("%s is %s",resident_names[own->visitor],
                                                        own->phase == RIDE_ABOARD ? "aboard" : "on the way") :
                           "Click it in town to invite a visitor";
        caption(ui,hint,box.x+box.width/2,box.y+338,box.width-30,24,finished ? UI_BARK : UI_TEAK);
    }
    Rectangle button = {box.x+15,box.y+358,box.width-30,56};
    if (own) {
        button.width = (button.width-8)/2;
        ui_bar_button(ui,UI_BLUE,button,"Find",(Action){ACT_RIDE_FIND,(int)kind},true);
        button.x += button.width+8;
    }
    ui_bar_button(ui,own ? UI_BLUE : UI_GREEN,button,own ? "Move" : !finished ? "Locked" : enabled ? "Choose spot" :
                  TextFormat("Need %d more coins",price-coins),click,enabled);
}

static void places_cards(Ui *ui, int page)
{
    // Roughly in the order they become available.
    static const int homes[] = {BILL_LOT,SANDY_LOT,JUDY_LOT,HARRY_LOT,ANCHOR_LOT,
                                FRANK_LOT,MARTHA_LOT,TOMMY_LOT,SQUILLIAM_LOT,
                                KEVIN_LOT,REG_LOT,JOHN_LOT,SUSIE_LOT,TYLER_LOT,SOPHIE_LOT,LENNY_LOT,BOB_LOT};
    enum { HOMES = sizeof homes/sizeof *homes, HOME_PAGES = 1+(HOMES-1)/HOMES_PER_PAGE };
    _Static_assert(HOME_PAGES == MORE_HOMES_PAGE-HOMES_PAGE+1, "Match the pages of homes");
    static const int places[] = {FIELDS_LOT,LAGOON_LOT,TICKI_LOT,CINEMA_LOT};
    static const int shops[] = {MARKET_LOT,JUICE_LOT,CHUM_LOT,ICE_CREAM_LOT};
    bool home = page == HOMES_PAGE || page == MORE_HOMES_PAGE;
    if (page == RIDES_PAGE) {
        for (int i = 0; i < RIDE_KINDS; ++i) ride_card(ui,i,(Rectangle){139+507*i,188,495,428});
    } else if (home) {
        for (int i = (page-HOMES_PAGE)*HOMES_PER_PAGE, row = 0; row < 3 && i < HOMES; ++row, i += 3)
            card_row(ui,homes+i,HOMES-i,3,188+146*row,138);
    } else {
        card_row(ui,places,4,4,188,208);
        card_row(ui,shops,4,4,408,208);
    }
    // The same tabs as over the garden, below the cards as under Decor.
    static const struct { const char *name; int page, x, width; } tabs[] = {
        {"Homes",HOMES_PAGE,157,486}, {"Places & shops",1,651,262}, {"Rides",RIDES_PAGE,921,218}
    };
    int current = home ? 0 : page == RIDES_PAGE ? 2 : 1;
    for (int i = 0; i < 3; ++i) {
        Rectangle tab = {tabs[i].x,625,tabs[i].width,50};
        if (i != current) {
            ui_bar_button(ui,UI_BLUE,tab,TextFormat(i < current ? "<  %s" : "%s  >",tabs[i].name),
                          (Action){ACT_BUILD_PAGE,tabs[i].page},true);
            continue;
        }
        if (ui->draw) {
            Rectangle face = {tab.x+4,tab.y+2,tab.width-8,tab.height-4};
            float x = tab.x+tab.width/2;
            DrawRectangleRounded(face,.55f,8,UI_SEA);
            DrawRectangleRoundedLinesEx(face,.55f,8,3,UI_HONEY);
            DrawTriangle((Vector2){x,tab.y-3},(Vector2){x-11,tab.y+3},(Vector2){x+11,tab.y+3},UI_HONEY);
            ui_text(ui,ui->art->title,tabs[i].name,(Vector2){x,tab.y+24},28,UI_HONEY);
        }
        if (home)
            ui_pager(ui,(Vector2){tab.x+tab.width-14,tab.y+25},ACT_BUILD_PAGE,HOMES_PAGE,page-HOMES_PAGE,HOME_PAGES);
    }
}

static void workshop_step(Ui *ui, const char *label, float x, bool done)
{
    DrawCircleV((Vector2){x,402},10,UI_INK);
    if (done) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x-15,387,30,30},WHITE,true);
    caption(ui,label,x+97,402,161,21,done ? UI_KELP : UI_CREAM);
}

static void services(Ui *ui)
{
    static const int venues[] = {SCHOOL_LOT,PUFF_LOT,MUSEUM_LOT,JAIL_LOT};
    static const int businesses[] = {CHUMINATOR_LOT,WORKSHOP_LOT,POLICE_LOT,KELPSHAKE_LOT};
    for (int i = 0; i < 4; ++i) {
        building_card(ui,venues[i],(Rectangle){139+254*i,188,240,140});
        building_card(ui,businesses[i],(Rectangle){139+254*i,434,240,208});
    }
    if (!ui->draw) return;

    const FirstDay *d = &ui->game->day;
    const char *hint = "School quest: serve Mrs. Puff her first meal and collect a driving lesson.";
    if (!day_placed(d,SCHOOL_LOT) && !day_unlocked(d,SCHOOL_LOT))
        hint = "Reach level 5 and open the Bakery to build the Boating School.";
    else if (day_puff_ready(d)) hint = "School quest complete! Open the Boating School to claim your reward.";
    else if (d->puff_reward)
        hint = day_built(d,MUSEUM_LOT) ? "Click the Boating School in town to plan the next class." :
                                        "Open the Fry Cook Museum to take the class on a field trip.";
    caption(ui,hint,640,345,995,23,UI_CREAM);

    inset(ui,(Rectangle){139,363,1002,62},UI_SEA,UI_INK);
    ui_text(ui,ui->art->title,"Workshop goals",(Vector2){640,377},24,UI_HONEY);
    workshop_step(ui,"Chum Bucket (Places)",160,day_built(d,CHUM_LOT));
    workshop_step(ui,"Open Chuminator",357,day_built(d,CHUMINATOR_LOT));
    workshop_step(ui,"Serve Chum Burger",554,d->chum_served);
    workshop_step(ui,"Claim experiment",751,d->lab_done);
    workshop_step(ui,"Claim Drum up business",948,d->work_done[PLANKTON]);
}

static void orchard_cards(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    int total = day_trees(d,-1), ripe_total = 0;
    bool market = day_built(d,MARKET_LOT);
    int capacity = city_orchard_capacity(g->city,d);
    for (int i = 0; i < TREE_TYPES; ++i) {
        int kind = APPLE_TREE+i;
        TreeDef def = tree_defs[i];
        int count = 0, ripe = 0;
        for (int j = 0; j < total; ++j) {
            if (d->trees[j].kind != kind) continue;
            ++count;
            if (!d->trees[j].ticks) ++ripe;
        }
        ripe_total += ripe;
        int limit = city_tree_limit(g->city,d,kind);
        bool full = total >= capacity || (limit && count >= limit);
        bool enabled = tree_available(g,kind,total);
        Action plant = {ACT_LOT,TREE_OFFER+i};
        float x = 259+254*i;
        Rectangle box = {x-120,231,240,403};
        bool hot = enabled && ui_hover(ui,box);
        if (hot) ui->act = plant;
        inset(ui,box,hot ? UI_CREAM : UI_PARCH,hot ? UI_AQUA : UI_TEAK);
        if (ui->draw) {
            const char *name = catalog[kind].name;
            Font title = ui->art->title;
            ui_text(ui,title,name,(Vector2){x,259},ui_fit(title,name,32,214),UI_CREAM);
            inset(ui,(Rectangle){x-104,282,208,122},(Color){184,231,236,255},UI_SEA);
            ui_image(ui,ui->art->objects[kind],(Rectangle){x-97,288,194,110},WHITE,true);
            ui_image(ui,ui->art->food[def.food],(Rectangle){x-96,358,42,42},WHITE,true);
            int speed = g->fast ? 20 : 1;
            caption(ui,TextFormat("2-6 in %s at %dx",ui_countdown(def.seconds*SIM_HZ/speed),speed),
                    x,425,216,25,UI_SEA);
            caption(ui,TextFormat("Level %d   /   %d coins",def.level,def.price),x,455,216,24,UI_BARK);
        }
        if (count) {
            caption(ui,TextFormat("%d/%d trees   %d ripe",count,limit,ripe),x,485,216,23,UI_TEAK);
            ui_bar_button(ui,UI_BLUE,(Rectangle){x-108,507,216,48},ripe ? "Find ripe tree" : "Find tree",
                          (Action){ACT_FIND,kind},true);
        } else caption(ui,limit ? TextFormat("0 / %d planted",limit) : "None planted",x,510,216,23,UI_TEAK);
        const char *label = "Unavailable";
        if (enabled) label = "Choose spot";
        else if (!market) label = "Market locked";
        else if (!limit) label = TextFormat("Level %d",def.level);
        else if (full) label = limit < STORY_TREES_PER_KIND ?
                               TextFormat("Next at level %d",def.level+2*limit) : "Limit reached";
        else if (d->kitchen.coins < def.price) label = TextFormat("Need %d more coins",def.price-d->kitchen.coins);
        ui_bar_button(ui,UI_GREEN,(Rectangle){x-108,565,216,55},label,plant,enabled);
    }
    if (!ui->draw) return;
    if (!market) {
        const char *hint = day_placed(d,MARKET_LOT) ? "Finish building Barg'N-Mart to start planting." :
                                                     "Open Barg'N-Mart in Places to start planting.";
        caption(ui,TextFormat("Orchard: %d / %d trees    -    %s",total,capacity,hint),640,205,990,25,UI_SEA);
        return;
    }
    caption(ui,TextFormat("Orchard: %d / %d trees    -    %d ripe    -    Harvest in town. Fruit regrows for free.",
                          total,capacity,ripe_total),640,192,990,23,UI_SEA);
    const char *step;
    if (capacity == TREE_LIMIT) {
        step = TextFormat("All orchard space unlocked! Up to %d trees of each kind.",capacity/TREE_TYPES);
    } else {
        // Every shared milestone adds one Story orchard, even without buying another market.
        CityProgress target = chain_goal(FRUIT,capacity/STORY_TREES+1);
        int next = STORY_TREES+city_tree_allowance(target);
        if (city_story(g->city) == d && day_housing_status(d) == HOUSING_READY) {
            CityProgress p = city_progress(g->city);
            step = TextFormat("For %d trees (%d per kind):   %" PRIu64 " / %d occupied homes    "
                              "%" PRIu64 " / %d civilian meals",
                              next,next/TREE_TYPES,p.homes,(int)target.homes,p.meals,(int)target.meals);
        } else {
            step = TextFormat("For %d trees: claim Full house, fill %d civilian homes and serve %d civilian meals.",
                              next,(int)target.homes,(int)target.meals);
        }
    }
    caption(ui,step,640,216,990,22,UI_BARK);
}

static const char *gift_shop_status(const Game *g, const CityBranch *b, bool short_label)
{
    if (!b->construction)
        return TextFormat(short_label ? "%d %s" : "Open   /   %d %s",b->slots,b->slots == 1 ? "slot" : "slots");
    if (city_work_queued(g->city,&g->day,&b->construction)) return short_label ? "Queued" : "Waiting for a worker";
    int left = site_eta(g,b->construction,branch_target(b->station,b->number));
    return TextFormat(short_label ? "%s left" : "Building   /   %s left",ui_countdown(left));
}

static void gift_branch_card(Ui *ui, Station s, int number, float x, GiftPage page)
{
    const Game *g = ui->game;
    const CityBranch *b = city_numbered(g->city,s,number);
    // On long lists reserve the fourth row for the City page controls.
    int rows = page.pages > 1 ? GIFT_ROWS+1 : page.last-1;
    bool compact = rows > 1;
    bool single_line = rows >= 4;
    float top = single_line ? 410 : rows == 3 ? 417 : 423, step = (609-top)/rows;
    Rectangle box = {x,top+(number-page.first)*step,491,step-(single_line ? 6 : 8)};
    float center = box.y+box.height/2;
    int index = b ? (int)(b-city_branch(g->city,0)) : -1;
    Action click = b ? (Action){ACT_GIFT_MOVE,index} : (Action){ACT_GIFT_EXPANSION,branch_offer_key(s,number)};
    bool hot = ui_hover(ui,box);
    if (hot) ui->act = click;
    if (ui->draw) {
        inset(ui,box,hot ? UI_CREAM : UI_PARCH,hot ? UI_AQUA : UI_TEAK);
        Font f = ui->art->title;
        const char *name = TextFormat("%s %d",chain_name(s),number);
        const char *status = b ? gift_shop_status(g,b,single_line) : single_line ? TextFormat("%d coins",branch_price(s)) :
            TextFormat("%d coins   /   %s",branch_price(s),ui_countdown(ui_job_eta(g,branch_duration(s))));
        if (single_line) {
            ui_text(ui,f,name,(Vector2){x+79,center},ui_fit(f,name,23,143),UI_CREAM);
            caption(ui,status,x+222,center,132,20,UI_SEA);
        } else {
            float margin = rows == 3 ? 6 : 10;
            Rectangle image = compact ? (Rectangle){x+10,box.y+margin,75,box.height-2*margin} :
                                        (Rectangle){x+13,436,134,94};
            inset(ui,image,(Color){184,231,236,255},UI_SEA);
            image.x += 5;
            image.y += 4;
            image.width -= 10;
            image.height -= 11;
            ui_facing_image(ui,chain_kind(s),b ? b->facing : 0,image,WHITE);
            float cx = x+(compact ? 189 : 319), width = compact ? 197 : 312;
            float cy = compact ? center : box.y+42, offset = rows == 3 ? 12 : 16;
            ui_text(ui,f,name,(Vector2){cx,cy-offset},ui_fit(f,name,compact ? 25 : 31,width),UI_CREAM);
            caption(ui,status,cx,cy+offset,width,compact ? 21 : 25,UI_SEA);
            if (!compact) {
                const char *hint = b ? TextFormat("Tile %d, %d",b->at.x+1,b->at.y+1) :
                                   chain_open(&g->day,s) ? "Original shop open" : "Open the original shop first";
                caption(ui,hint,cx,513,312,23,UI_BARK);
            }
        }
    }
    float left = x+(compact ? 293 : 12), width = compact ? 91 : 231;
    float height = single_line ? box.height : rows == 3 ? 46 : 52, y = compact ? center-height/2 : 540;
    if (b) {
        ui_bar_button(ui,UI_BLUE,(Rectangle){left,y,width,height},b->construction && !compact ? "Find site" : "Find",
                      (Action){ACT_BRANCH_FIND,index},true);
        ui_bar_button(ui,UI_BLUE,(Rectangle){left+width+5,y,width,height},"Move",click,true);
    } else ui_bar_button(ui,UI_BLUE,(Rectangle){left,y,2*width+5,height},"City > Expansion",click,true);
}

static void gift_progress(const Ui *ui, CityProgress p, int placed)
{
    const FirstDay *d = &ui->game->day;
    int paid = city_pot_allowance(p), limit = city_pot_limit(ui->game->city,d);
    const char *status = limit ?
        TextFormat("Shared pots: %d / %d placed    -    First %d free, then %d coins each.",
                   placed,limit,POT_COUNT,CITY_POT_PRICE) :
        TextFormat("%s the Flower Shop for up to %d pots. First %d free, then %d coins each.",
                   day_placed(d,FLOWER_LOT) ? "Finish" : "Open",POT_COUNT+paid,POT_COUNT,CITY_POT_PRICE);
    Font f = ui->art->title;
    inset(ui,(Rectangle){139,606,1002,49},UI_SEA,UI_TEAK);
    ui_text(ui,f,status,(Vector2){640,618},ui_fit(f,status,23,976),UI_CREAM);
    const char *hint = "All gift shops share the pots. Use Manage pots to plant or harvest.";
    if (paid < CITY_POTS) {
        int next = next_gift_tier(paid);
        CityProgress goal = chain_goal(FLORIST,next);
        hint = TextFormat("Next: %d pots and %d of each shop    -    %" PRIu64 "/%d occupied homes    "
                          "%" PRIu64 "/%d civilian meals",POT_COUNT+city_pot_allowance(goal),next,
                          p.homes,(int)goal.homes,p.meals,(int)goal.meals);
    } else if (!placed) hint = "Grow Flowers and Cup Coral in pots for both gift shops.";
    ui_text(ui,f,hint,(Vector2){640,641},ui_fit(f,hint,23,976),UI_HONEY);
}

static void move_list(Ui *ui)
{
    const Town *town = &ui->game->town;
    enum { PAGE_SIZE = 9 };
    int last = (town->count-1)/PAGE_SIZE, page = ui->game->move_page;
    if (page < 0 || page > last) page = 0;
    if (ui->game->city)
        caption(ui,"Click a picture to move it, or Find to visit.",827,148,617,26,UI_SEA);
    int plot = 0, start = PAGE_SIZE*page;
    for (int i = 0; i < town->count && i < start+PAGE_SIZE; i++) {
        Object o = town->objects[i];
        if (o.kind == GARDEN) ++plot;
        if (i < start) continue;
        float x = 299 + 341*(i%3), y = 252 + 119*((i-start)/3);
        Rectangle box = {x-160,y-52,320,104};
        bool hot = ui_hover(ui,box);
        if (hot) ui->act = (Action){ACT_MOVE,i};
        CityId address = city_at(ui->game->city,(Cell){o.x,o.y});
        Rectangle locate = {x-47,y+1,192,42};
        bool find = address && ui_hover(ui,locate);
        if (find) ui->act = (Action){ACT_FIND_ADDRESS,(int)address};
        if (!ui->draw) continue;
        inset(ui,box,hot ? UI_CREAM : UI_PARCH, hot ? UI_AQUA : UI_TEAK);
        ui_placed_image(ui,i,(Rectangle){x-146,y-43,90,84},WHITE);
        const char *title = o.kind == GARDEN ? TextFormat("Garden plot %d",plot) :
                            o.kind == FLOWER_POT ? TextFormat("Flower Pot %d",pot_number(ui->game,i)) :
                            o.kind == MOAI ? "Squidward's House" : original_name(ui->game,o.kind);
        caption(ui,title,x+49,y-17,194,29,UI_SEA);
        if (address) {
            inset(ui,locate,find ? UI_AQUA : UI_SEA,UI_BARK);
            caption(ui,TextFormat("Find   %d, %d",o.x+1,o.y+1),x+49,y+22,174,23,find ? UI_SEA : UI_CREAM);
        } else caption(ui,TextFormat("Tile %d, %d",o.x+1,o.y+1),x+49,y+19,190,23,UI_TEAK);
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){460,570,360,61},"Choose on map",(Action){ACT_MOVE,-1},true);
    if (last) {
        ui_bar_button(ui,UI_BLUE,(Rectangle){139,570,184,61},"Previous",(Action){ACT_MOVE_PAGE,page-1},page>0);
        ui_text(ui,ui->art->title,TextFormat("%d / %d",page+1,last+1),(Vector2){390,600},30,UI_CREAM);
        ui_bar_button(ui,UI_BLUE,(Rectangle){957,570,184,61},"Next",(Action){ACT_MOVE_PAGE,page+1},page<last);
    }
}

void neighborhood_panel(Ui *ui)
{
    planner(ui);
    if (ui->game->panel == LIST_PANEL) {
        move_list(ui);
        return;
    }
    if (ui->game->build_page == GIFT_PAGE) {
        const FirstDay *d = &ui->game->day;
        int n = day_slots(d,POTS);
        building_card(ui,FLOWER_LOT,(Rectangle){139,197,320,208});
        building_card(ui,n < POT_LIMIT ? pot_lot(n) : LAST_CITY_POT,(Rectangle){480,197,320,208});
        building_card(ui,PERFUME_LOT,(Rectangle){821,197,320,208});
        const City *city = ui->game->city;
        if (city_story(city) == d && day_housing_status(d) == HOUSING_READY) {
            CityProgress p = city_progress(city);
            for (int i = 0; i < 2; ++i) {
                Station s = i ? PERFUMERY : FLORIST;
                GiftPage page = gift_page(ui->game,s,p);
                float x = 139+511*i;
                for (int number = page.first; number <= page.last; ++number)
                    gift_branch_card(ui,s,number,x,page);
                if (page.pages > 1) {
                    ui_bar_button(ui,UI_BLUE,(Rectangle){x+61,559,85,44},"<",
                                  (Action){ACT_GIFT_PAGE,branch_offer_key(s,page.first-1)},page.index>0);
                    ui_text(ui,ui->art->title,TextFormat("%d / %d",page.index+1,page.pages),
                            (Vector2){x+245,580},26,UI_CREAM);
                    ui_bar_button(ui,UI_BLUE,(Rectangle){x+344,559,85,44},">",
                                  (Action){ACT_GIFT_PAGE,branch_offer_key(s,page.last+1)},page.index+1<page.pages);
                }
            }
            if (ui->draw) gift_progress(ui,p,n);
            return;
        }
        if (!ui->draw) return;
        inset(ui,(Rectangle){139,423,1002,200},UI_SEA,UI_BARK);
        ui_image(ui,ui->art->food[SEA_FLOWER],(Rectangle){170,438,74,74},WHITE,true);
        ui_image(ui,ui->art->food[BOUQUET],(Rectangle){163,508,94,93},WHITE,true);
        ui_image(ui,ui->art->food[CAPSIZE],(Rectangle){1010,460,90,120},WHITE,true);
        const char *title = flower_learned(d) ? "Level 13 Flower recipe earned!" : "Earn the Flower recipe at level 13";
        ui_text(ui,ui->art->title,title,(Vector2){640,451},30,UI_HONEY);
        caption(ui,TextFormat("Flower Shop: level 27     Free pots placed: %d / %d",n,POT_COUNT),640,487,707,26,UI_CREAM);
        caption(ui,"Perfume Shop: level 30, one pot and Judy or Mrs. Puff",640,520,710,25,UI_CREAM);
        caption(ui,"Collect a gift, then drag it to its neighbor from Gifts.",640,553,726,25,UI_AQUA);
        CityProgress goal = chain_goal(FLORIST,2);
        caption(ui,TextFormat("For %d pots: Full house, %d occupied homes and %d civilian meals.",
                              POT_COUNT+city_pot_allowance(goal),(int)goal.homes,(int)goal.meals),
                640,588,726,23,UI_HONEY);
        return;
    }
    if (ui->game->build_page == ORCHARD_PAGE) {
        orchard_cards(ui);
        return;
    }
    if (ui->game->build_page == 6) {
        services(ui);
        return;
    }
    if (places_page(ui->game->build_page)) {
        places_cards(ui,ui->game->build_page);
        return;
    }
    if (decor_page(ui->game->build_page)) {
        decor_cards(ui);
        return;
    }
    if (ui->game->build_page == 3) {
        for (int i = 0; i < LIGHT_COUNT; ++i) {
            Rectangle card = i < 3 ? (Rectangle){139+341*i,194,320,208} :
                                     (Rectangle){139+254*(i-3),418,240,208};
            building_card(ui,LIGHT_OFFER+i,card);
        }
        return;
    }
    static const int starter[] = {PINEAPPLE_LOT,DAVE_LOT,BAKERY_LOT,GYM_LOT};
    static const int expansion[] = {PATRICK_LOT,SQUIDWARD_LOT,NET_LOT,PLOT_OFFER};
    for (int i = 0; i < 4; ++i)
        building_card(ui,starter[i],(Rectangle){139+254*i,194,240,208});
    for (int i = 0; i < 4; ++i)
        building_card(ui,expansion[i],(Rectangle){139+254*i,418,240,208});
}

// Keep the same orientation as the playable town. Each diamond on this
// chart is one parcel, and building locations come from the live layout.
static Vector2 chart(float x, float y)
{
    const float s = 80.f / DAY_EDGE;
    return (Vector2){468 + (x-y)*s, 405 + (x+y-TOWN_SIZE+1)*s*.5f};
}

static void parcel_tile(Vector2 p, float w, Color fill, Color outline, float thickness)
{
    Vector2 q[] = {{p.x,p.y-w/2},{p.x-w,p.y},{p.x,p.y+w/2},{p.x+w,p.y}};
    if (fill.a) {
        DrawTriangle(q[0],q[1],q[2],fill);
        DrawTriangle(q[0],q[2],q[3],fill);
    }
    for (int i = 0; i < 4; ++i) DrawLineEx(q[i],q[(i+1)%4],thickness,outline);
}

static Vector2 parcel_center(int id)
{
    Cell p = parcel_origin(id);
    float half = (DAY_EDGE-1)*.5f;
    return chart(p.x+half,p.y+half);
}

static void land_chart(Ui *ui)
{
    const Game *g = ui->game;
    inset(ui,(Rectangle){130,198,676,430},UI_SEA,UI_INK);
    for (int id = 0; id < MAP_PARCELS; ++id) {
        Vector2 p = parcel_center(id);
        bool hot = ui->live && fabsf(p.x-g->pointer.x) + 2*fabsf(p.y-g->pointer.y) < 80;
        if (hot) ui->act = (Action){ACT_PARCEL,id};
        if (!ui->draw) continue;
        bool owned = day_owned(&g->day,parcel_origin(id)), available = day_adjacent(&g->day,id);
        Color color = owned ? UI_PARCH : available ? (Color){32,157,166,255} : (Color){49,88,117,255};
        if (hot) color = ColorBrightness(color,.25f);
        parcel_tile(p,80,color,UI_SEA,3);
        if (available) ui_glyph(ui,GLYPH_PLUS,p,36);
        if (!owned && !available)
            ui_image(ui,ui->art->objects[REEF],(Rectangle){p.x-30,p.y-23,60,44},(Color){175,208,230,200},false);
    }
    if (!ui->draw) return;
    for (int y = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x)
            if (g->town.paths[y][x]) DrawCircleV(chart(x,y),5, (Color){130,138,150,255});
    for (int i = 0; i < g->town.count; ++i) {
        Object o = g->town.objects[i];
        Footprint f = town_footprint(&g->town,footprints,i);
        Vector2 p = chart(o.x+(f.w-1)*.5f,o.y+(f.h-1)*.5f);
        float w = o.kind == GARDEN || orchard_kind(o.kind) ? 15 : o.kind == SEED_SHOP || o.kind == KRUSTY_KRAB ? 62 : 45;
        ui_placed_image(ui,i,(Rectangle){p.x-w/2,p.y-w*.72f,w,w},WHITE);
    }
    if (g->parcel >= 0)
        parcel_tile(parcel_center(g->parcel),80,ColorAlpha(UI_HONEY,.22f),UI_HONEY,5);
    caption(ui,"Sand: your land       +  Neighboring parcels",468,596,626,25,UI_CREAM);
}

static Vector2 plot_center(TownCamera camera, Cell plot)
{
    float half = (DAY_EDGE-1)*.5f;
    return cell_screen(camera,plot.x*DAY_EDGE+half,plot.y*DAY_EDGE+half);
}

static void owned_edges(const City *city, Cell origin, Vector2 p, float w)
{
    Vector2 corners[] = {{p.x,p.y-w/2},{p.x-w,p.y},{p.x,p.y+w/2},{p.x+w,p.y}};
    const Cell across[] = {{-1,0},{0,DAY_EDGE},{DAY_EDGE,0},{0,-1}};
    for (int i = 0; i < 4; ++i) {
        Vector2 a = corners[i], b = corners[(i+1)%4];
        Cell c = {origin.x+across[i].x,origin.y+across[i].y};
        if (city_owned(city,c)) {
            // Draw shared edges once, lightly enough to see the town through them.
            if (i == 0 || i == 3) DrawLineEx(a,b,2,ColorAlpha(UI_SEA,.45f));
        } else {
            DrawLineEx(a,b,6,UI_SEA);
            DrawLineEx(a,b,3,UI_AQUA);
        }
    }
}

// Keep a plus on the visible part of its own diamond, even when the center
// scrolls under a control. Leave tiny slivers unmarked until the player pans.
enum { LAND_CONTROLS = 5 };
static void plot_plus(const Ui *ui, Vector2 center, float w, bool hot,
                      const Rectangle controls[LAND_CONTROLS])
{
    Rectangle v = view_bounds();
    const float margin = 32;
    Vector2 p = {fminf(v.x+v.width-margin,fmaxf(v.x+margin,center.x)),
                 fminf(v.y+v.height-margin,fmaxf(v.y+margin,center.y))};
    for (int i = 0; i < LAND_CONTROLS; ++i) {
        Rectangle box = controls[i];
        if (!box.width) continue;
        if (!CheckCollisionCircleRec(p,margin,box)) continue;
        float side = p.x < box.x+box.width/2 ? box.x-margin : box.x+box.width+margin;
        float y = i == 3 ? box.y-margin : box.y+box.height+margin;
        if (side >= v.x+margin && side <= v.x+v.width-margin && fabsf(side-p.x) < 2*fabsf(y-p.y))
            p.x = side;
        else p.y = y;
    }
    // Perpendicular distance to the nearest side of the projected diamond.
    float room = (w-fabsf(p.x-center.x)-2*fabsf(p.y-center.y))/sqrtf(5);
    if (room < margin) return;
    float r = hot ? 28 : 24;
    DrawCircleV((Vector2){p.x,p.y+3},r+2,ColorAlpha(UI_INK,.36f));
    DrawCircleV(p,r+2,UI_SEA);
    DrawCircleV(p,r-1,hot ? UI_HONEY : UI_AQUA);
    DrawCircleV(p,r-4,hot ? (Color){231,131,22,255} : (Color){11,144,157,255});
    ui_glyph(ui,GLYPH_PLUS,p,r*1.14f);
}

static void land_overlay(const Ui *ui, const Rectangle controls[LAND_CONTROLS])
{
    const Game *g = ui->game;
    TownCamera camera = g->camera;
    Rectangle v = view_bounds();
    // In this projection x increases toward the lower right, y toward the
    // lower left. Use the same signed tile and parcel rounding as a click.
    float l = v.x-5, t = v.y-5, r = v.x+v.width+5, b = v.y+v.height+5;
    int x0 = city_parcel(screen_cell(camera,(Vector2){l,t})).x;
    int x1 = city_parcel(screen_cell(camera,(Vector2){r,b})).x;
    int y0 = city_parcel(screen_cell(camera,(Vector2){r,t})).y;
    int y1 = city_parcel(screen_cell(camera,(Vector2){l,b})).y;
    float w = project(DAY_EDGE*zoom_scale(camera.zoom),0).x;
    bool over = ui->live && ui->act.type == ACT_CITY_PICK && !g->panning && in_view(g->pointer);
    Cell hover = city_parcel(screen_cell(camera,g->pointer));
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
            Cell plot = {x,y}, origin = {x*DAY_EDGE,y*DAY_EDGE};
            Vector2 p = plot_center(camera,plot);
            if (p.x+w < l || p.x-w > r || p.y+w/2 < t || p.y-w/2 > b) continue;
            bool hot = over && hover.x == x && hover.y == y;
            bool selected = g->land_selected && g->land_plot.x == x && g->land_plot.y == y;
            CityQuote quote;
            if (city_owned(g->city,origin)) owned_edges(g->city,origin,p,w);
            else if (city_quote(g->city,plot,&quote)) plot_plus(ui,p,w,selected || hot,controls);
            else continue;
            if (hot && !g->land_selected)
                parcel_tile(p,w,ColorAlpha(UI_AQUA,.16f),UI_CREAM,3);
        }
    if (g->land_selected) {
        Vector2 p = plot_center(camera,g->land_plot);
        parcel_tile(p,w,ColorAlpha(UI_HONEY,.27f),UI_INK,9);
        parcel_tile(p,w,BLANK,UI_HONEY,5);
    }
}

static void land_details(Ui *ui, Rectangle box, bool owned, bool caution)
{
    const Game *g = ui->game;
    CityQuote q = g->land_quote;
    float x = box.x+box.width/2, y = box.y, bottom = y+box.height;
    if (ui->draw) {
        ui_panel(ui,(Rectangle){box.x,y+16,box.width,box.height-16});
        ui_plank(ui,(Rectangle){box.x+25,y,box.width-50,55});
        int section = boardwalk_section(g->city,g->land_plot);
        const char *name = section ? TextFormat("Boardwalk  %d of %d",section,BOARDWALK_SECTIONS) :
                                     TextFormat("Parcel  %d, %d",g->land_plot.x,g->land_plot.y);
        Font f = ui->art->title;
        ui_text(ui,f,name,(Vector2){x,y+26},ui_fit(f,name,32,box.width-78),UI_CREAM);
        inset(ui,(Rectangle){box.x+17,y+65,box.width-34,box.height-(owned || q.cost ? 146 : 85)},
              UI_SEA,UI_BARK);
        if (owned || !q.cost) {
            const char *state = "Choose a parcel that shares", *note = "an edge with your land.";
            switch (city_land_status(g->city,g->land_plot)) {
            case LAND_OWNED:
                state = "Your land   /   9 x 9 tiles";
                note = TextFormat("Next parcel: %d coins",city_price(city_purchases(g->city)));
                break;
            case LAND_EARLY:
                state = "Buy a parcel of sand first.";
                note = "The boardwalk comes after.";
                break;
            case LAND_WATER:
                state = "Water and its shore";
                note = "are never for sale.";
                break;
            default: break;
            }
            caption(ui,state,x,y+91,292,24,UI_CREAM);
            caption(ui,note,x,y+120,292,23,UI_AQUA);
        } else {
            const char *unit = q.balance == -1 || q.balance == 1 ? "coin" : "coins";
            const char *balance = q.balance < 0 ? TextFormat("Need %d more %s",-q.balance,unit) :
                                                 TextFormat("After purchase: %d %s",q.balance,unit);
            ui_text(ui,f,balance,(Vector2){x,y+91},ui_fit(f,balance,27,292),
                    q.balance < 0 ? UI_CORAL : UI_CREAM);
            caption(ui,TextFormat("Next parcel: %d coins",q.next_cost),x,y+121,292,23,UI_AQUA);
            if (q.first_bonus)
                caption(ui,"First parcel: +10 coins, +25 XP",x,y+151,292,22,UI_KELP);
            if (caution) {
                bool dave = day_placed(&g->day,DAVE_LOT);
                const char *note = dave || q.balance >= DAVE_PRICE ? "Buying may delay the Bakery." :
                                                                    "Buying may delay Dave's house.";
                if (q.first_bonus || q.balance < 0)
                    note = dave ? TextFormat("Save %d coins for the Bakery.",BAKERY_PRICE) :
                                  TextFormat("Save %d coins for Dave's house.",DAVE_PRICE);
                caption(ui,note,x,bottom-127,292,22,UI_HONEY);
                caption(ui,day_built(&g->day,PINEAPPLE_LOT) ? "Collect Pineapple rent for coins." :
                        "Open the Pineapple to earn rent.",x,bottom-101,292,21,UI_CREAM);
            }
        }
    }
    if (!owned && !q.cost) return;
    Rectangle button = {box.x+18,bottom-71,box.width-36,57};
    bool can_buy = q.balance >= 0 && g->day.kitchen.coins >= q.cost;
    ui_bar_button(ui,owned ? UI_BLUE : UI_GREEN,button,
                  owned ? "Visit" : TextFormat("Buy for %d coins",q.cost),
                  (Action){owned ? ACT_VISIT : ACT_EXPAND,0},owned || can_buy);
}

static void city_land_panel(Ui *ui)
{
    const Game *g = ui->game;
    Rectangle v = view_bounds();
    float right = v.x+v.width, bottom = v.y+v.height;
    Rectangle title = {v.x+20,v.y+28,246,64};
    Rectangle info = {396,bottom-72,488,50};
    bool owned = false, caution = false;
    if (g->land_selected) {
        Cell p = g->land_plot;
        owned = city_owned(g->city,(Cell){p.x*DAY_EDGE,p.y*DAY_EDGE});
        CityQuote q = g->land_quote;
        int reserve = BAKERY_PRICE + (day_placed(&g->day,DAVE_LOT) ? 0 : DAVE_PRICE);
        caution = q.cost && !day_placed(&g->day,BAKERY_LOT) && q.balance < reserve;
        float height = owned || q.cost ? 226 : 165;
        if (q.first_bonus) height += 30;
        if (caution) height += 58;
        // Put the confirmation in the corner opposite the selected parcel.
        float left = plot_center(g->camera,p).x > VIEW_W/2 ? v.x+18 : right-366;
        info = (Rectangle){left,bottom-height-16,348,height};
    }
    bool roads = day_built(&g->day,PINEAPPLE_LOT), clear = day_has_cleared(&g->day);
    Rectangle tools = {title.x+255,v.y+30,roads || clear ? 277 : 0,60};
    Rectangle controls[LAND_CONTROLS] = {title,{565,v.y+29,150,62},{right-184,v.y+20,170,80},info,tools};
    for (int i = 0; i < LAND_CONTROLS; ++i)
        if (controls[i].width) ui_block(ui,controls[i]);
    if (ui->draw) {
        land_overlay(ui,controls);
        ui_plank(ui,title);
        size_t count = city_purchases(g->city);
        ui_text(ui,ui->art->title,"Land",(Vector2){title.x+57,title.y+30},36,UI_CREAM);
        inset(ui,(Rectangle){title.x+108,title.y+11,125,40},UI_SEA,UI_BARK);
        caption(ui,TextFormat("%zu owned",count+4),title.x+170,title.y+31,112,23,UI_CREAM);
        if (!g->land_selected) {
            inset(ui,info,UI_SEA,UI_AQUA);
            caption(ui,"Drag to pan   /   Choose a +",info.x+147,info.y+25,265,24,UI_CREAM);
            ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){info.x+291,info.y+3,44,44},WHITE,true);
            caption(ui,TextFormat("%d coins",city_price(count)),info.x+405,info.y+25,136,25,UI_HONEY);
        }
    }
    ui_balance(ui,UI_COINS,g->day.kitchen.coins,568);
    if (roads || clear) {
        ui_bar_button(ui,UI_BLUE,(Rectangle){tools.x,tools.y,136,tools.height},
                      "Road (R)",(Action){ACT_ROADS,0},roads);
        ui_bar_button(ui,UI_BLUE,(Rectangle){tools.x+139,tools.y,138,tools.height},
                      "Clear (C)",(Action){ACT_BRUSH,0},clear);
    }
    ui_icon_button(ui,UI_HOME,GLYPH_NONE,(Vector2){right-142,v.y+60},70,NULL,(Action){ACT_HOME,0},true);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){right-55,v.y+60},76,NULL,(Action){ACT_CLOSE,0},true);
    if (g->land_selected) land_details(ui,info,owned,caution);
}

void land_panel(Ui *ui)
{
    const Game *g = ui->game;
    if (g->city) {
        city_land_panel(ui);
        return;
    }
    const FirstDay *d = &g->day;
    int id = g->parcel, price = day_price(d), count = day_expansions(d);
    bool owned = id >= 0 && day_owned(d,parcel_origin(id));
    bool available = day_adjacent(d,id);
    bool can_buy = available && d->kitchen.coins >= price;
    planner(ui);
    land_chart(ui);
    inset(ui,(Rectangle){826,198,323,430},UI_PARCH,UI_TEAK);
    if (ui->draw) {
        const char *title = id < 0 ? "Town map" : TextFormat("Parcel %c%d",'A'+id%MAP_SIDE,1+id/MAP_SIDE);
        ui_text(ui,ui->art->title,title,(Vector2){987,240},38,UI_CREAM);
        caption(ui,TextFormat("%u parcels owned",(unsigned)count+4),987,286,295,26,UI_SEA);
        DrawLineEx((Vector2){855,312},(Vector2){1119,312},2,UI_TEAK);
        const char *hint = owned ? "Already yours" :
            id < 0 ? "Choose a + on the map" : available ? "9 x 9 new tiles" : "Out of reach";
        caption(ui,hint,987,348,295,28,UI_SEA);
        if (owned) {
            ui_image(ui,ui->art->ui[UI_HOME],(Rectangle){940,370,94,94},WHITE,true);
            caption(ui,"Pick a parcel to visit.",987,504,286,24,UI_BARK);
        } else {
            ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){868,381,60,60},WHITE,true);
            caption(ui,TextFormat("%d coins",price),1017,410,178,31,UI_BARK);
            const char *note = id >= 0 && !available ? "Buy land next to it first." :
                price > d->kitchen.coins ? TextFormat("Need %d more coins",price-d->kitchen.coins) :
                !count ? "First purchase bonus" : "Adds 81 buildable tiles.";
            caption(ui,note,987,473,296,24,UI_BARK);
            if (!count && (available || id < 0) && price <= d->kitchen.coins)
                caption(ui,"+10 coins   +25 XP",987,505,280,25,UI_SEA);
        }
    }
    ui_bar_button(ui,owned ? UI_BLUE : UI_GREEN,(Rectangle){849,538,277,66},
                  owned ? "Visit" : "Buy parcel",
                  (Action){owned ? ACT_VISIT : ACT_EXPAND,id},owned || can_buy);
}
