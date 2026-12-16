/* HUD, tool bars and modal panels. One immediate-mode layout serves both drawing
 * and hit testing; the platform loop scales the 1280x720 design space. */
#include "game.h"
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
    Vector2 center = {x, 60};
    bool hot = ui_hover_circle(ui, center, 31);
    if (hot) ui->act = enabled ? act : ACT(ACT_BLOCK, 0);
    if (!ui->draw) return;

    // The gear has a two-pixel transparent border; the blank has one empty column.
    float size = image == UI_OPTIONS ? 64.884f : 62;
    Rectangle box = {x - size/2, 60 - size/2, size, size};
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
    Rectangle plaque = {70, 29, 295, 62};
    ui_block(ui, plaque);
    ui_plank(ui, plaque);
    Font f = title_font(ui);
    const char *name = ui->game->mode == STORY ? ui->game->day.name : "Bikini Bottom";
    float ts = ui_fit(f, name, 34, plaque.width - 62);
    ui_text(ui, f, name, (Vector2){214.5f, 60}, ts, UI_CREAM);
    Rectangle flower = {343, 42, 36, 36};
    ui_block(ui, flower);
    ui_image(ui, ui->art->ui[UI_FLOWER], flower, WHITE, true);
    rail_button(ui, UI_OPTIONS, GLYPH_NONE, 55, ACT(ACT_PAUSE, 0), true);
}

static void camera_cluster(Ui *ui)
{
    const Game *g = ui->game;
    if (g->tool == BROWSE) sky_clock(ui);
    rail_button(ui, UI_ROUND, GLYPH_MINUS, 1057, ACT(ACT_ZOOM, -1), g->camera.zoom > ZOOM_MIN);
    rail_button(ui, UI_ROUND, GLYPH_PLUS, 1141, ACT(ACT_ZOOM, 1), g->camera.zoom < ZOOM_MAX);
    rail_button(ui, UI_HOME, GLYPH_NONE, 1225, ACT(ACT_HOME, 0), true);
}

static void edit_cluster(Ui *ui)
{
    const Game *g = ui->game;
    Vector2 grid = {68, 636};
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
        ui_icon_button(ui, UI_ROUND, GLYPH_UNDO, (Vector2){172, 636}, 88, "Undo", ACT(ACT_UNDO, 0), true);
}

static void build_cluster(Ui *ui)
{
    Vector2 paths = {1050, 640}, build = {1190, 616};
    if (ui_icon_button(ui, UI_PATH, GLYPH_NONE, paths, 96, "Paths", ACT(ACT_ROADS, 0), true))
        ui_key_chip(ui, "R", (Vector2){paths.x + 36, paths.y - 38}, 26);
    if (ui_icon_button(ui, UI_BUILD, GLYPH_NONE, build, 136, "Build", ACT(ACT_BUILD, 0), true))
        ui_key_chip(ui, "B", (Vector2){build.x + 52, build.y - 54}, 28);
}

