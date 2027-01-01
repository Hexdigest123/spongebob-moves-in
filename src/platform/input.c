#include "editor.h"
#include "clear_brush.h"
#include "ui/season.h"
#include "render/homes.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void end_drag(Game *game)
{
    if (game->mode == STORY && game->painting) story_layout_changed(game,-1);
    game->pressed = game->panning = game->painting = false;
    game->stroke_cell = false;
    game->house_press = 0;
    game->rent_press = false;
    game->drag_fish = game->drag_offer = 0;
    free(game->drag_wishes);
    game->drag_wishes = NULL;
    game->drag_wish_count = 0;
    game->drag_food = -1;
    game->last_cell = (Cell){-1, -1};
}

void editor_cancel_pointer(Game *game)
{
    if (game->tool == CLEAR_BRUSH && game->panel == NO_PANEL) brush_begin(game);
    end_drag(game);
    game->over_world = false;
    game->hovered = -1;
    game->house_hover = 0;
    game->hover_cell = (Cell){-1, -1};
}

static ActionType turn_key(const Game *game)
{
    if ((!IsKeyPressed(KEY_F) && !IsKeyPressedRepeat(KEY_F)) ||
        game->pressed || game->panning || game->drag_food >= 0) return ACT_NONE;
    for (int button = MOUSE_BUTTON_LEFT; button <= MOUSE_BUTTON_MIDDLE; ++button)
        if (IsMouseButtonDown(button) || IsMouseButtonReleased(button)) return ACT_NONE;
    return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT) ? ACT_TURN_BACK : ACT_FLIP;
}

