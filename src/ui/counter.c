#include "ui/widgets.h"

static void label(const Ui *ui, const char *text, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui_font(&ui->art->title);
    ui_text(ui,f,text,(Vector2){x,y},ui_fit(f,text,size,width),ink);
}

static void strip(Rectangle box)
{
    DrawRectangleRounded(box,.24f,10,UI_SEA);
    DrawRectangleRoundedLinesEx(box,.24f,10,3,UI_BARK);
}

static void counter_header(const Ui *ui, int index, int total, const int *foods, int count)
{
    const City *city = ui->game->city;
    int customers = counter_claimed(city,index,-1);
    label(ui,TextFormat("%s counter",counter_title(city,index)),329,106,407,42,UI_CREAM);
    strip((Rectangle){552,76,566,63});
    label(ui,TextFormat("%d / %d stocked",total,COUNTER_SIZE),632,107,143,26,UI_HONEY);
    int space = 0;
    for (int i = 0; i < COUNTER_SIZE; ++i)
        DrawCircle(732+46*i,107,20,ColorAlpha(WHITE,.16f));
    for (int i = 0; i < count; ++i) {
        int food = foods[i], portions = counter_count(city,index,food);
        for (int j = 0; j < portions; ++j) {
            int x = 732+46*space++;
            DrawCircle(x,107,20,UI_PARCH);
            ui_image(ui,ui->art->food[food],(Rectangle){x-18,89,36,36},WHITE,false);
        }
    }
    label(ui,TextFormat("%d %s en route",customers,customers == 1 ? "customer" : "customers"),
          1003,107,204,24,customers ? UI_AQUA : UI_CREAM);
    label(ui,"Civilian customers walk here to collect orders. All items share four spaces.",
          640,158,1010,26,UI_CREAM);
    label(ui,"Item",266,199,254,26,UI_HONEY);
    label(ui,"Free after",489,188,172,22,UI_HONEY);
    label(ui,"Story wishes",489,210,172,22,UI_HONEY);
    label(ui,"Stocked",644,199,128,26,UI_HONEY);
    label(ui,"En route",780,199,125,26,UI_HONEY);
}

static void counter_row(Ui *ui, int index, int total, int food, float y, float height)
{
    const Game *g = ui->game;
    int stocked = counter_count(g->city,index,food);
    int available = counter_available(g->city,food);
    bool full = total >= COUNTER_SIZE, over = counter_over_limit(g,food);
    float radius = height/2-5;
    if (ui->draw) {
        int claimed = counter_claimed(g->city,index,food);
        strip((Rectangle){118,y-height/2,1044,height});
        DrawCircleV((Vector2){164,y},radius,UI_PARCH);
        float icon = radius-2;
        ui_image(ui,ui->art->food[food],(Rectangle){164-icon,y-icon,2*icon,2*icon},WHITE,true);
        label(ui,recipes[food].name,297,y,191,28,UI_CREAM);
        label(ui,TextFormat("%d",available),489,y,170,31,available ? UI_KELP : UI_CREAM);
        label(ui,TextFormat("%d",stocked),644,y,115,31,stocked ? UI_HONEY : UI_CREAM);
        label(ui,TextFormat("%d",claimed),780,y,115,31,claimed ? UI_AQUA : UI_CREAM);
    }
    ui_bar_button(ui,UI_GREEN,(Rectangle){852,y-radius,126,2*radius},over ? "Over limit" : full ? "Full" : "Stock",
                  (Action){ACT_COUNTER_STOCK,food},available > 0 && !full && !over);
    ui_bar_button(ui,UI_BLUE,(Rectangle){980,y-radius,174,2*radius},"Withdraw",
                  (Action){ACT_COUNTER_WITHDRAW,food},stocked > 0 && !over);
}

