#include "ui/widgets.h"
#include "render/lighting.h"
#include "render/outfit_art.h"
#include "core/level.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>

// Widths are in projected pixels. Keep placement, drawing and picking on
// the same anchor, including the empty parts of the larger venue sprites.
typedef struct { int object, icon; float width, anchor; } SiteArt;
static const SiteArt styles[SITE_COUNT] = {
    [SITE_TRAP]     = {0,UI_TRAP,58,.87f},
    [SITE_HIVE]     = {JELLY_HIVE,0,66,.85f},
    [SITE_FLOWERS]  = {FLOWERS,0,52,.78f},
    [SITE_ARCH]     = {REEF_ARCH,0,105,.83f},
    [SITE_CORAL]    = {PINK_CORAL,0,57,.86f},
    [SITE_KELP]     = {TALL_KELP,0,49,.92f},
    [SITE_CASTLE]   = {0,UI_CASTLE,177,.79f},
    [SITE_STADIUM]  = {0,UI_STADIUM,246,.73f},
    [SITE_TOWER]    = {LIFEGUARD_TOWER,0,68,.89f},
    [SITE_UMBRELLA] = {BEACH_UMBRELLA,0,70,.85f},
    [SITE_HAMMOCK]  = {HAMMOCK,0,110,.85f},
    [SITE_MUSSEL]   = {MUSSEL_SIGN,0,63,.89f},
    [SITE_BUBBLES]  = {BUBBLE_STAND,0,85,.74f},
    [SITE_TORCH]    = {TIKI_TORCH,0,39,.94f},
    [SITE_PALMS]    = {HAMMOCK,0,110,.85f},
    [SITE_BLOOM]    = {FLOWERS,0,52,.78f},
    [SITE_MUSIC]    = {JUKEBOX,0,44,.91f},
    [SITE_SHELL]    = {SHELL,0,32,.65f}
};

static Texture2D texture(const Art *art, int kind, int facing)
{
    SiteArt a = styles[kind];
    if (facing & 2) return a.icon ? art->site_rear[kind] : art->rear[a.object];
    return a.icon ? art->ui[a.icon] : art->objects[a.object];
}

static void site_image(const Ui *ui, int kind, int facing, Rectangle box, Color tint)
{
    if (!ui->draw) return;
    SiteArt a = styles[kind];
    Texture2D t = texture(ui->art,kind,facing);
    if (facing == 1) {
        Texture2D reverse = {0};
        if (kind == SITE_STADIUM) reverse = ui->art->stadium_reverse;
        else if (!a.icon) reverse = ui->art->reverse[a.object];
        if (reverse.id) {
            ui_image(ui,reverse,box,tint,false);
            return;
        }
    }
    if (!(facing & 1)) {
        ui_image(ui,t,box,tint,false);
        return;
    }
    if (!t.id || !t.width || !t.height) return;
    float scale = fminf(box.width/t.width,box.height/t.height);
    float w = t.width*scale, h = t.height*scale;
    Rectangle dst = {box.x+(box.width-w)/2,box.y+(box.height-h)/2,w,h};
    DrawTexturePro(t,(Rectangle){0,0,-t.width,t.height},dst,(Vector2){0},0,tint);
}

// A pre-channel layout can have one end of a stand on the opposite
// bank. Keep the saved footprint occupied, but draw and pick at its origin.
static Footprint visible_size(int map, Site s, int facing)
{
    Footprint size = site_size(s.kind,facing);
    if (map == TICKI && ticki_bank((Cell){s.x,s.y}) !=
        ticki_bank((Cell){s.x+size.w-1,s.y+size.h-1})) return (Footprint){1,1};
    return size;
}

static Rectangle bounds(const Ui *ui, TownCamera camera, Site s, int facing)
{
    SiteArt a = styles[s.kind];
    Texture2D t = texture(ui->art,s.kind,facing);
    Footprint size = visible_size(ui->game->destination.map,s,facing);
    camera = destination_site_camera(camera,ui->game->destination.map,(Cell){s.x,s.y});
    Vector2 p = cell_screen(camera,s.x+(size.w-1)*.5f,s.y+(size.h-1)*.5f);
    float width = a.width*zoom_scale(camera.zoom);
    float height = t.width ? width*t.height/t.width : width;
    return (Rectangle){p.x-width*.5f,p.y-height*a.anchor,width,height};
}