static ActionType shortcut(const Game *game)
{
    if (IsKeyPressed(KEY_ESCAPE)) return ACT_CLOSE;
    if (game->panel != NAME_PANEL && IsKeyPressed(KEY_M)) return ACT_MUTE;
    if (game->mode == STORY && (game->tool == BROWSE || game->tool == ROADS || game->tool == CLEAR_BRUSH) &&
        (game->panel == NO_PANEL || (game->panel == LAND_PANEL && game->city) ||
         (game->panel == BRUSH_PANEL && game->tool == CLEAR_BRUSH))) {
        if (IsKeyPressed(KEY_L)) return ACT_LAND;
        if (IsKeyPressed(KEY_R)) return ACT_ROADS;
        if (IsKeyPressed(KEY_C)) return ACT_BRUSH;
    }
    if (game->panel == LAND_PANEL && game->city) {
        if (IsKeyPressed(KEY_HOME)) return ACT_HOME;
        if (game->land_selected && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)))
            return game->land_quote.cost ? ACT_EXPAND : ACT_VISIT;
    }
    if (game->panel == TALK_PANEL)
        return IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) ? ACT_TALK_NEXT : ACT_NONE;
    if (game->panel == ALLOWANCE_PANEL && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)))
        return ACT_ALLOWANCE_LINE;
    if (game->panel == NAME_PANEL && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)))
        return ACT_CREATE;
    if (game->mode == STORY && IsKeyPressed(KEY_V)) {
        if (game->panel == FILMS_PANEL) return ACT_CLOSE;
        if (game->panel == PAUSE_PANEL || (game->tool == BROWSE && game->panel == NO_PANEL))
            return ACT_FILMS;
    }
    if (game->mode == STORY && (game->panel == NO_PANEL || game->panel == PRODUCTION_PANEL ||
                                game->panel == COUNTER_PANEL || game->panel == COUNTER_EDIT_PANEL ||
                                game->panel == FISH_PANEL || game->panel == DESTINATION_PANEL ||
                                game->panel == WORK_PANEL || game->panel == LAB_PANEL || game->panel == SCHOOL_PANEL ||
                                 game->panel == WORKSHOP_PANEL || game->panel == POLICE_PANEL ||
                                 game->panel == LEASH_PANEL || game->panel == OUTING_PANEL ||
                                 game->panel == MUSEUM_PANEL || game->panel == COOKOFF_PANEL ||
                                 game->panel == ALLOWANCE_PANEL || game->panel == CINEMA_PANEL || game->panel == JAIL_PANEL ||
                                 game->panel == FINDS_PANEL || game->panel == WARDROBE_PANEL) &&
        IsKeyPressed(KEY_SPACE)) return ACT_SPEED;
    ActionType turn = turn_key(game);
    if (game->panel == DESTINATION_PANEL) {
        DestinationMode mode = game->destination.mode;
        if (lagoon_tray(game) && IsKeyPressed(KEY_O)) return ACT_RESIDENT;
        if ((mode == DEST_INSPECT || mode == DEST_PLACE) && turn != ACT_NONE) return turn;
        if (IsKeyPressed(KEY_HOME)) return ACT_HOME;
        if (IsKeyPressed(KEY_G)) return ACT_GRID;
        if (IsKeyPressed(KEY_B)) return ACT_BUILD;
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) return ACT_CONFIRM;
    }
    if (game->panel == TASK_PANEL) {
        if (IsKeyPressed(KEY_Q)) return ACT_CLOSE;
        if (IsKeyPressed(KEY_B)) return ACT_BUILD;
    }
    if (game->panel == FINDS_PANEL && IsKeyPressed(KEY_T)) return ACT_CLOSE;
    if (game->mode == STORY && game->panel == BUILD_PANEL && IsKeyPressed(KEY_R)) return ACT_ROADS;
    if (game->panel == DECOR_PANEL || game->panel == PENNANT_PANEL) return turn;
    if (game->panel != NO_PANEL) return ACT_NONE;
    if (turn != ACT_NONE && ((game->tool == PLACE && editor_facings(game,game->preview.kind) > 1) ||
        (game->mode == SANDBOX && game->tool == BROWSE && game->selected >= 0))) return turn;
    if (game->mode == STORY && game->tool == BROWSE) {
        if (IsKeyPressed(KEY_T)) return ACT_FINDS;
        if (IsKeyPressed(KEY_Q)) return ACT_GUIDE;
        if (IsKeyPressed(KEY_E)) return ACT_MOVE;
        if (IsKeyPressed(KEY_I)) return ACT_PANTRY;
        if (IsKeyPressed(KEY_O)) return ACT_RESIDENT;
    }
    if (IsKeyPressed(KEY_B) && (game->mode == SANDBOX || game->tool == BROWSE)) return ACT_BUILD;
    if (game->mode == SANDBOX && IsKeyPressed(KEY_R)) return ACT_ROADS;
    if (IsKeyPressed(KEY_G)) return ACT_GRID;
    if (IsKeyPressed(KEY_HOME)) return ACT_HOME;
    if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) &&
        !IsKeyDown(KEY_LEFT_SHIFT) && !IsKeyDown(KEY_RIGHT_SHIFT) && IsKeyPressed(KEY_Z))
        return ACT_UNDO;
    if (game->tool == PLACE && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)))
        return ACT_CONFIRM;
    return ACT_NONE;
}

// The number keys match the chips on the cards.
static Action wardrobe_key(const Game *game)
{
    if (game->panel != WARDROBE_PANEL || game->pressed) return (Action){ACT_NONE,0};
    if (IsKeyPressed(KEY_TAB))
        return wardrobe_tab(game,IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT) ? -1 : 1);
    for (int i = 0; i < 9; ++i)
        if (IsKeyPressed(KEY_ONE+i) || IsKeyPressed(KEY_KP_1+i)) return wardrobe_card(game,i);
    return (Action){ACT_NONE,0};
}

