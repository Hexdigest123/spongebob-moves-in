/* HUD, tool bars and modal panels. One immediate-mode layout serves both drawing
 * and hit testing; panels stay centered as the map expands around them. */
#include "game.h"
#include "clear_brush.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>

#define ACT(type, value) ((Action){(type), (value)})

static Font title_font(const Ui *ui) { return ui_font(&ui->art->title); }
static Font body_font(const Ui *ui) { return ui_font(&ui->art->body); }

static bool valid_kind(int kind) { return kind >= 0 && kind < KIND_COUNT; }

static const char *kind_name(int kind)
{
    return valid_kind(kind) && catalog[kind].name ? catalog[kind].name : "Building";
}

/* ---------------------------------------------------------------- HUD corners */

// Keep the outer rim and hit radius fixed on hover. Only the artwork brightens.
static void rail_button(Ui *ui, UiImage image, UiGlyph glyph, float x, Action act, bool enabled)
{
    Vector2 center = {x, 60 + view_bounds().y};
    bool hot = ui_hover_circle(ui, center, 31);
    if (hot) ui->act = enabled ? act : ACT(ACT_BLOCK, 0);
    if (!ui->draw) return;

    // The gear has a two-pixel transparent border; the blank has one empty column.
    float size = image == UI_OPTIONS ? 64.884f : 62;
    Rectangle box = {x - size/2, center.y - size/2, size, size};
    if (image == UI_ROUND) box.x += .352f;
    Texture2D texture = ui->art->ui[image];
    Color tint = enabled ? WHITE : (Color){150, 150, 150, 200};
    if (enabled && hot && ui->game->pressed) tint = (Color){210, 210, 210, 255};
    ui_image(ui, texture, box, tint, true);
    if (enabled && hot && !ui->game->pressed) {
        BeginBlendMode(BLEND_ADDITIVE);
        ui_image(ui, texture, box, (Color){60, 60, 50, 255}, false);
        EndBlendMode();
    }
    if (glyph != GLYPH_NONE) ui_glyph(ui, glyph, center, 31);
}

static void town_sign(Ui *ui)
{
    // Gear porthole with the town name plaque tucked behind it.
    Rectangle v = view_bounds();
    Rectangle plaque = {70 + v.x, 29 + v.y, 295, 62};
    ui_block(ui, plaque);
    ui_plank(ui, plaque);
    Font f = title_font(ui);
    const char *name = ui->game->mode == STORY ? ui->game->day.name : "Bikini Bottom";
    float ts = ui_fit(f, name, 34, plaque.width - 62);
    ui_text(ui, f, name, (Vector2){214.5f + v.x, 60 + v.y}, ts, UI_CREAM);
    Rectangle flower = {343 + v.x, 42 + v.y, 36, 36};
    ui_block(ui, flower);
    ui_image(ui, ui->art->ui[UI_FLOWER], flower, WHITE, true);
    rail_button(ui, UI_OPTIONS, GLYPH_NONE, 55 + v.x, ACT(ACT_PAUSE, 0), true);
}

static void camera_cluster(Ui *ui)
{
    const Game *g = ui->game;
    if (g->tool == BROWSE) sky_clock(ui);
    float right = -view_bounds().x;
    rail_button(ui, UI_ROUND, GLYPH_MINUS, 1057 + right, ACT(ACT_ZOOM, -1), g->camera.zoom > ZOOM_MIN);
    rail_button(ui, UI_ROUND, GLYPH_PLUS, 1141 + right, ACT(ACT_ZOOM, 1), g->camera.zoom < ZOOM_MAX);
    rail_button(ui, UI_HOME, GLYPH_NONE, 1225 + right, ACT(ACT_HOME, 0), true);
}

static void edit_cluster(Ui *ui)
{
    const Game *g = ui->game;
    Rectangle v = view_bounds();
    Vector2 grid = {68 + v.x, 636 - v.y};
    ui_icon_button(ui, UI_ROUND, GLYPH_GRID, grid, 88, "Grid", ACT(ACT_GRID, 0), true);
    if (g->grid) { // Aqua "on" lamp is part of the Grid button.
        Vector2 lamp = {grid.x + 30, grid.y - 30};
        if (ui_hover_circle(ui, lamp, 12)) ui->act = ACT(ACT_GRID, 0);
        if (ui->draw) {
            DrawCircleV(lamp, 12, UI_INK);
            DrawCircleV(lamp, 9, UI_AQUA);
            DrawCircleV((Vector2){lamp.x - 3, lamp.y - 3}, 3, WHITE);
        }
    }
    if (g->history_count > 0)
        ui_icon_button(ui, UI_ROUND, GLYPH_UNDO, (Vector2){grid.x + 104, grid.y}, 88, "Undo", ACT(ACT_UNDO, 0), true);
}

static void build_cluster(Ui *ui)
{
    Rectangle v = view_bounds();
    Vector2 paths = {1050 - v.x, 640 - v.y}, build = {1190 - v.x, 616 - v.y};
    if (ui_icon_button(ui, UI_PATH, GLYPH_NONE, paths, 96, "Paths", ACT(ACT_ROADS, 0), true))
        ui_key_chip(ui, "R", (Vector2){paths.x + 36, paths.y - 38}, 26);
    if (ui_icon_button(ui, UI_BUILD, GLYPH_NONE, build, 136, "Build", ACT(ACT_BUILD, 0), true))
        ui_key_chip(ui, "B", (Vector2){build.x + 52, build.y - 54}, 28);
}

/* Shared top banner for PLACE and ROADS. */
static void banner(Ui *ui, const char *title, const char *line, Color line_color)
{
    Rectangle r = {400, view_bounds().y + 18, 480, 100};
    ui_block(ui, r);
    ui_panel(ui, r);
    Font tf = title_font(ui), bf = body_font(ui);
    ui_text(ui, tf, title, (Vector2){640, r.y + 32}, ui_fit(tf, title, 40, r.width - 60), UI_CREAM);
    if (line && ui->draw) { // Status on a dark inset so green/red feedback reads on wood.
        float ls = ui_fit(bf, line, 25, r.width - 90);
        Vector2 m = ui_measure(bf, line, ls);
        Rectangle pill = {640 - m.x / 2 - 18, r.y + 56, m.x + 36, 32};
        DrawRectangleRounded(pill, 1.0f, 12, ColorAlpha(UI_BARK, 0.92f));
        DrawRectangleRoundedLinesEx(pill, 1.0f, 12, 2, UI_INK);
        DrawTextEx(bf, line, (Vector2){roundf(640 - m.x / 2), roundf(pill.y + 16 - m.y / 2)}, ls, ls * 0.02f, line_color);
    }
}

static void selection_plaque(Ui *ui)
{
    const Game *g = ui->game;
    if (g->selected < 0 || g->selected >= g->town.count)
        return;
    int kind = g->town.objects[g->selected].kind;
    bool light = light_type(kind) >= 0;
    float bottom = -view_bounds().y;
    if (light)
        ui_bar_button(ui,UI_BLUE,(Rectangle){524,526+bottom,232,64},"Lighting",ACT(ACT_LIGHT_PANEL,0),true);
    if (catalog_rotatable(kind))
        ui_turn_buttons(ui, 558+bottom, g->town.flipped[g->selected]);
    else if (catalog_flippable(kind))
        ui_bar_button(ui,UI_BLUE,(Rectangle){light ? 350 : 558,526+bottom,164,64},"Flip (F)",ACT(ACT_FLIP,0),true);
    Rectangle r = {372, 596+bottom, 536, 112};
    ui_block(ui, r);
    ui_panel(ui, r);
    Font tf = title_font(ui), bf = body_font(ui);
    const char *name = kind_name(kind);
    float ts = ui_fit(tf, name, 38, 250);
    Vector2 m = ui_measure(tf, name, ts);
    ui_text(ui, tf, name, (Vector2){r.x + 30 + m.x / 2, r.y + 44}, ts, UI_CREAM);
    if (valid_kind(kind)) {
        char size[32];
        Footprint f = town_footprint(&g->town, footprints, g->selected);
        snprintf(size, sizeof size, "%d x %d tiles", f.w, f.h);
        ui_text_left(ui, bf, size, (Vector2){r.x + 32, r.y + 70}, 24, UI_BARK);
    }
    ui_icon_button(ui, UI_MOVE, GLYPH_NONE, (Vector2){r.x + 344, r.y + 50}, 74, "Move", ACT(ACT_MOVE, g->selected), true);
    ui_icon_button(ui, UI_REMOVE, GLYPH_NONE, (Vector2){r.x + 448, r.y + 50}, 74, "Remove", ACT(ACT_REMOVE, g->selected), true);
    ui_icon_button(ui, UI_CANCEL, GLYPH_NONE, (Vector2){r.x + r.width - 8, r.y + 6}, 52, NULL, ACT(ACT_CLOSE, 0), true);
}