static bool visible_hit(const Ui *ui, int kind, Rectangle r, int facing)
{
    if (!ui_hover(ui,r)) return false;
    SiteArt a = styles[kind];
    Image mask = facing & 2 ? (a.icon ? ui->art->site_rear_masks[kind] : ui->art->rear_masks[a.object]) :
                 a.icon ? ui->art->venue_masks[a.icon-UI_TRAP] : ui->art->masks[a.object];
    Vector2 p = ui->game->pointer;
    int x = (int)((p.x-r.x)*mask.width/r.width);
    int y = (int)((p.y-r.y)*mask.height/r.height);
    if (facing & 1) x = mask.width-1-x;
    return mask.data && x >= 0 && x < mask.width && y >= 0 && y < mask.height &&
           GetImageColor(mask,x,y).a >= 32;
}

static void diamond(TownCamera camera, int map, int x, int y, Color color)
{
    if (map == TICKI && (x >= DEST_SIZE || y >= DEST_SIZE || ticki_reserved((Cell){x,y}))) return;
    camera = destination_site_camera(camera,map,(Cell){x,y});
    Vector2 p = cell_screen(camera,x,y);
    float w = 32*zoom_scale(camera.zoom);
    Vector2 corners[] = {{p.x,p.y-w/2},{p.x-w,p.y},{p.x,p.y+w/2},{p.x+w,p.y},{p.x,p.y-w/2}};
    DrawTriangle(corners[0],corners[1],corners[2],ColorAlpha(color,.28f));
    DrawTriangle(corners[2],corners[3],corners[0],ColorAlpha(color,.28f));
    for (int i = 0; i < 4; ++i) DrawLineEx(corners[i],corners[i+1],1.6f,color);
}

static void draw_site(const Ui *ui, Site s, Rectangle box, int facing, Color tint)
{
    float x = box.x+box.width*.5f, y = box.y+box.height*styles[s.kind].anchor;
    float z = box.width/styles[s.kind].width;
    float t = (ui->game->clock.ticks % (SIM_HZ*600))/(float)SIM_HZ;
    float direction = ui->game->sky_ticks < DAYLIGHT_TICKS/2 ? 1 : -1;
    DrawEllipseV((Vector2){x+direction*box.width*.09f,y},box.width*.45f,
                 box.width*.16f,(Color){77,42,72,65});
    site_image(ui,s.kind,facing,box,tint);
    if (s.ticks <= 0) return;
    if (s.kind == SITE_TRAP) {
        draw_jelly((Vector2){x,y-(30+4*sinf(t*4))*z},21*z,10*cosf(t*3),t*6,JELLY_PINK,.92f);
    } else {
        // Sand sprays from opposite sides during construction and matches.
        for (int i = 0; i < 12; ++i) {
            float u = fmodf(t*1.35f+i*.173f,1);
            float dx = (i%2 ? 1 : -1)*(.27f+.21f*u);
            Vector2 p = {x+box.width*dx,y-(9+125*u*(1-u))*z};
            DrawCircleV(p,(4-2*u)*z,i%3 ? UI_HONEY : UI_CREAM);
        }
    }
}

static void marker(Ui *ui, Site s, int index, Rectangle box)
{
    bool ready = s.ticks < 0;
    if (!ready && !s.ticks && !s.cooldown) return;
    Vector2 p = {box.x+box.width*.5f,box.y-(ready ? 23 : 12)};
    if (ready && ui_hover_circle(ui,p,30)) ui->act = (Action){ACT_SITE_CLAIM,index};
    if (!ready && ui_hover(ui,(Rectangle){p.x-31,p.y-13,62,26})) ui->act = (Action){ACT_SITE_SELECT,index};
    if (!ui->draw) return;
    if (ready) {
        Color tint = bubble_tint(ui->game->sky_ticks);
        ui_image(ui,ui->art->ui[UI_BUBBLE],(Rectangle){p.x-31,p.y-31,62,62},tint,true);
        UiImage icon = s.kind == SITE_TRAP ? UI_JELLY : s.kind == SITE_CASTLE ? UI_XP : UI_COINS;
        ui_image(ui,ui->art->ui[icon],(Rectangle){p.x-19,p.y-19,38,38},tint,false);
    } else {
        Rectangle badge = {p.x-31,p.y-13,62,26};
        DrawRectangleRounded(badge,1,8,UI_SEA);
        DrawRectangleRoundedLinesEx(badge,1,8,2,s.cooldown ? UI_HONEY : UI_AQUA);
        int left = s.ticks ? s.ticks : s.cooldown;
        if (ui->game->fast && s.kind == SITE_TRAP) left = (left+19)/20;
        ui_text(ui,ui->art->title,ui_countdown(left),p,20,
                s.cooldown ? UI_HONEY : WHITE);
    }
}