static void camera_controls(Game *game, float dt)
{
    int x = (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) - (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D));
    int y = (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W)) - (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S));
    float distance = 600.0f * dt * (x && y ? 0.707107f : 1.0f);
    Vector2 delta = {x * distance, y * distance};
    float wheel = game->over_world ? GetMouseWheelMove() : 0;
    int steps = (wheel > 0) - (wheel < 0);
    if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) steps++;
    if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) steps--;
    Vector2 anchor = game->over_world ? game->pointer : (Vector2){VIEW_W * 0.5f, VIEW_H * 0.5f};
    if (game->panel == DESTINATION_PANEL) {
        if (x || y || steps) destination_camera(game,delta,steps,anchor);
        return;
    }
    if (game->mode == STORY && game->city) {
        if (x || y) {
            game->following = 0;
            game->house_follow = 0;
        }
        if (x || y) story_pan(&game->camera,delta);
        if (steps) story_zoom(&game->camera,steps,anchor);
    } else {
        if (x || y) camera_pan(&game->camera,delta);
        if (steps) camera_zoom(&game->camera, steps, anchor);
    }
}

// Someone in the street who isn't a resident.
static bool visitor(Action hit) { return hit.type == ACT_GARY || hit.type == ACT_STAN; }

// Include the release frame. A chord cancels capture rather than switching
// between a pan, paint and erase midway through a gesture.
static int active_button(void)
{
    int active = -1;
    for (int button = MOUSE_BUTTON_LEFT; button <= MOUSE_BUTTON_MIDDLE; button++) {
        if (!IsMouseButtonDown(button) && !IsMouseButtonReleased(button)) continue;
        if (active >= 0) return -1;
        active = button;
    }
    return active;
}

static void capture_wishes(Game *game)
{
    size_t count = city_home_count(game->city);
    if (!count || game->panel != NO_PANEL || game->drag_food < 0) return;
    // Age pauses during a visit and starts only after fullness wears off.
    // Keep the offer already queued at pickup, even before the first hover.
    game->drag_wishes = calloc(count,sizeof *game->drag_wishes);
    if (!game->drag_wishes) {
        end_drag(game);
        editor_message(game,"Couldn't check wishes. Try dragging the meal again.");
        return;
    }
    game->drag_wish_count = count;
    for (size_t i = 0; i < count; ++i) {
        const CityHome *h = city_home(game->city,i);
        game->drag_wishes[i].fish = h->fish;
        game->drag_wishes[i].offer = h->wish.offer;
    }
}

static bool planting_button(const Game *game, Action hit)
{
    return (hit.type == ACT_START_JOB || hit.type == ACT_START_ALL) &&
           (game->station == FARM || game->station == POTS);
}

