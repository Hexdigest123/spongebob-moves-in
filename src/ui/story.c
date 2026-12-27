#include "ui/widgets.h"
#include "core/level.h"
#include "core/daily.h"
#include "core/selling.h"
#include "core/counter.h"

#include <stdio.h>

static void text(Ui *ui, const char *s, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->body;
    size = ui_fit(f, s, size, width);
    Vector2 m = ui_measure(f, s, size);
    DrawTextEx(f, s, (Vector2){x-m.x/2, y-m.y/2}, size, size*.02f, ink);
}

static bool status_pill(Ui *ui, UiImage icon, float x, float y)
{
    Rectangle box = {x,y-28,144,56};
    bool hot = ui_hover(ui,(Rectangle){x+28,y-31,88,62}) ||
               ui_hover_circle(ui,(Vector2){x+28,y},31) ||
               ui_hover_circle(ui,(Vector2){x+116,y},31);
    if (!ui->draw) return hot;
    bool level = icon == UI_XP && ui->game->panel != DESTINATION_PANEL;
    DrawRectangleRounded(box,1,16,level ? UI_SEA : UI_BARK);
    DrawRectangleRoundedLinesEx(box,1,16,3,level ? (hot ? WHITE : UI_AQUA) : UI_HONEY);
    // The jar has one transparent column and row on the right and bottom.
    float size = icon == UI_JELLY ? 62.53f : 62;
    ui_image(ui,ui->art->ui[icon],(Rectangle){x-3,y-31,size,size},WHITE,true);
    return hot;
}

void ui_balance(Ui *ui, UiImage icon, int value, float x)
{
    float y = view_bounds().y+60;
    if (status_pill(ui,icon,x,y)) ui->act = (Action){ACT_BLOCK,0};
    if (!ui->draw) return;
    char n[32];
    snprintf(n, sizeof n, "%d", value);
    Font f = ui->art->title;
    ui_text(ui, f, n, (Vector2){x+101,y}, ui_fit(f,n,34,72), UI_CREAM);
}

static void level_badge(Ui *ui)
{
    bool daily = daily_available(&ui->game->day,ui->game->local_date);
    bool stamps = passport_state(&ui->game->day,passport_next(&ui->game->day)) == STAMP_READY;
    float y = view_bounds().y+60;
    Vector2 dot = {716,y-32};
    bool hover = status_pill(ui,UI_XP,576,y) || ((daily || stamps) && ui_hover_circle(ui,dot,15));
    if (hover) ui->act = (Action){ACT_LEVEL,0};
    if (!ui->draw) return;

    int xp = ui->game->day.kitchen.xp;
    TownLevel level = town_level(xp);
    Font f = ui->art->title;
    ui_text(ui,f,TextFormat("Lv %d",level.number),(Vector2){604,y+16},23,UI_HONEY);
    const char *total = TextFormat("%d",xp);
    ui_text(ui,f,total,(Vector2){677,y-8},ui_fit(f,total,32,72),UI_CREAM);
    Rectangle bar = {642,y+11,70,7};
    DrawRectangleRounded(bar,1,8,ColorAlpha(WHITE,.28f));
    bar.width *= level.progress;
    if (bar.width > 0) DrawRectangleRounded(bar,1,8,UI_AQUA);
    if (daily || stamps) {
        DrawCircleV(dot,15,UI_INK);
        DrawCircleV(dot,13,UI_HONEY);
        DrawCircleV(dot,10,RED);
        ui_text(ui,f,"!",dot,20,UI_CREAM);
    }
    if (hover) ui_text(ui,f,stamps ? "Town progress  /  Stamp ready!" : daily ? "Town progress  /  Daily bonus!" : "Town progress",
                       (Vector2){648,y+50},24,UI_CREAM);
}

static void locator(Ui *ui)
{
    const Game *g = ui->game;
    if (!ui->draw || g->find_left <= 0 || g->find_index < 0 || g->find_index >= g->town.count) return;
    Object o = g->town.objects[g->find_index];
    Footprint f = town_footprint(&g->town,footprints,g->find_index);
    Vector2 p = cell_screen(g->camera,o.x+(f.w-1)*.5f,o.y+(f.h-1)*.5f);
    float r = zoom_scale(g->camera.zoom)*(o.kind == BOATING_SCHOOL ? 30*f.w : catalog[o.kind].width*.5f);
    DrawEllipseLinesV(p,r,r*.44f,UI_HONEY);
    const char *name = catalog[o.kind].name;
    for (size_t i = 0; i < city_branch_count(g->city); ++i) {
        if (chain_kind(city_branch(g->city,i)->station) == o.kind) {
            name = TextFormat("%s 1",name);
            break;
        }
    }
    ui_text(ui,ui->art->title,TextFormat("Click the %s",name),
            (Vector2){p.x,p.y+r*.44f+25},31,UI_CREAM);
}