static void shore_guest(Ui *ui, TownCamera camera)
{
    const Game *g = ui->game;
    if (!shore_reaction(g)) {
        lagoon_guest(ui,camera);
        return;
    }
    if (!ui->draw) return;
    Rectangle box = lagoon_box(g,camera,NULL);
    if (!box.width) return;
    int who = g->day.lagoon.visitor;
    Rectangle shape = resident_shape(g,who,box);
    Vector2 feet = {box.x+box.width*.5f+shape_shift(shape,box),box.y+box.height};
    DrawEllipseV(feet,shape.width*.34f,7*zoom_scale(camera.zoom),ColorAlpha(UI_BARK,.29f));
    if (g->meals[who].left) draw_meal(g,ui->art,who,box);
    else if (who == SQUIDWARD) draw_clarinet(g,ui->art,box,WHITE,false);
    else draw_celebration(g,ui->art,who,box,WHITE);
}

static void map_view(Ui *ui, TownCamera camera)
{
    const Game *g = ui->game;
    const DestinationEditor *e = &g->destination;
    const Site *sites = g->day.sites[e->map];
    bool placing = e->mode == DEST_PLACE;
    ui->act = (Action){ACT_DEST_TILE,0};
    if (ui->draw) draw_destination_land(g,ui->art,e->map,camera);
    if (e->map == LAGOON) beach_actors(ui,camera);
    // Let the player reach even a shell behind a performer in grid view.
    bool editing_island = e->map == TICKI && (placing || e->grid);
    if (editing_island) tiki_cast(ui,camera,-INFINITY,INFINITY);
    if (ui->draw) {
        if (placing || e->grid)
            for (int x = 0; x < destination_size(e->map); ++x)
                for (int y = 0; y < destination_size(e->map); ++y)
                    diamond(camera,e->map,x,y,day_site_at(&g->day,e->map,(Cell){x,y}) >= 0 ?
                            (Color){147,65,41,132} : (Color){31,111,98,105});
    }
    Cell tile = destination_cell(camera,e->map,g->pointer,(Footprint){1,1});
    int hit = day_site_at(&g->day,e->map,tile);
    if (hit >= 0 && e->map == TICKI &&
        ticki_bank(tile) != ticki_bank((Cell){sites[hit].x,sites[hit].y})) hit = -1;
    // Order by the actual ground mark. Across a channel two successive
    // logical rows can be on opposite banks, far apart in the projection.
    struct Layer { int index; float depth; } layers[DEST_LIMIT];
    int count = 0;
    for (int i = 0; i < DEST_LIMIT; ++i) {
        Site s = sites[i];
        if (!s.kind || (placing && i == e->selected)) continue;
        Footprint size = visible_size(e->map,s,site_flipped(&g->day,e->map,i));
        TownCamera patch = destination_site_camera(camera,e->map,(Cell){s.x,s.y});
        Vector2 base = project(s.x+(size.w-1)*.5f,s.y+(size.h-1)*.5f);
        float depth = base.y-project(6.5f,6.5f).y+camera.center.y-patch.center.y;
        int j = count++;
        while (j && layers[j-1].depth > depth) {
            layers[j] = layers[j-1];
            --j;
        }
        layers[j] = (struct Layer){i,depth};
    }
    bool interleave = e->map == TICKI && !editing_island;
    float after = -INFINITY;
    for (int j = 0; j < count; ++j) {
        int i = layers[j].index;
        Site s = sites[i];
        int facing = site_flipped(&g->day,e->map,i);
        Rectangle box = bounds(ui,camera,s,facing);
        if (interleave && layers[j].depth > after) {
            tiki_cast(ui,camera,after,layers[j].depth);
            after = layers[j].depth;
        }
        if (!placing && (i == hit || visible_hit(ui,s.kind,box,facing)))
            ui->act = (Action){ACT_SITE_SELECT,i};
        if (!ui->draw) continue;
        if (e->selected == i) {
            Footprint size = visible_size(e->map,s,facing);
            for (int x = 0; x < size.w; ++x)
                for (int y = 0; y < size.h; ++y) diamond(camera,e->map,s.x+x,s.y+y,WHITE);
        }
        draw_site(ui,s,box,facing,WHITE);
    }
    if (interleave) tiki_cast(ui,camera,after,INFINITY);
    if (editing_island && !placing && hit >= 0) ui->act = (Action){ACT_SITE_SELECT,hit};
    if (e->map == MEADOW) fields_chase(ui,camera);
    if (e->map == LAGOON) shore_guest(ui,camera);
    if (ui->draw) {
        draw_sky(g->sky_ticks);
        if (e->map == TICKI && night_amount(g->sky_ticks) > .01f) {
            for (int i = 0; i < DEST_LIMIT; ++i) {
                int kind = sites[i].kind;
                if ((kind != SITE_TORCH && kind != SITE_MUSIC) || (placing && i == e->selected)) continue;
                int facing = site_flipped(&g->day,TICKI,i);
                island_light(g,ui->art,styles[kind].object,bounds(ui,camera,sites[i],facing),facing);
            }
        }
        if (placing && (e->pin.x >= 0 || g->over_world)) {
            Cell p = destination_preview(g);
            if (e->map == TICKI && p.x < 0) return;
            Site s = {e->kind,p.x,p.y,0,0};
            Footprint size = site_size(s.kind,e->flipped);
            bool ok = day_site_check_facing(&g->day,e->map,s.kind,p,e->selected,e->flipped) == PLACE_OK;
            for (int x = 0; x < size.w; ++x)
                for (int y = 0; y < size.h; ++y)
                    diamond(camera,e->map,p.x+x,p.y+y,ok ? UI_AQUA : RED);
            Color ghost = ColorTint(ok ? WHITE : UI_CORAL,bubble_tint(g->sky_ticks));
            Rectangle box = bounds(ui,camera,s,e->flipped);
            draw_site(ui,s,box,e->flipped,ColorAlpha(ghost,.8f));
            if (ok && (s.kind == SITE_TORCH || s.kind == SITE_MUSIC) && night_amount(g->sky_ticks) > .01f)
                island_light(g,ui->art,styles[s.kind].object,box,e->flipped);
        }
    }
    if (e->mode == DEST_BROWSE)
        for (int i = 0; i < DEST_LIMIT; ++i)
            if (sites[i].kind) marker(ui,sites[i],i,bounds(ui,camera,sites[i],site_flipped(&g->day,e->map,i)));
}

