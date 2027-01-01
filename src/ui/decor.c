#include "ui/widgets.h"
#include "core/prizes.h"
#include "render/lighting.h"

#include <math.h>
#include <stddef.h>

void sky_clock(Ui *ui)
{
    int t = ui->game->sky_ticks;
    bool night = t >= DAYLIGHT_TICKS;
    Rectangle view = view_bounds();
    Rectangle box = {920-view.x,view.y+32,81,56};
    bool hot = ui_hover(ui,(Rectangle){box.x+28,box.y-3,25,62}) ||
               ui_hover_circle(ui,(Vector2){box.x+28,box.y+28},31) ||
               ui_hover_circle(ui,(Vector2){box.x+53,box.y+28},31);
    if (hot) ui->act = (Action){ACT_SKY,0};
    if (!ui->draw) return;
    Color color = night ? UI_AQUA : UI_HONEY;
    DrawRectangleRounded(box,1,12,UI_SEA);
    DrawRectangleRoundedLinesEx(box,1,12,3,hot ? WHITE : color);
    Vector2 center = {box.x+box.width/2,box.y+17};
    if (night) {
        DrawCircleV(center,13,UI_CREAM);
        DrawCircleV((Vector2){center.x+6,center.y-5},12,UI_SEA);
        DrawCircleV((Vector2){center.x+13,center.y},2,UI_HONEY);
        DrawCircleV((Vector2){center.x-11,center.y-11},1.5f,WHITE);
    } else {
        DrawCircleV(center,9,UI_HONEY);
        for (int i = 0; i < 8; ++i) {
            float a = PI*i/4;
            DrawLineEx((Vector2){center.x+12*cosf(a),center.y+12*sinf(a)},
                       (Vector2){center.x+16*cosf(a),center.y+16*sinf(a)},3,UI_HONEY);
        }
    }
    int sec = ((night ? SKY_TICKS : DAYLIGHT_TICKS)-t+SIM_HZ-1)/SIM_HZ;
    ui_text(ui,ui->art->title,TextFormat("%d:%02d",sec/60,sec%60),(Vector2){center.x,box.y+42},22,UI_CREAM);
    if (hot) ui_text(ui,ui->art->title,night ? "Until sunrise" : "Until sunset",(Vector2){center.x,box.y+78},23,UI_CREAM);
}

static void lighting_controls(Ui *ui, int kind)
{
    const Game *g = ui->game;
    int index = g->decor_index, mode = g->town.light_mode[index];
    bool dim = mode >= 6;
    int hue = dim ? mode-6 : mode;
    if (ui->draw) {
        DrawCircle(448,340,131,(Color){16,38,78,255});
        Texture2D texture = ui->art->objects[kind];
        float scale = fminf(168.f/texture.width,178.f/texture.height);
        float w = texture.width*scale, h = texture.height*scale;
        Rectangle box = {448-w/2,326-h/2,w,h};
        ui_placed_image(ui,index,box,(Color){140,162,210,255});
        lamp_preview(ui->art,kind,mode,box,g->town.flipped[index]);
        ui_text(ui,ui->art->title,"Night preview",(Vector2){448,494},26,UI_CREAM);
        ui_text(ui,ui->art->title,"Bulb color",(Vector2){774,223},32,UI_CREAM);
        ui_text(ui,ui->art->title,"Brightness",(Vector2){774,396},31,UI_CREAM);
    }
    static const char *names[] = {"Original","Amber","Aqua","Rose","Violet"};
    for (int i = 0; i < 5; ++i) {
        Vector2 center = {614+80*i,291};
        bool hover = ui_hover_circle(ui,center,36);
        if (hover) ui->act = (Action){ACT_LIGHT_MODE,i+(dim ? 6 : 0)};
        if (!ui->draw) continue;
        DrawCircleV(center,35,hover ? WHITE : i == hue ? UI_KELP : UI_BARK);
        DrawCircleV(center,30,UI_SEA);
        DrawCircleV(center,25,fixture_color(kind,i));
        DrawCircleV((Vector2){center.x-8,center.y-9},7,Fade(WHITE,.72f));
        ui_text(ui,ui->art->title,names[i],(Vector2){center.x,344},21,i == hue ? UI_HONEY : UI_CREAM);
    }
    int on = mode == 5 ? 0 : hue;
    const char *levels[] = {"Off","Dim","Bright"};
    int options[] = {5,on+6,on};
    for (int i = 0; i < 3; ++i)
        ui_bar_button(ui,mode == options[i] ? UI_GREEN : UI_BLUE,(Rectangle){588+126*i,424,119,62},
                      levels[i],(Action){ACT_LIGHT_MODE,options[i]},true);
    if (g->mode == STORY) {
        ui_bar_button(ui,UI_PLANK,(Rectangle){294,536,226,65},
                      TextFormat("Return: %d coins",light_prices[light_type(kind)]),
                      (Action){ACT_REMOVE_LIGHT,index},true);
        ui_bar_button(ui,UI_BLUE,(Rectangle){530,536,140,65},"Flip (F)",(Action){ACT_FLIP,0},true);
        ui_bar_button(ui,UI_BLUE,(Rectangle){680,536,140,65},"Move",(Action){ACT_MOVE,index},true);
    } else ui_bar_button(ui,UI_BLUE,(Rectangle){375,536,165,65},"Flip (F)",(Action){ACT_FLIP,0},true);
    ui_bar_button(ui,UI_GREEN,(Rectangle){g->mode == STORY ? 830 : 558,536,g->mode == STORY ? 140 : 178,65},
                  "Done",(Action){ACT_CLOSE,0},true);
}