static const char *place_problem(PlaceResult result)
{
    switch (result) {
    case PLACE_OUTSIDE: return "Doesn't fit inside the town";
    case PLACE_OCCUPIED: return "Something is already there";
    case PLACE_PATH: return "A path is in the way";
    case PLACE_FULL: return "The town is full";
    case PLACE_INVALID: return "Can't be placed";
    case PLACE_PLANKS: return "Plots and trees need sand, not planks";
    case PLACE_OK: break;
    }
    return NULL;
}

static void place_bar(Ui *ui)
{
    const Game *g = ui->game;
    PlaceResult result = valid_kind(g->preview.kind)
        ? preview_result(g) : PLACE_INVALID;
    bool ok = result == PLACE_OK;
    bool new_pot = g->mode == STORY && g->preview.kind == FLOWER_POT && g->moving < 0;
    char title[96];
    bool restore = g->restore_lot && g->restore_lot < PRIZE_OFFER; // A prize may never have been in town.
    snprintf(title, sizeof title, "%s %s", g->moving >= 0 ? "Move" : restore ? "Restore" : "Place",
             kind_name(g->preview.kind));
    const char *line = !ok ? place_problem(result)
        : g->pinned ? "Looks good! Confirm to finish" : "Click a spot to pin it";
    if (g->mode == STORY) {
        if (!g->pinned && !g->over_world) {
            line = "Move the pointer over your land";
            ok = true;
        } else if (result == PLACE_OUTSIDE) {
            line = "Keep the whole building on your land";
        } else if (result == PLACE_OCCUPIED) {
            Footprint f = g->preview.kind == BOATING_SCHOOL ? (Footprint){CAMPUS_SIZE,CAMPUS_SIZE} :
                          oriented(footprints[g->preview.kind],g->preview_flipped);
            for (int y = 0; g->city && y < f.h; ++y)
                for (int x = 0; x < f.w; ++x) {
                    Cell c = {g->preview.x+x,g->preview.y+y};
                    if (!town_inside(c) && city_obstacle(g->city,c))
                        line = deck_debris(city_root_kind(g->city,c)) ? "Clear the crates and barrels here first" :
                                                                       "Clear the plants or rocks here first";
                }
            for (int i = 0; i < FIND_COUNT; ++i) {
                Cell c = find_cell(&g->day.finds.item[i]);
                if (town_inside(c) && c.x >= g->preview.x && c.x < g->preview.x+f.w &&
                    c.y >= g->preview.y && c.y < g->preview.y+f.h) {
                    line = i == FIND_CHEST ? "Collect the chest first (Esc, then T)" :
                                             "Pick up the driftwood first (Esc, then T)";
                }
            }
        } else if (ok) {
            int cost = g->preview.kind == GARDEN ? g->plot_cost : 0;
            if (orchard_kind(g->preview.kind)) cost = tree_defs[g->preview.kind-APPLE_TREE].price;
            int light = light_type(g->preview.kind);
            if (light >= 0) cost = light_prices[light];
            int duration = 0;
            for (int lot = 0; lot < LOT_COUNT; ++lot)
                if (lot_kinds[lot] == g->preview.kind && (!new_pot || lot == g->pot_offer)) {
                    cost = lot_prices[lot];
                    duration = build_ticks(lot);
                }
            const char *step = g->pinned ? "Confirm or pick another spot" : "Click to pin";
            line = g->moving >= 0 ? TextFormat("Free move  -  %s",step) :
                   g->restore_lot ? TextFormat("From storage  -  Free  -  %s",step) :
                   duration ? TextFormat("%d coins  -  %s  -  %s",cost,ui_countdown(duration),step) :
                   cost ? TextFormat("%d coins  -  %s",cost,step) : TextFormat("Free  -  %s",step);
        }
    }
    bool turn = catalog_rotatable(g->preview.kind);
    bool flip = catalog_flippable(g->preview.kind);
    if (g->mode == STORY && g->preview.kind == FESTIVAL_PENNANTS) {
        snprintf(title,sizeof title,"%s Festival Pennants #%u",g->pennant_selected ? "Move" : "Place",
                 (unsigned)pennant_key(g,g->pennant_moving));
        if (ok) line = g->pinned ? "Free  /  Confirm or pick another spot" : "Click to pin on a clear tile";
        else if (result == PLACE_OCCUPIED) line = "Leave room for doors and other buildings";
    } else if (g->mode == STORY && g->branch_preview) {
        Station station = g->branch_station;
        snprintf(title,sizeof title,"%s %s %d",g->branch_moving ? "Move" : "Place",chain_name(station),g->branch_number);
        if (!branch_preview_current(g)) {
            ok = false;
            line = "Check your coins and choose the shop again in City.";
        } else if (ok) line = g->branch_moving ? "Free move  /  Keep all orders and progress" :
            TextFormat("%d coins / %s / %s / %s",branch_price(station),
                       ui_countdown(ui_job_eta(g,branch_duration(station))),branch_capacity_label(station),
                       g->pinned ? "Confirm to build" : "Click to pin");
    } else if (g->mode == STORY && g->moving >= 0 &&
               (g->preview.kind == FLOWER_SHOP || g->preview.kind == PERFUME_SHOP)) {
        Station shop = g->preview.kind == FLOWER_SHOP ? FLORIST : PERFUMERY;
        if (city_second(g->city,shop)) snprintf(title,sizeof title,"Move %s 1",chain_name(shop));
    } else if (new_pot) {
        if (pot_offer_current(g))
            snprintf(title,sizeof title,"Place Flower Pot %d of %d",day_slots(&g->day,POTS)+1,
                     city_pot_limit(g->city,&g->day));
        else {
            ok = false;
            line = "Check your coins and choose a pot again in Build > Gifts.";
        }
    } else if (g->mode == STORY && g->preview.kind == FLOWER_POT) {
        snprintf(title,sizeof title,"Move Flower Pot %d",pot_number(g,g->moving));
    } else if (g->mode == STORY && g->preview.kind == GARDEN) {
        int number = g->moving >= 0 ? garden_number(g,g->moving) : g->plot_number;
        snprintf(title,sizeof title,"%s garden plot %d",g->moving >= 0 ? "Move" : "Place",number);
    }
    if (g->mode == STORY && civilian_house_kind(g->preview.kind)) {
        if (g->house_moving) {
            snprintf(title,sizeof title,"Move Civilian House");
            if (ok) line = "Free move  /  The resident keeps this house";
        } else if (ok) {
            line = TextFormat("%d coins  /  %s  /  %s",HOUSE_PRICE,ui_countdown(ui_job_eta(g,HOUSE_BUILD)),
                              g->pinned ? "Confirm to build" : "Click to pin");
        }
        if (result == PLACE_OCCUPIED) line = "Clear the lot and leave an open doorstep";
    }
    if (ok && g->mode == STORY && g->preview.kind == GARDEN && g->moving < 0 && !plot_offer_current(g)) {
        ok = false;
        line = "Check your coins and choose a plot again in Build.";
    }
    if (ok && placement_needs_work(g) && !city_work_slots(g->city,&g->day)) {
        ok = false;
        line = "2 / 2 jobs busy. Wait for a build or clear to finish.";
    }
    if (flip && !g->pinned && g->moving >= 0 && ok)
        line = turn ? "Turn in place or click a new spot" : "Flip in place or click a new spot";
    banner(ui, title, line, ok ? UI_KELP : UI_CORAL);
    float y = 636 - view_bounds().y;
    if (turn)
        ui_turn_buttons(ui, y, g->preview_flipped);
    else if (flip)
        ui_bar_button(ui, UI_BLUE, (Rectangle){558, y-35, 164, 70}, "Flip (F)", ACT(ACT_FLIP, 0), true);
    int spread = turn ? 326 : flip ? 160 : 74;
    ui_icon_button(ui, UI_CANCEL, GLYPH_NONE, (Vector2){640-spread, y}, 96, "Cancel", ACT(ACT_CLOSE, 0), true);
    int quote = g->mode == STORY && g->branch_preview ? branch_confirm_value(g) :
                g->mode == STORY && g->preview.kind == FESTIVAL_PENNANTS ? pennant_key(g,g->pennant_moving) :
                new_pot ? g->pot_offer : 0;
    ui_icon_button(ui, UI_TICK, GLYPH_NONE, (Vector2){640+spread, y-6}, 116, "Confirm",
                   ACT(ACT_CONFIRM, quote), ok && g->pinned);
}