static void build(Ui *ui)
{
    const Game *g = ui->game;
    int map = g->destination.map, count = 0, col = 0;
    for (int i = 0; i < DEST_LIMIT; ++i) count += g->day.sites[map][i].kind != 0;
    Rectangle panel = {22,458-view_bounds().y,1236,250};
    ui_block(ui,panel);
    ui_panel(ui,panel);
    const char *name = map == TICKI ? "Island" : map == MEADOW ? "Meadow" : "Beach";
    ui_text(ui,ui->art->title,TextFormat("%s   %d / %d",name,count,DEST_LIMIT),
            (Vector2){640,panel.y+37},32,UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1232,panel.y+18},66,NULL,(Action){ACT_CLOSE,0},true);
    for (int i = 1; i < SITE_COUNT; ++i) {
        SiteDef def = site_defs[i];
        if (def.map != map) continue;
        Rectangle r = {54+198*col++,panel.y+64,183,154};
        bool full = count == DEST_LIMIT || site_count(&g->day,map,i) >= def.limit;
        bool enabled = !full && g->day.kitchen.coins >= def.price;
        bool hover = ui_hover(ui,r);
        if (enabled && hover) ui->act = (Action){ACT_PICK,i};
        if (!ui->draw) continue;
        DrawRectangleRounded(r,.16f,10,enabled ? UI_PARCH : LIGHTGRAY);
        DrawRectangleRoundedLinesEx(r,.16f,10,4,enabled && hover ? UI_AQUA : UI_BARK);
        ui_image(ui,texture(ui->art,i,0),(Rectangle){r.x+15,r.y+6,153,80},WHITE,true);
        Font f = ui->art->title;
        ui_text(ui,f,def.name,(Vector2){r.x+91,r.y+103},ui_fit(f,def.name,26,169),UI_CREAM);
        ui_text(ui,f,full ? "Limit reached" : TextFormat("%d coins",def.price),
                (Vector2){r.x+91,r.y+132},23,enabled ? UI_HONEY : UI_CORAL);
    }
}