static bool capture_ui(Game *game, const Art *art, int button, Action hit)
{
    // Promote only the winning pickup hit, never a bubble under another control.
    if (game->batch_shift && hit.type == ACT_COLLECT) hit.type = ACT_COLLECT_ALL;
    if (button < 0 || !in_view(game->pointer)) {
        end_drag(game);
    } else if (IsMouseButtonPressed(button)) {
        end_drag(game);
        // The confirmation overlaps both the Shift recipe row and the single
        // Plant button underneath. Wait for a pause in a run of clicks here.
        if (game->review_repeat > 0 && (hit.type == ACT_PLANT_CONFIRM || planting_button(game,hit)) &&
            fabsf(game->pointer.x-game->review_at.x) < 10 && fabsf(game->pointer.y-game->review_at.y) < 10) {
            hit = (Action){ACT_BLOCK,0};
            game->review_at = game->pointer;
            game->review_repeat = .5f;
        }
        bool map_button = button != MOUSE_BUTTON_RIGHT || game->tool == ROADS;
        game->pressed = game->over_world ? map_button : button == MOUSE_BUTTON_LEFT;
        game->panning = game->pressed && button == MOUSE_BUTTON_MIDDLE;
        game->press_at = game->pointer;
        game->pressed_action = hit;
        game->pressed_job = hit.type == ACT_SEASON_CLAIM ? season_task(&game->day,hit.value) : NULL;
        if (planting_button(game,hit)) {
            game->pressed_slots = day_slots(&game->day,game->station);
            game->pressed_next = available_slot(game);
        }
        if (game->pressed && (hit.type == ACT_MEAL || hit.type == ACT_GIFT_DRAG)) {
            editor_action(game,hit);
            if (hit.type == ACT_MEAL) capture_wishes(game);
        }
        // Only a gesture that began on the map has a world drag anchor.
        game->last_pointer = game->over_world ? game->pointer : (Vector2){-1, -1};
    }

    if (!game->pressed || in_view(game->last_pointer)) return false;
    game->over_world = false;
    const CityHome *recipient = hit.type == ACT_CIVILIAN ? city_home(game->city,(size_t)hit.value) : NULL;
    if (game->drag_food >= 0 && recipient && recipient->fish != game->drag_fish) {
        game->drag_offer = civilian_drag_offer(game,(size_t)hit.value,recipient);
        game->drag_fish = recipient->fish;
    }
    if (IsMouseButtonReleased(button)) {
        // A newly ready job can change the layout while the mouse is down.
        Action start = game->pressed_action;
        if (start.type == ACT_MEAL || start.type == ACT_GIFT_DRAG) {
            if (game->drag_food >= 0 && hit.type == ACT_RESIDENT)
                story_drop(game,hit.value);
            else if (game->drag_food >= 0 && recipient)
                story_feed_fish(game,game->drag_fish,game->drag_offer);
            else if (game->drag_food >= 0 && hit.type == ACT_MEAL)
                editor_message(game,"Drag the meal onto a hungry neighbor or their wish.");
            else if (game->drag_food >= 0 && lagoon_tray(game))
                editor_message(game,"No delivery. Your meal is back in the tray.");
            end_drag(game);
            return true;
        }
        end_drag(game);
        if (start.type == ACT_SEASON_CLAIM && game->pressed_job != season_task(&game->day,start.value))
            return true;
        bool pickup = game->panel == NO_PANEL && (start.type == ACT_MOMENT_CLAIM ||
                        start.type == ACT_FISH_CLAIM || start.type == ACT_WORK_CLAIM ||
                        start.type == ACT_STASH_CLAIM || start.type == ACT_MUSEUM_CLAIM ||
                        start.type == ACT_CRITIC_CLAIM ||
                        start.type == ACT_TUXEDO_CLAIM ||
                        start.type == ACT_COOKOFF_CLAIM || start.type == ACT_ALLOWANCE_CLAIM ||
                        start.type == ACT_CLASS_CLAIM || start.type == ACT_POLICE_RENT ||
                        start.type == ACT_LEASH_CLAIM || start.type == ACT_OUTING_CLAIM ||
                        start.type == ACT_SEASON_CLAIM);
        if (pickup && fabsf(game->pointer.x-game->press_at.x) < 6 &&
            fabsf(game->pointer.y-game->press_at.y) < 6) {
            story_deselect(game);
            editor_action(game,start);
        } else if (start.type == ACT_BRANCH_FINISH && hit.type == ACT_BRANCH_FINISH &&
                   start.value != hit.value) {
            editor_message(game,"The site or price changed. Check the jelly cost and try again.");
        } else if (start.type == hit.type && start.value == hit.value) {
            // A resized grid can put another plot or pot behind the same Plant button.
            if (planting_button(game,hit) && (game->pressed_slots != day_slots(&game->day,game->station) ||
                                               game->pressed_next != available_slot(game))) return true;
            if (game->mode == STORY && hit.type != ACT_RESIDENT && hit.type != ACT_POPUP &&
                hit.type != ACT_TRAY_SCROLL)
                story_deselect(game);
            if (hit.type == ACT_BRUSH_APPLY && game->panel == BRUSH_PANEL && game->tool == CLEAR_BRUSH) {
                int count = game->brush.count;
                bool ok = brush_confirm(game,art);
                brush_begin(game);
                game->panel = NO_PANEL;
                game->dirty |= ok;
                game->cue = ok ? CUE_PLANT : CUE_CLOSE;
                editor_message(game,ok ? TextFormat("Clearing %d. Collect the stars when ready.",count) :
                                     "Selection changed. Drag again to check the price.");
            } else if (hit.type == ACT_CAKE_PREVIEW || hit.type == ACT_CAKE_USE)
                editor_cake(game,art,hit.type);
            else {
                editor_action(game, hit);
                if ((hit.type == ACT_START_ALL && game->panel == PLANT_PANEL) ||
                    (hit.type == ACT_PLANT_CONFIRM && game->panel == PRODUCTION_PANEL)) {
                    game->review_at = game->pointer;
                    game->review_panel = game->panel;
                    game->review_repeat = .5f;
                } else if (hit.type == ACT_PLANT_DELTA) game->review_repeat = 0;
            }
        }
    }
    return true;
}