static void roads_bar(Ui *ui)
{
    const Game *g = ui->game;
    banner(ui, g->mode == STORY ? "Asphalt   /   Free" : "Paths",
           g->erasing ? "Drag to erase  -  Middle drag pans"
                                   : "Left drag paints  -  Right drag erases", UI_PARCH);

    // Paint / erase segmented toggle.
    Rectangle view = view_bounds();
    if (g->mode == STORY && day_has_cleared(&g->day))
        ui_bar_button(ui,UI_BLUE,(Rectangle){553-view.x,603-view.y,225,72},"Clear (C)",ACT(ACT_BRUSH,0),true);
    Rectangle seg = {800-view.x, 600-view.y, 300, 84};
    ui_block(ui, seg);
    if (ui->draw) {
        DrawRectangleRounded((Rectangle){seg.x + 2, seg.y + 6, seg.width, seg.height}, 0.5f, 12, ColorAlpha(BLACK, 0.3f));
        DrawRectangleRounded(seg, 0.5f, 12, UI_BARK);
        DrawRectangleRoundedLinesEx(seg, 0.5f, 12, 3, UI_INK);
    }
    const char *labels[2] = {"Paint", "Erase"};
    UiImage icons[2] = {UI_PATH, UI_REMOVE};
    for (int i = 0; i < 2; i++) {
        Rectangle half = {seg.x + 8 + i * 146.0f, seg.y + 8, 138, seg.height - 16};
        bool active = (i == 1) == g->erasing;
        bool hover = ui_hover(ui, half);
        if (hover)
            ui->act = active ? ACT(ACT_BLOCK, 0) : ACT(ACT_ERASER, 0);
        if (ui->draw) {
            if (active) {
                DrawRectangleRounded(half, 0.5f, 12, (Color){38, 150, 168, 255});
                DrawRectangleRounded((Rectangle){half.x + 6, half.y + 4, half.width - 12, half.height * 0.4f}, 0.6f, 8, ColorAlpha(UI_AQUA, 0.45f));
                DrawRectangleRoundedLinesEx(half, 0.5f, 12, 3, UI_INK);
            } else if (hover) {
                DrawRectangleRounded(half, 0.5f, 12, ColorAlpha(UI_HONEY, 0.25f));
            }
        }
        Color tint = active || hover ? WHITE : (Color){190, 180, 170, 255};
        ui_image(ui, ui->art->ui[icons[i]], (Rectangle){half.x + 6, half.y + 6, 56, half.height - 12}, tint, true);
        ui_text(ui, title_font(ui), labels[i], (Vector2){half.x + 98, half.y + half.height / 2}, 28,
                active ? UI_CREAM : (Color){230, 210, 180, 255});
    }
    ui_icon_button(ui, UI_TICK, GLYPH_NONE, (Vector2){1196-view.x, 626-view.y}, 112, "Done", ACT(ACT_ROADS, 0), true);
}

/* ---------------------------------------------------------------- modal panels */

static void panel_frame(Ui *ui, Rectangle r, const char *title, bool close)
{
    ui_panel(ui, r);
    Font tf = title_font(ui);
    float ts = ui_fit(tf, title, 48, 320);
    float w = fmaxf(260, ui_measure(tf, title, ts).x + 90);
    Rectangle plank = {r.x + r.width / 2 - w / 2, r.y - 30, w, 72};
    ui_plank(ui, plank);
    ui_text(ui, tf, title, (Vector2){plank.x + w / 2, plank.y + 34}, ts, UI_CREAM);
    if (close)
        ui_icon_button(ui, UI_CANCEL, GLYPH_NONE, (Vector2){r.x + r.width - 12, r.y + 12}, 78, NULL, ACT(ACT_CLOSE, 0), true);
}

static void inset(const Ui *ui, Rectangle r, Color fill)
{
    if (!ui->draw)
        return;
    DrawRectangleRounded(r, 0.16f, 8, fill);
    DrawRectangleRoundedLinesEx(r, 0.16f, 8, 3, ColorAlpha(UI_INK, 0.8f));
}

static void build_card(Ui *ui, Rectangle r, int kind)
{
    bool hover = ui_hover(ui, r);
    if (hover)
        ui->act = ACT(ACT_PICK, kind);
    if (!ui->draw)
        return;
    Rectangle c = r;
    if (hover)
        c.y -= ui->game->pressed ? 0 : 4;
    DrawRectangleRounded((Rectangle){r.x + 2, r.y + 7, r.width, r.height}, 0.12f, 8, ColorAlpha(BLACK, 0.28f));
    DrawRectangleRounded(c, 0.12f, 8, hover ? (Color){255, 252, 236, 255} : UI_PARCH);
    // Soft sea-blue stage behind the art.
    Rectangle stage = {c.x + 10, c.y + 10, c.width - 20, 132};
    DrawRectangleRounded(stage, 0.14f, 8, hover ? (Color){176, 236, 240, 255} : (Color){196, 232, 236, 255});
    DrawEllipse((int)(stage.x + stage.width / 2), (int)(stage.y + stage.height - 14), stage.width * 0.32f, 10,
                ColorAlpha(UI_SEA, 0.18f));
    DrawRectangleRoundedLinesEx(c, 0.12f, 8, hover ? 5 : 3, hover ? (Color){38, 170, 190, 255} : UI_TEAK);

    Texture2D t = ui->art->objects[kind];
    ui_image(ui, t, (Rectangle){stage.x + 8, stage.y + 6, stage.width - 16, stage.height - 14}, WHITE, false);
    if (t.id == 0) {
        Font bf = body_font(ui);
        ui_text(ui, bf, "?", (Vector2){stage.x + stage.width / 2, stage.y + stage.height / 2}, 48, UI_CREAM);
    }

    Font bf = body_font(ui);
    const char *name = kind_name(kind);
    float ns = ui_fit(bf, name, 27, c.width - 20);
    Vector2 m = ui_measure(bf, name, ns);
    DrawTextEx(bf, name, (Vector2){roundf(c.x + c.width / 2 - m.x / 2), roundf(c.y + 162 - m.y / 2)}, ns, ns * 0.02f, UI_INK);

    char size[16];
    snprintf(size, sizeof size, "%dx%d", footprints[kind].w, footprints[kind].h);
    ui_key_chip(ui, size, (Vector2){c.x + c.width - 34, c.y + 24}, 30);
}