static void inspect(Ui *ui)
{
    const Game *g = ui->game;
    const DestinationEditor *e = &g->destination;
    int i = e->selected;
    Site s = g->day.sites[e->map][i];
    SiteDef def = site_defs[s.kind];
    Rectangle panel = {54,555-view_bounds().y,1172,150};
    ui_block(ui,panel);
    ui_panel(ui,panel);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1210,panel.y+14},64,NULL,(Action){ACT_CLOSE,0},true);
    int facing = site_flipped(&g->day,e->map,i);
    site_image(ui,s.kind,facing,(Rectangle){88,panel.y+29,100,95},WHITE);
    Font title = ui->art->title;
    ui_text(ui,title,def.name,(Vector2){339,panel.y+55},ui_fit(title,def.name,34,288),UI_CREAM);
    const char *description = s.kind == SITE_TRAP ? "1 jelly every 3 min" :
                              s.kind == SITE_CASTLE ? "2 min   +5 XP" :
                              s.kind == SITE_STADIUM ? "3 min   +15 coins   +5 XP" : "Decoration";
    ui_text(ui,ui->art->body,description,(Vector2){339,panel.y+98},23,UI_HONEY);
    if (def.seconds) {
        bool full = s.ticks < 0 && !day_can_credit(&g->day,def.reward);
        const char *action = full ? "Balance full" : s.ticks < 0 ? "Collect" : s.ticks ? ui_countdown(s.ticks) :
                             s.kind == SITE_CASTLE ? "Build turrets" : "Sand match";
        ui_activity_button(ui,UI_GREEN,(Rectangle){494,panel.y+36,194,80},action,
                           (Action){s.ticks < 0 ? ACT_SITE_CLAIM : ACT_SITE_START,i},
                           !full && s.ticks <= 0,s.cooldown);
    }
    if (site_rotatable(s.kind)) {
        ui_turn_buttons(ui,panel.y-37,facing);
        ui_bar_button(ui,UI_BLUE,(Rectangle){706,panel.y+41,227,71},"Move",(Action){ACT_MOVE,i},true);
    } else {
        ui_bar_button(ui,UI_BLUE,(Rectangle){690,panel.y+41,137,71},"Flip (F)",(Action){ACT_FLIP,0},true);
        ui_bar_button(ui,UI_BLUE,(Rectangle){829,panel.y+41,118,71},"Move",(Action){ACT_MOVE,i},true);
    }
    bool refund = !s.cooldown && (!s.ticks || (s.kind == SITE_TRAP && s.ticks > 0)) &&
                  g->day.kitchen.coins <= INT_MAX-def.price;
    ui_bar_button(ui,UI_RED,(Rectangle){949,panel.y+41,217,71},TextFormat("Return +%d",def.price),
                  (Action){ACT_REMOVE,i},refund);
}

static void larry_button(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    BeachJob job = d->beach;
    bool gift = day_larry_ready(d);
    bool ready = job.kind && !job.travel && !job.ticks;
    const char *status = d->larry_reward ? "Beach activities" : "Welcome quest";
    if (ready) status = "Collect reward!";
    else if (job.travel == BEACH_APPROACH) status = "Walking to sign";
    else if (job.travel) status = TextFormat("Arriving  %s",ui_countdown(job.travel));
    else if (job.kind) status = TextFormat("%s  %s",job.kind == CONTEST ? "Contest" : "On duty",
                                           ui_countdown(job.ticks));
    else if (gift) status = "Welcome gift!";
    Rectangle v = view_bounds();
    ui_bar_button(ui,ready || gift ? UI_GREEN : UI_BLUE,(Rectangle){22+v.x,591-v.y,302,100},NULL,
                  (Action){ACT_BEACH_PANEL,0},true);
    if (!ui->draw) return;
    ui_image(ui,ui->art->people[LARRY],(Rectangle){27+v.x,585-v.y,97,96},WHITE,true);
    Font title = ui->art->title;
    ui_text(ui,title,"Larry",(Vector2){208+v.x,622-v.y},35,UI_CREAM);
    ui_text(ui,title,status,(Vector2){208+v.x,656-v.y},ui_fit(title,status,23,183),UI_HONEY);
}