PickupHud story_hud(Ui *ui)
{
    const Game *g = ui->game;
    Rectangle view = view_bounds();
    locator(ui);
    wish_markers(ui);
    const CityHome *home = g->house_follow ? city_address(g->city,g->house_follow) : NULL;
    if ((g->following || home) && !g->level_ticks && g->message_time <= 0 && g->panel == NO_PANEL) {
        const char *name = home ? city_first_name(home->name) : resident_mention(g->following-1);
        ui_bar_button(ui,UI_BLUE,(Rectangle){465,view.y+105,350,48},
                      TextFormat("Following %s   /   Stop",name),
                      (Action){ACT_CLOSE,0},true);
    }
    Rectangle pickups[PICKUP_CAPACITY];
    PickupHud hud = {.toast_text=TOAST_TEXT};
    int count = g->drag_food < 0 ? pickup_layout(ui,pickups,&hud) : 0;
    ui_balance(ui,UI_COINS,g->day.kitchen.coins,404);
    level_badge(ui);
    ui_balance(ui,UI_JELLY,g->day.jelly,748);
    task_tracker(ui);
    ui_bar_button(ui,UI_PLANK,(Rectangle){view.x+408,617-view.y,104,64},g->fast ? "20x" : "1x",
                  (Action){ACT_SPEED,0},true);
    meal_tray(ui);
    ui_icon_button(ui,UI_MOVE,GLYPH_NONE,(Vector2){925-view.x,635-view.y},96,"Move",(Action){ACT_MOVE,-1},true);
    ui_icon_button(ui,UI_INVENTORY,GLYPH_NONE,(Vector2){1044-view.x,635-view.y},102,"Pantry",(Action){ACT_PANTRY,0},true);
    ui_icon_button(ui,UI_BUILD,GLYPH_NONE,(Vector2){1180-view.x,624-view.y},126,"Build",(Action){ACT_BUILD,0},true);
    activity_hud_avoiding(ui,pickups,count);
    return hud;
}

static void board(Ui *ui, const char *name, bool wide)
{
    float inset = wide ? 26 : 102;
    ui_panel(ui,(Rectangle){inset,106,VIEW_W-2*inset,525});
    ui_plank(ui,(Rectangle){423,76,434,78});
    ui_text(ui,ui->art->title,name,(Vector2){640,113},44,UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){VIEW_W-inset-15,122},82,NULL,(Action){ACT_CLOSE,0},true);
}

static void card(Ui *ui, Rectangle box, bool selected)
{
    if (!ui->draw) return;
    DrawRectangleRounded(box,.14f,10,UI_PARCH);
    DrawRectangleRoundedLinesEx(box,.14f,10,selected ? 5 : 3, selected ? UI_AQUA : UI_BARK);
}

void ui_pages(Ui *ui, ActionType type, int page, int pages, Rectangle box)
{
    float width = (box.width-96)/2;
    ui_bar_button(ui,UI_BLUE,(Rectangle){box.x,box.y,width,box.height},"Prev",(Action){type,page-1},page > 0);
    if (ui->draw) DrawRectangleRounded((Rectangle){box.x+width+2,box.y+5,92,box.height-10},.5f,8,UI_SEA);
    text(ui,TextFormat("%d / %d",page+1,pages),box.x+box.width/2,box.y+box.height/2,90,25,UI_CREAM);
    ui_bar_button(ui,UI_BLUE,(Rectangle){box.x+box.width-width,box.y,width,box.height},
                  "Next",(Action){type,page+1},page < pages-1);
}

void product_pages(Ui *ui, ActionType type, int page, int count, float x, float y)
{
    ui_pages(ui,type,page,1+(count-1)/PRODUCTS_PER_PAGE,(Rectangle){x,y,328,46});
}

