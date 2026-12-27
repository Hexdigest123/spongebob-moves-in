#include "ui/widgets.h"
#include "render/homes.h"
#include "render/outfit_art.h"

#include <math.h>
#include <stddef.h>
#include <rlgl.h>

static bool has(Texture2D t) { return t.id != 0 && t.width > 0 && t.height > 0; }

static Rectangle grow(Rectangle r, float k)
{
    float dw = r.width * (k - 1.0f), dh = r.height * (k - 1.0f);
    return (Rectangle){r.x - dw / 2, r.y - dh / 2, r.width + dw, r.height + dh};
}

static Rectangle square(Vector2 c, float s) { return (Rectangle){c.x - s / 2, c.y - s / 2, s, s}; }

Font ui_font(const Font *font)
{
    return font && font->texture.id != 0 && font->glyphCount > 0 ? *font : GetFontDefault();
}

static float spacing(float size) { return size * 0.02f; }

Vector2 ui_measure(Font font, const char *text, float size)
{
    return MeasureTextEx(font, text, size, spacing(size));
}

float ui_fit(Font font, const char *text, float size, float max_width)
{
    float w = ui_measure(font, text, size).x;
    return w > max_width && w > 0 ? size * max_width / w : size;
}

void ui_text(const Ui *ui, Font font, const char *text, Vector2 center, float size, Color fill)
{
    if (!ui->draw || !text || !*text)
        return;
    Vector2 m = ui_measure(font, text, size);
    Vector2 p = {roundf(center.x - m.x / 2), roundf(center.y - m.y / 2)};
    float o = fmaxf(1.5f, size * 0.06f), sp = spacing(size);
    Color ink = ColorAlpha(UI_INK, fill.a / 255.0f);
    DrawTextEx(font, text, (Vector2){p.x, p.y + o * 1.8f}, size, sp, ColorAlpha(UI_INK, 0.55f * fill.a / 255.0f));
    for (int i = 0; i < 8; i++) {
        float a = (float)i * PI / 4;
        DrawTextEx(font, text, (Vector2){p.x + cosf(a) * o, p.y + sinf(a) * o}, size, sp, ink);
    }
    DrawTextEx(font, text, p, size, sp, fill);
}

void ui_text_left(const Ui *ui, Font font, const char *text, Vector2 at, float size, Color fill)
{
    if (!ui->draw || !text || !*text)
        return;
    float sp = spacing(size);
    DrawTextEx(font, text, (Vector2){at.x, at.y + 2}, size, sp, ColorAlpha(UI_INK, 0.35f * fill.a / 255.0f));
    DrawTextEx(font, text, at, size, sp, fill);
}

static void fitted_image(const Ui *ui, Texture2D tex, Rectangle dest, Color tint, bool shadow, bool mirror)
{
    if (!ui->draw || !has(tex))
        return;
    float k = fminf(dest.width / (float)tex.width, dest.height / (float)tex.height);
    float w = tex.width * k, h = tex.height * k;
    Rectangle src = {0, 0, mirror ? -tex.width : tex.width, (float)tex.height};
    Rectangle d = {dest.x + (dest.width - w) / 2, dest.y + (dest.height - h) / 2, w, h};
    if (shadow) {
        Rectangle s = d;
        s.y += fmaxf(2.0f, h * 0.05f);
        DrawTexturePro(tex, src, s, (Vector2){0, 0}, 0, ColorAlpha(BLACK, 0.32f * tint.a / 255.0f));
    }
    DrawTexturePro(tex, src, d, (Vector2){0, 0}, 0, tint);
}

void ui_image(const Ui *ui, Texture2D tex, Rectangle dest, Color tint, bool shadow)
{
    fitted_image(ui,tex,dest,tint,shadow,false);
}

Texture2D ui_person(const Ui *ui, int who)
{
    return resident_picture(ui->art,&ui->game->day,who,FACE_NORMAL);
}

void ui_figure(const Ui *ui, int who, Rectangle box, Color tint)
{
    Texture2D tex = ui_person(ui,who);
    DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},picture_frame(ui->art,who,tex,box),
                   (Vector2){0},0,tint);
}

