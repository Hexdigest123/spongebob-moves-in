#include "city_menu.h"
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
    label(ui,TextFormat("%s   %" PRIu64 " / %" PRIu64,name,have,want),x,203,296,26,ink);
    Rectangle bar = {x-139,226,278,13};
    DrawRectangleRounded(bar,1,12,ColorAlpha(WHITE,.23f));
    if (have < want) bar.width *= (float)have/want;
    if (bar.width > 0) DrawRectangleRounded(bar,1,12,ink);
}

static const char *goal_name(CityMilestone m)
{
    if (m.station == STATION_COUNT) return TextFormat("%" PRIu64 " of each shop",m.locations);
    return TextFormat("%s %" PRIu64,chain_name(m.station),m.locations);
}

static void milestones(const Ui *ui, CityProgress p)
{
    if (!ui->draw) return;
    CityMilestone next = city_milestone(p,0), later = city_milestone(p,1);
    strip(ui,166,96,false);
    label(ui,"Next expansion",311,192,336,23,UI_AQUA);
    label(ui,goal_name(next),311,229,345,33,UI_CREAM);
    meter(ui,661,p.homes,next.goal.homes,"Homes");
    meter(ui,990,p.meals,next.goal.meals,"Meals");
    label(ui,TextFormat("Then: %s   /   %" PRIu64 " occupied homes and %" PRIu64 " civilian meals",
          goal_name(later),later.goal.homes,later.goal.meals),640,284,1010,25,UI_CREAM);
}

static int shop_index(const Game *g, int kind)
{
    for (int i = 0; i < g->town.count; ++i)
        if (g->town.objects[i].kind == kind) return i;
    return -1;
}

static void growth_row(Ui *ui, Station s, CityProgress p, float y)
{
    const Game *g = ui->game;
    int kind = chain_kind(s);
    bool open = chain_open(&g->day,s), built = shop_index(g,kind) >= 0;
    uint64_t allowed = city_allowance(p,s);
    CityProgress target = chain_goal(s,allowed+1);
    strip(ui,y-32,64,false);
    if (ui->draw) {
        ui_image(ui,ui->art->objects[kind],(Rectangle){134,y-27,69,54},WHITE,true);
        label(ui,chain_name(s),314,y,211,27,UI_CREAM);
        label(ui,open ? "1 open" : built ? "1 building" : "Original needed",505,y,158,23,
              open ? UI_KELP : UI_HONEY);
        label(ui,TextFormat("%" PRIu64 " allowed",allowed),662,y,142,24,allowed > 1 ? UI_HONEY : UI_CREAM);
        label(ui,TextFormat("Next: %" PRIu64 " homes",target.homes),858,y-13,222,21,UI_AQUA);
        label(ui,TextFormat("%" PRIu64 " meals",target.meals),858,y+12,222,21,UI_CREAM);
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){981,y-27,165,54},built ? "Locate" : "See Build",
                  (Action){ACT_CITY_SHOP,s},true);
}

static void shop_row(Ui *ui, Station s, float y)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    int kind = chain_kind(s), index = shop_index(g,kind);
    bool open = chain_open(d,s);
    strip(ui,y-43,86,false);
    if (ui->draw) {
        ui_image(ui,ui->art->objects[kind],(Rectangle){132,y-36,92,72},WHITE,true);
        label(ui,TextFormat("%s 1",chain_name(s)),351,y-15,243,27,UI_HONEY);
        if (index >= 0) {
            Object o = g->town.objects[index];
            label(ui,TextFormat("Tile %d, %d",o.x+1,o.y+1),351,y+16,237,22,UI_AQUA);
        } else label(ui,"Original needed",351,y+16,220,23,UI_AQUA);
        if (open) {
            int slots = day_slots(d,s);
            for (int i = 0; i < slots; ++i) {
                Job j = d->kitchen.jobs[job_slot(s,i)];
                float x = 660+(i-(slots-1)*.5f)*51;
                DrawCircleV((Vector2){x,y-9},21,ColorAlpha(WHITE,.17f));
                if (j.food < 0) continue;
                ui_image(ui,ui->art->food[j.food],(Rectangle){x-19,y-28,38,38},WHITE,false);
                bool full = !j.ticks && !day_batch_fits(d,j.food);
                int eta = day_production_eta(d,j.food,j.ticks,g->fast);
                label(ui,j.ticks ? ui_countdown(ui_job_eta(g,eta)) : full ? "Full" : "Ready",
                      x,y+24,50,19,j.ticks ? UI_CREAM : full ? UI_CORAL : UI_KELP);
            }
            label(ui,TextFormat("%d %s",slots,slots == 1 ? "slot" : "slots"),906,y-15,128,24,UI_CREAM);
            label(ui,d->boost[s] ? TextFormat("2x  %s",ui_countdown(d->boost[s])) : "No boost",
                  906,y+15,133,22,d->boost[s] ? UI_KELP : UI_AQUA);
        } else label(ui,index >= 0 ? "Under construction" : "Open the first shop to use this allowance.",
                     721,y,461,24,UI_CREAM);
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){981,y-28,165,56},index >= 0 ? "Locate" : "See Build",
                  (Action){ACT_CITY_SHOP,s},true);
}