void pantry_panel(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    bool unlocked = d->wishes[DAVE].served > 0;
    bool selling = unlocked && ui->game->selling;
    bool any = false;
    bool parts_hover = false;
    int items[PANTRY_ITEMS], count = pantry_items(d,items);
    bool paged = count > PANTRY_CAPACITY;
    int page = paged ? ui->game->pantry_page : 0;
    if (paged && page > (count-1)/PRODUCTS_PER_PAGE) page = (count-1)/PRODUCTS_PER_PAGE;
    int first = page*PRODUCTS_PER_PAGE;
    bool wide = count > 20;
    board(ui,selling ? "Sell from Pantry" : "Pantry",wide);
    // Keep every stack above the sale confirmation target, even with both extras.
    if (paged) product_pages(ui,ACT_PANTRY_PAGE,page,count,72,116);
    bool compact = !paged && count > 24;
    int columns = compact ? 7 : wide ? 6 : count > 16 ? 5 : 4;
    int rows = paged ? 4 : (count+columns-1)/columns;
    int step = rows >= 4 ? 98 : rows == 3 ? 130 : 191;
    float pitch = (wide ? 1144.f : 992.f)/columns;
    int capacity = paged ? PRODUCTS_PER_PAGE : count;
    for (int index = 0; index < capacity && first+index < count; ++index) {
        int i = items[first+index];
        bool jar = i == PANTRY_JAR, parts = i == PANTRY_PARTS, wood = i == PANTRY_WOOD;
        Rectangle box = {(wide ? 75 : 151) + pitch*(index%columns), 172+step*(index/columns), pitch-16,step-16};
        float cx = box.x+box.width/2;
        bool eligible = selling && i < FOOD_COUNT && sale_quote(d,i,1) > 0;
        any |= eligible;
        bool over = ui_hover(ui,box);
        if (parts) parts_hover = over;
        bool hover = over && (!selling || eligible);
        int kind = wood ? -1 : jar ? NET_STORE : parts ? CHUM_BUCKET : (int)recipe_source(i);
        if (hover) ui->act = selling ? (Action){ACT_SALE_OPEN,i} :
                             wood ? (Action){ACT_FINDS,0} : kind == FLOWER_POT ? (Action){ACT_FIND_POT,i} :
                             i < FOOD_COUNT ? ui_kitchen_link(ui->game,i) : (Action){ACT_FIND,kind};
        card(ui,box,hover);
        float coin = compact ? 23 : 30;
        if (eligible)
            ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){box.x+4,box.y+27-coin/2,coin,coin},WHITE,true);
        Texture2D icon = wood ? ui->art->ui[UI_DRIFTWOOD] : jar ? ui->art->ui[UI_JELLY] :
                         parts ? ui->art->ui[UI_OPTIONS] : ui->art->food[i];
        float height = rows >= 4 ? 44 : rows == 3 ? 72 : 112;
        float left = eligible ? coin+6 : 10, badge_width = compact ? 70 : 88;
        ui_image(ui,icon,(Rectangle){box.x+left,box.y+5,box.width-left-badge_width-6,height},WHITE,true);
        int have = wood ? d->finds.driftwood : jar ? d->jelly : parts ? d->robot_parts : d->kitchen.stock[i];
        int held = i < FOOD_COUNT ? counter_held(ui->game->city,i) : 0;
        int limit = jar || wood ? 0 : parts ? PARTS_LIMIT : city_stock_limit(ui->game->city,d,i);
        bool full = parts ? have >= limit : i < FOOD_COUNT && !story_product_fits(ui->game,i);
        const char *amount = !limit ? TextFormat("%d",have) : TextFormat("%d/%d",have+held,limit);
        float x = box.x+box.width-5-badge_width/2, y = box.y+5+height/2;
        Rectangle badge = {x-badge_width/2,y-(full || held ? 22 : 16),badge_width,full || held ? 44 : 32};
        if (ui->draw) DrawRectangleRounded(badge,.5f,8,full ? (Color){161,52,33,255} : UI_SEA);
        text(ui,amount,x,y-(full || held ? 9 : 0),badge_width-8,full || held ? 21 : 24,UI_CREAM);
        if (held) text(ui,TextFormat("%d held",held),x,y+11,badge_width-8,19,UI_HONEY);
        else if (full) {
            int space = limit-have;
            text(ui,space > 0 ? TextFormat("%d free",space) : "Full",x,y+11,badge_width-8,19,UI_CREAM);
        }
        const char *label = wood ? "Driftwood" : jar ? "Jelly" : parts ? "Robot parts" : recipes[i].name;
        if (hover) {
            if (wood) label = "Town finds";
            else if (selling) label = TextFormat("Sell %s",label);
            else if (i < FOOD_COUNT && !orchard_only(i) && city_second(ui->game->city,recipes[i].station)) {
                Action target = ui_producer_target(ui->game,i,NULL);
                const CityBranch *b = target.type == ACT_BRANCH_FIND ? city_branch(ui->game->city,target.value) : NULL;
                label = TextFormat("Find %s %d",catalog[kind].name,b ? b->number : 1);
            } else label = TextFormat("Find %s",catalog[kind].name);
        }
        text(ui,label,cx,box.y+(rows >= 4 ? 63 : rows == 3 ? 94 : 140),box.width-18,
             rows >= 4 ? 23 : rows == 3 ? 26 : 30,UI_BARK);
        if (ui->draw && selling && !eligible)
            DrawRectangleRounded(box,.14f,10,ColorAlpha(UI_PARCH,.58f));
    }
    const char *hint = counter_held(ui->game->city,-1) ?
                       "Held servings are on restaurant counters." :
                       "More plots and production slots raise storage limits.";
    if (!unlocked) hint = "Serve Dave his first meal to unlock selling.";
    else if (selling) hint = any ? "Pick an item marked with a coin." :
                             paged ? "No items to sell on this page." : "No items to sell right now.";
    if (parts_hover) hint = "Trade robot parts at Karen's lab in the Chum Bucket.";
    ui_bar_button(ui,UI_BLUE,(Rectangle){151,554,218,54},"Recipe book",(Action){ACT_RECIPES,0},true);
    text(ui,hint,659,579,544,25,UI_BARK);
    ui_bar_button(ui,selling ? UI_BLUE : UI_GREEN,(Rectangle){949,554,178,54},selling ? "Done" : "Sell",
                  (Action){ACT_SELL_MODE,0},unlocked);
}

