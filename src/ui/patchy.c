/* The visit to Patchy's town: its button, the crossings, the talks, the chests and
 * the name tags. What belongs to Patchy comes from src/core/patchy_town.c, and
 * src/render/patchy.c draws it. */
#include "ui/widgets.h"
#include "patchy_visit.h"
#include "core/patchy.h"
#include "render/lighting.h"
#include "render/patchy.h"

#include <math.h>

static int waiting_chests(const Game *g)
{
    int mask = patchy_chests(&g->day,g->local_date), count = 0;
    for (int i = 0; i < PATCHY_CHESTS; ++i) count += (mask >> i) & 1;
    return count;
}

// Include the enlarged portrait, chest badge and outlined caption on both passes.
Rectangle patchy_button_box(const Game *g)
{
    if (!patchy_ready(g) || g->tool != BROWSE || g->drag_food >= 0) return (Rectangle){0};
    Rectangle v = view_bounds();
    return (Rectangle){1194-v.x-50,498-v.y-50,100,110};
}

void patchy_button(Ui *ui)
{
    const Game *g = ui->game;
    Rectangle box = patchy_button_box(g);
    if (!box.width) return;
    Vector2 p = {box.x+50,box.y+50}, badge = {p.x+32,p.y-31};
    int count = waiting_chests(g);
    bool hot = ui_hover_circle(ui,p,46) || ui_hover(ui,(Rectangle){p.x-30,p.y+31,60,24}) ||
               (count && ui_hover_circle(ui,badge,17));
    if (hot) ui->act = (Action){ACT_PATCHY,0};
    if (!ui->draw) return;
    draw_patchy_button(ui->art,p,hot ? (g->pressed ? 43 : 49) : 46);
    ui_text(ui,ui->art->title,"Visit",(Vector2){p.x,p.y+43},24,UI_CREAM);
    if (!count) return;
    DrawCircleV(badge,17,UI_BARK);
    DrawCircleV(badge,15,RED);
    ui_text(ui,ui->art->title,TextFormat("%d",count),badge,23,WHITE);
}

void patchy_talk_panel(Ui *ui)
{
    const PatchyLine *line = patchy_line(ui->game,0);
    if (!line) return;
    Rectangle panel = {64,490,1152,212};
    ui_block(ui,panel);
    ui_panel(ui,panel);
    if (ui->draw) {
        draw_patchy_speaker(ui->art,line->face,(Rectangle){74,448,192,192});
        ui_plank(ui,(Rectangle){78,639,184,48});
        ui_text(ui,ui->art->title,line->speaker,(Vector2){170,662},ui_fit(ui->art->title,line->speaker,30,164),UI_HONEY);
        ui_speech(ui,(Rectangle){274,512,702,168},line->text);
    }
    ui_bar_button(ui,UI_GREEN,(Rectangle){994,523,198,66},NULL,(Action){ACT_TALK_NEXT,0},true);
    ui_bar_button(ui,UI_BLUE,(Rectangle){994,603,198,66},NULL,(Action){ACT_TALK_SKIP,0},true);
    ui_text(ui,ui->art->title,patchy_line(ui->game,1) ? "Next" : "Finish",(Vector2){1051,554},31,UI_CREAM);
    ui_key_chip(ui,"Enter",(Vector2){1141,554},30);
    ui_text(ui,ui->art->title,"Skip",(Vector2){1051,634},31,UI_CREAM);
    ui_key_chip(ui,"Esc",(Vector2){1141,634},30);
}

static void crossing(const Ui *ui)
{
    const bool home = ui->game->visit.phase == VISIT_RETURNING;
    const char *text = home ? patchy_town.leave : patchy_town.enter;
    draw_patchy_crossing(ui->art);
    float bottom = VIEW_H-view_bounds().y;
    ui_text(ui,ui->art->title,patchy_town.loading,(Vector2){640,bottom-86},36,UI_HONEY);
    if (text) ui_text(ui,ui->art->title,text,(Vector2){640,bottom-36},ui_fit(ui->art->title,text,48,620),UI_CREAM);
}

static Rectangle chest_bar(void)
{
    return (Rectangle){470,640-view_bounds().y,340,54};
}

static Rectangle visit_plank(Ui *ui, Rectangle box)
{
    ui_plank(ui,box);
    box.width += 2; // The plank casts a shadow down and to the right.
    box.height += 5;
    ui_block(ui,box);
    return box;
}