static void demand_row(Ui *ui, int food, const DishDemand *d, float y)
{
    Rectangle box = {118,y-34,1044,68};
    bool hot = ui_hover(ui,box);
    if (hot) ui->act = (Action){ACT_CITY_DISH,food};
    strip(ui,box.y,box.height,hot);
    if (!ui->draw) return;
    ui_image(ui,ui->art->food[food],(Rectangle){136,y-27,60,54},WHITE,true);
    label(ui,recipes[food].name,312,y-12,225,26,UI_CREAM);
    label(ui,catalog[recipe_source(food)].name,312,y+15,224,20,UI_AQUA);
    label(ui,TextFormat("%zu",d->wanted),496,y,103,30,UI_CREAM);
    label(ui,TextFormat("%d",d->stock),621,y,108,30,UI_KELP);
    label(ui,TextFormat("%d",d->ready),745,y,103,30,UI_HONEY);
    label(ui,TextFormat("%d",d->cooking),868,y,103,30,UI_AQUA);
    label(ui,TextFormat("%zu",d->make),1011,y,112,30,d->make ? UI_CORAL : UI_CREAM);
    label(ui,">",1115,y,32,31,UI_HONEY);
}

static void diner_row(Ui *ui, const Diner *d, float y)
{
    const Game *g = ui->game;
    const CityHome *h = d->fish ? city_address(g->city,d->fish) : NULL;
    int key = h ? (int)d->address : -1-d->resident;
    strip(ui,y-29,58,false);
    if (ui->draw) {
        if (h) {
            float w = civilian_width(h->look)*53/78;
            float phase = ((g->clock.ticks+h->appearance)%(3*SIM_HZ))/(float)(3*SIM_HZ);
            draw_civilian(ui->art,(Rectangle){171-w/2,y-27,w,53},h->look,false,FISH_WAIT,phase,WHITE);
        } else ui_image(ui,ui->art->people[d->resident],(Rectangle){145,y-25,52,50},WHITE,true);
        label(ui,h ? city_first_name(h->name) : resident_names[d->resident],326,y,239,28,UI_CREAM);
        label(ui,h ? TextFormat("House %zu",d->address) : "Story",535,y,159,24,UI_AQUA);
        label(ui,d->ticks < 0 ? "No timer" : ui_countdown(d->ticks),702,y,141,25,UI_HONEY);
    }
    if (h) ui_bar_button(ui,UI_BLUE,(Rectangle){789,y-25,168,50},"Find home",(Action){ACT_CITY_HOME,key},true);
    ui_bar_button(ui,UI_GREEN,(Rectangle){965,y-25,178,50},"Follow",(Action){ACT_CITY_DINER,key},true);
}

static void dish_header(Ui *ui, int food, const DishDemand *d)
{
    strip(ui,226,88,false);
    if (ui->draw) {
        ui_image(ui,ui->art->food[food],(Rectangle){133,238,75,64},WHITE,true);
        label(ui,recipes[food].name,349,252,268,28,UI_HONEY);
        label(ui,TextFormat("%zu wanted   /   %zu short",d->wanted,d->missing),349,287,267,22,UI_CREAM);
        label(ui,TextFormat("%zu to make    /    %d of %d slots busy",d->make,d->active,d->slots),
              697,252,404,24,UI_CREAM);
        const char *hint = d->shortage && (unsigned)d->ingredient < FOOD_COUNT ?
            TextFormat("Need %zu more: %s",d->shortage,recipes[d->ingredient].name) :
            d->ready ? TextFormat("%d ready for collection",d->ready) :
            d->make ? "Ingredients in stock" : d->missing ? "Already cooking" : "In the pantry";
        label(ui,hint,697,286,404,23,d->shortage ? UI_CORAL : UI_KELP);
    }
    int source = recipe_source(food);
    int supplier = d->shortage && (unsigned)d->ingredient < FOOD_COUNT ? (int)recipe_source(d->ingredient) : source;
    Rectangle locate = supplier == source ? (Rectangle){923,242,224,56} : (Rectangle){923,232,224,38};
    ui_bar_button(ui,UI_BLUE,locate,TextFormat("Find %s",catalog[source].name),(Action){ACT_FIND,source},true);
    if (supplier != source)
        ui_bar_button(ui,UI_BLUE,(Rectangle){923,271,224,38},TextFormat("Find %s",catalog[supplier].name),
                      (Action){ACT_FIND,supplier},true);
}

