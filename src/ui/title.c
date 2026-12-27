#include "ui/widgets.h"
#include "render/outfit_art.h"
#include "core/level.h"

#include <math.h>
#include <stdio.h>

static void caption(const Ui *ui, const char *text, float x, float y, float width, float size, Color ink)
{
    Font font = ui->art->body;
    ui_text_left(ui, font, text, (Vector2){x, y}, ui_fit(font, text, size, width), ink);
}

static void save_card(Ui *ui, int i)
{
    const SaveSlot *save = &ui->game->saves[i];
    bool saved = save->state == SLOT_SAVED, valid = save->state != SLOT_INVALID;
    float y = 164 + i * 127;
    Rectangle r = {730, y, 466, 110};
    bool hover = valid && ui_hover(ui, r);
    if (hover) ui->act = (Action){ACT_PLAY, i};
    if (ui->draw) {
        DrawRectangleRounded((Rectangle){r.x, y + 5, r.width, r.height}, .22f, 10, UI_TEAK);
        DrawRectangleRounded(r, .22f, 10, hover ? UI_CREAM : UI_PARCH);
        DrawRectangleRoundedLinesEx(r, .22f, 10, 3, hover ? UI_AQUA : UI_BARK);
        DrawCircle(786, (int)y+54, 41, UI_BARK);
        DrawCircle(786, (int)y+54, 38, saved ? (Color){154,222,230,255} : UI_TEAK);
        if (saved) {
            const FirstDay *d = &save->day;
            // Rank milestones rather than serialized resident IDs. A new
            // early-game resident shouldn't replace an advanced town's icon.
            static const Lot milestones[] = {
                JAIL_LOT, WORKSHOP_LOT, PUFF_LOT, GYM_LOT, SQUILLIAM_LOT, CHUM_LOT, TOMMY_LOT, MARTHA_LOT, FRANK_LOT,
                HARRY_LOT, ANCHOR_LOT, JUDY_LOT,
                SANDY_LOT, CINEMA_LOT, SQUIDWARD_LOT, PATRICK_LOT, POLICE_LOT, BILL_LOT, DAVE_LOT, PINEAPPLE_LOT
            };
            int kind = KRUSTY_KRAB;
            for (unsigned j = 0; j < sizeof milestones/sizeof *milestones; ++j)
                if (day_built(d,milestones[j])) {
                    kind = lot_kinds[milestones[j]];
                    break;
                }
            ui_image(ui, ui->art->objects[kind], (Rectangle){752,y+19,68,70}, WHITE, true);
            caption(ui, d->name, 840, y+14, 186, 34, UI_BARK);
            ui_text(ui,ui->art->title,"Continue",(Vector2){1084,y+30},24,hover ? UI_AQUA : UI_CREAM);
            char text[64];
            snprintf(text, sizeof text, "%d", d->kitchen.coins);
            ui_image(ui, ui->art->ui[UI_COINS], (Rectangle){838,y+56,36,36}, WHITE, false);
            caption(ui, text, 880, y+59, 68, 28, UI_BARK);
            ui_image(ui, ui->art->ui[UI_XP], (Rectangle){950,y+56,35,35}, WHITE, false);
            snprintf(text, sizeof text, "%d", d->kitchen.xp);
            caption(ui, text, 991, y+59, 68, 28, UI_BARK);
            snprintf(text, sizeof text, "%d / %d", day_population(d), RESIDENT_COUNT);
            int face = day_present(d,PLANKTON) ? PLANKTON : KRABS;
            ui_image(ui, resident_picture(ui->art,d,face,FACE_NORMAL), (Rectangle){1066,y+52,30,44}, WHITE, false);
            caption(ui, text, 1101, y+60, 67, 25, UI_BARK);
        } else {
            char text[48];
            snprintf(text, sizeof text, "Bikini Bottom %d", i+1);
            if (valid) ui_glyph(ui, GLYPH_PLUS, (Vector2){786,y+54}, 41);
            else ui_text(ui,ui->art->title,"!",(Vector2){786,y+54},54,UI_HONEY);
            caption(ui, text, 844, y+17, 290, 34, UI_BARK);
            caption(ui, valid ? "Start a new town" :
                        save->newer ? "Saved by a newer version. File kept." : "Cannot read save. File kept.",
                    844, y+59, 333, 27, UI_SEA);
            if (valid) ui_key_chip(ui, "NEW", (Vector2){1135,y+54}, 37);
        }
    }
    if (saved)
        ui_icon_button(ui, UI_CANCEL, GLYPH_NONE, (Vector2){1165,y+29}, 42, NULL,
                       (Action){ACT_DELETE, i}, true);
}