void ui_turn_buttons(Ui *ui, float y, int facing)
{
    if (ui_bar_button(ui,UI_BLUE,(Rectangle){382,y-33,190,66},"Turn left",(Action){ACT_TURN_BACK,0},true))
        ui_key_chip(ui,"Shift+F",(Vector2){477,y-45},26);
    if (ui_bar_button(ui,UI_BLUE,(Rectangle){708,y-33,190,66},"Turn right",(Action){ACT_FLIP,0},true))
        ui_key_chip(ui,"F",(Vector2){803,y-45},26);
    ui_block(ui,(Rectangle){572,y-24,136,48});
    ui_key_chip(ui,TextFormat("%d°",facing*90),(Vector2){640,y},42);
}

void ui_facing_image(const Ui *ui, int kind, int facing, Rectangle dest, Color tint)
{
    bool reverse = facing == 1 && ui->art->reverse[kind].id;
    Texture2D tex = facing >= 2 ? ui->art->rear[kind] :
                    reverse ? ui->art->reverse[kind] : ui->art->objects[kind];
    fitted_image(ui,tex,dest,tint,true,(facing & 1) && !reverse);
}

void ui_grill_image(const Ui *ui, int number, int facing, bool opening, Rectangle dest)
{
    if (!ui->draw) return;
    ui_facing_image(ui,KRUSTY_KRAB,facing,dest,WHITE);
    float scale = fminf(dest.width/682,dest.height/546);
    Rectangle box = {dest.x+(dest.width-682*scale)*.5f,dest.y+(dest.height-546*scale)*.5f,
                     682*scale,546*scale};
    if (number == 2) draw_marquee(ui->art,box,facing,opening,WHITE);
    else if (number > 2) {
        // Even the small Expansion thumbnail needs a full-height digit.
        float z = fmaxf(.6f,box.width/catalog[KRUSTY_KRAB].width);
        ShopBadge badge = shop_plate(KRUSTY_KRAB,number,box,facing,z);
        draw_shop_badge(ui->game,ui->art,badge,WHITE,false);
    }
}

void ui_placed_image(const Ui *ui, int index, Rectangle dest, Color tint)
{
    const Town *town = &ui->game->town;
    if (index < 0 || index >= town->count) return;
    ui_facing_image(ui,town->objects[index].kind,town->flipped[index],dest,tint);
}

void ui_nine(const Ui *ui, Texture2D tex, Rectangle d, float border, float scale, Color tint)
{
    if (!ui->draw || !has(tex))
        return;
    float tw = (float)tex.width, th = (float)tex.height;
    float sb = fminf(tw, th) * border;                 // Source border.
    float db = fminf(sb * scale, fminf(d.width, d.height) / 2); // Destination border.
    float sx[4] = {0, sb, tw - sb, tw}, sy[4] = {0, sb, th - sb, th};
    float dx[4] = {d.x, d.x + db, d.x + d.width - db, d.x + d.width};
    float dy[4] = {d.y, d.y + db, d.y + d.height - db, d.y + d.height};
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++) {
            Rectangle s = {sx[i], sy[j], sx[i + 1] - sx[i], sy[j + 1] - sy[j]};
            Rectangle r = {dx[i], dy[j], dx[i + 1] - dx[i], dy[j + 1] - dy[j]};
            if (s.width > 0 && s.height > 0 && r.width > 0 && r.height > 0)
                DrawTexturePro(tex, s, r, (Vector2){0, 0}, 0, tint);
        }
}

static void fallback_board(Rectangle r, Color fill)
{
    DrawRectangleRounded(r, 0.18f, 8, fill);
    DrawRectangleRoundedLinesEx(r, 0.18f, 8, 4, UI_INK);
}

// The original placard is only 63 x 34. Sample the painted grain inside
// the bevel, but trace the silhouette in screen space at every window size.
static void wood_vertex(Rectangle face, Vector2 point)
{
    rlTexCoord2f((7 + 53*(point.x-face.x)/face.width)/63,
                 (2 + 29*(point.y-face.y)/face.height)/34);
    rlVertex2f(point.x,point.y);
}