// Eight cards to a sheet, one season after the other.
static void season_cards(Ui *ui, Rectangle first, float stride_x, float stride_y)
{
    const int all = season_first(season_count);
    int sheet = ui->game->season_sheet, season = 0;
    if (sheet < 0 || sheet >= all) sheet = 0;
    while (sheet >= season_first(season+1)) ++season;
    const SeasonPage *page = &season_pages[season];
    const int from = (sheet-season_first(season))*ORIGINAL_TAB_SIZE;
    for (int i = 0; i < ORIGINAL_TAB_SIZE && from+i < page->count; ++i) {
        int row = i/4*4, cards = page->count-from-row;
        Rectangle c = first;
        c.x += (i-row+(cards < 4 ? (4-cards)*.5f : 0))*stride_x;
        c.y += i/4*stride_y;
        build_card(ui, c, page->kinds[from+i]);
    }

    ui_bar_button(ui, UI_BLUE, (Rectangle){146,635,158,50}, "Previous", ACT(ACT_SEASON_SHEET, sheet-1), sheet > 0);
    ui_bar_button(ui, UI_BLUE, (Rectangle){976,635,158,50}, "Next", ACT(ACT_SEASON_SHEET, sheet+1), sheet < all-1);
    float width = fminf(238, (660-12.f*(season_count-1))/season_count);
    for (int i = 0; i < season_count; ++i) {
        char name[48];
        int sheets = season_sheets(i);
        if (i == season && sheets > 1)
            snprintf(name, sizeof name, "%s  %d / %d", season_pages[i].name, sheet-season_first(i)+1, sheets);
        else snprintf(name, sizeof name, "%s", season_pages[i].name);
        ui_bar_button(ui, i == season ? UI_BLUE : UI_PLANK,
                      (Rectangle){640+(i-.5f*season_count)*(width+12)+6,635,width,50}, name,
                      i == season ? ACT(ACT_BLOCK, 0) : ACT(ACT_SEASON_SHEET, season_first(i)), true);
    }
}

static void build_panel(Ui *ui)
{
    const Game *g = ui->game;
    int tab = g->tab < 0 ? 0 : g->tab >= TAB_COUNT ? TAB_COUNT - 1 : g->tab;
    bool decor = tab == DECOR_TAB || tab == LANDMARKS_TAB || tab == BEACH_TAB;
    bool paged = decor || tab == SEASONS_TAB;
    Rectangle r = {120, 72, 1040, paged ? 630 : 610};
    ui_block(ui, r);
    panel_frame(ui, r, "Build", true);

    // Keep the six main tabs fixed; extra decor pages and sheets live below the cards.
    enum { MAIN_TABS = NIGHT_TAB + 2 };
    float tw = 146, gap = 14, x0 = 640 - (MAIN_TABS * tw + (MAIN_TABS - 1) * gap) / 2;
    for (int j = 0; j < MAIN_TABS; j++) {
        int i = j <= NIGHT_TAB ? j : SEASONS_TAB;
        Rectangle t = {x0 + j * (tw + gap), 132, tw, 58};
        const char *name = tab_names[i] ? tab_names[i] : "";
        if (i == tab || (i == DECOR_TAB && decor)) {
            ui_block(ui, t);
            if (ui->draw) {
                Rectangle glow = {t.x - 4, t.y - 4, t.width + 8, t.height + 8};
                DrawRectangleRounded(glow, 0.5f, 10, ColorAlpha(UI_HONEY, 0.9f));
            }
            ui_bar_button(ui, UI_BLUE, t, name, ACT(i == tab ? ACT_BLOCK : ACT_TAB, i), true);
        } else {
            ui_bar_button(ui, UI_PLANK, t, name, ACT(ACT_TAB, i), true);
        }
    }

    // The Homes page has five cards along the bottom, within the same inset.
    float cw = 222, ch = 196, cg = 20, rg = 18;
    float gx = 640 - (4 * cw + 3 * cg) / 2, gy = paged ? 207 : 214;
    inset(ui, (Rectangle){gx - 14, gy - 12, 4 * cw + 3 * cg + 28, 2 * ch + rg + 30}, (Color){150, 84, 36, 120});
    for (int i = 0; i < TAB_SIZE; i++) {
        int kind = catalog_item(tab,i);
        if (kind == CIVILIAN_HOME) kind = sandbox_house_kind(&g->town);
        if (!valid_kind(kind))
            continue;
        Rectangle c = {gx + (i % 4) * (cw + cg), gy + (float)(i / 4) * (ch + rg), cw, ch};
        if (tab == 0 && i >= 4) {
            c.width = (4*cw-cg)/5;
            c.x = gx + (i-4)*(c.width+cg);
            c.y = gy + ch + rg;
        }
        if (i >= 4 && tab == LANDMARKS_TAB) c.x += (cw + cg) / 2;
        if (i >= 4 && tab == BEACH_TAB) c.x += cw + cg;
        build_card(ui, c, kind);
    }
    if (tab == SEASONS_TAB) season_cards(ui, (Rectangle){gx, gy, cw, ch}, cw + cg, ch + rg);
    if (decor) {
        static const int pages[] = {DECOR_TAB, LANDMARKS_TAB, BEACH_TAB};
        for (int i = 0; i < 3; ++i) {
            bool active = tab == pages[i];
            ui_bar_button(ui, active ? UI_BLUE : UI_PLANK, (Rectangle){271+250*i,635,238,50},
                          i ? tab_names[pages[i]] : "Classics",
                          ACT(active ? ACT_BLOCK : ACT_TAB, pages[i]), true);
        }
    }
}

static void toggle_row(Ui *ui, Rectangle r, UiImage icon, UiGlyph glyph, const char *label, bool on, ActionType type)
{
    bool hover = ui_hover(ui, r);
    if (hover)
        ui->act = ACT(type, 0);
    inset(ui, r, hover ? (Color){255, 244, 214, 255} : (Color){255, 236, 196, 235});
    if (glyph != GLYPH_NONE) {
        ui_image(ui, ui->art->ui[UI_ROUND], (Rectangle){r.x + 10, r.y + 6, r.height - 12, r.height - 12}, WHITE, true);
        ui_glyph(ui, glyph, (Vector2){r.x + 10 + (r.height - 12) / 2, r.y + r.height / 2}, (r.height - 12) * 0.5f);
    } else {
        Rectangle box = {r.x + 10, r.y + 6, r.height - 12, r.height - 12};
        ui_image(ui, ui->art->ui[UI_ROUND], box, WHITE, true);
        ui_image(ui, ui->art->ui[icon], (Rectangle){box.x + 9, box.y + 9, box.width - 18, box.height - 18}, WHITE, false);
    }
    if (ui->draw) {
        Font tf = title_font(ui);
        Vector2 m = ui_measure(tf, label, 32);
        DrawTextEx(tf, label, (Vector2){r.x + r.height + 12, roundf(r.y + r.height / 2 - m.y / 2)}, 32, 0.64f, UI_BARK);
    }
    ui_switch(ui, (Rectangle){r.x + r.width - 104, r.y + 12, 88, r.height - 24}, on);
}

static void pause_panel(Ui *ui)
{
    const Game *g = ui->game;
    Rectangle r = {400, 92, 480, 580};
    ui_block(ui, r);
    panel_frame(ui, r, "Paused", true);
    ui_icon_button(ui, UI_OPTIONS, GLYPH_NONE, (Vector2){412, 104}, 78,
                   "Settings", ACT(ACT_SOUND, 0), true);
    float x = r.x + 50, w = r.width - 100, h = 66, y = r.y + 70, step = h + 14;
    ui_bar_button(ui, UI_GREEN, (Rectangle){x, y, w, h}, "Resume", ACT(ACT_CLOSE, 0), true);
    toggle_row(ui, (Rectangle){x, y + step, w, h}, UI_ROUND, GLYPH_GRID, "Grid", g->grid, ACT_GRID);
    toggle_row(ui, (Rectangle){x, y + step * 2, w, h}, UI_BUBBLE, GLYPH_NONE, "Bubbles", g->bubbles, ACT_BUBBLES);
    ui_bar_button(ui, UI_BLUE, (Rectangle){x, y + step * 3, w, h}, "Help & Controls", ACT(ACT_HELP, 0), true);
    ui_bar_button(ui, UI_BLUE, (Rectangle){x, y + step * 4, w, h}, "Switch town", ACT(ACT_TITLE, 0), true);
    if (g->mode == SANDBOX)
        ui_bar_button(ui, UI_RED, (Rectangle){x,y+step*5+6,204,h-8}, "Reset layout", ACT(ACT_RESET,0),true);
    else ui_bar_button(ui,UI_BLUE,(Rectangle){x,y+step*5+6,204,h-8},"Movies (V)",ACT(ACT_FILMS,0),true);
    ui_bar_button(ui, UI_PLANK, (Rectangle){x+220,y+step*5+6,160,h-8}, "Quit", ACT(ACT_QUIT, 0), true);
}