static void drag_view(Game *game)
{
    Vector2 point = game->pointer;
    float dx = point.x - game->press_at.x, dy = point.y - game->press_at.y;
    if (!game->panning && dx * dx + dy * dy < 25.0f) return;
    if (game->activity_open) story_deselect(game);
    game->following = 0;
    game->house_follow = 0;
    game->panning = true;
    Vector2 delta = {point.x - game->last_pointer.x, point.y - game->last_pointer.y};
    if (game->panel == DESTINATION_PANEL) destination_camera(game,delta,0,point);
    else if (game->mode == STORY && game->city) story_pan(&game->camera,delta);
    else camera_pan(&game->camera,delta);
    game->last_pointer = point;
}

static void story_bounds(Game *game)
{
    // Let the camera follow an irregular coastline without trapping the
    // player behind the old edges or letting them pan far into empty water.
    Vector2 center = {VIEW_W/2,VIEW_H/2};
    Vector2 c = screen_grid(game->camera, center);
    if (game->city) {
        Cell p = city_nearest_parcel(game->city,screen_cell(game->camera,center));
        float margin = game->panel == LAND_PANEL ? DAY_EDGE+.5f : .5f;
        float x = fmaxf(p.x*DAY_EDGE-margin,fminf(p.x*DAY_EDGE+8+margin,c.x));
        float y = fmaxf(p.y*DAY_EDGE-margin,fminf(p.y*DAY_EDGE+8+margin,c.y));
        if (x != c.x || y != c.y) game->camera.center = project(x,y);
        return;
    }
    Vector2 nearest = c;
    float best = INFINITY;
    for (int i = 0; i < MAP_PARCELS; i++) {
        Cell p = parcel_origin(i);
        if (!day_owned(&game->day, p)) continue;
        float x = fmaxf(p.x - .5f, fminf(p.x + DAY_EDGE - .5f, c.x));
        float y = fmaxf(p.y - .5f, fminf(p.y + DAY_EDGE - .5f, c.y));
        float d = (c.x-x)*(c.x-x) + (c.y-y)*(c.y-y);
        if (d == 0) return;
        if (d < best) {
            nearest = (Vector2){x, y};
            best = d;
        }
    }
    game->camera.center = project(nearest.x, nearest.y);
}

static bool season_keys(Game *game, const Art *art, bool inside)
{
    if (game->panel != SEASON_PANEL || game->pressed || active_button() >= 0) return false;
    float wheel = inside ? GetMouseWheelMove() : 0;
    int direction = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_PAGE_UP) || wheel > 0 ? -1 :
                    IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_PAGE_DOWN) || wheel < 0 ? 1 : 0;
    if (direction) {
        if (game->season_menu) {
            const SeasonLook *look = &season_looks[game->day.season.id];
            int option = look->page ? look->page(game,direction) : 0;
            if (option) editor_action(game,(Action){ACT_SEASON_OPTION,option});
        } else {
            int anchor = season_helper_page(game,direction);
            if (anchor) editor_action(game,(Action){ACT_SEASON_PAGE,anchor});
        }
        return true;
    }
    if (!inside || (!IsKeyPressed(KEY_ENTER) && !IsKeyPressed(KEY_KP_ENTER))) return false;
    editor_action(game,menus(game,art,false));
    return true;
}

