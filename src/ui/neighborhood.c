#include "ui/widgets.h"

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
    return page == 2 || page == 4 || page == 5;
}

static void planner(Ui *ui)
{
    bool decor = ui->game->panel == BUILD_PANEL && decor_page(ui->game->build_page);
    ui_panel(ui, (Rectangle){90,66,1100,decor ? 628 : 602});
    ui_plank(ui, (Rectangle){433,30,414,76});
    ui_text(ui, ui->art->title, "Town planning", (Vector2){640,65}, 42, UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1175,85},82,NULL,(Action){ACT_CLOSE,0},true);
    static const struct { const char *label; Panel panel; int page; ActionType open; } tabs[] = {
        {"Build", BUILD_PANEL, 0, ACT_BUILD}, {"Move", LIST_PANEL, 0, ACT_LIST},
        {"Land", LAND_PANEL, 0, ACT_LAND}, {"Places", BUILD_PANEL, 1, ACT_BUILD_PAGE},
        {"Services", BUILD_PANEL, 6, ACT_BUILD_PAGE}, {"Orchard", BUILD_PANEL, 7, ACT_BUILD_PAGE},
        {"Decor", BUILD_PANEL, 2, ACT_BUILD_PAGE},
        {"Lights", BUILD_PANEL, 3, ACT_BUILD_PAGE}
    };
    bool build = ui->game->panel == BUILD_PANEL;
    int count = build ? (int)(sizeof tabs / sizeof tabs[0]) : 3;
    for (int i = 0; i < count; ++i) {
        int page = tabs[i].page;
        bool active = ui->game->panel == tabs[i].panel && (!build || ui->game->build_page == page);
        bool selected = active || (page == 2 && decor);
        ActionType open = build && i == 0 ? ACT_BUILD_PAGE : tabs[i].open;
        ui_bar_button(ui,selected ? UI_BLUE : UI_PLANK,(Rectangle){128+129*i,118,121,60},
                      tabs[i].label,(Action){active ? ACT_BLOCK : open,page},true);
    }
    if (build) {
        ui_bar_button(ui,UI_BLUE,(Rectangle){910,47,190,57},"Asphalt (R)",(Action){ACT_ROADS,0},
                      day_built(&ui->game->day,PINEAPPLE_LOT));
    }
    inset(ui,(Rectangle){153,55,198,52},UI_BARK,UI_HONEY);
    ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){141,47,64,64},WHITE,true);
    if (ui->draw) {
        const char *coins = TextFormat("%d", ui->game->day.kitchen.coins);
        ui_text(ui,ui->art->title,coins,(Vector2){268,80},ui_fit(ui->art->title,coins,33,134),UI_CREAM);
    }
}