static void edit_counter(Ui *ui)
{
    const Game *g = ui->game;
    const CounterReview *q = &g->counter;
    bool current = counter_review_current(g);
    const char *verb = q->withdraw ? "Withdraw" : "Stock";
    ui_panel(ui,(Rectangle){220,108,840,504});
    if (ui->draw) {
        label(ui,TextFormat("%s at %s",verb,counter_title(g->city,q->index)),640,157,746,42,UI_CREAM);
        strip((Rectangle){259,194,762,141});
        DrawCircle(354,264,58,UI_PARCH);
        ui_image(ui,ui->art->food[q->food],(Rectangle){300,210,108,108},WHITE,true);
        label(ui,recipes[q->food].name,699,231,520,36,UI_HONEY);
        label(ui,TextFormat("%d of %d",q->count,q->maximum),699,290,102,36,UI_CREAM);
        strip((Rectangle){259,351,762,138});
        if (current) {
            int delta = q->withdraw ? -q->count : q->count;
            label(ui,TextFormat("%s %d %s %s pantry   /   0 coins, 0 jelly",
                  q->withdraw ? "Return" : "Move",q->count,q->count == 1 ? "serving" : "servings",
                  q->withdraw ? "to the" : "from the"),640,379,728,27,UI_HONEY);
            label(ui,TextFormat("Left in pantry: %d      On counter: %d      Total stocked: %d / %d",
                  q->pantry-delta,q->stocked+delta,q->total+delta,COUNTER_SIZE),640,420,728,28,UI_CREAM);
            int canceled = q->withdraw ? q->count-(q->stocked-q->claimed) : 0;
            const char *note = canceled > 0 ? TextFormat("Cancels %d %s. Customers keep their wishes.",
                canceled,canceled == 1 ? "pickup" : "pickups") :
                q->withdraw ? "No pickups will be canceled." :
                TextFormat("Free after Story wishes: %d",q->available-delta);
            label(ui,note,640,461,728,25,canceled > 0 ? UI_CORAL : UI_AQUA);
        } else {
            label(ui,"Stock or orders changed.",640,398,715,33,UI_HONEY);
            label(ui,"Cancel and choose again. No meals moved.",640,446,715,27,UI_CREAM);
        }
    }
    // Keep every edit control clear of the list's Stock and Withdraw targets.
    ui_bar_button(ui,UI_BLUE,(Rectangle){557,259,86,62},"-",(Action){ACT_COUNTER_DELTA,-1},
                  current && q->count > 1);
    ui_bar_button(ui,UI_BLUE,(Rectangle){755,259,86,62},"+",(Action){ACT_COUNTER_DELTA,1},
                  current && q->count < q->maximum);
    ui_bar_button(ui,UI_BLUE,(Rectangle){438,509,176,68},"Cancel",(Action){ACT_CLOSE,0},true);
    ui_bar_button(ui,UI_GREEN,(Rectangle){622,509,220,68},TextFormat("%s %d",verb,q->count),
                  (Action){ACT_COUNTER_CONFIRM,q->serial},current);
}

void counter_panel(Ui *ui)
{
    const Game *g = ui->game;
    int index = selected_counter(g);
    if (!index || (g->panel == COUNTER_EDIT_PANEL && !counter_accepts(&g->day,index,g->counter.food))) {
        ui_panel(ui,(Rectangle){315,237,650,246});
        label(ui,"This kitchen changed. Open it again.",640,310,573,33,UI_CREAM);
        ui_bar_button(ui,UI_BLUE,(Rectangle){524,362,232,66},"Close",(Action){ACT_CLOSE,0},true);
        return;
    }
    if (g->panel == COUNTER_EDIT_PANEL) {
        edit_counter(ui);
        return;
    }
    int foods[FOOD_COUNT], count = counter_dishes(&g->day,index,foods);
    DishPage page = dish_page(count,COUNTER_ROWS,g->counter_page);
    int total = counter_count(g->city,index,-1);
    // Fit six dishes without moving the first row or shrinking the text.
    float step = page.rows > 5 ? 64 : 72;
    float footer = 261+step*page.rows;
    ui_panel(ui,(Rectangle){80,58,1120,footer-4});
    if (ui->draw) counter_header(ui,index,total,foods,count);
    for (int i = page.first; i < page.end; ++i)
        counter_row(ui,index,total,foods[i],257+step*(i-page.first),step-8);
    ui_bar_button(ui,UI_BLUE,(Rectangle){118,footer-30,254,60},"Back to kitchen",(Action){ACT_CLOSE,0},true);
    bool paged = page.pages > 1;
    if (paged) ui_pages(ui,ACT_DISH_PAGE,page.index,page.pages,(Rectangle){832,footer-24,330,50});
    label(ui,paged ? "Counter stock counts toward pantry limits." :
                     "Food and drinks here still count toward pantry limits.",
          paged ? 602 : 770,footer,paged ? 436 : 754,25,UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1170,106},74,NULL,(Action){ACT_CLOSE,0},true);
}