static void confirm_panel(Ui *ui)
{
    const Game *g = ui->game;
    bool create = g->panel == NAME_PANEL;
    ui_panel(ui, (Rectangle){686, 160, 556, 408});
    ui_plank(ui, (Rectangle){764, 140, 400, 76});
    ui_text(ui, ui->art->title, create ? "Name your town" : "Delete this town?",
            (Vector2){964,176}, 42, UI_CREAM);
    if (ui->draw) {
        char name[64];
        if (create && !*g->new_name) snprintf(name, sizeof name, "Bikini Bottom %d", g->town_slot+1);
        else snprintf(name, sizeof name, "%s", create ? g->new_name : g->saves[g->town_slot].day.name);
        Rectangle box = {730,266,466,80};
        DrawRectangleRounded(box, .25f, 8, UI_CREAM);
        DrawRectangleRoundedLinesEx(box, .25f, 8, 3, create ? UI_SEA : UI_TEAK);
        caption(ui, name, 749, 286, 422, 40, create && !*g->new_name ? GRAY : UI_SEA);
        if (create && (int)(GetTime()*2)%2 == 0) {
            Font f = ui->art->body;
            float w = ui_measure(f,g->new_name,ui_fit(f,name,40,422)).x;
            DrawRectangle(746 + (int)w,283,3,44,UI_SEA);
        }
        caption(ui, create ? "Type a name or keep the default." : "This will erase this town's progress.",
                735, 370, 460, 28, UI_BARK);
    }
    ui_bar_button(ui, UI_BLUE, (Rectangle){725,440,209,74}, "Cancel", (Action){ACT_CLOSE,0}, true);
    ui_bar_button(ui, create ? UI_GREEN : UI_RED, (Rectangle){956,440,240,74},
                  create ? "Create" : "Delete", (Action){create ? ACT_CREATE : ACT_DELETE_YES,0}, true);
}

static void fishhook(Vector2 eye, Color metal)
{
    Vector2 bend = {eye.x-9,eye.y+15};
    DrawRing(eye,2.4f,5.6f,0,360,24,metal);
    DrawLineEx((Vector2){eye.x,eye.y+4},(Vector2){eye.x,bend.y},3.6f,metal);
    DrawRing(bend,7.2f,10.8f,0,180,24,metal);
    Vector2 tip = {bend.x-9,bend.y-8};
    DrawLineEx((Vector2){tip.x,bend.y},tip,3.6f,metal);
    DrawTriangle((Vector2){tip.x-1.8f,tip.y-3},(Vector2){tip.x-1.8f,tip.y+5},
                 (Vector2){tip.x+6,tip.y+6},metal);
}