static const char *card_hint(const FirstDay *d, int lot, bool unlocked)
{
    if (lot >= LIGHT_OFFER) {
        if (!day_built(d,PINEAPPLE_LOT)) return "Finish the Pineapple";
        return TextFormat("Lights up at night   %d/%d",day_lights(d),LIGHT_LIMIT);
    }
    if (lot == PLOT_OFFER) {
        int next = day_next_plot_wishes(d);
        if (unlocked) return TextFormat("Raises each crop limit to %d",
                                        stock_limit(TOMATO,day_slots(d,FARM)+1));
        if (next) return TextFormat("New wishes: %d / %d",d->growth_orders,next);
        if (day_plot_limit(d) == PLOT_COUNT) return "All garden plots placed";
        if (day_built(d,PATRICK_LOT)) return "Welcome Squidward";
        if (day_built(d,SQUIDWARD_LOT)) return "Welcome Patrick";
        return "Welcome Patrick or Squidward";
    }
    if (!unlocked) {
        if (lot == FIELDS_LOT) return "Collect a jellyfishing trip";
        if (lot == LAGOON_LOT) return "Open the Net Store";
        if (lot == TICKI_LOT) return "Place Jellyfish Fields sign";
        if (lot == GYM_LOT) return "Meet Larry at Goo Lagoon";
        if (lot == SANDY_LOT) return "Net Store + 2 expansions";
        if (lot == JUDY_LOT) return "Net Store, level 4, 5 residents";
        if (lot == HARRY_LOT) return "Net Store, level 5, 6 residents";
        if (lot == MARKET_LOT) return "Open the Net Store";
        if (lot == JUICE_LOT) return "Open Barg'N-Mart";
        if (lot == CINEMA_LOT || lot == SCHOOL_LOT) return "Level 5 + Bakery";
        if (lot == POLICE_LOT) return "Level 4 + Bakery";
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
        return "Expand and clear one piece";
    }
    if (lot == FIELDS_LOT) return "Jellyfish traps and trips";
    if (lot == LAGOON_LOT) return "Build your own beach";
    if (lot == TICKI_LOT) return "Meet the singing Tikis";
    if (lot == GYM_LOT) return "Larry's home and workout";
    if (lot == MARKET_LOT) return "Fruit orders and rotating specials";
    if (lot == JUICE_LOT) return "Press fruit into fresh juice";
    if (lot == CINEMA_LOT) return "Popcorn outing with Dave";
    if (lot == SCHOOL_LOT) return "Includes a driving course";
    if (lot == PUFF_LOT) return "Welcome Mrs. Puff";
    if (lot == MUSEUM_LOT) return "Class field trips";
    if (lot == CHUMINATOR_LOT) return "Make Chum Chunks";
    if (lot == KELPSHAKE_LOT) return "Blend kelp shakes   +10 XP";
    if (lot == WORKSHOP_LOT) return "Welcome three robots   +10 XP";
    if (lot == POLICE_LOT) return "Welcome two officers   +10 XP";
    if (lot == CHUM_LOT) return "Welcome Plankton";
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
    int index = plot || light ? -1 : day_lot_index(d,lot);
    bool placed = index >= 0;
    int left = placed ? d->construction[lot] : 0;
    int plots = day_slots(d,FARM);
    bool full = light ? day_lights(d) >= LIGHT_LIMIT : plot && plots == PLOT_COUNT;
    bool unlocked = light ? !full && day_built(d,PINEAPPLE_LOT) :
                    plot ? plots < day_plot_limit(d) : day_unlocked(d,lot);
    int price = light ? light_prices[lot-LIGHT_OFFER] : plot ? day_plot_price(d) : lot_prices[lot];
    bool can_place = placed || (unlocked && d->kitchen.coins >= price);
    Action click = placed ? (Action){ACT_MOVE,index} : (Action){ACT_LOT,lot};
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
        else ui_image(ui,ui->art->objects[kind],picture,WHITE,true);
        const char *name = plot ? (full ? "Garden plots" : TextFormat("Garden plot %d",plots+1)) :
                            lot == SQUIDWARD_LOT ? "Squidward's House" :
                            lot == NET_LOT ? "Net Store" : catalog[kind].name;
        Font f = ui->art->title;
        ui_text(ui,f,name,(Vector2){text_x,y+(compact ? 21 : 29)},ui_fit(f,name,30,width),UI_CREAM);
        int duration = plot || light ? 0 : build_ticks(lot);
        const char *cost = placed ? "In town" : plot && full ? "Complete" : price ? TextFormat("%d coins",price) : "Free";
        if (left) cost = TextFormat("Building   %s",ui_countdown(left));
        else if (!placed && duration) cost = TextFormat("%s   %s",cost,ui_countdown(duration));
        caption(ui,cost,text_x,y+(compact ? 49 : 62),width,26,UI_SEA);
        Footprint size = placed ? town_footprint(&ui->game->town,footprints,index) : footprints[kind];
        if (lot == SCHOOL_LOT && !placed) size = (Footprint){CAMPUS_SIZE,CAMPUS_SIZE};
        Vector2 chip = compact ? (Vector2){box.x+13+icon/2,y+116} : (Vector2){text_x,y+93};
        ui_key_chip(ui,TextFormat("%dx%d",size.w,size.h),chip,25);
        const char *hint = left ? "Click site to finish with jelly" : placed ? "Move for free" : card_hint(d,lot,unlocked);
        caption(ui,hint,compact ? text_x : x,
                y+(compact ? 76 : 128),compact ? width : box.width-22,23,UI_BARK);
    }
    const char *label = placed ? "Move" : full ? (light ? "Max lights" : "Max plots") : !unlocked ? "Locked" :
                        can_place ? "Choose spot" : TextFormat("Need %d more coins",price-d->kitchen.coins);
    Rectangle button = compact ? (Rectangle){box.x+icon+22,y+92,box.width-icon-32,42} :
                                 (Rectangle){box.x+12,y+146,box.width-24,52};
    if (left || (placed && (lot == KELPSHAKE_LOT || lot == TICKI_LOT))) {
        Rectangle find = button;
        find.width = button.width*.54f;
        ui_bar_button(ui,UI_BLUE,find,left ? "Find site" : "Find",(Action){ACT_FIND,kind},true);
        button.x += find.width+4;
        button.width -= find.width+4;
    }
    ui_bar_button(ui,placed ? UI_BLUE : UI_GREEN,button,label,click,can_place);
}

