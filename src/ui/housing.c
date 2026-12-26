#include "ui/widgets.h"
#include "core/counter.h"
#include "core/level.h"
#include "render/civilian.h"

static void label(const Ui *ui, const char *text, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    ui_text(ui,f,text,(Vector2){x,y},ui_fit(f,text,size,width),ink);
}

static void plate(Rectangle box, Color color, Color edge)
{
    DrawRectangleRounded(box,.19f,12,color);
    DrawRectangleRoundedLinesEx(box,.19f,12,3,edge);
}

static void portrait(const Ui *ui, const CityHome *home, float x, float y, float radius)
{
    DrawCircleV((Vector2){x,y},radius+3,UI_INK);
    DrawCircleV((Vector2){x,y},radius,UI_AQUA);
    DrawCircleV((Vector2){x,y},radius-5,(Color){57,168,204,255});
    DrawCircleV((Vector2){x-radius*.61f,y-radius*.5f},radius*.1f,ColorAlpha(WHITE,.52f));
    DrawCircleV((Vector2){x-radius*.45f,y-radius*.68f},radius*.06f,ColorAlpha(WHITE,.45f));
    if (home && !home->construction) {
        draw_civilian_portrait(ui->art,home,ui->game->clock,(Vector2){x,y},radius*1.8f,radius*1.76f);
    } else {
        ui_facing_image(ui,home ? city_house_kind(home->id) : city_next_house_kind(ui->game->city),
                        home ? home->facing : 0,
                        (Rectangle){x-radius*.7f,y-radius*.88f,radius*1.4f,radius*1.76f},WHITE);
    }
}

static const char *time_left(const Game *g, const CityHome *h)
{
    int left = h->construction ? h->construction : h->rent;
    if (!left) return TextFormat("Collect %d coins",HOUSE_COINS);
    if (city_work_queued(g->city,&g->day,&h->construction)) return "Waiting for a worker";
    return TextFormat("%s   %s",h->construction ? "Building" : "Rent in",ui_countdown(ui_job_eta(g,left)));
}

static const char *appetite(const Game *g, const CityHome *h)
{
    const CivilianWish *wish = &h->wish;
    if (wish->eating) return recipe_drink(wish->previous) ? "Enjoying a drink" : "Enjoying a meal";
    if (wish->wait) return TextFormat("Full for %s",ui_countdown(ui_job_eta(g,wish->wait)));
    if (!civilian_hungry(h)) return h->phase == HOUSE_INSIDE ? "Visiting home" : "At the door";
    return TextFormat("%s   /   %s",recipes[wish->food].name,ui_countdown(WISH_TICKS-wish->age));
}

static void address_card(Ui *ui, const CityHome *h, int column, int columns, size_t number)
{
    float x = 640+244*(column-(columns-1)*.5f);
    Rectangle box = {x-114,194,228,267};
    bool hot = ui_hover(ui,box);
    if (hot) ui->act = (Action){ACT_HOUSE_SELECT,column};
    if (!ui->draw) return;
    bool due = !h->construction && !h->rent;
    plate(box,hot ? (Color){17,90,122,255} : UI_SEA,hot ? UI_AQUA : due ? UI_HONEY : UI_BARK);
    int counter = counter_assigned(ui->game->city,h->fish);
    label(ui,TextFormat("House %zu",number),x,counter ? 211 : 221,198,25,UI_AQUA);
    if (counter)
        label(ui,TextFormat("%s   /   %s",counter_title(ui->game->city,counter),ui_countdown(WISH_TICKS-h->wish.age)),
              x,235,202,20,UI_HONEY);
    portrait(ui,h,x,309,57);
    if (civilian_hungry(h)) {
        DrawCircleV((Vector2){x+55,345},27,UI_BARK);
        DrawCircleV((Vector2){x+55,345},24,UI_CREAM);
        ui_image(ui,ui->art->food[h->wish.food],(Rectangle){x+36,326,38,38},WHITE,false);
    }
    label(ui,h->construction ? "Moving in" : city_first_name(h->name),x,394,201,30,UI_CREAM);
    label(ui,time_left(ui->game,h),x,431,198,23,due ? UI_HONEY : UI_KELP);
}

