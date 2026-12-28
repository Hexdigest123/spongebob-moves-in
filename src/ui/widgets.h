/* Immediate-mode widgets shared by the menus. One call both lays out and hit-tests
 * a widget; drawing happens only when Ui.draw is set. Later widgets win hits, so
 * call them in back-to-front order. The 1280x720 center uses design units;
 * view_bounds() gives the edges of the current canvas in the same units. */
#ifndef TOWN_UI_WIDGETS_H
#define TOWN_UI_WIDGETS_H

#include "game.h"
#include "render/hunt.h"

typedef struct {
    const Game *game;
    const Art *art;
    bool draw;
    bool live;      // False while a modal covers this layer: widgets draw but never hit.
    Action act;
} Ui;

#define UI_INK    (Color){44, 24, 12, 255}
#define UI_TEAK   (Color){116, 62, 28, 255}
#define UI_BARK   (Color){82, 44, 20, 255}
#define UI_HONEY  (Color){250, 190, 60, 255}
#define UI_CREAM  (Color){255, 247, 224, 255}
#define UI_PARCH  (Color){255, 238, 196, 255}
#define UI_AQUA   (Color){104, 232, 236, 255}
#define UI_SEA    (Color){12, 54, 84, 255}
#define UI_CORAL  (Color){255, 118, 96, 255}
#define UI_KELP   (Color){132, 222, 92, 255}

Font ui_font(const Font *font);
Vector2 ui_measure(Font font, const char *text, float size);
/* Largest size <= size that fits text into max_width. */
float ui_fit(Font font, const char *text, float size, float max_width);
/* Outlined, shadowed text centred on a point. */
void ui_text(const Ui *ui, Font font, const char *text, Vector2 center, float size, Color fill);
/* Plain text with a soft shadow, left aligned at a point. */
void ui_text_left(const Ui *ui, Font font, const char *text, Vector2 at, float size, Color fill);

/* Aspect-fit a whole texture into dest (centred), with an optional drop shadow. */
void ui_image(const Ui *ui, Texture2D tex, Rectangle dest, Color tint, bool shadow);
/* The portrait of a resident as they're dressed now. */
Texture2D ui_person(const Ui *ui, int who);
/* Stretched into the box with the true shape of the usual one. Outfits have their own shape. */
void ui_figure(const Ui *ui, int who, Rectangle box, Color tint);
void ui_facing_image(const Ui *ui, int kind, int facing, Rectangle dest, Color tint);
void ui_grill_image(const Ui *ui, int number, int facing, bool opening, Rectangle dest);
void ui_placed_image(const Ui *ui, int index, Rectangle dest, Color tint);
/* Nine-slice: border is a fraction of the source size, drawn `scale` times larger. */
void ui_nine(const Ui *ui, Texture2D tex, Rectangle dest, float border, float scale, Color tint);
void ui_panel(const Ui *ui, Rectangle r);        // Orange wood screen panel.
void ui_plank(const Ui *ui, Rectangle r);        // Small wood plaque.
void ui_dim(const Ui *ui);                       // Full-screen modal backdrop.

bool ui_hover(const Ui *ui, Rectangle r);
bool ui_hover_circle(const Ui *ui, Vector2 c, float radius);
/* Claims the pointer when it is inside r: ACT_BLOCK for UI background. */
void ui_block(Ui *ui, Rectangle r);
/* Only the painted part of a rounded notification covers the Story map. */
void ui_block_notice(Ui *ui, Rectangle r, float outline);

/* Round icon button with an optional outlined caption under it. A disabled button
 * still blocks clicks. Returns true when hovered. */
typedef enum { GLYPH_NONE, GLYPH_PLUS, GLYPH_MINUS, GLYPH_GRID, GLYPH_UNDO } UiGlyph;
bool ui_icon_button(Ui *ui, UiImage image, UiGlyph glyph, Vector2 center, float size,
                    const char *label, Action act, bool enabled);
/* Wide bar button (green, red, blue or plank) with a caption. */
bool ui_bar_button(Ui *ui, UiImage image, Rectangle r, const char *label, Action act, bool enabled);
/* "<  1 / 2  >" for a heading row, ending at right.x. The action's value is first + page. */
void ui_pager(Ui *ui, Vector2 right, ActionType type, int first, int page, int pages);
void ui_journal_tab(Ui *ui, int page, const char *label, bool selected, bool ready);
const char *ui_countdown(int ticks);
/* Work and cooldowns follow production speed. Travel stays in real time. */
static inline int ui_job_eta(const Game *g, int ticks)
{
    return g->fast && ticks > 0 ? 1+(ticks-1)/20 : ticks;
}
/* Keep the action label above its remaining cooldown. Preview tabs stay selectable. */
void ui_activity_button(Ui *ui, UiImage image, Rectangle r, const char *label,
                        Action act, bool enabled, int cooldown);
bool ui_activity_available(const Game *g, int who);
/* Small honey key chip, e.g. "B", drawn at a point. */
void ui_key_chip(const Ui *ui, const char *key, Vector2 center, float height);
void ui_turn_buttons(Ui *ui, float y, int facing);
/* On/off pill switch. */
void ui_switch(const Ui *ui, Rectangle r, bool on);

/* Vector glyph (plus, minus, grid lattice, undo arrow) centred in a box of size s. */
void ui_glyph(const Ui *ui, UiGlyph glyph, Vector2 c, float s);