void editor_update(Game *game, const Art *art, float dt)
{
    // Refocus can close production before the first live tick. Consume that
    // input so a press on the old Confirm can't click through to Holidays.
    bool expired = editor_expire_season_preview(game);
    if (season_refresh_panel(game) || expired) {
        editor_cancel_pointer(game);
        return;
    }
    if (game->review_repeat > 0)
        game->review_repeat = game->panel == game->review_panel ? game->review_repeat-dt : 0;
    // Keep the fallback tab selected if a missing page later reappears.
    if (game->garden_page && game->panel == PRODUCTION_PANEL && (game->station == FARM || game->station == POTS)) {
        int slots = day_slots(&game->day,game->station);
        game->garden_page = planting_page(game->station,slots,game->garden_page).index;
    }
    if (game->locate_scenery) story_locate_scenery(game,art);
    if (game->panel != CLEAR_PANEL && !(game->find_left > 0 && game->find_index < 0))
        game->clear_kind = KIND_COUNT;
    if (game->panel == NAME_PANEL) {
        size_t length = strlen(game->new_name);
        for (int c; (c = GetCharPressed()) != 0; ) {
            if (c < 32 || c > 126 || c == '|' || (c == ' ' && length == 0)) continue;
            if (length + 1 < NAME_SIZE) game->new_name[length++] = (char)c;
        }
        if (length && (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)))
            game->new_name[length - 1] = '\0';
    }
    if (game->message_time > 0) {
        game->message_time -= dt;
        if (game->message_time < 0) game->message_time = 0;
    }
    ActionType key = shortcut(game);
    if (game->drag_food >= 0 && (key == ACT_SPEED || key == ACT_MUTE)) {
        editor_action(game,(Action){key,0});
        key = ACT_NONE;
    }
    if (key != ACT_NONE) {
        bool cancel_meal = game->drag_food >= 0 && key == ACT_CLOSE;
        editor_cancel_pointer(game);
        if (!cancel_meal) editor_action(game, (Action){key, key == ACT_RESIDENT || key == ACT_MOVE ? -1 : 0});
        return;
    }

    Action change = wardrobe_key(game);
    if (change.type != ACT_NONE) {
        editor_action(game,change);
        return;
    }

    bool inside = in_view(game->pointer);
    if (season_keys(game,art,inside)) return;
    if (inside && game->panel == CITY_PANEL && !game->pressed && active_button() < 0) {
        float wheel = GetMouseWheelMove();
        if (wheel) editor_action(game,(Action){ACT_CITY_PAGE,wheel > 0 ? -1 : 1});
    }
    if (game->mode == STORY && (game->panel == NO_PANEL || lagoon_tray(game)) && game->tool == BROWSE &&
        !game->pressed && active_button() < 0 && CheckCollisionPointRec(game->pointer,tray_box())) {
        float wheel = GetMouseWheelMove();
        if (wheel) tray_scroll_by(game,wheel > 0 ? -1 : 1);
    }
    // Keep the modifier from mouse-down through release, including row hit tests.
    if (!game->pressed)
        game->batch_shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    Action hit = inside ? menus(game, art, false) : (Action){ACT_BLOCK, 0};
    bool on_resident = hit.type == ACT_RESIDENT && hit.value >= 0;
    game->over_world = (hit.type == ACT_NONE || on_resident || hit.type == ACT_CIVILIAN || visitor(hit) ||
                        hit.type == ACT_CLAIM_FIND) && game->panel == NO_PANEL;
    bool destination = game->panel == DESTINATION_PANEL;
    bool land = game->panel == LAND_PANEL && game->city;
    if (land) game->over_world = hit.type == ACT_CITY_PICK;
    if (destination)
        game->over_world = on_resident || hit.type == ACT_DEST_TILE || hit.type == ACT_SITE_SELECT ||
                           hit.type == ACT_SITE_CLAIM || hit.type == ACT_TIKI_MEET ||
                           hit.type == ACT_FIELD_JELLY || hit.type == ACT_FIELDS ||
                           (hit.type == ACT_TIKI_PANEL && hit.value == 1);
    game->hovered = -1;
    game->house_hover = 0;
    game->fish_hover = false;
    game->hover_cell = (Cell){-1, -1};
    int button = active_button();
    if (capture_ui(game, art, button, hit)) return;

    if (!game->pressed && (game->panel == NO_PANEL || destination || land)) camera_controls(game, dt);
    if (game->pressed && (game->panning || (game->tool != ROADS && game->tool != CLEAR_BRUSH)))
        drag_view(game);
    if (land) {
        story_bounds(game);
        if (game->pressed && IsMouseButtonReleased(button)) {
            bool click = !game->panning && game->over_world && game->pressed_action.type == ACT_CITY_PICK;
            end_drag(game);
            if (click) editor_action(game,(Action){ACT_CITY_PICK,0});
        }
        return;
    }
    if (destination) {
        if (game->pressed && IsMouseButtonReleased(button)) {
            // A net or a fast-moving bell may have left the pointer in
            // mid-click. Keep the original target, just as on a town walk.
            Action start = game->pressed_action;
            bool moving = start.type == ACT_FIELDS || start.type == ACT_FIELD_JELLY;
            bool click = !game->panning && game->over_world &&
                         (moving || (start.type == hit.type && start.value == hit.value));
            end_drag(game);
            if (click) editor_action(game,start);
        }
        return;
    }
    if (game->mode == STORY) story_bounds(game);

    if (game->over_world) game->hover_cell = screen_cell(game->camera, game->pointer);
    bool released = game->pressed && IsMouseButtonReleased(button);
    bool click = released && !game->panning && game->over_world;
    if (game->mode == STORY && game->panel == NO_PANEL && !game->panning &&
        (game->tool == BROWSE || game->tool == RELOCATE) && has_city_sprites(game)) {
        if (hit.type == ACT_CIVILIAN) {
            const CityHome *home = city_home(game->city,(size_t)hit.value);
            if (home) {
                game->house_hover = home->id;
                game->fish_hover = true;
            }
        } else if (hit.type == ACT_NONE && game->over_world) {
            game->house_hover = pick_house(game,art,game->pointer,&game->fish_hover);
            if (game->tool == RELOCATE) {
                CityId tile = city_sprite_at(game->city,game->hover_cell);
                if (tile) game->house_hover = tile;
            }
        }
        if (button == MOUSE_BUTTON_LEFT && IsMouseButtonPressed(button)) {
            game->house_press = game->house_hover;
            if (game->house_press && !game->fish_hover && game->tool == BROWSE) {
                HomeView view = scene_homes(game,art);
                for (size_t i = 0; i < view.count; ++i) {
                    HomeSprite s = view.items[i];
                    if (s.home && s.home->id == game->house_press && rent_hit(game,view,s,game->pointer)) {
                        game->rent_press = true;
                        break;
                    }
                }
                free_home_view(view);
            }
        }
        if (game->house_press || (game->house_hover && !game->pressed)) {
            if (click && button == MOUSE_BUTTON_LEFT) {
                if (city_pennant_by_id(game->city,game->house_press)) pennant_select(game,game->house_press);
                else if (city_location(game->city,game->house_press)) restaurant_select(game,game->house_press);
                else story_house_select(game,game->house_press,false);
                if (game->rent_press && game->panel == HOUSE_PANEL) {
                    editor_action(game,(Action){ACT_HOUSE_RENT,0});
                    game->panel = NO_PANEL;
                    game->house_selected = 0;
                }
            } else if (game->house_hover && !game->fish_hover && turn_key(game) != ACT_NONE) {
                ActionType turn = turn_key(game);
                if (city_pennant_by_id(game->city,game->house_hover)) {
                    pennant_select(game,game->house_hover);
                } else if (city_location(game->city,game->house_hover)) {
                    game->tool = RELOCATE;
                    restaurant_select(game,game->house_hover);
                } else story_house_select(game,game->house_hover,false);
                if (game->panel == HOUSE_PANEL) editor_action(game,(Action){ACT_HOUSE_MOVE,0});
                editor_action(game,(Action){turn,0});
            }
            if (released) end_drag(game);
            return;
        }
    }
    // Let wheel zoom and a map drag start on a walking resident, but never
    // turn the release into an accidental building click underneath them.
    if (visitor(hit) || (game->pressed && visitor(game->pressed_action))) {
        if (released && !game->panning && visitor(game->pressed_action))
            editor_action(game,game->pressed_action);
        if (released) end_drag(game);
        return;
    }
    if (on_resident || (game->pressed && game->pressed_action.type == ACT_RESIDENT)) {
        // A walker can leave the pointer during a long click. Resolve the
        // original recipient, never a new arrival or the building below.
        if (released && !game->panning && game->pressed_action.type == ACT_RESIDENT &&
            resident_available(game,game->pressed_action.value))
            editor_action(game,game->pressed_action);
        else if (click && game->mode == STORY) story_deselect(game);
        if (released) end_drag(game);
        return;
    }
    if (hit.type == ACT_CLAIM_FIND || (game->pressed && game->pressed_action.type == ACT_CLAIM_FIND)) {
        if (click && button == MOUSE_BUTTON_LEFT && hit.type == game->pressed_action.type &&
            hit.value == game->pressed_action.value)
            editor_action(game,hit);
        if (released) end_drag(game);
        return;
    }
    if (game->tool == CLEAR_BRUSH && game->panel == NO_PANEL) {
        if (game->pressed && !game->panning && button == MOUSE_BUTTON_LEFT) {
            if (IsMouseButtonPressed(button)) brush_begin(game);
            if (game->over_world) {
                Vector2 start = game->stroke_cell ? game->last_pointer : game->pointer;
                brush_sample(game,art,start,game->pointer);
                game->last_pointer = game->pointer;
            }
            game->stroke_cell = game->over_world;
            if (released && game->brush.count) {
                game->panel = BRUSH_PANEL;
                game->cue = CUE_TAP;
            } else if (released) editor_message(game,!game->brush.full ? "Drag over a plant or rock on your land." :
                city_work_slots(game->city,&game->day) ? "Collect a clearing star first." :
                "Both jobs are busy. Wait for a build or clearing to finish.");
        }
    } else if (game->tool == ROADS) {
        if (game->pressed && !game->panning)
            editor_paint(game, game->erasing || button == MOUSE_BUTTON_RIGHT);
    } else if (game->tool == PLACE) {
        if (game->over_world && (!game->pinned || click)) editor_preview_at(game, game->pointer);
        if (click) {
            game->pinned = game->mode == SANDBOX || preview_result(game) == PLACE_OK;
            game->message_time = 0;
        }
    } else if (game->over_world && !game->panning) {
        // A garden behind a tall house must still be movable by its tile.
        int index = -1;
        if (game->tool == RELOCATE || game->find_left > 0) {
            int tile = town_at(&game->town, footprints, game->hover_cell);
            if (game->tool == RELOCATE || tile == game->find_index) index = tile;
        }
        if (index < 0) index = pick_object(game, art, game->pointer);
        if (index >= 0 && index < game->town.count)
            game->hovered = index;
        // A frond can project into the next (possibly unowned) parcel.
        if (game->mode == STORY) {
            // Use the very same pick as a click, after HUD and resident hit tests.
            ActionType turn = turn_key(game);
            if (game->hovered >= 0 && turn != ACT_NONE) {
                editor_action(game, (Action){turn, 0});
                return;
            }
            bool scenery = index < 0 && story_scenery(game,art,click);
            if (click) {
                game->following = 0;
                game->house_follow = 0;
            }
            if (click && !scenery) story_click(game,index);
        } else if (click && game->selected != game->hovered) {
            game->selected = game->hovered;
            game->cue = game->selected < 0 ? CUE_CLOSE : CUE_TAP;
        }
    }
    if (released) end_drag(game);
}