// EN_Sheet1, !!BLDG_NAME_*_DESC. Keep the breaks short enough for the
// narrow side of the placed item's panel, including after the event ends.
static bool winter_note(Ui *ui, int kind)
{
    static const char *const text[KIND_COUNT][2] = {
        [WINTER_PLANT_2] = {"One wintry", "coral plant"},
        [WINTER_PLANT_5] = {"Group of wintry", "coral plants"},
        [CANDY_ARCH] = {"For sweetly", "strolling beneath."},
        [GIFT_STACK_2] = {"Jellyfish Nets"},
        [SNOW_SNORKELER] = {"Taking a vacation", "in warmer climes."},
        [GARLAND_POLE] = {"A pole, festively", "festooned."},
        [LAWN_REINDEER] = {"On Dandelion...", "On Daisy..."},
        [SANTA_TRAP] = {"Maybe we'll catch", "him this year?"},
        [NUTCRACKER_2] = {"A hungry Patrick", "nutcracker."},
        [NUTCRACKER_1] = {"Note: Sponge nutcrackers", "may not actually work"},
        [HOLIDAY_TREE] = {"Topped with the", "classic starfish."},
        [GIFT_STACK_3] = {"SpongeBob's", "Favorite Underpants"},
        [SNOW_GLOBE] = {"Dreaming of a", "white Xmas?"},
        [NUTCRACKER_PLANKTON] = {"Plankton Nutcracker"}
    };
    const char *first = text[kind][0], *second = text[kind][1];
    if (!first) return false;
    Font f = ui->art->title;
    const char *event = season_defs[SEASON_WINTER].name;
    ui_text(ui,f,event,(Vector2){799,255},ui_fit(f,event,32,326),UI_HONEY);
    float size = ui_fit(f,first,32,326);
    if (second) size = ui_fit(f,second,size,326);
    ui_text(ui,f,first,(Vector2){799,second ? 322 : 341},size,UI_CREAM);
    if (second) ui_text(ui,f,second,(Vector2){799,360},size,UI_CREAM);
    return true;
}