static void wood_bar(Texture2D tex, Rectangle box, Color tint)
{
    float unit = fminf(1.25f,fminf(box.width,box.height)/64);
    float edge = 2.4f*unit, radius = 10*unit;
    Rectangle bevel = {box.x+edge,box.y+edge,box.width-2*edge,box.height-2*edge};
    Rectangle face = {bevel.x+unit,bevel.y+2*unit,bevel.width-2*unit,bevel.height-5*unit};
    Color ink = ColorTint((Color){79,37,8,255},tint);
    DrawRectangleRounded(box,2*radius/box.height,12,ink);
    DrawRectangleRounded(bevel,2*(radius-edge)/bevel.height,12,ColorTint((Color){153,69,6,255},tint));
    bevel.height -= 4*unit;
    DrawRectangleRounded(bevel,2*(radius-edge)/bevel.height,12,ColorTint((Color){255,195,86,255},tint));

    // A continuous UV across the fan avoids hairline joins between slices.
    float r = radius-edge-unit;
    Vector2 center = {face.x+face.width/2,face.y+face.height/2};
    Vector2 last = {face.x+face.width-r,face.y};
    rlSetTexture(tex.id);
    rlBegin(RL_TRIANGLES);
    rlColor4ub(tint.r,tint.g,tint.b,tint.a);
    for (int corner = 0; corner < 4; ++corner) {
        float cx = face.x + (corner < 2 ? r : face.width-r);
        float cy = face.y + (corner == 0 || corner == 3 ? r : face.height-r);
        for (int i = 0; i <= 10; ++i) {
            float angle = (1+corner+i*.1f)*PI/2;
            Vector2 point = {cx+r*cosf(angle),cy-r*sinf(angle)};
            wood_vertex(face,center);
            wood_vertex(face,last);
            wood_vertex(face,point);
            last = point;
        }
    }
    rlEnd();
    rlSetTexture(0);

    // Short, tapered end-grain cuts line up with the darker painted bands.
    for (int side = 0; side < 2; ++side) {
        float x = side ? box.x+box.width : box.x;
        float dir = side ? -unit : unit;
        for (int i = 0; i < 3; ++i) {
            float y = face.y + face.height*(8+8*i)/29;
            DrawTriangle((Vector2){x,y-1.6f*dir},(Vector2){x,y+1.6f*dir},
                         (Vector2){x+dir*(i == 1 ? 8 : 13),y-.5f*unit},ink);
        }
    }
}

static void button_bar(const Ui *ui, Texture2D tex, Rectangle dst, Color tint)
{
    if (tex.id == ui->art->ui[UI_PLANK].id) {
        wood_bar(tex,dst,tint);
        return;
    }
    // The colored bars have one finished right end. Keep its proportions
    // even on wide buttons; stretch only the flat center of the board.
    bool blue = tex.id == ui->art->ui[UI_BLUE].id;
    float end = blue ? 152 : 159, top = blue ? 2 : 1;
    float half = dst.width/2, cap = fminf(half*.6f,22*dst.height/58);
    Rectangle left = {dst.x,dst.y,cap,dst.height};
    Rectangle middle = {dst.x+cap,dst.y,half-cap,dst.height};
    DrawTexturePro(tex,(Rectangle){end-22,top,-22,58},left,(Vector2){0},0,tint);
    DrawTexturePro(tex,(Rectangle){24,top,46-end,58},middle,(Vector2){0},0,tint);
    middle.x = dst.x + half;
    left.x = dst.x + dst.width-cap;
    DrawTexturePro(tex,(Rectangle){24,top,end-46,58},middle,(Vector2){0},0,tint);
    DrawTexturePro(tex,(Rectangle){end-22,top,22,58},left,(Vector2){0},0,tint);
}

void ui_panel(const Ui *ui, Rectangle r)
{
    if (!ui->draw)
        return;
    Rectangle s = {r.x + 8, r.y + 12, r.width - 12, r.height - 12};
    DrawRectangleRounded(s, 0.06f, 8, ColorAlpha(BLACK, 0.35f));
    Texture2D t = ui->art->ui[UI_WOOD];
    if (has(t)) {
        float scale = fminf(0.8f, fmaxf(0.32f, fminf(r.width, r.height) / 600.0f));
        ui_nine(ui, t, r, 0.11f, scale, WHITE);
    } else {
        fallback_board(r, (Color){232, 164, 92, 255});
    }
}

void ui_plank(const Ui *ui, Rectangle r)
{
    if (!ui->draw)
        return;
    Rectangle s = {r.x + 2, r.y + 5, r.width, r.height};
    DrawRectangleRounded(s, fminf(25/r.height,.3125f), 12, ColorAlpha(BLACK, 0.3f));
    Texture2D t = ui->art->ui[UI_PLANK];
    if (has(t))
        button_bar(ui, t, r, WHITE);
    else
        fallback_board(r, UI_TEAK);
}

void ui_dim(const Ui *ui)
{
    if (ui->draw)
        DrawRectangleRec(view_bounds(), (Color){4, 22, 40, 150});
}

bool ui_hover(const Ui *ui, Rectangle r)
{
    return ui->live && CheckCollisionPointRec(ui->game->pointer, r);
}