static void demand(Ui *ui, const CityPage *v)
{
    const Game *g = ui->game;
    int dish = g->overview.dish;
    static const char *const filters[] = {"All","Story","Civilians","Ready to serve"};
    for (int i = 0; i < DEMAND_ASSIGNED; ++i)
        ui_bar_button(ui,i == g->overview.filter ? UI_GREEN : UI_PLANK,
                      (Rectangle){142+250*i,162,244,53},filters[i],(Action){ACT_CITY_FILTER,i},true);
    if (dish < 0) {
        label(ui,"Choose a dish",271,248,260,26,UI_CREAM);
        label(ui,"Wanted",496,248,115,24,UI_CREAM);
        label(ui,"Pantry",621,248,115,24,UI_CREAM);
        label(ui,"Ready",745,248,115,24,UI_CREAM);
        label(ui,"Cooking",868,248,116,24,UI_CREAM);
        label(ui,"To make",1011,248,132,24,UI_CREAM);
        for (int i = 0; i < v->count; ++i)
            demand_row(ui,v->items[i],&v->demand.dish[v->items[i]],305+i*79);
    } else {
        dish_header(ui,dish,&v->demand.dish[dish]);
        for (int i = 0; i < v->count; ++i) diner_row(ui,v->diners+i,356+66*i);
    }
    if (!v->count)
        label(ui,g->overview.filter == DEMAND_READY ? "No current wishes match your available food." :
              "No current wishes here.",640,430,955,33,UI_CREAM);
}

void city_panel(Ui *ui)
{
    const Game *g = ui->game;
    CityPage v;
    city_menu_page(g,&v);
    int tab = g->overview.tab;
    ui_panel(ui,(Rectangle){77,51,1126,630});
    ui_plank(ui,(Rectangle){438,17,404,82});
    label(ui,"City",640,56,340,46,UI_CREAM);
    label(ui,TextFormat("%d Story residents",day_population(&g->day)),261,83,292,26,UI_CREAM);
    label(ui,TextFormat("%d coins",g->day.kitchen.coins),995,83,261,27,UI_HONEY);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1182,67},82,NULL,(Action){ACT_CLOSE,0},true);
    static const char *const tabs[] = {"Expansion","Live wishes","Locations"};
    for (int i = 0; i < CITY_TABS; ++i)
        ui_bar_button(ui,i == tab ? UI_GREEN : UI_BLUE,(Rectangle){231+275*i,104,266,54},tabs[i],
                      (Action){ACT_CITY_TAB,i},true);
    if (tab == CITY_GROWTH) {
        CityProgress p = city_progress(g->city);
        milestones(ui,p);
        for (int i = 0; i < v.count; ++i) growth_row(ui,v.items[i],p,340+72*i);
    } else if (tab == CITY_SHOPS) {
        label(ui,"Locate a shop, then click it on the map to manage its orders.",640,193,1018,26,UI_CREAM);
        for (int i = 0; i < v.count; ++i) shop_row(ui,v.items[i],258+94*i);
    } else demand(ui,&v);
    ui_bar_button(ui,UI_PLANK,(Rectangle){130,598,235,58},g->overview.dish >= 0 ? "All dishes" : "Back",
                  (Action){ACT_CLOSE,0},true);
    if (v.pages > 1) {
        ui_bar_button(ui,UI_BLUE,(Rectangle){456,598,85,58},"<",(Action){ACT_CITY_PAGE,-1},v.page>0);
        label(ui,TextFormat("%zu / %zu",v.page+1,v.pages),640,626,188,26,UI_CREAM);
        ui_bar_button(ui,UI_BLUE,(Rectangle){739,598,85,58},">",(Action){ACT_CITY_PAGE,1},v.page+1<v.pages);
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){910,598,240,58},"Civilian homes",(Action){ACT_HOUSES,0},true);
}