static void decor_cards(Ui *ui)
{
    static const struct { int page, tab, first, last; } groups[] = {
        {2,DECOR_TAB,POSTER_LOT,HAMMOCK_LOT},
        {4,LANDMARKS_TAB,WISHING_LOT,HIVE_LOT},
        {5,BEACH_TAB,TOWER_LOT,JUKEBOX_LOT}
    };
    for (int i = 0; i < 3; ++i) {
        bool active = ui->game->build_page == groups[i].page;
        ui_bar_button(ui,active ? UI_BLUE : UI_PLANK,(Rectangle){271+250*i,625,238,50},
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

static void workshop_step(Ui *ui, const char *label, float x, bool done)
{
    DrawCircleV((Vector2){x,402},10,UI_INK);
    if (done) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x-15,387,30,30},WHITE,true);
    caption(ui,label,x+97,402,161,21,done ? UI_KELP : UI_CREAM);
}

static void services(Ui *ui)
{
    static const int schools[] = {SCHOOL_LOT,PUFF_LOT,MUSEUM_LOT};
    static const int businesses[] = {CHUMINATOR_LOT,WORKSHOP_LOT,POLICE_LOT,KELPSHAKE_LOT};
    for (int i = 0; i < 3; ++i)
        building_card(ui,schools[i],(Rectangle){139+341*i,188,320,140});
    for (int i = 0; i < 4; ++i)
        building_card(ui,businesses[i],(Rectangle){139+254*i,434,240,208});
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
    const FirstDay *d = &ui->game->day;
    int total = day_trees(d,-1);
    bool market = day_built(d,MARKET_LOT);
    caption(ui,market ? TextFormat("Orchard: %d / %d trees    -    Pick ripe fruit in town. Trees grow another crop for free.",total,TREE_LIMIT)
                      : "Open Barg'N-Mart in Places to start your orchard.",
            640,205,990,25,UI_SEA);
    for (int i = 0; i < TREE_TYPES; ++i) {
        int kind = APPLE_TREE+i;
        TreeDef def = tree_defs[i];
        int count = day_trees(d,kind), limit = day_tree_limit(d,kind);
        bool full = total >= TREE_LIMIT || (limit && count >= limit);
        bool enabled = limit && !full && d->kitchen.coins >= def.price;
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
            inset(ui,(Rectangle){x-104,284,208,142},(Color){184,231,236,255},UI_SEA);
            ui_image(ui,ui->art->objects[kind],(Rectangle){x-97,290,194,130},WHITE,true);
            ui_image(ui,ui->art->food[def.food],(Rectangle){x-96,380,42,42},WHITE,true);
            int speed = ui->game->fast ? 20 : 1;
            caption(ui,TextFormat("2-6 in %s at %dx",ui_countdown(def.seconds*SIM_HZ/speed),speed),
                    x,450,216,25,UI_SEA);
            caption(ui,TextFormat("Level %d   /   %d coins",def.level,def.price),x,484,216,24,UI_BARK);
        }
        if (count)
            ui_bar_button(ui,UI_BLUE,(Rectangle){x-108,507,216,48},TextFormat("Find   %d / %d",count,limit),
                          (Action){ACT_FIND,kind},true);
        else
            caption(ui,limit ? TextFormat("0 / %d planted",limit) : "None planted",x,531,210,23,UI_TEAK);
        const char *label = !market ? "Market locked" : !limit ? TextFormat("Level %d",def.level) :
                            full ? "Limit reached" : enabled ? "Choose spot" :
                            TextFormat("Need %d more coins",def.price-d->kitchen.coins);
        ui_bar_button(ui,UI_GREEN,(Rectangle){x-108,565,216,55},label,plant,enabled);
    }
}