bool ui_hover_circle(const Ui *ui, Vector2 c, float radius)
{
    return ui->live && CheckCollisionPointCircle(ui->game->pointer, c, radius);
}

void ui_block(Ui *ui, Rectangle r)
{
    if (ui_hover(ui, r))
        ui->act = (Action){ACT_BLOCK, 0};
}

void ui_block_notice(Ui *ui, Rectangle r, float outline)
{
    const Game *g = ui->game;
    if (g->mode != STORY || g->panel != NO_PANEL || g->tool != BROWSE) return;
    float radius = r.height/2;
    float x = fmaxf(r.x+radius,fminf(g->pointer.x,r.x+r.width-radius));
    if (ui_hover_circle(ui,(Vector2){x,r.y+radius},radius+outline))
        ui->act = (Action){ACT_BLOCK,0};
}

static float press_scale(const Ui *ui, bool hover)
{
    if (!hover)
        return 1.0f;
    return ui->game->pressed ? 0.94f : 1.06f;
}

static void glow(const Ui *ui, Texture2D t, Rectangle d)
{
    if (!ui->draw || !has(t))
        return;
    BeginBlendMode(BLEND_ADDITIVE);
    ui_image(ui, t, d, (Color){60, 60, 50, 255}, false);
    EndBlendMode();
}

static void fallback_round(Vector2 c, float s)
{
    DrawCircleV((Vector2){c.x, c.y + 4}, s * 0.46f, ColorAlpha(BLACK, 0.3f));
    DrawCircleV(c, s * 0.46f, UI_INK);
    DrawCircleV(c, s * 0.42f, UI_TEAK);
    DrawCircleV(c, s * 0.33f, (Color){150, 86, 40, 255});
}

bool ui_icon_button(Ui *ui, UiImage image, UiGlyph glyph, Vector2 center, float size,
                    const char *label, Action act, bool enabled)
{
    bool hover = ui_hover_circle(ui, center, size * 0.5f);
    if (label && !hover) {
        float ts = fmaxf(24.0f, size * 0.26f);
        float w = ui_measure(ui_font(&ui->art->title), label, ts).x;
        hover = ui_hover(ui, (Rectangle){center.x - w/2, center.y + size*.46f - ts/2, w, ts});
    }
    if (hover)
        ui->act = enabled ? act : (Action){ACT_BLOCK, 0};
    if (!ui->draw)
        return hover;
    float k = enabled ? press_scale(ui, hover) : 1.0f;
    Rectangle d = grow(square(center, size), k);
    Color tint = enabled ? WHITE : (Color){150, 150, 150, 200};
    Texture2D t = ui->art->ui[image];
    if (has(t))
        ui_image(ui, t, d, tint, true);
    else
        fallback_round(center, d.width);
    if (hover && enabled)
        glow(ui, t, d);
    if (glyph != GLYPH_NONE)
        ui_glyph(ui, glyph, center, d.width * 0.5f);
    if (label) {
        Font f = ui_font(&ui->art->title);
        float ts = fmaxf(24.0f, size * 0.26f);
        ui_text(ui, f, label, (Vector2){center.x, center.y + size * 0.46f}, ts,
                enabled ? UI_CREAM : (Color){200, 190, 170, 220});
    }
    return hover;
}

bool ui_bar_button(Ui *ui, UiImage image, Rectangle r, const char *label, Action act, bool enabled)
{
    bool hover = ui_hover(ui, r);
    if (hover)
        ui->act = enabled ? act : (Action){ACT_BLOCK, 0};
    if (!ui->draw)
        return hover;
    float k = enabled ? press_scale(ui, hover) : 1.0f;
    Rectangle d = grow(r, k == 1.0f ? 1.0f : (k > 1 ? 1.03f : 0.97f));
    Color tint = enabled ? WHITE : (Color){150, 150, 150, 210};
    Texture2D t = ui->art->ui[image];
    if (has(t)) {
        if (image == UI_BLUE || image == UI_GREEN || image == UI_RED) {
            d.x += 4;
            d.width -= 8;
            d.y += d.height*.04f;
            d.height *= .92f;
        }
        button_bar(ui, t, d, tint);
        if (hover && enabled) {
            BeginBlendMode(BLEND_ADDITIVE);
            button_bar(ui, t, d, (Color){50, 50, 40, 255});
            EndBlendMode();
        }
    } else {
        fallback_board(d, image == UI_RED ? (Color){200, 40, 40, 255}
                        : image == UI_GREEN ? (Color){60, 190, 40, 255} : (Color){40, 120, 220, 255});
    }
    if (!label)
        return hover;
    Font f = ui_font(&ui->art->title);
    // Compact Find / Move pairs need a proportionate inset on the short bars.
    float ts = ui_fit(f, label, fminf(36.0f, d.height * 0.56f), d.width - fminf(36,d.width*.25f));
    ui_text(ui, f, label, (Vector2){d.x + d.width / 2, d.y + d.height * 0.47f}, ts,
            enabled ? UI_CREAM : (Color){220, 210, 190, 230});
    return hover;
}