static void directory(Ui *ui)
{
    const Game *g = ui->game;
    size_t n = city_home_count(g->city), occupied = city_occupied_homes(g->city);
    size_t pages = n ? 1+(n-1)/HOUSE_PAGE_SIZE : 1;
    size_t page = g->house_page < pages ? g->house_page : pages-1;
    bool afford = g->day.kitchen.coins >= HOUSE_PRICE;
    bool busy = !city_work_slots(g->city,&g->day);
    if (ui->draw) {
        ui_panel(ui,(Rectangle){100,73,1080,585});
        ui_plank(ui,(Rectangle){387,38,506,86});
        label(ui,"Civilian homes",640,79,438,45,UI_CREAM);
        label(ui,TextFormat("%zu moved in   /   %zu building",occupied,n-occupied),333,153,360,26,UI_CREAM);
        unsigned long long served = (unsigned long long)city_served(g->city);
        label(ui,TextFormat("%llu %s served",served,served == 1 ? "meal" : "meals"),659,153,268,26,UI_CREAM);
        label(ui,TextFormat("%d / %d stamps",passport_count(&g->day,STAMP_TAKEN),STAMP_COUNT),
              976,153,264,29,UI_CREAM);
        if (!n) {
            plate((Rectangle){174,194,932,267},UI_SEA,UI_BARK);
            portrait(ui,NULL,329,328,108);
            label(ui,"A new neighbor for every home",742,248,575,35,UI_HONEY);
            label(ui,"Choose a 2x2 lot with room at the door.",742,307,565,27,UI_CREAM);
            label(ui,"When the house opens, one fish moves in.",742,351,565,27,UI_CREAM);
            label(ui,"Move the house for free any time.",742,401,560,26,UI_AQUA);
        }
        plate((Rectangle){226,478,828,59},UI_SEA,UI_BARK);
        ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){248,483,49,49},WHITE,true);
        label(ui,TextFormat("%d coins",g->day.kitchen.coins),394,506,186,25,UI_HONEY);
        label(ui,TextFormat("Build: %d coins   /   %s",HOUSE_PRICE,ui_countdown(ui_job_eta(g,HOUSE_BUILD))),
              654,506,298,25,UI_CREAM);
        label(ui,TextFormat("Rent: %d / %s",HOUSE_COINS,ui_countdown(ui_job_eta(g,HOUSE_RENT))),
              927,506,205,25,UI_KELP);
    }
    size_t left = n-page*HOUSE_PAGE_SIZE;
    int columns = left > HOUSE_PAGE_SIZE ? HOUSE_PAGE_SIZE : (int)left;
    for (int i = 0; i < columns; ++i) {
        size_t index = page*HOUSE_PAGE_SIZE+i;
        address_card(ui,city_home(g->city,index),i,columns,index+1);
    }
    if (pages > 1) {
        ui_bar_button(ui,UI_BLUE,(Rectangle){144,560,85,62},"<",(Action){ACT_HOUSE_PAGE,-1},page>0);
        label(ui,TextFormat("%zu / %zu",page+1,pages),304,590,134,25,UI_CREAM);
        ui_bar_button(ui,UI_BLUE,(Rectangle){378,560,85,62},">",(Action){ACT_HOUSE_PAGE,1},page+1<pages);
    }
    ui_bar_button(ui,UI_PLANK,(Rectangle){pages > 1 ? 479 : 288,557,218,69},n ? "Back" : "Later",
                  (Action){ACT_CLOSE,0},true);
    ui_bar_button(ui,UI_GREEN,(Rectangle){pages > 1 ? 713 : 524,557,423,69},
                  busy ? "Build & clear: 2 / 2 busy" :
                  afford ? n ? TextFormat("Build: %s",catalog[city_next_house_kind(g->city)].name) :
                               "Build a civilian house" : TextFormat("Need %d more coins",HOUSE_PRICE-g->day.kitchen.coins),
                  (Action){ACT_HOUSE_BUILD,0},afford && !busy);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1160,87},82,NULL,(Action){ACT_CLOSE,0},true);
}