static void fullscreen_row(Ui *ui)
{
    const Game *g = ui->game;
    Rectangle row = {266, 149, 748, 70};
    bool hover = ui_hover(ui, row);
    if (hover) ui->act = ACT(ACT_FULLSCREEN, 0);
    if (!ui->draw) return;

    inset(ui, row, hover ? (Color){215, 251, 250, 255} : (Color){176, 236, 240, 255});
    ui_key_chip(ui, "F11", (Vector2){306, 184}, 34);
    ui_text_left(ui, title_font(ui), "Fullscreen", (Vector2){346, 167}, 34, UI_BARK);
    if (g->display_width > 0 && g->display_height > 0) {
        const char *resolution = TextFormat("Resolution: %d × %d", g->display_width, g->display_height);
        Font font = body_font(ui);
        float size = ui_fit(font, resolution, 30, 340);
        Vector2 m = ui_measure(font, resolution, size);
        ui_text_left(ui, font, resolution, (Vector2){700 - m.x / 2, 184 - m.y / 2}, size, UI_SEA);
    }
    ui_switch(ui, (Rectangle){906, 163, 88, 42}, g->fullscreen);
}

static void sound_panel(Ui *ui)
{
    static const char *const labels[MIX_COUNT] = {
        [MIX_MUSIC] = "Music", [MIX_AMBIENCE] = "Ambience",
        [MIX_EFFECTS] = "Effects", [MIX_MOVIE] = "Movie"
    };
    const AudioSettings *sound = &ui->game->sound;
    Font font = title_font(ui);
    bool pending = ui->game->sound_unsaved;
    panel_frame(ui, (Rectangle){224, 88, 832, 584}, pending ? "Sound not saved" : "Settings", true);
    fullscreen_row(ui);
    for (int i = 0; i < MIX_COUNT; ++i) {
        float y = 270 + i * 80;
        int level = sound->level[i];
        inset(ui, (Rectangle){266, y - 35, 748, 70}, UI_PARCH);
        if (ui->draw) {
            bool off = sound->muted || !level;
            UiImage icon = i == MIX_MUSIC ? (off ? UI_MUSIC_OFF : UI_MUSIC_ON)
                                          : (off ? UI_SOUND_OFF : UI_SOUND_ON);
            ui_image(ui, ui->art->ui[icon], (Rectangle){280, y - 26, 52, 52}, WHITE, false);
            ui_text_left(ui, font, labels[i], (Vector2){346, y - 17}, 34, UI_BARK);

            DrawRectangleRounded((Rectangle){588, y - 15, 224, 30}, 1, 12, UI_SEA);
            if (level > 0) {
                Rectangle fill = {592, y - 11, 216 * level / 100.0f, 22};
                DrawRectangleRounded(fill, 1, 12, sound->muted ? LIGHTGRAY : UI_AQUA);
                fill.height = 8;
                DrawRectangleRounded(fill, 1, 12, ColorAlpha(WHITE, 0.45f));
            }
            char percent[12];
            snprintf(percent, sizeof percent, "%d%%", level);
            ui_text(ui, font, percent, (Vector2){950, y}, 34, UI_CREAM);
        }
        ui_icon_button(ui, UI_ROUND, GLYPH_MINUS, (Vector2){540, y}, 60, NULL,
                       ACT(ACT_QUIETER, i), level > 0);
        ui_icon_button(ui, UI_ROUND, GLYPH_PLUS, (Vector2){860, y}, 60, NULL,
                       ACT(ACT_LOUDER, i), level < 100);
    }
    ui_bar_button(ui, sound->muted ? UI_RED : UI_BLUE, (Rectangle){266, 564, 350, 72},
                  sound->muted ? "Unmute all" : "Mute all", ACT(ACT_MUTE, 0), true);
    ui_key_chip(ui, "M", (Vector2){566, 598}, 36);
    if (pending)
        ui_bar_button(ui, UI_GREEN, (Rectangle){638, 564, 194, 72}, "Retry save", ACT(ACT_RETRY_SAVE, 0), true);
    Rectangle back = pending ? (Rectangle){848, 564, 166, 72} : (Rectangle){664, 564, 350, 72};
    ui_bar_button(ui, pending ? UI_BLUE : UI_GREEN, back, "Back", ACT(ACT_CLOSE, 0), true);
}

static void sound_error_panel(Ui *ui)
{
    bool discard = ui->game->confirm_discard;
    panel_frame(ui,(Rectangle){292,185,696,350},discard ? "Discard changes?" : "Sound not saved",false);
    if (ui->draw) {
        const char *a = discard ? "Quit without saving sound settings?" : "Couldn't save your sound settings.";
        const char *b = discard ? "Your last sound changes will be lost." :
                                  "Check the save folder or close other game windows.";
        inset(ui,(Rectangle){333,255,614,122},UI_SEA);
        ui_text(ui,title_font(ui),a,(Vector2){640,294},ui_fit(title_font(ui),a,32,570),UI_HONEY);
        ui_text(ui,body_font(ui),b,(Vector2){640,339},ui_fit(body_font(ui),b,27,570),UI_CREAM);
    }
    Rectangle left = {331,411,300,68}, right = {649,411,300,68};
    if (discard) {
        ui_bar_button(ui,UI_RED,left,"Quit and discard",ACT(ACT_DISCARD_QUIT,1),true);
        ui_bar_button(ui,UI_BLUE,right,"Go back",ACT(ACT_CLOSE,0),true);
    } else {
        ui_bar_button(ui,UI_GREEN,left,"Retry and quit",ACT(ACT_RETRY_SAVE,0),true);
        ui_bar_button(ui,UI_PLANK,right,"Quit without saving",ACT(ACT_DISCARD_QUIT,0),true);
    }
}

static void save_error_panel(Ui *ui)
{
    const Game *g = ui->game;
    bool conflict = story_save_conflict(g);
    bool discard = g->confirm_discard;
    ActionType action = g->save_switch ? ACT_DISCARD_SWITCH : ACT_DISCARD_QUIT;
    Rectangle frame = {292,151,696,429};
    const char *title = discard ? (g->save_switch ? "Switch without saving?" : "Quit without saving?") :
                        conflict ? "Town slot changed" : "Couldn't save";
    panel_frame(ui,frame,title,false);
    if (ui->draw) {
        const char *name = g->mode == STORY ? g->day.name : "Sandbox";
        bool busy = g->mode == STORY && city_slot_busy(g->city);
        bool lock_error = g->mode == STORY && city_slot_lock_error(g->city);
        const char *a = discard ? "Unsaved changes to this town will be lost." :
                        conflict ? "This window's edits can't be saved." :
                        busy ? "Another window is saving this town." :
                        lock_error ? "Couldn't lock this town." :
                                     "Your changes are still in this window.";
        const char *b = conflict ? "Another window changed or deleted this town." :
                        discard ? "You can go back and try saving again." :
                        busy ? "Wait a moment, then try saving again." :
                        lock_error ? "Check access to the save folder and .lck file." :
                                     "Check disk space and access to the save folder.";
        inset(ui,(Rectangle){333,219,614,150},UI_SEA);
        ui_text(ui,title_font(ui),name,(Vector2){640,248},ui_fit(title_font(ui),name,35,568),UI_HONEY);
        ui_text(ui,body_font(ui),a,(Vector2){640,297},ui_fit(body_font(ui),a,28,578),UI_CREAM);
        ui_text(ui,body_font(ui),b,(Vector2){640,333},ui_fit(body_font(ui),b,26,578),UI_CREAM);
    }
    Rectangle left = {331,391,300,68}, right = {649,391,300,68};
    if (discard) {
        ui_bar_button(ui,UI_RED,left,g->save_switch ? "Discard and switch" : "Quit and discard",
                      ACT(action,1),true);
        ui_bar_button(ui,UI_BLUE,right,"Go back",ACT(ACT_CLOSE,0),true);
    } else {
        ui_bar_button(ui,UI_BLUE,left,"Go back",ACT(ACT_CLOSE,0),true);
        if (conflict) {
            ui_bar_button(ui,UI_PLANK,right,g->save_switch ? "Switch without saving" : "Quit without saving",
                          ACT(action,0),true);
            return;
        }
        ui_bar_button(ui,UI_GREEN,right,g->save_switch ? "Save and switch" : "Save and quit",
                      ACT(ACT_RETRY_SAVE,0),true);
        if (!g->save_switch)
            ui_bar_button(ui,UI_PLANK,(Rectangle){472,478,336,62},"Quit without saving",
                          ACT(ACT_DISCARD_QUIT,0),true);
    }
}