static Rectangle name_tag(Ui *ui, const char *name, const PatchyThing *thing, Vector2 at, Rectangle notice)
{
    Rectangle v = view_bounds();
    // Include a thumbnail so even a decoration hidden by the next roof is visible.
    bool picture = thing && thing->kind == PATCHY_PICTURE;
    float width = ui_measure(ui->art->title,name,27).x+44+(picture ? 42 : 0);
    float top = v.y+(ui->game->level_ticks ? 198 : 128);
    if (notice.width) top = fmaxf(top,notice.y+notice.height+30);
    // Clamping above a high roof can cover the very point used to cycle
    // through objects. In that case hang the plank below the click.
    at.y = at.y-34 < top ? fmaxf(top,at.y+34) : fminf(chest_bar().y-32,at.y-34);
    float right = at.y > 98 && at.y < 380 ? 1182-v.x : v.x+v.width-12;
    at.x = fmaxf(v.x+width/2+12,fminf(right-width/2,at.x));
    Rectangle box = visit_plank(ui,(Rectangle){at.x-width/2,at.y-22,width,44});
    if (!ui->draw) return box;
    if (picture) {
        const PatchyPicture *p = &patchy_town.pictures[thing->picture];
        float scale = 36.f/fmaxf(p->w,p->h);
        Rectangle box = {at.x-width/2+36-p->w*scale/2,at.y-p->h*scale/2,p->w*scale,p->h*scale};
        draw_patchy_picture(ui->art,p,thing->flipped,box);
        at.x += 21;
    }
    ui_text(ui,ui->art->title,name,at,27,UI_CREAM);
    return box;
}

/* ---- chests ----------------------------------------------------------------- */

// As large as the finds in the player's own town.
static Rectangle chest_box(TownCamera camera, Cell cell)
{
    Vector2 base = cell_screen(camera,cell.x,cell.y);
    float size = 40*zoom_scale(camera.zoom);
    return (Rectangle){base.x-size*.5f,base.y-size*.86f,size,size};
}

// An opened one hops, shines and fades.
static void draw_chest(const Ui *ui, Rectangle box, bool open)
{
    const Game *g = ui->game;
    const float t = open ? (float)g->visit.lid/SIM_HZ : 0, size = box.width;
    const float solid = open ? fminf(1,fmaxf(0,4-2*t)) : 1, hop = t < .5f ? sinf(2*PI*t) : 0;
    const Vector2 foot = {box.x+size*.5f,box.y+size*.86f};
    DrawEllipseV(foot,size*.48f,size*.2f,Fade((Color){8,26,44,255},.28f*solid));
    if (open) DrawCircleGradient((Vector2){foot.x,foot.y-size*.4f},size*1.1f,
                                 Fade((Color){255,226,130,255},.75f*solid),Fade((Color){255,226,130,255},0));
    box.y -= .3f*size*hop;
    ui_image(ui,ui->art->ui[UI_TREASURE],box,Fade(bubble_tint(g->sky_ticks),solid),false);
}

static void chests(Ui *ui, TownCamera camera)
{
    const Game *g = ui->game;
    // Keep every closed chest in front of the previous lid and flying coins.
    Cell opening;
    if (ui->draw && g->visit.opening && patchy_chest(g,g->visit.opening-1,&opening))
        draw_chest(ui,chest_box(camera,opening),true);
    pickup_effects(ui);
    for (int i = 0; i < PATCHY_CHESTS; ++i) {
        Cell cell;
        if (g->visit.opening == i+1 || !patchy_chest(g,i,&cell)) continue;
        const Rectangle box = chest_box(camera,cell);
        const Vector2 middle = {box.x+box.width*.5f,box.y+box.height*.5f};
        if (!g->visit.line && ui_hover_circle(ui,middle,fmaxf(14,box.width*.46f)))
            ui->act = (Action){ACT_PATCHY_CHEST,i};
        if (ui->draw) draw_chest(ui,box,false);
    }
}

// Only the winning hit can advertise a payment. All HUD layers, including
// the moving inspection tag and the two independent messages, have voted.
static void chest_hint(const Ui *ui, Rectangle notice, Rectangle tag)
{
    const Game *g = ui->game;
    Cell cell;
    if (!ui->draw || ui->act.type != ACT_PATCHY_CHEST || !patchy_chest(g,ui->act.value,&cell)) return;
    Rectangle box = chest_box(g->visit.camera,cell);
    Vector2 at = {box.x+box.width*.5f,box.y-20};
    Rectangle label = ui_text_bounds(ui->art->title,"Open treasure",at,24);
    Rectangle v = view_bounds();
    if (label.y < v.y+(g->level_ticks ? 171 : 98) || CheckCollisionRecs(label,notice) ||
        CheckCollisionRecs(label,tag) || CheckCollisionRecs(label,chest_bar()) ||
        CheckCollisionRecs(label,(Rectangle){1192-v.x,130,72,218})) return;
    ui_text(ui,ui->art->title,"Open treasure",at,24,UI_CREAM);
}

/* ---- the visit -------------------------------------------------------------- */