void title_screen(Ui *ui);
void production_panel(Ui *ui);
const char *ui_planting_caption(const Game *g, int number, int quantity);
void pennant_panel(Ui *ui);
void counter_panel(Ui *ui);
void construction_panel(Ui *ui);
void upgrade_panel(Ui *ui);
void full_panel(Ui *ui);
// The street may need the ends of the payout strip or discovery banner.
// Keep drawing and pointer tests on the same fitted layout.
enum { TOAST_TEXT = 700, TOAST_PAD = 28 };
typedef struct { float toast_text; bool compact_discovery; } PickupHud;
static inline Rectangle level_notice_box(bool second)
{
    return (Rectangle){212,view_bounds().y+109,847,second ? 123 : 58};
}
static inline Rectangle discovery_box(bool compact)
{
    return compact ? (Rectangle){464,525,352,72} : (Rectangle){392,510,496,87};
}
PickupHud story_hud(Ui *ui);
void finds_map(Ui *ui);
void finds_button(Ui *ui);
void finds_panel(Ui *ui);
void ui_balance(Ui *ui, UiImage icon, int value, float x);
void task_tracker(Ui *ui);
void task_panel(Ui *ui);
Action ui_producer_target(const Game *g, int food, int *seconds);
bool task_branch_target(const Game *g, int index);
void dialogue_panel(Ui *ui);
void ui_sentence(const Ui *ui, const char *text, Rectangle box, float size, Color fill);
void level_panel(Ui *ui);
void passport_panel(Ui *ui);
void daily_panel(Ui *ui);
void level_banner(Ui *ui, float y);
void fishing_panel(Ui *ui);
void activity_hud(Ui *ui);
void activity_hud_avoiding(Ui *ui, const Rectangle *pickups, int count);
void fields_panel(Ui *ui);
void destination_panel(Ui *ui);
void beach_panel(Ui *ui);
void beach_actors(Ui *ui, TownCamera camera);
Rectangle lagoon_box(const Game *g, TownCamera camera, bool *left);
void lagoon_guest(Ui *ui, TownCamera camera);
void tiki_cast(Ui *ui, TownCamera camera, float after, float through);
void tiki_portrait(const Ui *ui, int who, Rectangle box);
void tiki_button(Ui *ui);
void tiki_panel(Ui *ui);
void films_panel(Ui *ui);
void school_panel(Ui *ui);
int school_roster_pages(void);
void lab_panel(Ui *ui);
void workshop_panel(Ui *ui);
void police_panel(Ui *ui);
void fields_chase(Ui *ui, TownCamera camera);
void work_panel(Ui *ui);
const char *errand_name(const FirstDay *day, int who); // The job a resident is on, for status lines.
void wardrobe_panel(Ui *ui);
// The one place that picks and proportions the picture of an outfit. -1 is the usual clothes.
// Both stand on the bottom edge of the box. Icons only show the upper part, or Squidward
// would be a thin line.
void outfit_portrait(const Ui *ui, int who, int outfit, Rectangle box, Color tint);
void outfit_icon(const Ui *ui, int who, int outfit, Rectangle box, Color tint);
// The name of an outfit or its job around a point. A long one takes two lines.
void outfit_label(const Ui *ui, const char *text, Vector2 center, float size, float width, Color fill);
Action wardrobe_card(const Game *g, int index); // Click or number key. Card 0 is the usual clothes.
Action wardrobe_tab(const Game *g, int step);
void cinema_panel(Ui *ui);
void jail_panel(Ui *ui);
void outing_panel(Ui *ui);
void outing_portraits(const Ui *ui, Vector2 center, float size, Color tint);
void leash_panel(Ui *ui);
const char *leash_title(int kind);
void leash_portrait(const Ui *ui, int kind, Vector2 center, float size, Color tint);
void decor_panel(Ui *ui);
void sky_clock(Ui *ui);
void pickup_bubbles(Ui *ui);
int pickup_targets(Ui *ui, Rectangle bounds[PICKUP_CAPACITY]);
int pickup_layout(Ui *ui, Rectangle bounds[PICKUP_CAPACITY], PickupHud *hud);
void pickup_effects(Ui *ui);
void neighborhood_panel(Ui *ui);
void housing_panel(Ui *ui);
void city_panel(Ui *ui);
void restaurant_panel(Ui *ui);
void land_panel(Ui *ui);
void clearing_panel(Ui *ui);
void cake_preview(Ui *ui);
void cake_burst(const Ui *ui);
void cake_icon(const Ui *ui, Vector2 center, float size);
void wish_markers(Ui *ui);
void meal_tray(Ui *ui);
void meal_overlay(Ui *ui);
// Keep the same space beside the worker even after the visible wish goes away.
static inline bool at_post(const Game *g, int who)
{
    return (who == KEVIN || who == REG) && g->day.work[who].phase == WORK_OUTSIDE;
}
enum { POST_SIDE = 9, POST_ROOFS = POST_SIDE*POST_SIDE };
int post_roofs(const Game *g, Rectangle roofs[POST_ROOFS]);
Rectangle wish_box(const Game *g, int who);
Rectangle meal_cloud_box(const Game *g, int who);
Rectangle meal_clearance(Rectangle cloud);
Rectangle tray_box(void);
Vector2 meal_center(const Game *g, int food);
void pantry_panel(Ui *ui);
void product_pages(Ui *ui, ActionType type, int page, int count, float x, float y);
void recipes_panel(Ui *ui);
bool ui_recipe_ready(const Game *g, int food);
void museum_panel(Ui *ui);
void cookoff_panel(Ui *ui);
void allowance_panel(Ui *ui);
Kind recipe_source(int food);
void sale_panel(Ui *ui);

#endif