static void brush_bar(Ui *ui)
{
    const Game *g = ui->game;
    Rectangle v = view_bounds();
    banner(ui,"Clear scenery","Drag to select   /   Middle drag to pan",UI_CREAM);
    Rectangle hud = {338,601-v.y,498,71};
    ui_block(ui,hud);
    if (ui->draw) {
        inset(ui,hud,UI_SEA);
        int slots = brush_slots(g);
        const char *price = g->brush.count ? TextFormat("%d selected    /    %d coins",
                                                        g->brush.count,g->brush.cost) :
                            slots ? TextFormat("Select up to %d %s",slots,slots == 1 ? "piece" : "pieces") :
                            city_work_slots(g->city,&g->day) ? "Collect a clearing star first" : "2 / 2 jobs busy";
        ui_text(ui,title_font(ui),price,(Vector2){587,hud.y+35},27,UI_CREAM);
    }
    if (day_built(&g->day,PINEAPPLE_LOT))
        ui_bar_button(ui,UI_BLUE,(Rectangle){870-v.x,hud.y,224,70},"Asphalt (R)",ACT(ACT_ROADS,0),true);
    ui_icon_button(ui,UI_TICK,GLYPH_NONE,(Vector2){1196-v.x,626-v.y},110,"Done",ACT(ACT_BRUSH,0),true);
}

static void brush_panel(Ui *ui)
{
    const Game *g = ui->game;
    int amount = g->brush.cost, count = g->brush.count;
    bool enough = amount <= g->day.kitchen.coins;
    int slots = brush_slots(g);
    panel_frame(ui,(Rectangle){299,186,682,355},"Clear scenery?",false);
    if (ui->draw) {
        inset(ui,(Rectangle){336,249,608,148},UI_SEA);
        const char *title = TextFormat("%d %s   /   %d coins",count,count == 1 ? "piece" : "pieces",amount);
        const char *hint = count > slots ? "Wait for a job to finish, then try again." :
                           "Building and clearing share two jobs.";
        ui_text(ui,title_font(ui),title,(Vector2){640,278},32,UI_HONEY);
        ui_text(ui,body_font(ui),hint,(Vector2){640,323},24,UI_CREAM);
        const char *wallet = enough ? TextFormat("After clearing: %d coins",g->day.kitchen.coins-amount)
                                    : TextFormat("Need %d more coins",amount-g->day.kitchen.coins);
        ui_text(ui,body_font(ui),wallet,(Vector2){640,363},26,enough ? UI_AQUA : UI_CORAL);
    }
    ui_bar_button(ui,UI_BLUE,(Rectangle){337,418,234,72},"Cancel",ACT(ACT_CLOSE,0),true);
    ui_bar_button(ui,UI_GREEN,(Rectangle){587,418,356,72},TextFormat("Spend %d coins",amount),
                  ACT(ACT_BRUSH_APPLY,0),enough && count > 0 && count <= slots);
}

static void reset_panel(Ui *ui)
{
    Rectangle r = {370, 196, 540, 330};
    ui_block(ui, r);
    panel_frame(ui, r, "Reset layout?", false);
    Font bf = body_font(ui);
    const char *a = "Your town goes back to the", *b = "starter layout. This can't be undone.";
    if (ui->draw)
        for (int i = 0; i < 2; i++) {
            const char *t = i ? b : a;
            float ts = ui_fit(bf, t, 32, r.width - 70);
            Vector2 m = ui_measure(bf, t, ts);
            DrawTextEx(bf, t, (Vector2){roundf(640 - m.x / 2), roundf(r.y + 100 + i * 42 - m.y / 2)}, ts, ts * 0.02f, UI_BARK);
        }
    ui_bar_button(ui, UI_BLUE, (Rectangle){r.x + 50, r.y + 214, 200, 70}, "Cancel", ACT(ACT_CLOSE, 0), true);
    ui_bar_button(ui, UI_RED, (Rectangle){r.x + r.width - 250, r.y + 214, 200, 70}, "Reset", ACT(ACT_RESET_YES, 0), true);
}

typedef struct { const char *keys, *what; } Control;

static void help_column(Ui *ui, const Control *rows, int count, float x, float y)
{
    Font bf = body_font(ui);
    for (int i = 0; i < count; i++) {
        float ry = y + i * (count == 8 ? 49.f : 52.f);
        inset(ui, (Rectangle){x, ry, 412, 44}, i % 2 ? (Color){255, 236, 196, 200} : (Color){255, 244, 216, 220});
        float ks = 26;
        float kw = ui_measure(bf, rows[i].keys, ks * 0.72f).x + 18;
        ui_key_chip(ui, rows[i].keys, (Vector2){x + 14 + kw / 2, ry + 21}, ks);
        if (ui->draw) {
            float ds = ui_fit(bf, rows[i].what, 25, 412 - kw - 44);
            Vector2 m = ui_measure(bf, rows[i].what, ds);
            DrawTextEx(bf, rows[i].what, (Vector2){x + kw + 32, roundf(ry + 22 - m.y / 2)}, ds, ds * 0.02f, UI_BARK);
        }
    }
}

static void help_panel(Ui *ui)
{
    static const Control town[] = {
        {"Click", "Select a building"}, {"Drag", "Pan the town"}, {"Wheel", "Zoom in and out"},
        {"WASD / Arrows", "Move the camera"}, {"F / Shift+F", "Turn right / left or flip decor"},
        {"Home", "Recenter the view"}, {"F11 / M", "Fullscreen / mute"},
        {"Esc", "Back or close"},
    };
    static const Control edit[] = {
        {"B", "Open the build menu"}, {"Click", "Pin a plot"}, {"Enter", "Confirm placement"},
        {"R", "Paths tool"}, {"L / R drag", "Paint / erase paths"}, {"Middle", "Drag to pan"},
        {"G  Ctrl+Z", "Grid, undo"},
    };
    static const Control play[] = {
        {"Q / V","Tasks / movie collection"}, {"B / E","Build / move a building"}, {"L / R / C","Land / roads / clear scenery"},
        {"Click / Enter","Pin / confirm placement"}, {"Drag","Meal onto a neighbor"},
        {"I / O / T","Pantry / wishes / town finds"}, {"Space","Change game speed"},
        {"Shift-click","Fill slots / collect all"},
    };
    Rectangle r = {180, 70, 920, 600};
    ui_block(ui, r);
    panel_frame(ui, r, "Controls", true);
    Font tf = title_font(ui);
    float left = r.x + 36, right = r.x + r.width / 2 + 12;
    ui_text(ui, tf, "Town", (Vector2){left + 206, r.y + 72}, 32, UI_CREAM);
    ui_text(ui, tf, ui->game->mode == STORY ? "Town life" : "Building",
            (Vector2){right + 206, r.y + 72}, 32, UI_CREAM);
    help_column(ui, town, 8, left, r.y + 104);
    if (ui->game->mode == STORY) help_column(ui,play,8,right,r.y+104);
    else help_column(ui,edit,7,right,r.y+104);
    ui_bar_button(ui, UI_GREEN, (Rectangle){640 - 110, r.y + r.height - 92, 220, 68}, "Got it", ACT(ACT_CLOSE, 0), true);
}