static void move_list(Ui *ui)
{
    const Town *town = &ui->game->town;
    enum { PAGE_SIZE = 9 };
    int last = (town->count-1)/PAGE_SIZE, page = ui->game->move_page;
    if (page < 0 || page > last) page = 0;
    int plot = 0, start = PAGE_SIZE*page;
    for (int i = 0; i < town->count && i < start+PAGE_SIZE; i++) {
        Object o = town->objects[i];
        if (o.kind == GARDEN) ++plot;
        if (i < start) continue;
        float x = 299 + 341*(i%3), y = 252 + 119*((i-start)/3);
        Rectangle box = {x-160,y-52,320,104};
        bool hot = ui_hover(ui,box);
        if (hot) ui->act = (Action){ACT_MOVE,i};
        if (!ui->draw) continue;
        inset(ui,box,hot ? UI_CREAM : UI_PARCH, hot ? UI_AQUA : UI_TEAK);
        ui_placed_image(ui,i,(Rectangle){x-146,y-43,90,84},WHITE);
        const char *title = o.kind == GARDEN ? TextFormat("Garden plot %d",plot) :
                            o.kind == MOAI ? "Squidward's House" : catalog[o.kind].name;
        caption(ui,title,x+49,y-17,194,29,UI_SEA);
        caption(ui,TextFormat("Tile %d, %d",o.x+1,o.y+1),x+49,y+19,190,23,UI_TEAK);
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
    if (ui->game->build_page == 7) {
        orchard_cards(ui);
        return;
    }
    if (ui->game->build_page == 6) {
        services(ui);
        return;
    }
    if (ui->game->build_page == 1) {
        static const int homes[] = {SANDY_LOT,JUDY_LOT,HARRY_LOT};
        static const int places[] = {FIELDS_LOT,LAGOON_LOT,TICKI_LOT,CINEMA_LOT};
        static const int shops[] = {MARKET_LOT,JUICE_LOT,CHUM_LOT};
        for (int i = 0; i < 3; ++i) {
            building_card(ui,homes[i],(Rectangle){139+341*i,188,320,140});
            building_card(ui,shops[i],(Rectangle){139+341*i,490,320,140});
        }
        for (int i = 0; i < 4; ++i)
            building_card(ui,places[i],(Rectangle){139+254*i,339,240,140});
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

static void parcel_tile(Vector2 p, Color fill, Color outline, float thickness)
{
    Vector2 q[] = {{p.x,p.y-40},{p.x-80,p.y},{p.x,p.y+40},{p.x+80,p.y}};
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
        parcel_tile(p,color,UI_SEA,3);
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
        parcel_tile(parcel_center(g->parcel),ColorAlpha(UI_HONEY,.22f),UI_HONEY,5);
    caption(ui,"Sand: your land       +  Neighboring parcels",468,596,626,25,UI_CREAM);
}

void land_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    int id = g->parcel, price = day_price(d), count = day_expansions(d);
    bool owned = id >= 0 && day_owned(d,parcel_origin(id));
    bool available = day_adjacent(d,id), open = day_built(d,BAKERY_LOT);
    bool can_buy = open && available && d->kitchen.coins >= price;
    planner(ui);
    land_chart(ui);
    inset(ui,(Rectangle){826,198,323,430},UI_PARCH,UI_TEAK);
    if (ui->draw) {
        const char *title = id < 0 ? "Town map" : TextFormat("Parcel %c%d",'A'+id%MAP_SIDE,1+id/MAP_SIDE);
        ui_text(ui,ui->art->title,title,(Vector2){987,240},38,UI_CREAM);
        caption(ui,TextFormat("%d of 16 parcels owned",count+4),987,286,295,26,UI_SEA);
        DrawLineEx((Vector2){855,312},(Vector2){1119,312},2,UI_TEAK);
        const char *hint = owned ? "Already yours" : !price ? "All land is yours!" :
            id < 0 ? "Choose a + on the map" : available ? "9 x 9 new tiles" : "Out of reach";
        caption(ui,hint,987,348,295,28,UI_SEA);
        if (owned || !price) {
            ui_image(ui,ui->art->ui[UI_HOME],(Rectangle){940,370,94,94},WHITE,true);
            caption(ui,"Pick a parcel to visit.",987,504,286,24,UI_BARK);
        } else {
            ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){868,381,60,60},WHITE,true);
            caption(ui,TextFormat("%d coins",price),1017,410,178,31,UI_BARK);
            const char *note = !open ? "Open the bakery to expand." :
                id >= 0 && !available ? "Buy land next to it first." :
                price > d->kitchen.coins ? TextFormat("Need %d more coins",price-d->kitchen.coins) :
                !count ? "First purchase bonus" : "Adds 81 buildable tiles.";
            caption(ui,note,987,473,296,24,UI_BARK);
            if (!count && open && (available || id < 0) && price <= d->kitchen.coins)
                caption(ui,"+10 coins   +25 XP",987,505,280,25,UI_SEA);
        }
    }
    ui_bar_button(ui,owned ? UI_BLUE : UI_GREEN,(Rectangle){849,538,277,66},
                  owned ? "Visit" : !price ? "Fully expanded" : "Buy parcel",
                  (Action){owned ? ACT_VISIT : ACT_EXPAND,id},owned || can_buy);
}