void sale_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    int food = g->sale_food, quantity = g->sale_quantity;
    bool item = food >= 0 && food < FOOD_COUNT;
    int stock = item ? d->kitchen.stock[food] : 0;
    int price = item ? sale_price(d,food) : 0;
    int total = item ? sale_quote(d,food,quantity) : 0;
    bool valid = total > 0 && stock == g->sale_stock;

    board(ui,"Sell from Pantry",false);
    card(ui,(Rectangle){161,183,337,323},false);
    card(ui,(Rectangle){521,183,598,323},false);
    Font title = ui->art->title;
    if (item) {
        ui_image(ui,ui->art->food[food],(Rectangle){222,205,216,157},WHITE,true);
        ui_text(ui,title,recipes[food].name,(Vector2){330,401},
                ui_fit(title,recipes[food].name,38,305),UI_CREAM);
    }
    text(ui,price ? TextFormat("%d coin%s each",price,price == 1 ? "" : "s") : "Unavailable",
         330,457,303,29,UI_BARK);

    text(ui,"Quantity to sell",820,221,500,29,UI_BARK);
    ui_icon_button(ui,UI_ROUND,GLYPH_MINUS,(Vector2){627,293},74,NULL,
                   (Action){ACT_SALE_DELTA,-1},quantity > 1);
    const char *amount = TextFormat("%d",quantity);
    ui_text(ui,title,amount,(Vector2){751,292},ui_fit(title,amount,52,148),UI_CREAM);
    ui_icon_button(ui,UI_ROUND,GLYPH_PLUS,(Vector2){875,293},74,NULL,
                   (Action){ACT_SALE_DELTA,1},quantity < stock && price > 0);
    ui_bar_button(ui,UI_BLUE,(Rectangle){939,260,122,66},"Max",(Action){ACT_SALE_ALL,0},
                  stock > 0 && quantity != stock && price > 0);
    int limit = item ? city_stock_limit(ui->game->city,d,food) : 0;
    int held = item ? counter_held(g->city,food) : 0;
    text(ui,held ? TextFormat("%d available, %d held",stock,held) : TextFormat("In stock: %d/%d",stock,limit),
         683,365,254,26,UI_BARK);
    text(ui,TextFormat("After sale: %d/%d",stock+held-(valid ? quantity : 0),limit),957,365,254,26,UI_BARK);

    if (ui->draw) DrawRectangleRounded((Rectangle){559,405,522,78},1,16,UI_SEA);
    ui_image(ui,ui->art->ui[UI_COINS],(Rectangle){581,413,62,62},WHITE,true);
    const char *result = valid ? TextFormat("You get %d coin%s",total,total == 1 ? "" : "s") : "Sale unavailable";
    ui_text(ui,title,result,(Vector2){850,443},ui_fit(title,result,38,405),UI_HONEY);
    // Keep the entire confirm target below the final row of inventory cards.
    // A second click at the selected stack must never authorize a sale.
    ui_bar_button(ui,UI_RED,(Rectangle){383,554,213,55},"Cancel",(Action){ACT_CLOSE,0},true);
    ui_bar_button(ui,UI_GREEN,(Rectangle){620,554,278,55},"Confirm sale",(Action){ACT_SALE_CONFIRM,0},valid);
}