/* ---------------------------------------------------------------- messages */

static void fitted_toast(Ui *ui, float y, float width)
{
    const Game *g = ui->game;
    if (g->message_time <= 0 || !g->message[0]) return;
    if (!ui->draw && g->panel != NO_PANEL) return;
    Font bf = body_font(ui);
    float ts = ui_fit(bf, g->message, 28, width);
    Vector2 m = ui_measure(bf, g->message, ts);
    Rectangle r = {640 - m.x / 2 - TOAST_PAD, y, m.x + 2*TOAST_PAD, m.y + 20};
    bool wrap = false;
    if (g->panel == NO_PANEL && g->level_ticks && g->focus_hint && g->activity_open) {
        // Keep the pinned menu still. Fit only its hint on the wider side
        // of the second line, leaving room for both outlines.
        Rectangle b = g->activity_box;
        const float gap = 9;
        Rectangle menu = {b.x-gap,b.y-gap,b.width+2*gap,b.height+2*gap};
        if (CheckCollisionRecs(r,menu)) {
            Rectangle area = level_notice_box(true);
            float left = menu.x-area.x, right = area.x+area.width-(menu.x+menu.width);
            float space = fmaxf(left,right);
            r.width = fminf(r.width,space);
            r.x = (left > right ? area.x : menu.x+menu.width)+(space-r.width)/2;
            ts = ui_fit(bf,g->message,ts,r.width-2*TOAST_PAD);
            wrap = ts < 18;
            r.height = wrap ? 48 : ts+20;
        }
    }
    ui_block_notice(ui,r,2.5f);
    if (!ui->draw) return;
    float a = fminf(1.0f, g->message_time / 0.4f);
    DrawRectangleRounded((Rectangle){r.x, r.y + 4, r.width, r.height}, 1.0f, 12, ColorAlpha(BLACK, 0.25f * a));
    DrawRectangleRounded(r, 1.0f, 12, ColorAlpha(UI_SEA, 0.86f * a));
    DrawRectangleRoundedLinesEx(r, 1.0f, 12, 2.5f, ColorAlpha(UI_AQUA, 0.7f * a));
    if (wrap)
        ui_sentence(ui,g->message,(Rectangle){r.x+TOAST_PAD,r.y,r.width-2*TOAST_PAD,r.height},20,ColorAlpha(UI_CREAM,a));
    else
        DrawTextEx(bf, g->message, (Vector2){roundf(r.x+TOAST_PAD), roundf(r.y + 10)}, ts, ts * 0.02f, ColorAlpha(UI_CREAM, a));
}

static void toast(Ui *ui, float y)
{
    fitted_toast(ui,y,TOAST_TEXT);
}

// What he says about his special wish. A click finds him.
static void special_wish(Ui *ui, int who, bool compact)
{
    const Game *g = ui->game;
    int outfit = outfit_worn(&g->day,who);
    const OutfitWish *wish = outfit_wish(outfit);
    if (!wish || !g->day.usual_wish[who]) return;
    Rectangle board = discovery_box(compact);
    bool hover = ui_hover(ui,board);
    ui_block(ui,board);
    if (hover) ui->act = (Action){ACT_RESIDENT,who};
    if (!ui->draw) return;
    if (compact) board = (Rectangle){board.x+4,board.y+4,board.width-8,board.height-8};
    DrawRectangleRounded(board,.54f,12,UI_SEA);
    DrawRectangleRoundedLinesEx(board,.54f,12,4,hover ? WHITE : UI_HONEY);
    float r = compact ? 24 : 33;
    Vector2 p = {board.x+r+(compact ? 10 : 16),board.y+board.height/2};
    DrawCircleV(p,r+2,(Color){22,87,117,255});
    outfit_icon(ui,who,outfit,(Rectangle){p.x-r,p.y-r,2*r,2*r-3},WHITE);
    float left = p.x+r+10;
    ui_sentence(ui,wish->line,(Rectangle){left,board.y,board.x+board.width-18-left,board.height},compact ? 17 : 21,WHITE);
}

static void discovery(Ui *ui, bool compact)
{
    const Game *g = ui->game;
    if (g->discovery_ticks <= 0 || g->tool != BROWSE || g->drag_food >= 0) return;
    if (g->activity_open && (g->new_outfit || g->special_wish)) return;
    if (g->special_wish) {
        special_wish(ui,g->special_wish-1,compact);
        return;
    }
    Rectangle board = discovery_box(compact);
    ui_block(ui,board);
    bool hover = g->new_outfit && ui_hover(ui,board);
    if (hover) ui->act = (Action){ACT_OUTFITS,outfit_defs[g->new_outfit-1].who};
    if (!ui->draw) return;
    int food = g->discovery;
    const Recipe *recipe = &recipes[food];
    const OutfitDef *outfit = g->new_outfit ? &outfit_defs[g->new_outfit-1] : NULL;
    const char *place = recipe->station == OVEN ? "Bakery" : "Krusty Krab";
    // Keep the outline inside the smaller reservation. The bottom edge
    // stays above the same worker controls in either layout.
    if (compact) board = (Rectangle){board.x+4,board.y+4,board.width-8,board.height-8};
    DrawRectangleRounded(board,.54f,12,UI_SEA);
    DrawRectangleRoundedLinesEx(board,.54f,12,4,hover ? WHITE : UI_HONEY);
    int x = compact ? 504 : 444, y = compact ? 561 : 554, r = compact ? 23 : 32;
    DrawCircle(x,y,r+2,outfit ? (Color){22,87,117,255} : UI_PARCH);
    if (outfit) outfit_portrait(ui,outfit->who,g->new_outfit-1,(Rectangle){x-r,y-r,2*r,2*r},WHITE);
    else ui_image(ui,ui->art->food[food],(Rectangle){x-r,y-r,2*r,2*r},WHITE,true);
    const char *title = outfit ? outfit->name : TextFormat("Learned: %s",recipe->name);
    const char *line = outfit ? "New outfit! Click here to try it on." : TextFormat("Make it at the %s",place);
    ui_text(ui,ui->art->title,title,compact ? (Vector2){664,548} : (Vector2){676,537},
            compact ? ui_fit(ui->art->title,title,26,252) : 32,UI_HONEY);
    ui_text(ui,ui->art->body,line,compact ? (Vector2){664,574} : (Vector2){676,571},
            compact ? ui_fit(ui->art->body,line,21,252) : 24,WHITE);
}

/* ---------------------------------------------------------------- entry point */