static void details(Ui *ui, const CityHome *h)
{
    const Game *g = ui->game;
    bool site = h->construction > 0;
    size_t number = (size_t)(h-city_home(g->city,0))+1;
    const char *name = city_first_name(h->name);
    if (ui->draw) {
        ui_panel(ui,(Rectangle){155,104,970,505});
        ui_plank(ui,(Rectangle){381,63,518,86});
        label(ui,TextFormat("House %zu",number),640,104,446,44,UI_CREAM);
        plate((Rectangle){209,166,862,260},UI_SEA,UI_BARK);
        ui_facing_image(ui,city_house_kind(h->id),h->facing,(Rectangle){238,185,160,209},WHITE);
        label(ui,site ? "Under construction" : name,640,207,388,37,UI_HONEY);
        label(ui,TextFormat("Tile %d, %d",h->at.x+1,h->at.y+1),640,247,390,25,UI_AQUA);
        label(ui,time_left(g,h),640,288,394,28,UI_CREAM);
        if (site) {
            float built = 1-h->construction/(float)HOUSE_BUILD;
            DrawRectangleRounded((Rectangle){508,355,264,16},1,12,UI_INK);
            if (built > 0) DrawRectangleRounded((Rectangle){508,355,264*built,16},1,12,UI_KELP);
            label(ui,"Moving in soon",940,298,201,25,UI_AQUA);
        } else {
            portrait(ui,h,940,293,89);
            bool furry = h->wish.fur_ticks > 0;
            int ticks = furry ? h->wish.fur_ticks : h->wish.shake_window;
            label(ui,TextFormat("Favorite: %s",recipes[h->favorite].name),640,ticks ? 323 : 334,390,23,UI_AQUA);
            label(ui,appetite(g,h),640,ticks ? 358 : 382,404,29,UI_KELP);
            if (ticks > 0)
                label(ui,TextFormat("%s   %s active time left",furry ? "Green fur" : "1/2 Kelp Shakes",
                                    ui_countdown(ticks)),640,395,390,23,UI_HONEY);
        }
        int counter = counter_assigned(g->city,h->fish);
        label(ui,site ? "Moving keeps the time left on the build." :
              counter ? TextFormat("%s is heading to %s for %s.",name,counter_title(g->city,counter),recipes[h->wish.food].name) :
              civilian_hungry(h) ? TextFormat("Follow %s and drag %s onto the wish.",name,recipes[h->wish.food].name) :
              TextFormat("Meals served: %d. Moving the house keeps this neighbor.",h->wish.served),
              640,463,823,25,UI_CREAM);
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){211,500,186,67},"Find home",(Action){ACT_HOUSE_VIEW,0},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){405,500,155,67},"Move",(Action){ACT_HOUSE_MOVE,0},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){568,500,206,67},"Follow",(Action){ACT_HOUSE_FOLLOW,0},!site);
    ui_bar_button(ui,UI_GREEN,(Rectangle){782,500,284,67},"Collect rent",(Action){ACT_HOUSE_RENT,0},!site && !h->rent);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1103,116},84,NULL,(Action){ACT_CLOSE,0},true);
}

void housing_panel(Ui *ui)
{
    const Game *g = ui->game;
    const CityHome *h = g->panel == HOUSE_PANEL ? city_address(g->city,g->house_selected) : NULL;
    if (h) details(ui,h);
    else directory(ui);
}