static int walker_at(const Game *stage, Vector2 point, const PatchyThing *thing)
{
    for (int i = 0; i < patchy_town.walker_count; ++i) {
        const int who = patchy_town.walkers[i].who;
        const Vector2 at = stage->walkers[who].position;
        // Not through a building in front of them.
        const bool covered = thing && 2*(thing->x+thing->y)+thing->w+thing->h-2 > 2*(at.x+at.y);
        if (!covered && CheckCollisionPointRec(point,resident_box(stage,who))) return i;
    }
    return -1;
}

// As long as the owner is in sight, even if it's only a hand.
static Rectangle tags(Ui *ui, const Game *stage, Rectangle notice)
{
    const PatchyVisit *v = &ui->game->visit;
    const Rectangle view = view_bounds();
    if (v->thing) {
        const Vector2 at = cell_screen(v->camera,v->tag.x,v->tag.y);
        const PatchyThing *thing = &patchy_town.things[v->thing-1];
        if (CheckCollisionPointRec(at,view)) return name_tag(ui,thing->name,thing,at,notice);
    } else if (v->walker) {
        const int who = patchy_town.walkers[v->walker-1].who;
        const Rectangle body = resident_box(stage,who);
        if (CheckCollisionRecs(body,view))
            return name_tag(ui,resident_names[who],NULL,(Vector2){body.x+body.width*.5f,body.y},notice);
    }
    return (Rectangle){0};
}

void patchy_panel(Ui *ui, Rectangle notice)
{
    const Game *g = ui->game;
    Rectangle v = view_bounds();
    if (patchy_crossing(g) >= 0) {
        ui_block(ui,v);
        if (ui->draw) crossing(ui);
        return;
    }
    const TownCamera camera = g->visit.camera;
    const Game *stage = patchy_stage(g,camera);
    ui->act = (Action){ACT_BLOCK,0};
    if (!g->visit.line) {
        const PatchyThing *thing = patchy_pick(stage,ui->art,g->pointer);
        const int walker = walker_at(stage,g->pointer,thing);
        if (g->visit.thing && thing && walker < 0) {
            Vector2 previous = cell_screen(camera,g->visit.tag.x,g->visit.tag.y);
            if (CheckCollisionPointCircle(g->pointer,previous,6))
                thing = patchy_pick_after(stage,ui->art,g->pointer,&patchy_town.things[g->visit.thing-1]);
        }
        ui->act = walker >= 0 ? (Action){ACT_PATCHY_WALKER,walker} :
                  thing ? (Action){ACT_PATCHY_THING,(int)(thing-patchy_town.things)} : (Action){ACT_PATCHY_GROUND,0};
    }
    if (ui->draw) draw_patchy(stage,ui->art);
    chests(ui,camera);
    ui_block(ui,notice);
    Rectangle tag = g->visit.line ? (Rectangle){0} : tags(ui,stage,notice);

    ui_bar_button(ui,UI_BLUE,(Rectangle){21+v.x,23+v.y,163,70},"Home",(Action){ACT_PATCHY_HOME,0},true);
    ui_balance(ui,UI_COINS,g->day.kitchen.coins,371+v.x);
    const char *title = patchy_town.title ? patchy_town.title : "Patchy's town";
    Vector2 center = {fmaxf(640,718+v.x),56+v.y};
    float size = ui_fit(ui->art->title,title,48,376);
    ui_block(ui,ui_text_bounds(ui->art->title,title,center,size));
    ui_text(ui,ui->art->title,title,center,size,UI_CREAM);
    level_banner(ui,v.y+140);
    if (g->visit.line) {
        patchy_talk_panel(ui);
        return;
    }
    ui_bar_button(ui,UI_PLANK,(Rectangle){922-v.x,26+v.y,107,65},g->fast ? "20x" : "1x",(Action){ACT_SPEED,0},true);
    ui_icon_button(ui,UI_ROUND,GLYPH_PLUS,(Vector2){1228-v.x,166},66,NULL,(Action){ACT_ZOOM,1},camera.zoom < ZOOM_MAX);
    ui_icon_button(ui,UI_ROUND,GLYPH_MINUS,(Vector2){1228-v.x,239},66,NULL,(Action){ACT_ZOOM,-1},camera.zoom > ZOOM_MIN);
    ui_icon_button(ui,UI_HOME,GLYPH_NONE,(Vector2){1228-v.x,312},66,NULL,(Action){ACT_HOME,0},true);
    if (g->local_date) {
        int count = waiting_chests(g);
        Rectangle bar = chest_bar();
        visit_plank(ui,bar);
        ui_text(ui,ui->art->title,count ? TextFormat("Chests to find today: %d",count) : "More chests tomorrow",
                (Vector2){640,bar.y+27},27,count ? UI_HONEY : UI_CREAM);
    }
    chest_hint(ui,notice,tag);
}