static void keepsake(Ui *ui, int kind)
{
    static const struct { const char *title, *line; } notes[KIND_COUNT] = {
        [WANTED_POSTER] = {"Hall Monitor", "Seen this face before?"},
        [BUBBLE_STAND] = {"Bubblestand", "It's all in the technique!"},
        [SIGN] = {"Bikini Bottom", "Welcome to town!"},
        [HAMMOCK] = {"Island time", "Patrick's favorite spot."},
        [WISHING_WELL] = {"Make a wish", "Was that an echo or a splash?"},
        [GLOVE_BALLOON] = {"High five!", "Hold on to that string!"},
        [DUTCHMAN_STATUE] = {"Shiver me timbers!", "Even his shadow glows green."},
        [GOLDEN_SPATULA] = {"Fit for a fry cook", "Who can pull it from the grease?"},
        [SPONGEBUCK] = {"Dead Eye Gulch", "This town remembers its sheriff."},
        [ROCKET] = {"Next stop: Mars", "Did anyone pack the helmets?"},
        [PINK_CORAL_TREE] = {"Snow Wars", "A gift from SpongeBob."},
        [SILVER_TREE] = {"Snow Wars", "A gift from Patrick."},
        [FORT_SQUIDWARD] = {"Rent every 24 production hours", "180 coins and 2 XP"},
        [JELLY_HIVE] = {"Buzzing coral", "Listen for the jellyfish."},
        [LIFEGUARD_TOWER] = {"On patrol", "Larry can see the whole lagoon."},
        [BEACH_UMBRELLA] = {"A shady spot", "Even starfish need sunscreen."},
        [MUSSEL_SIGN] = {"Mussel Beach", "Flex before entering!"},
        [MERMAID_STATUE] = {"Mermaid Man", "Defender of the secret formula!"},
        [BARNACLE_STATUE] = {"Barnacle Boy", "A sidekick with extra pickles."},
        [JUKEBOX] = {"One more song", "Who picked the clarinet solo?"}
    };
    const Game *g = ui->game;
    bool poster = kind == WANTED_POSTER;
    int prize = g->mode == STORY ? prize_slot(&g->day,&g->town,g->decor_index) : -1;
    if (ui->draw) {
        DrawRectangleRounded((Rectangle){314,192,303,395},.19f,12,UI_SEA);
        if (poster) {
            Texture2D tex = g->town.flipped[g->decor_index] && ui->art->reverse[kind].id
                            ? ui->art->reverse[kind] : ui->art->objects[kind];
            DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},(Rectangle){465,388,254,367},
                           (Vector2){127,183.5f},g->poster_flipped ? 180 : 0,WHITE);
        } else ui_placed_image(ui,g->decor_index,(Rectangle){332,218,266,330},WHITE);
    }
    if (ui->draw && !winter_note(ui,kind)) {
        bool night = g->sky_ticks >= DAYLIGHT_TICKS;
        // Prizes without words of their own share these.
        const char *title = notes[kind].title ? notes[kind].title : "You earned it!";
        ui_text(ui,ui->art->title,title,(Vector2){799,255},ui_fit(ui->art->title,title,39,326),UI_HONEY);
        const char *line = notes[kind].line ? notes[kind].line : "Now the whole town can see it.";
        if (poster && g->poster_flipped) line = night ? "He's out AFTER DARK?!" : "Wait... that's me!";
        ui_text(ui,ui->art->title,line,(Vector2){799,322},ui_fit(ui->art->title,line,31,326),UI_CREAM);
    }
    if (kind == FORT_SQUIDWARD) {
        int ticks = g->day.snow.rent;
        ui_bar_button(ui,UI_GREEN,(Rectangle){658,366,283,66},
                      ticks ? TextFormat("Rent in %s",ui_countdown(ui_job_eta(g,ticks))) : "Collect rent",
                      (Action){ACT_FORT_RENT,0},!ticks);
        ui_bar_button(ui,UI_BLUE,(Rectangle){628,461,174,66},"Move",(Action){ACT_MOVE,g->decor_index},true);
        ui_bar_button(ui,UI_PLANK,(Rectangle){808,461,164,66},"Put away",(Action){ACT_FORT_STORE,0},true);
        if (ui->draw) {
            const char *note = "Storage pauses rent and cancels unfinished visits.";
            ui_text(ui,ui->art->title,note,(Vector2){799,563},ui_fit(ui->art->title,note,22,337),UI_CREAM);
        }
        return;
    }
    if (poster)
        ui_bar_button(ui,UI_GREEN,(Rectangle){658,378,283,66},g->poster_flipped ? "Turn back" : "Turn upside down",
                      (Action){ACT_POSTER_FLIP,0},true);
    if (kind == ROCKET && g->mode == STORY)
        ui_bar_button(ui,UI_GREEN,(Rectangle){658,378,283,66},
                      day_present(&g->day,PATRICK) ? "Trip to Mars" : "Needs Patrick",
                      (Action){ACT_OUTING_PANEL,0},day_present(&g->day,PATRICK));
    int lot = prize >= 0 ? PRIZE_OFFER+prize : decor_lot(kind);
    bool store = can_store_decor(g,lot), turn = catalog_flippable(kind);
    float y = turn ? 454 : 492;
    ui_bar_button(ui,UI_BLUE,(Rectangle){628,y,174,66},"Move",(Action){ACT_MOVE,g->decor_index},true);
    ui_bar_button(ui,UI_PLANK,(Rectangle){808,y,164,66},store ? "Put away" : "In use",
                  (Action){ACT_STORE_DECOR,lot},store);
    if (!turn) return;
    if (catalog_rotatable(kind)) {
        ui_bar_button(ui,UI_BLUE,(Rectangle){628,530,171,66},"Turn left",(Action){ACT_TURN_BACK,0},true);
        ui_bar_button(ui,UI_BLUE,(Rectangle){801,530,171,66},"Turn right",(Action){ACT_FLIP,0},true);
    } else ui_bar_button(ui,UI_BLUE,(Rectangle){628,530,344,66},"Flip (F)",(Action){ACT_FLIP,0},true);
}