static void beta_notice(Ui *ui)
{
    Rectangle link = {407,653,239,43};
    bool hot = ui_hover(ui,link);
    if (hot) ui->act = (Action){ACT_CONTACT,0};
    if (!ui->draw) return;

    Rectangle panel = {153,606,508,100};
    DrawRectangleRounded((Rectangle){153,611,508,100},.36f,12,ColorAlpha(BLACK,.3f));
    DrawRectangleRounded(panel,.36f,12,(Color){7,47,74,244});
    DrawRectangleRoundedLinesEx(panel,.36f,12,2,(Color){129,222,230,255});
    DrawRectangleRounded((Rectangle){169,618,135,29},.55f,8,UI_HONEY);
    Font title = ui->art->title;
    ui_text_left(ui,title,"BETA VERSION",(Vector2){179,622},20,UI_SEA);
    caption(ui,"A community recreation of the original",316,619,330,24,UI_CREAM);
    ui_text(ui,title,"SpongeBob Moves In!",(Vector2){280,674},26,UI_HONEY);

    Color ink = hot ? UI_SEA : UI_AQUA;
    DrawRectangleRounded(link,.8f,10,hot ? (ui->game->pressed ? UI_HONEY : UI_AQUA) : (Color){12,71,100,255});
    DrawRectangleRoundedLinesEx(link,.8f,10,1.5f,UI_AQUA);
    const char *label = "merckel.dev";
    float width = ui_measure(title,label,22).x;
    float x = link.x + (link.width - width + 36)*.5f;
    fishhook((Vector2){x-12,664},ink);
    ui_text_left(ui,title,label,(Vector2){x,662},22,ink);
    DrawLineEx((Vector2){x,687},(Vector2){x+width,687},1.5f,ink);
}

static void splash(const Ui *ui)
{
    // Fit the painted scene vertically without stretching it. The bottom
    // of the supplied sheet contains button art; sample only the town.
    Rectangle v = view_bounds();
    Texture2D image = ui->art->ui[UI_SPLASH];
    float width = VIEW_W * v.height / VIEW_H;
    DrawTexturePro(image, (Rectangle){0,0,2048,1151},
                   (Rectangle){(VIEW_W-width)/2,v.y,width,v.height}, (Vector2){0}, 0, WHITE);
    if (v.x >= 0) return;

    Color top = {147,221,222,255}, bottom = {8,79,137,255};
    for (int i = 0; i < 2; ++i) {
        float edge = i ? VIEW_W : 0;
        float feather = fminf(125, -v.x);
        Rectangle sea = {i ? edge : v.x,0,-v.x,VIEW_H};
        DrawRectangleGradientEx(sea,top,bottom,bottom,top);
        Rectangle blend = {i ? edge-feather : 0,0,feather,VIEW_H};
        if (i) DrawRectangleGradientEx(blend,Fade(top,0),Fade(bottom,0),bottom,top);
        else DrawRectangleGradientEx(blend,top,bottom,Fade(bottom,0),Fade(top,0));
        for (int j = 0; j < 12; ++j) {
            float size = 23 + (j*37 % 62);
            float x = edge + (i ? 1 : -1)*(68 + (j*153 % 590));
            Rectangle bubble = {x-size/2, (i*423 + j*127) % 695, size, size};
            ui_image(ui,ui->art->ui[UI_BUBBLE],bubble,Fade(WHITE,.55f),false);
        }
    }
}

void title_screen(Ui *ui)
{
    if (ui->draw) splash(ui);
    if (ui->game->panel == SOUND_PANEL || ui->game->panel == SOUND_ERROR_PANEL) return;
    if (ui->game->panel != TITLE_PANEL) {
        confirm_panel(ui);
        return;
    }
    ui_icon_button(ui, UI_OPTIONS, GLYPH_NONE, (Vector2){82,628}, 104,
                   "Settings", (Action){ACT_SOUND,0}, true);
    beta_notice(ui);
    ui_panel(ui, (Rectangle){686,70,556,602});
    ui_plank(ui, (Rectangle){707,62,514,84});
    ui_image(ui, ui->art->ui[UI_CHOOSE], (Rectangle){732,78,464,48}, WHITE, true);
    for (int i = 0; i < SAVE_COUNT; i++) save_card(ui, i);
    ui_bar_button(ui, UI_BLUE, (Rectangle){730,555,276,66}, "Sandbox", (Action){ACT_SANDBOX,0}, true);
    ui_bar_button(ui, UI_PLANK, (Rectangle){1025,555,171,66}, "Quit", (Action){ACT_QUIT,0}, true);
}