void destination_panel(Ui *ui)
{
    const Game *g = ui->game;
    const DestinationEditor *e = &g->destination;
    TownCamera camera = e->views[e->map];
    map_view(ui,camera);
    if (lagoon_tray(g)) {
        wish_markers(ui);
        meal_tray(ui);
    }
    Rectangle v = view_bounds();
    ui_bar_button(ui,UI_BLUE,(Rectangle){21+v.x,23+v.y,163,70},"To town",(Action){ACT_DEST_RETURN,0},true);
    ui_balance(ui,UI_XP,g->day.kitchen.xp,211+v.x);
    ui_balance(ui,UI_COINS,g->day.kitchen.coins,371+v.x);
    ui_balance(ui,UI_JELLY,g->day.jelly,1057-v.x);
    const char *name = e->map == TICKI ? "Ticki Tacka Town" : e->map == MEADOW ? "Jellyfish Fields" : "Goo Lagoon";
    if (ui->draw)
        ui_text(ui,ui->art->title,name,(Vector2){fmaxf(640,718+v.x),56+v.y},ui_fit(ui->art->title,name,48,376),UI_CREAM);
    ui_bar_button(ui,UI_PLANK,(Rectangle){922-v.x,26+v.y,107,65},g->fast ? "20x" : "1x",(Action){ACT_SPEED,0},true);
    ui_icon_button(ui,UI_ROUND,GLYPH_PLUS,(Vector2){1228-v.x,166},66,NULL,(Action){ACT_ZOOM,1},camera.zoom<ZOOM_MAX);
    ui_icon_button(ui,UI_ROUND,GLYPH_MINUS,(Vector2){1228-v.x,239},66,NULL,(Action){ACT_ZOOM,-1},camera.zoom>1);
    ui_icon_button(ui,UI_HOME,GLYPH_NONE,(Vector2){1228-v.x,312},66,NULL,(Action){ACT_HOME,0},true);
    if (e->mode != DEST_BEACH)
        ui_icon_button(ui,UI_ROUND,GLYPH_GRID,(Vector2){1228-v.x,385},66,NULL,(Action){ACT_GRID,0},true);
    switch (e->mode) {
    case DEST_BUILD: build(ui); break;
    case DEST_INSPECT: inspect(ui); break;
    case DEST_FISH: fields_panel(ui); break;
    case DEST_BEACH: beach_panel(ui); break;
    case DEST_TIKI: tiki_panel(ui); break;
    case DEST_PLACE: {
        Rectangle bar = {380,612-v.y,520,84};
        ui_plank(ui,bar);
        ui_block(ui,bar);
        ui_text(ui,ui->art->title,site_defs[e->kind].name,(Vector2){560,bar.y+25},32,UI_CREAM);
        ui_text(ui,ui->art->body,e->pinned ? "Confirm or pick another spot" :
                e->map == TICKI ? "Pin on green sand tiles" : "Click open ground to pin",
                (Vector2){560,bar.y+57},23,UI_HONEY);
        if (site_rotatable(e->kind)) {
            ui_turn_buttons(ui,bar.y-94,e->flipped);
            site_image(ui,e->kind,e->flipped,(Rectangle){735,bar.y+6,138,71},WHITE);
        } else {
            ui_bar_button(ui,UI_BLUE,(Rectangle){730,bar.y+6,154,71},"Flip (F)",(Action){ACT_FLIP,0},true);
        }
        ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){323,bar.y+40},88,NULL,(Action){ACT_CLOSE,0},true);
        ui_icon_button(ui,UI_TICK,GLYPH_NONE,(Vector2){958,bar.y+40},88,NULL,(Action){ACT_CONFIRM,0},e->pinned);
        break;
    }
    case DEST_BROWSE:
        ui_icon_button(ui,UI_BUILD,GLYPH_NONE,(Vector2){1175-v.x,621-v.y},121,"Build",(Action){ACT_BUILD,0},true);
        if (e->map == MEADOW) {
            const char *label = "Go fishing";
            for (int i = 0; i < TRIP_COUNT; ++i)
                if (g->day.trips[i].fields && g->day.trips[i].members) {
                    if (!g->day.trips[i].ticks) { label = "Catch ready!"; break; }
                    int left = g->day.trips[i].ticks;
                    label = ui_countdown(g->fast ? (left+19)/20 : left);
                }
            ui_bar_button(ui,UI_GREEN,(Rectangle){47+v.x,601-v.y,231,78},label,(Action){ACT_DEST_FISH,0},true);
            ui_image(ui,ui->art->ui[UI_NET],(Rectangle){11+v.x,567-v.y,61,113},WHITE,true);
            if (ui->draw && !e->grid && !g->field_tap)
                ui_text(ui,ui->art->title,"Click a jellyfish to chase it",(Vector2){640,694-v.y},24,UI_CREAM);
        } else if (e->map == TICKI) tiki_button(ui);
        else larry_button(ui);
        break;
    }
}