void pennant_panel(Ui *ui)
{
    const Game *g = ui->game;
    const CityPennant *p = city_pennant_by_id(g->city,g->pennant_selected);
    if (!p || !p->placed) return;
    int key = pennant_key(g,p->id);
    ui_panel(ui,(Rectangle){252,147,776,438});
    ui_plank(ui,(Rectangle){384,104,512,86});
    if (ui->draw) {
        Font title = ui->art->title;
        ui_text(ui,title,catalog[FESTIVAL_PENNANTS].name,(Vector2){640,145},42,UI_CREAM);
        DrawRectangleRounded((Rectangle){293,206,282,329},.19f,12,UI_SEA);
        ui_facing_image(ui,FESTIVAL_PENNANTS,p->facing,(Rectangle){325,229,218,276},WHITE);
        const char *name = TextFormat("Festival #%u",(unsigned)key);
        ui_text(ui,title,name,(Vector2){790,252},ui_fit(title,name,40,362),UI_HONEY);
        ui_text(ui,title,"Press F to choose between",(Vector2){790,307},25,UI_CREAM);
        ui_text(ui,title,"the tile's two back edges.",(Vector2){790,340},25,UI_CREAM);
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){604,393,182,65},"Move",(Action){ACT_PENNANT_MOVE,key},true);
    ui_bar_button(ui,UI_PLANK,(Rectangle){792,393,182,65},"Put away",(Action){ACT_PENNANT_STORE,key},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){604,467,370,65},"Flip (F)",(Action){ACT_FLIP,0},true);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1002,161},82,NULL,(Action){ACT_CLOSE,0},true);
}

void decor_panel(Ui *ui)
{
    const Game *g = ui->game;
    int index = g->decor_index;
    if (index < 0 || index >= g->town.count) return;
    int kind = g->town.objects[index].kind;
    ui_panel(ui,(Rectangle){252,115,776,530});
    ui_plank(ui,(Rectangle){410,79,460,86});
    if (ui->draw) {
        const char *name = catalog[kind].name;
        ui_text(ui,ui->art->title,name,(Vector2){640,119},ui_fit(ui->art->title,name,42,404),UI_CREAM);
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1002,129},82,NULL,(Action){ACT_CLOSE,0},true);
    if (light_type(kind) >= 0) lighting_controls(ui,kind);
    else keepsake(ui,kind);
}