Action menus(const Game *game, const Art *art, bool draw)
{
    Ui ui = {game, art, draw, game->panel == NO_PANEL, ACT(ACT_NONE, 0)};

    if (game->panel == TITLE_PANEL || game->panel == NAME_PANEL || game->panel == DELETE_PANEL ||
        game->panel == SOUND_ERROR_PANEL ||
        (game->panel == SOUND_PANEL && game->sound_return == TITLE_PANEL)) {
        ui.live = true;
        ui.act = ACT(ACT_BLOCK,0);
        title_screen(&ui);
        if (game->panel == SOUND_ERROR_PANEL) {
            ui_dim(&ui);
            sound_error_panel(&ui);
        } else if (game->panel == SOUND_PANEL) {
            ui_dim(&ui);
            sound_panel(&ui);
        }
        toast(&ui,10);
        return ui.act;
    }
    if (game->panel == LAND_PANEL && game->city) {
        ui.live = true;
        ui.act = ACT(ACT_CITY_PICK,0);
        land_panel(&ui);
        toast(&ui,view_bounds().y+105);
        return ui.act;
    }
    if (game->panel == DESTINATION_PANEL) {
        ui.live = true;
        destination_panel(&ui);
        pickup_effects(&ui);
        float top = view_bounds().y;
        level_banner(&ui,top+140);
        toast(&ui,top+(game->level_ticks ? 181 : 101));
        if (lagoon_tray(game) && game->drag_food >= 0) meal_overlay(&ui);
        return ui.act;
    }
    if (game->panel == TALK_PANEL) {
        ui.live = true;
        ui.act = ACT(ACT_BLOCK,0);
        dialogue_panel(&ui);
        pickup_effects(&ui);
        level_banner(&ui,55);
        toast(&ui,game->level_ticks ? 106 : 22);
        return ui.act;
    }
    PickupHud hud = {.toast_text=TOAST_TEXT};
    if (game->mode == STORY) {
        if (game->panel == CLEAR_PANEL && game->cake.preview) {
            ui.live = true;
            ui.act = ACT(ACT_BLOCK,0);
            cake_preview(&ui);
            return ui.act;
        }
        if (draw && game->clock.ticks < game->cake.until) cake_burst(&ui);
        finds_map(&ui);
        if (game->tool == BROWSE) {
            hud = story_hud(&ui);
            finds_button(&ui);
            season_button(&ui);
        }
    }
    town_sign(&ui);
    camera_cluster(&ui);
    switch (game->tool) {
    case BROWSE:
        if (game->mode == STORY) break;
        edit_cluster(&ui);
        build_cluster(&ui);
        selection_plaque(&ui);
        break;
    case PLACE:
        if (game->mode == SANDBOX) edit_cluster(&ui);
        place_bar(&ui);
        break;
    case RELOCATE: {
        int kind = game->hovered >= 0 && game->hovered < game->town.count
                 ? game->town.objects[game->hovered].kind : -1;
        banner(&ui, valid_kind(kind) ? kind_name(kind) : "Move a building",
               kind < 0 ? "Click to move or hover and press F to turn" :
               catalog_rotatable(kind) ? "Click to move  -  Shift+F left  /  F right" :
               catalog_flippable(kind) ? "Click to move or press F to flip" : "Click to move", UI_PARCH);
        float bottom = -view_bounds().y;
        ui_bar_button(&ui, UI_BLUE, (Rectangle){479,610+bottom,228,70}, "From list", ACT(ACT_LIST,0), true);
        ui_icon_button(&ui, UI_CANCEL, GLYPH_NONE, (Vector2){770,635+bottom}, 94, "Cancel", ACT(ACT_CLOSE,0), true);
        break;
    }
    case ROADS:
        edit_cluster(&ui);
        roads_bar(&ui);
        break;
    case CLEAR_BRUSH:
        brush_bar(&ui);
        break;
    }
    if (game->panel == NO_PANEL) {
        if (game->mode == STORY && game->tool == BROWSE && game->over_world && !game->pressed &&
            game->hovered >= 0 && game->hovered < game->town.count &&
            catalog_flippable(game->town.objects[game->hovered].kind)) {
            Vector2 p = game->pointer;
            bool turn = catalog_rotatable(game->town.objects[game->hovered].kind);
            float offset = turn ? 130 : 66;
            Rectangle v = view_bounds();
            p.x += p.x > v.x + v.width - 2*offset ? -offset : offset;
            p.y += p.y < v.y + 48 ? 25 : -25;
            ui_key_chip(&ui, turn ? "Shift+F: Left  /  F: Right" : "F: Flip", p, 27);
        }
        discovery(&ui,hud.compact_discovery);
        // Keep the payout text readable while the coins fly up to the HUD.
        if (game->mode == STORY) pickup_effects(&ui);
        float y = view_bounds().y + (game->tool == BROWSE ? 110 : 132);
        level_banner(&ui,y+28);
        if (!cake_airborne(game)) fitted_toast(&ui,game->level_ticks ? y+70 : y,hud.toast_text);
    }

    if (game->panel != NO_PANEL) {
        ui.live = true;
        ui.act = ACT(ACT_BLOCK, 0); // Nothing behind a modal can be clicked.
        if (game->panel != CLEAR_PANEL) ui_dim(&ui);
        switch (game->panel) {
        case BUILD_PANEL:
            if (game->mode == STORY) neighborhood_panel(&ui);
            else build_panel(&ui);
            break;
        case LIST_PANEL: neighborhood_panel(&ui); break;
        case HOUSE_PANEL: case HOUSES_PANEL: housing_panel(&ui); break;
        case CITY_PANEL: city_panel(&ui); break;
        case RESTAURANT_PANEL: restaurant_panel(&ui); break;
        case LAND_PANEL: land_panel(&ui); break;
        case CLEAR_PANEL: clearing_panel(&ui); break;
        case BRUSH_PANEL: brush_panel(&ui); break;
        case TASK_PANEL: task_panel(&ui); break;
        case LEVEL_PANEL: level_panel(&ui); break;
        case PASSPORT_PANEL: passport_panel(&ui); break;
        case DAILY_PANEL: daily_panel(&ui); break;
        case FISH_PANEL: fishing_panel(&ui); break;
        case WORK_PANEL: work_panel(&ui); break;
        case SEASON_PANEL: season_panel(&ui); break;
        case SNOW_PANEL: snow_panel(&ui); break;
        case CINEMA_PANEL: cinema_panel(&ui); break;
        case JAIL_PANEL: jail_panel(&ui); break;
        case OUTING_PANEL: outing_panel(&ui); break;
        case FINDS_PANEL: finds_panel(&ui); break;
        case LEASH_PANEL: leash_panel(&ui); break;
        case WARDROBE_PANEL: wardrobe_panel(&ui); break;
        case DECOR_PANEL: decor_panel(&ui); break;
        case PENNANT_PANEL: pennant_panel(&ui); break;
        case PAUSE_PANEL: pause_panel(&ui); break;
        case SAVE_ERROR_PANEL: save_error_panel(&ui); break;
        case SOUND_PANEL: sound_panel(&ui); break;
        case HELP_PANEL: help_panel(&ui); break;
        case RESET_PANEL: reset_panel(&ui); break;
        case PANTRY_PANEL: pantry_panel(&ui); break;
        case SALE_PANEL: sale_panel(&ui); break;
        case RECIPES_PANEL: recipes_panel(&ui); break;
        case PRODUCTION_PANEL: case PLANT_PANEL: production_panel(&ui); break;
        case COUNTER_PANEL: case COUNTER_EDIT_PANEL: counter_panel(&ui); break;
        case UPGRADE_PANEL: upgrade_panel(&ui); break;
        case FULL_PANEL: full_panel(&ui); break;
        case FILMS_PANEL: films_panel(&ui); break;
        case SCHOOL_PANEL: school_panel(&ui); break;
        case MUSEUM_PANEL: museum_panel(&ui); break;
        case COOKOFF_PANEL: cookoff_panel(&ui); break;
        case ALLOWANCE_PANEL: allowance_panel(&ui); break;
        case LAB_PANEL: lab_panel(&ui); break;
        case WORKSHOP_PANEL: workshop_panel(&ui); break;
        case POLICE_PANEL: police_panel(&ui); break;
        case CONSTRUCTION_PANEL: construction_panel(&ui); break;
        default: break;
        }
        toast(&ui,game->panel == SCHOOL_PANEL || game->panel == CITY_PANEL || game->panel == SEASON_PANEL ||
                  game->panel == SNOW_PANEL ? 658 : 5);
        level_banner(&ui,690);
    }
    if (game->mode == STORY && (game->panel == PRODUCTION_PANEL || game->panel == PLANT_PANEL ||
                               game->panel == COUNTER_PANEL || game->panel == COUNTER_EDIT_PANEL ||
                               game->panel == TASK_PANEL || game->panel == POLICE_PANEL ||
                               game->panel == MUSEUM_PANEL || game->panel == COOKOFF_PANEL ||
                               game->panel == ALLOWANCE_PANEL || game->panel == CINEMA_PANEL || game->panel == JAIL_PANEL ||
                               game->panel == DAILY_PANEL || game->panel == PASSPORT_PANEL ||
                               game->panel == HOUSE_PANEL || game->panel == HOUSES_PANEL ||
                               game->panel == SEASON_PANEL || game->panel == SNOW_PANEL))
        pickup_effects(&ui);
    if (game->drag_food >= 0 && game->panel == NO_PANEL) meal_overlay(&ui);
    return ui.act;
}