/* Shared top banner for PLACE and ROADS. */
static void banner(Ui *ui, const char *title, const char *line, Color line_color)
{
    Rectangle r = {400, 18, 480, 100};
    ui_block(ui, r);
    ui_panel(ui, r);
    Font tf = title_font(ui), bf = body_font(ui);
    ui_text(ui, tf, title, (Vector2){640, 50}, ui_fit(tf, title, 40, r.width - 60), UI_CREAM);
    if (line && ui->draw) { // Status on a dark inset so green/red feedback reads on wood.
        float ls = ui_fit(bf, line, 25, r.width - 90);
        Vector2 m = ui_measure(bf, line, ls);
        Rectangle pill = {640 - m.x / 2 - 18, 74, m.x + 36, 32};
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
    if (light)
        ui_bar_button(ui,UI_BLUE,(Rectangle){524,526,232,64},"Lighting",ACT(ACT_LIGHT_PANEL,0),true);
    if (catalog_rotatable(kind))
        ui_turn_buttons(ui, 558, g->town.flipped[g->selected]);
    else if (catalog_flippable(kind))
        ui_bar_button(ui,UI_BLUE,(Rectangle){light ? 350 : 558,526,164,64},"Flip (F)",ACT(ACT_FLIP,0),true);
    Rectangle r = {372, 596, 536, 112};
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
    char title[96];
    snprintf(title, sizeof title, "%s %s", g->moving >= 0 ? "Move" : "Place", kind_name(g->preview.kind));
    const char *line = !ok ? place_problem(result)
        : g->pinned ? "Looks good! Confirm to finish" : "Click a spot to pin it";
    if (g->mode == STORY) {
        if (!g->pinned && !g->over_world) {
            line = "Move the pointer over your land";
            ok = true;
        } else if (result == PLACE_OUTSIDE) {
            line = "Keep the whole building on your land";
        } else if (ok) {
            int cost = g->preview.kind == GARDEN ? day_plot_price(&g->day) : 0;
            if (orchard_kind(g->preview.kind)) cost = tree_defs[g->preview.kind-APPLE_TREE].price;
            int light = light_type(g->preview.kind);
            if (light >= 0) cost = light_prices[light];
            int duration = 0;
            for (int lot = 0; lot < LOT_COUNT; ++lot)
                if (lot_kinds[lot] == g->preview.kind) {
                    cost = lot_prices[lot];
                    duration = build_ticks(lot);
                }
            const char *step = g->pinned ? "Confirm or pick another spot" : "Click to pin";
            line = g->moving >= 0 ? TextFormat("Free move  -  %s",step) :
                   duration ? TextFormat("%d coins  -  %s  -  %s",cost,ui_countdown(duration),step) :
                   cost ? TextFormat("%d coins  -  %s",cost,step) : TextFormat("Free  -  %s",step);
        }
    }
    bool turn = catalog_rotatable(g->preview.kind);
    bool flip = catalog_flippable(g->preview.kind);
    if (flip && !g->pinned && g->moving >= 0 && ok)
        line = turn ? "Turn in place or click a new spot" : "Flip in place or click a new spot";
    banner(ui, title, line, ok ? UI_KELP : UI_CORAL);
    if (turn)
        ui_turn_buttons(ui, 636, g->preview_flipped);
    else if (flip)
        ui_bar_button(ui, UI_BLUE, (Rectangle){558, 601, 164, 70}, "Flip (F)", ACT(ACT_FLIP, 0), true);
    int spread = turn ? 326 : flip ? 160 : 74;
    ui_icon_button(ui, UI_CANCEL, GLYPH_NONE, (Vector2){640-spread, 636}, 96, "Cancel", ACT(ACT_CLOSE, 0), true);
    ui_icon_button(ui, UI_TICK, GLYPH_NONE, (Vector2){640+spread, 630}, 116, "Confirm", ACT(ACT_CONFIRM, 0), ok && g->pinned);
}

static void roads_bar(Ui *ui)
{
    const Game *g = ui->game;
    banner(ui, g->mode == STORY ? "Asphalt   /   Free" : "Paths",
           g->erasing ? "Drag to erase  -  Middle drag pans"
                                   : "Left drag paints  -  Right drag erases", UI_PARCH);

    // Paint / erase segmented toggle.
    Rectangle seg = {800, 600, 300, 84};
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
    ui_icon_button(ui, UI_TICK, GLYPH_NONE, (Vector2){1196, 626}, 112, "Done", ACT(ACT_ROADS, 0), true);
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

static void build_panel(Ui *ui)
{
    const Game *g = ui->game;
    int tab = g->tab < 0 ? 0 : g->tab >= TAB_COUNT ? TAB_COUNT - 1 : g->tab;
    bool decor = tab == DECOR_TAB || tab == LANDMARKS_TAB || tab == BEACH_TAB;
    Rectangle r = {120, 72, 1040, decor ? 630 : 610};
    ui_block(ui, r);
    panel_frame(ui, r, "Build", true);

    // Keep the five main tabs fixed; extra decor pages live below the cards.
    const int main_tabs = NIGHT_TAB + 1;
    float tw = 178, gap = 14, x0 = 640 - (main_tabs * tw + (main_tabs - 1) * gap) / 2;
    for (int i = 0; i < main_tabs; i++) {
        Rectangle t = {x0 + i * (tw + gap), 132, tw, 58};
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

    // 4 x 2 cards of real object art.
    float cw = 222, ch = 196, cg = 20, rg = 18;
    float gx = 640 - (4 * cw + 3 * cg) / 2, gy = decor ? 207 : 214;
    inset(ui, (Rectangle){gx - 14, gy - 12, 4 * cw + 3 * cg + 28, 2 * ch + rg + 30}, (Color){150, 84, 36, 120});
    for (int i = 0; i < TAB_SIZE; i++) {
        int kind = catalog_item(tab,i);
        if (!valid_kind(kind))
            continue;
        Rectangle c = {gx + (i % 4) * (cw + cg), gy + (float)(i / 4) * (ch + rg), cw, ch};
        if (i >= 4 && tab == LANDMARKS_TAB) c.x += (cw + cg) / 2;
        if (i >= 4 && tab == BEACH_TAB) c.x += cw + cg;
        build_card(ui, c, kind);
    }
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
    ui_icon_button(ui, g->sound.muted ? UI_SOUND_OFF : UI_SOUND_ON, GLYPH_NONE,
                   (Vector2){412, 104}, 78, "Sound", ACT(ACT_SOUND, 0), true);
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

static void sound_panel(Ui *ui)
{
    static const char *const labels[MIX_COUNT] = {
        [MIX_MUSIC] = "Music", [MIX_AMBIENCE] = "Ambience",
        [MIX_EFFECTS] = "Effects", [MIX_MOVIE] = "Movie"
    };
    const AudioSettings *sound = &ui->game->sound;
    Font font = title_font(ui);
    panel_frame(ui, (Rectangle){224, 96, 832, 560}, "Sound", true);
    for (int i = 0; i < MIX_COUNT; ++i) {
        float y = 204 + i * 92;
        int level = sound->level[i];
        inset(ui, (Rectangle){266, y - 38, 748, 76}, UI_PARCH);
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
        ui_icon_button(ui, UI_ROUND, GLYPH_MINUS, (Vector2){540, y}, 66, NULL,
                       ACT(ACT_QUIETER, i), level > 0);
        ui_icon_button(ui, UI_ROUND, GLYPH_PLUS, (Vector2){860, y}, 66, NULL,
                       ACT(ACT_LOUDER, i), level < 100);
    }
    ui_bar_button(ui, sound->muted ? UI_RED : UI_BLUE, (Rectangle){266, 544, 350, 72},
                  sound->muted ? "Unmute all" : "Mute all", ACT(ACT_MUTE, 0), true);
    ui_key_chip(ui, "M", (Vector2){566, 578}, 36);
    ui_bar_button(ui, UI_GREEN, (Rectangle){664, 544, 350, 72}, "Back", ACT(ACT_CLOSE, 0), true);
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
        {"WASD / Arrows", "Move the camera"}, {"F", "Turn right or flip decor"},
        {"Shift+F", "Turn left"}, {"Home", "Recenter the view"},
        {"Esc", "Back or close"},
    };
    static const Control edit[] = {
        {"B", "Open the build menu"}, {"Click", "Pin a plot"}, {"Enter", "Confirm placement"},
        {"R", "Paths tool"}, {"L / R drag", "Paint / erase paths"}, {"Middle", "Drag to pan"},
        {"G  Ctrl+Z", "Grid, undo"},
    };
    static const Control play[] = {
        {"Q / V","Tasks / movie collection"}, {"B / E","Build / move a building"}, {"L / R","Land / asphalt roads"},
        {"Click / Enter","Pin / confirm placement"}, {"Drag","Meal onto a neighbor"},
        {"I / O","Pantry / find a wish"}, {"Space","Change game speed"},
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

static void toast(const Ui *ui, float y)
{
    const Game *g = ui->game;
    if (!ui->draw || g->message_time <= 0 || !g->message[0])
        return;
    float a = fminf(1.0f, g->message_time / 0.4f);
    Font bf = body_font(ui);
    float ts = ui_fit(bf, g->message, 28, 700);
    Vector2 m = ui_measure(bf, g->message, ts);
    Rectangle r = {640 - m.x / 2 - 28, y, m.x + 56, m.y + 20};
    DrawRectangleRounded((Rectangle){r.x, r.y + 4, r.width, r.height}, 1.0f, 12, ColorAlpha(BLACK, 0.25f * a));
    DrawRectangleRounded(r, 1.0f, 12, ColorAlpha(UI_SEA, 0.86f * a));
    DrawRectangleRoundedLinesEx(r, 1.0f, 12, 2.5f, ColorAlpha(UI_AQUA, 0.7f * a));
    DrawTextEx(bf, g->message, (Vector2){roundf(640 - m.x / 2), roundf(r.y + 10)}, ts, ts * 0.02f, ColorAlpha(UI_CREAM, a));
}

static void discovery(Ui *ui)
{
    const Game *g = ui->game;
    if (g->discovery_ticks <= 0 || g->tool != BROWSE || g->drag_food >= 0) return;
    Rectangle board = {392,510,496,87};
    ui_block(ui,board);
    if (!ui->draw) return;
    int food = g->discovery;
    const Recipe *recipe = &recipes[food];
    const char *place = recipe->station == OVEN ? "Bakery" : "Krusty Krab";
    DrawRectangleRounded(board,.54f,12,UI_SEA);
    DrawRectangleRoundedLinesEx(board,.54f,12,4,UI_HONEY);
    DrawCircle(444,554,34,UI_PARCH);
    ui_image(ui,ui->art->food[food],(Rectangle){412,522,64,64},WHITE,true);
    ui_text(ui,ui->art->title,TextFormat("Learned: %s",recipe->name),(Vector2){676,537},32,UI_HONEY);
    ui_text(ui,ui->art->body,TextFormat("Make it at the %s",place),(Vector2){676,571},24,WHITE);
}

/* ---------------------------------------------------------------- entry point */

Action menus(const Game *game, const Art *art, bool draw)
{
    Ui ui = {game, art, draw, game->panel == NO_PANEL, ACT(ACT_NONE, 0)};

    if (game->panel == TITLE_PANEL || game->panel == NAME_PANEL || game->panel == DELETE_PANEL ||
        (game->panel == SOUND_PANEL && game->sound_return == TITLE_PANEL)) {
        ui.live = true;
        ui.act = ACT(ACT_BLOCK,0);
        title_screen(&ui);
        if (game->panel == SOUND_PANEL) {
            ui_dim(&ui);
            sound_panel(&ui);
        }
        toast(&ui,10);
        return ui.act;
    }
    if (game->panel == DESTINATION_PANEL) {
        ui.live = true;
        destination_panel(&ui);
        pickup_effects(&ui);
        level_banner(&ui,140);
        toast(&ui,game->level_ticks ? 181 : 101);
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
    if (game->mode == STORY && game->tool == BROWSE) story_hud(&ui);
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
        ui_bar_button(&ui, UI_BLUE, (Rectangle){479,610,228,70}, "From list", ACT(ACT_LIST,0), true);
        ui_icon_button(&ui, UI_CANCEL, GLYPH_NONE, (Vector2){770,635}, 94, "Cancel", ACT(ACT_CLOSE,0), true);
        break;
    }
    case ROADS:
        edit_cluster(&ui);
        roads_bar(&ui);
        break;
    }
    if (game->panel == NO_PANEL) {
        if (game->mode == STORY && game->tool == BROWSE && game->over_world && !game->pressed &&
            game->hovered >= 0 && game->hovered < game->town.count &&
            catalog_flippable(game->town.objects[game->hovered].kind)) {
            Vector2 p = game->pointer;
            bool turn = catalog_rotatable(game->town.objects[game->hovered].kind);
            float offset = turn ? 130 : 66;
            p.x += p.x > VIEW_W - 2*offset ? -offset : offset;
            p.y += p.y < 48 ? 25 : -25;
            ui_key_chip(&ui, turn ? "Shift+F: Left  /  F: Right" : "F: Flip", p, 27);
        }
        discovery(&ui);
        float y = game->tool == BROWSE ? 110 : 132;
        level_banner(&ui,y+28);
        toast(&ui,game->level_ticks ? y+70 : y);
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
        case LAND_PANEL: land_panel(&ui); break;
        case CLEAR_PANEL: clearing_panel(&ui); break;
        case TASK_PANEL: task_panel(&ui); break;
        case LEVEL_PANEL: level_panel(&ui); break;
        case DAILY_PANEL: daily_panel(&ui); break;
        case FISH_PANEL: fishing_panel(&ui); break;
        case WORK_PANEL: work_panel(&ui); break;
        case LEASH_PANEL: leash_panel(&ui); break;
        case DECOR_PANEL: decor_panel(&ui); break;
        case PAUSE_PANEL: pause_panel(&ui); break;
        case SOUND_PANEL: sound_panel(&ui); break;
        case HELP_PANEL: help_panel(&ui); break;
        case RESET_PANEL: reset_panel(&ui); break;
        case PANTRY_PANEL: pantry_panel(&ui); break;
        case SALE_PANEL: sale_panel(&ui); break;
        case RECIPES_PANEL: recipes_panel(&ui); break;
        case PRODUCTION_PANEL: production_panel(&ui); break;
        case UPGRADE_PANEL: upgrade_panel(&ui); break;
        case FULL_PANEL: full_panel(&ui); break;
        case FILMS_PANEL: films_panel(&ui); break;
        case SCHOOL_PANEL: school_panel(&ui); break;
        case LAB_PANEL: lab_panel(&ui); break;
        case WORKSHOP_PANEL: workshop_panel(&ui); break;
        case POLICE_PANEL: police_panel(&ui); break;
        case CONSTRUCTION_PANEL: construction_panel(&ui); break;
        default: break;
        }
        toast(&ui,game->panel == SCHOOL_PANEL ? 658 : 5);
        level_banner(&ui,690);
    }
    if (game->mode == STORY && (game->panel == NO_PANEL || game->panel == PRODUCTION_PANEL ||
                               game->panel == TASK_PANEL || game->panel == POLICE_PANEL ||
                               game->panel == DAILY_PANEL))
        pickup_effects(&ui);
    if (game->drag_food >= 0 && game->panel == NO_PANEL) meal_overlay(&ui);
    return ui.act;
}