void ui_pager(Ui *ui, Vector2 right, ActionType type, int first, int page, int pages)
{
    Rectangle button = {right.x-54,right.y-16,54,32};
    ui_bar_button(ui,UI_BLUE,button,">",(Action){type,first+page+1},page+1 < pages);
    button.x -= 106;
    ui_bar_button(ui,UI_BLUE,button,"<",(Action){type,first+page-1},page > 0);
    if (ui->draw)
        ui_text(ui,ui->art->title,TextFormat("%d / %d",page+1,pages),(Vector2){right.x-80,right.y},22,UI_CREAM);
}

void ui_journal_tab(Ui *ui, int page, const char *label, bool selected, bool ready)
{
    int step = day_built(&ui->game->day,LAGOON_LOT) ? 165 : 198;
    Rectangle r = {150 + step*page, 111, step-10, 50};
    bool hover = ui_hover(ui, r);
    if (hover)
        ui->act = (Action){selected ? ACT_BLOCK : ACT_QUEST_PAGE, page};
    if (!ui->draw)
        return;

    Texture2D t = ui->art->ui[selected ? UI_BLUE : ready ? UI_GREEN : UI_PLANK];
    if (has(t)) {
        button_bar(ui,t,r,hover && ui->game->pressed ? LIGHTGRAY : WHITE);
    } else {
        fallback_board(r, selected ? UI_SEA : ready ? UI_KELP : UI_TEAK);
    }
    Font f = ui_font(&ui->art->title);
    // Reserve room for the widest ready label on every tab, even before a claim.
    float size = ui_fit(f,"New neighbors !",23,r.width-16);
    ui_text(ui, f, ready ? TextFormat("%s !", label) : label,
            (Vector2){r.x + r.width/2, r.y + 24}, size, hover ? UI_HONEY : UI_CREAM);
}

const char *ui_countdown(int ticks)
{
    int seconds = ticks > 0 ? 1 + (ticks-1)/SIM_HZ : 0;
    if (seconds >= 3600)
        return TextFormat("%d:%02d:%02d",seconds/3600,seconds/60%60,seconds%60);
    return TextFormat("%d:%02d", seconds / 60, seconds % 60);
}

void ui_activity_button(Ui *ui, UiImage image, Rectangle r, const char *label,
                        Action act, bool enabled, int cooldown)
{
    bool tab = act.type == ACT_SPAR_PREVIEW;
    ui_bar_button(ui, image, r, cooldown ? NULL : label, act, enabled && (tab || !cooldown));
    if (!ui->draw || !cooldown)
        return;
    Font f = ui->art->title;
    float x = r.x + r.width / 2;
    const char *time = ui_countdown(cooldown);
    if (!tab)
        time = TextFormat("Cooldown %s", time);
    ui_text(ui, f, label, (Vector2){x, r.y + r.height * .30f},
            ui_fit(f, label, tab ? 20 : 26, r.width - 32), UI_CREAM);
    ui_text(ui, f, time, (Vector2){x, r.y + r.height * .66f}, tab ? 17 : 22, UI_HONEY);
}

void ui_key_chip(const Ui *ui, const char *key, Vector2 c, float h)
{
    if (!ui->draw)
        return;
    Font f = ui_font(&ui->art->body);
    float ts = h * 0.72f;
    Vector2 m = ui_measure(f, key, ts);
    float w = fmaxf(h, m.x + h * 0.6f);
    Rectangle r = {c.x - w / 2, c.y - h / 2, w, h};
    DrawRectangleRounded((Rectangle){r.x, r.y + 3, r.width, r.height}, 0.5f, 8, UI_INK);
    DrawRectangleRounded(r, 0.5f, 8, UI_HONEY);
    DrawRectangleRoundedLinesEx(r, 0.5f, 8, 2.5f, UI_INK);
    DrawTextEx(f, key, (Vector2){roundf(c.x - m.x / 2), roundf(c.y - m.y / 2)}, ts, spacing(ts), UI_INK);
}

void ui_switch(const Ui *ui, Rectangle r, bool on)
{
    if (!ui->draw)
        return;
    Color fill = on ? (Color){70, 196, 92, 255} : (Color){96, 58, 32, 255};
    DrawRectangleRounded((Rectangle){r.x, r.y + 3, r.width, r.height}, 1.0f, 12, UI_INK);
    DrawRectangleRounded(r, 1.0f, 12, fill);
    DrawRectangleRoundedLinesEx(r, 1.0f, 12, 3, UI_INK);
    float rad = r.height * 0.38f;
    Vector2 k = {on ? r.x + r.width - r.height / 2 : r.x + r.height / 2, r.y + r.height / 2};
    DrawCircleV((Vector2){k.x, k.y + 2}, rad + 2, UI_INK);
    DrawCircleV(k, rad, UI_CREAM);
    DrawCircleV((Vector2){k.x - rad * 0.3f, k.y - rad * 0.3f}, rad * 0.35f, WHITE);
}

static void bar(Vector2 a, Vector2 b, float w, Color c)
{
    DrawLineEx(a, b, w, c);
    DrawCircleV(a, w / 2, c);
    DrawCircleV(b, w / 2, c);
}

static void triangle(Vector2 a, Vector2 b, Vector2 c, Color col)
{
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross < 0)
        DrawTriangle(a, b, c, col);
    else
        DrawTriangle(a, c, b, col);
}

void ui_glyph(const Ui *ui, UiGlyph glyph, Vector2 c, float s)
{
    if (!ui->draw)
        return;
    float w = s * 0.2f, o = s * 0.08f;
    switch (glyph) {
    case GLYPH_PLUS:
    case GLYPH_MINUS:
        for (int pass = 0; pass < 2; pass++) {
            float ww = pass ? w : w + o * 2;
            Color col = pass ? UI_CREAM : UI_INK;
            bar((Vector2){c.x - s * 0.36f, c.y}, (Vector2){c.x + s * 0.36f, c.y}, ww, col);
            if (glyph == GLYPH_PLUS)
                bar((Vector2){c.x, c.y - s * 0.36f}, (Vector2){c.x, c.y + s * 0.36f}, ww, col);
        }
        break;
    case GLYPH_GRID: {
        // A 2x2 diamond lattice, the same projection as the town grid.
        float hx = s * 0.46f, hy = s * 0.26f;
        for (int pass = 0; pass < 2; pass++) {
            float ww = pass ? s * 0.08f : s * 0.08f + o * 1.6f;
            Color col = pass ? UI_CREAM : UI_INK;
            for (int i = 0; i <= 2; i++) {
                float t = (float)i / 2;
                Vector2 a = {c.x - hx + hx * t, c.y - hy * t}; // West-north edge to south-east.
                bar(a, (Vector2){a.x + hx, a.y + hy}, ww, col);
                Vector2 e = {c.x - hx + hx * t, c.y + hy * t}; // West-south edge to north-east.
                bar(e, (Vector2){e.x + hx, e.y - hy}, ww, col);
            }
        }
        break;
    }
    case GLYPH_UNDO: {
        // Counter-clockwise arc open on the left; the head sits at the upper-left end.
        float r = s * 0.36f;
        w = s * 0.17f;
        Vector2 cc = {c.x + s * 0.06f, c.y + s * 0.02f};
        float a = -150.0f * DEG2RAD;
        Vector2 p = {cc.x + cosf(a) * r, cc.y + sinf(a) * r};
        Vector2 dir = {sinf(a), -cosf(a)};
        Vector2 n = {-dir.y, dir.x};
        float h = s * 0.26f, hw = s * 0.22f;
        for (int pass = 0; pass < 2; pass++) {
            float e = pass ? 0 : o;
            Color col = pass ? UI_CREAM : UI_INK;
            DrawRing(cc, r - w / 2 - e, r + w / 2 + e, -150, 120, 32, col);
            Vector2 tip = {p.x + dir.x * (h + e * 1.6f), p.y + dir.y * (h + e * 1.6f)};
            Vector2 back = {p.x - dir.x * e, p.y - dir.y * e};
            triangle(tip, (Vector2){back.x + n.x * (hw + e), back.y + n.y * (hw + e)},
                     (Vector2){back.x - n.x * (hw + e), back.y - n.y * (hw + e)}, col);
        }
        break;
    }
    case GLYPH_NONE:
        break;
    }
}
