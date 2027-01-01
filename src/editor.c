#include "editor.h"
#include "clear_brush.h"
#include "dialogue.h"
#include "core/boardwalk.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const Vector2 view_center = {VIEW_W * 0.5f, VIEW_H * 0.5f};

void game_init(Game *game)
{
    *game = (Game){.selected = -1, .moving = -1, .hovered = -1, .bubbles = true,
                   .drag_food = -1, .focus_who = -1, .find_index = -1, .production_index = -1, .slot = -1,
                   .hover_cell = {-1, -1}, .last_cell = {-1, -1}, .clear_kind = KIND_COUNT};
    starter_town(&game->town);
    camera_home(&game->camera);
}

void editor_message(Game *game, const char *text)
{
    snprintf(game->message, sizeof game->message, "%s", text);
    game->message_time = 2.5f;
    game->sound_notice = NO_SOUND_NOTICE;
    game->focus_hint = false;
}

void story_deselect(Game *game)
{
    // Keep focus_who as the cursor for the next Wishes shortcut.
    game->focus_left = 0;
    game->activity_open = false;
    if (game->focus_hint) {
        game->message_time = 0;
        game->focus_hint = false;
    }
}

static void commit(Game *game, const Town *next)
{
    // A stroke owns one snapshot, taken only when its first cell changes.
    if (!game->painting) {
        const int capacity = sizeof game->history / sizeof game->history[0];
        if (game->history_count == capacity) {
            memmove(game->history, game->history + 1, (capacity - 1) * sizeof(Town));
            game->history_count--;
        }
        game->history[game->history_count++] = game->town;
    }
    game->town = *next;
    game->dirty = true;
}

static bool pave(Game *g, Town *town, Cell cell, bool enabled)
{
    if (enabled && city_ground(g->city,cell) == GROUND_PLANKS)
        editor_message(g,"Planks already work like a street. Asphalt needs sand.");
    if (g->mode == STORY && city_at(g->city,cell)) return false;
    if (g->mode == STORY && g->city && !town_inside(cell))
        return city_paint_road(g->city,cell,enabled);
    return g->mode == STORY ? day_road(&g->day,town,cell,enabled) :
                              town_path(town,footprints,cell,enabled);
}

void editor_paint(Game *game, bool erase)
{
    if (game->tool != ROADS) return;
    Cell end = game->hover_cell;
    Vector2 previous = game->last_pointer;
    game->last_pointer = game->pointer;
    bool extended = game->mode == STORY && game->city;
    bool tracked = extended ? game->stroke_cell : town_inside(game->last_cell);
    if (!game->over_world) {
        game->stroke_cell = false;
        game->last_cell = (Cell){-1,-1};
        return;
    }
    if (tracked && game->last_cell.x == end.x && game->last_cell.y == end.y) return;
    Cell at = tracked ? game->last_cell : end;
    game->last_cell = end;
    game->stroke_cell = true;
    if (!extended && !town_inside(at)) return;

    // Trace the actual pointer segment through the diamonds. Snapping both
    // endpoints to cell centers first makes the route depend on frame rate.
    Vector2 start = screen_grid(game->camera, previous);
    Vector2 finish = screen_grid(game->camera, game->pointer);
    float dx = fabsf(finish.x - start.x), dy = fabsf(finish.y - start.y);
    int sx = end.x > at.x ? 1 : -1, sy = end.y > at.y ? 1 : -1;
    Town next = game->town;
    size_t mark = city_road_mark(game->city);
    unsigned char before[ROAD_BYTES];
    if (game->mode == STORY && !game->painting) memcpy(before,game->day.paving,sizeof before);
    bool changed = pave(game,&next,at,!erase);
    while (at.x != end.x || at.y != end.y) {
        // Compare distances to the next grid lines as fractions of the
        // segment. Reverse the tie break on the way back through a corner.
        float tx = fabsf(at.x + sx * .5f - start.x) * dy;
        float ty = fabsf(at.y + sy * .5f - start.y) * dx;
        if (at.y == end.y || (at.x != end.x && (tx < ty || (tx == ty && sx > 0)))) {
            at.x += sx;
        } else {
            at.y += sy;
        }
        changed |= pave(game,&next,at,!erase);
    }
    if (changed) {
        if (game->mode == STORY) {
            if (!game->painting) {
                int capacity = sizeof game->road_history/sizeof game->road_history[0];
                if (game->history_count == capacity) {
                    size_t discard = game->road_marks[1];
                    city_forget_roads(game->city,discard);
                    mark -= discard;
                    for (int i = 1; i < capacity; ++i)
                        game->road_marks[i-1] = game->road_marks[i]-discard;
                    memmove(game->road_history,game->road_history+1,(capacity-1)*ROAD_BYTES);
                    --game->history_count;
                }
                game->road_marks[game->history_count] = mark;
                memcpy(game->road_history[game->history_count++],before,ROAD_BYTES);
            }
            bool expanded = !game->town.expanded_index_plus1 && next.expanded_index_plus1;
            game->town = next;
            if (expanded) story_layout_changed(game,BOATING_SCHOOL);
            else city_sync_roads(game->city,&game->town);
            game->dirty = true;
        } else commit(game, &next);
        if (!game->painting) game->cue = CUE_PATH;
        game->painting = true;
    }
}

static Footprint preview_size(const Game *game)
{
    if (game->mode == STORY && game->preview.kind == BOATING_SCHOOL)
        return (Footprint){CAMPUS_SIZE, CAMPUS_SIZE};
    return footprints[game->preview.kind];
}

void editor_preview_at(Game *game, Vector2 center)
{
    // Shift before rounding: even-sized footprints center between cells.
    Footprint size = oriented(preview_size(game), game->preview_flipped);
    Vector2 offset = project((size.w - 1) * 0.5f, (size.h - 1) * 0.5f);
    float scale = zoom_scale(game->camera.zoom);
    center.x -= offset.x * scale;
    center.y -= offset.y * scale;
    Cell origin = screen_cell(game->camera, center);
    game->preview.x = origin.x;
    game->preview.y = origin.y;
}

static void enter_tool(Game *game, Tool tool)
{
    game->panel = NO_PANEL;
    game->tool = tool;
    game->selected = game->moving = game->hovered = -1;
    game->pinned = game->erasing = false;
    game->restore_lot = 0;
    game->season_prop = false;
    game->preview_flipped = 0;
}

static void move_selected(Game *game)
{
    int selected = game->selected;
    if (selected < 0 || selected >= game->town.count) return;
    enter_tool(game, PLACE);
    game->moving = selected;
    game->preview = game->town.objects[selected];
    game->preview_flipped = game->town.flipped[selected];
    game->cue = CUE_TAP;
}

static void turn_preview(Game *game, int step)
{
    if (game->panel == PENNANT_PANEL) {
        pennant_action(game,(Action){ACT_PENNANT_MOVE,pennant_key(game,game->pennant_selected)});
        if (game->tool != PLACE) return;
    }
    bool decor = game->panel == DECOR_PANEL && game->tool == BROWSE;
    if (game->panel != NO_PANEL && !decor) return;
    if (game->tool != PLACE) {
        int index = -1;
        if (game->mode == STORY && (game->tool == BROWSE || game->tool == RELOCATE))
            index = decor ? game->decor_index : game->hovered;
        if (game->mode == SANDBOX && game->tool == BROWSE) index = game->selected;
        if (index < 0 || index >= game->town.count || !catalog_flippable(game->town.objects[index].kind)) return;
        if (game->mode == STORY) {
            story_deselect(game);
            story_action(game, (Action){ACT_MOVE, index});
        } else move_selected(game);
    }
    if (game->tool != PLACE || !catalog_flippable(game->preview.kind)) return;
    // A free move follows the pointer, even on the way to a turn button.
    // Until the player picks a destination, turn the building in place.
    int from = game->preview_flipped;
    if (!game->pinned && game->moving >= 0) {
        game->preview = game->town.objects[game->moving];
        from = game->town.flipped[game->moving];
        game->pinned = true;
    }
    int facings = catalog_rotatable(game->preview.kind) ? 4 : 2;
    game->preview_flipped = (game->preview_flipped + step + facings) % facings;
    Footprint size = preview_size(game);
    // Truncate half-tile shifts symmetrically so repeated turns never drift.
    int shift = (oriented(size, from).w - oriented(size, game->preview_flipped).w) / 2;
    game->preview.x += shift;
    game->preview.y -= shift;
    game->message_time = 0;
    game->cue = CUE_TAP;
}

static void open_panel(Game *game, Panel panel)
{
    if (game->mode == STORY) story_deselect(game);
    if (game->panel != panel) game->cue = CUE_OPEN;
    game->panel = panel;
}

static void back(Game *game)
{
    game->cue = CUE_CLOSE;
    if (game->panel == PRODUCTION_PANEL) game->garden_page = 0;
    if (game->panel == RESTAURANT_PANEL || game->panel == PRODUCTION_PANEL ||
        (game->panel == FULL_PANEL && game->full_return == NO_PANEL))
        game->branch_selected = 0;
    if (game->panel == BRUSH_PANEL) {
        game->panel = NO_PANEL;
        brush_begin(game);
    } else if (game->panel == CITY_PANEL) {
        if (game->overview.tab == CITY_PROJECTS && game->overview.project != PROJECT_MENU) {
            game->overview.project = PROJECT_MENU;
            game->overview.page = game->overview.dish_page;
        } else if (game->overview.dish >= 0) {
            game->overview.dish = -1;
            game->overview.page = game->overview.dish_page;
        } else game->panel = game->overview.parent;
        game->message_time = 0;
    } else if (game->panel == OWED_PANEL) {
        game->panel = BUILD_PANEL;
    } else if (game->panel == PENNANT_PANEL) {
        game->pennant_selected = 0;
        game->panel = NO_PANEL;
    } else if (game->panel == HOUSE_PANEL || game->panel == HOUSES_PANEL) {
        game->panel = game->panel == HOUSE_PANEL && game->house_from_list ? HOUSES_PANEL :
                      game->panel == HOUSE_PANEL ? NO_PANEL : game->house_return;
        game->house_selected = 0;
        game->message_time = 0;
    } else if (game->panel == LAND_PANEL && game->city && game->land_selected) {
        game->land_selected = false;
        game->message_time = 0;
    } else if (game->panel == CLEAR_PANEL && game->cake.preview) {
        game->cake.preview = false;
        game->camera = game->cake.previous;
        game->message_time = 0;
    } else if (game->panel == FILMS_PANEL) {
        game->panel = game->films_return;
        game->replay = 0;
        game->message_time = 0;
    } else if (game->passport_return && (game->panel == BUILD_PANEL || game->panel == LAND_PANEL ||
                                       game->panel == TASK_PANEL)) {
        game->passport_return = false;
        game->panel = PASSPORT_PANEL;
        game->message_time = 0;
    } else if (game->panel == DAILY_PANEL || game->panel == PASSPORT_PANEL) {
        game->panel = LEVEL_PANEL;
        game->message_time = 0;
    } else if (game->panel == LAB_PANEL) {
        game->panel = game->lab_return;
        game->message_time = 0;
    } else if (game->panel == FINDS_PANEL) {
        game->panel = game->finds_return;
        game->finds_return = NO_PANEL;
        game->message_time = 0;
    } else if (game->panel == OUTING_PANEL) {
        game->panel = game->outing_return;
        game->outing_return = NO_PANEL;
        game->message_time = 0;
    } else if (game->panel == MUSEUM_PANEL) {
        game->panel = game->museum_return;
        game->museum_return = NO_PANEL;
        game->message_time = 0;
    } else if (game->panel == SCHOOL_PANEL || game->panel == COOKOFF_PANEL ||
               game->panel == ALLOWANCE_PANEL) {
        game->panel = game->event_return;
        game->event_return = NO_PANEL;
        game->message_time = 0;
    } else if (game->panel == WORK_PANEL && game->work_return != NO_PANEL) {
        game->panel = game->work_return;
        game->work_return = NO_PANEL;
        game->message_time = 0;
    } else if (game->panel == FULL_PANEL) {
        game->panel = game->full_return;
        game->message_time = 0;
    } else if (game->panel == COUNTER_EDIT_PANEL || game->panel == COUNTER_PANEL) {
        if (!selected_counter(game)) {
            game->branch_selected = 0;
            game->panel = NO_PANEL;
        } else game->panel = game->panel == COUNTER_EDIT_PANEL ? COUNTER_PANEL : PRODUCTION_PANEL;
        game->message_time = 0;
    } else if (game->panel == UPGRADE_PANEL || game->panel == PLANT_PANEL) {
        game->panel = PRODUCTION_PANEL;
        game->message_time = 0;
    } else if (game->panel == RECIPES_PANEL && game->passport_book) {
        game->passport_book = false;
        game->panel = PASSPORT_PANEL;
        game->message_time = 0;
    } else if (game->panel == SALE_PANEL || game->panel == RECIPES_PANEL) {
        game->panel = PANTRY_PANEL;
        game->message_time = 0;
    } else if (game->panel != NO_PANEL) {
        game->panel = game->panel == HELP_PANEL || game->panel == RESET_PANEL
                    ? PAUSE_PANEL : NO_PANEL;
    } else if (game->tool == PLACE) {
        int original = game->moving;
        bool restore = game->restore_lot != 0;
        bool prop = game->season_prop;
        bool branch = game->branch_preview;
        enter_tool(game, BROWSE);
        if (game->pennant_moving) {
            game->panel = game->pennant_selected ? PENNANT_PANEL : BUILD_PANEL;
            game->pennant_moving = 0;
            game->message_time = 0;
        }
        if (branch) {
            CityId moving = game->branch_moving;
            game->branch_preview = false;
            game->branch_moving = 0;
            game->branch_number = 0;
            if (moving) restaurant_select(game,moving);
            else game->panel = CITY_PANEL;
        }
        if (game->mode == STORY && civilian_house_kind(game->preview.kind)) {
            game->panel = game->house_moving ? HOUSE_PANEL : HOUSES_PANEL;
            game->house_moving = 0;
            game->message_time = 0;
        }
        if (restore || prop) {
            game->panel = restore ? BUILD_PANEL : SEASON_PANEL;
            game->message_time = 0;
        }
        if (game->mode == SANDBOX) game->selected = original;
        if (original < 0 && game->mode == SANDBOX) game->panel = BUILD_PANEL;
    } else if (game->tool == ROADS || game->tool == CLEAR_BRUSH ||
               game->tool == RELOCATE || game->selected >= 0) {
        enter_tool(game, BROWSE);
    } else if (game->mode == STORY && game->activity_open && game->focus_left > 0) {
        story_deselect(game);
    } else {
        open_panel(game, PAUSE_PANEL);
    }
}

bool editor_expire_season_preview(Game *game)
{
    // Only the first placement is an offer. Moving an existing building can finish.
    if (!game->season_prop || game->tool != PLACE || game->panel != NO_PANEL ||
        season_can_place(&game->day)) return false;
    game->pressed = game->panning = game->over_world = false;
    back(game);
    return true;
}

static void story_land_tool(Game *game, ActionType action)
{
    if (game->tool != BROWSE && game->tool != ROADS && game->tool != CLEAR_BRUSH) return;
    if (action == ACT_LAND && game->panel == LAND_PANEL) {
        // L closes the map; Escape still backs out of the selection first.
        game->land_selected = false;
        game->message_time = 0;
        back(game);
        return;
    }
    if (action == ACT_ROADS && !day_built(&game->day,PINEAPPLE_LOT)) {
        editor_message(game,"Place the Pineapple before paving streets.");
        return;
    }
    if (action == ACT_BRUSH && !day_has_cleared(&game->day)) {
        editor_message(game,day_expansions(&game->day) ?
            "Clear one plant or rock first." : "Buy a parcel to unlock clearing.");
        return;
    }
    if (game->panel == LAND_PANEL && game->land_selected) {
        // Visit checks actual ownership, even for an unquoted, unreachable plot.
        story_action(game,(Action){ACT_VISIT,0});
        if (game->panel == LAND_PANEL) {
            editor_message(game,"Choose a parcel you own to pave or clear.");
            return;
        }
    }
    story_deselect(game);
    brush_begin(game);
    Tool tool = action == ACT_ROADS ? ROADS : action == ACT_BRUSH ? CLEAR_BRUSH : BROWSE;
    enter_tool(game,game->tool == tool ? BROWSE : tool);
    game->passport_return = false;
    game->find_left = game->message_time = 0;
    game->clear_kind = KIND_COUNT;
    game->cue = CUE_TAP;
    if (action == ACT_LAND) story_action(game,(Action){ACT_LAND,0});
}

static void confirm(Game *game)
{
    if (game->tool != PLACE) return;
    if (!game->pinned) {
        editor_message(game, "Click a spot in town first.");
        return;
    }
    Object obj = game->preview;
    int index = game->moving;
    Town next = game->town;
    if (!town_place_facing(&next, footprints, obj, index, game->preview_flipped)) {
        static const char *const reason[] = {
            [PLACE_OUTSIDE] = "Keep the whole footprint inside town.",
            [PLACE_OCCUPIED] = "Something is already here.",
            [PLACE_PATH] = "Clear the road here first.",
            [PLACE_FULL] = "The town is full.",
            [PLACE_INVALID] = "This item cannot be placed."
        };
        editor_message(game, reason[town_check_facing(&game->town, footprints, obj, index, game->preview_flipped)]);
        return;
    }
    if (index < 0 || obj.x != game->town.objects[index].x || obj.y != game->town.objects[index].y ||
        game->preview_flipped != game->town.flipped[index]) {
        commit(game, &next);
        game->cue = CUE_PLACE;
    }
    enter_tool(game, BROWSE);
    game->selected = index < 0 ? game->town.count - 1 : index;
}

// The target set depends on the visible sprite shapes, including secondary
// plants. Resolve it with the same art as map picking on both clicks.
void editor_cake(Game *g, const Art *art, ActionType action)
{
    if (g->mode != STORY || g->tool != BROWSE || g->panel != CLEAR_PANEL) return;
    if (action == ACT_CAKE_PREVIEW && !g->cake.preview) {
        CakeArea area = story_cake_area(g,art);
        if (!area.count) return;
        g->cake.area = area;
        g->cake.preview = true;
        g->cake.until = 0;
        g->cake.previous = g->camera;
        // Frame the five-tile diamond clear of the confirmation board.
        g->camera.zoom = ZOOM_MAX-1;
        g->camera.center = project(area.center.x,area.center.y);
        float z = zoom_scale(g->camera.zoom);
        g->camera.center.x += 230/z;
        g->camera.center.y -= 30/z;
        g->message_time = 0;
        g->cue = CUE_OPEN;
    } else if (action == ACT_CAKE_USE && g->cake.preview) {
        if (g->day.jelly < CAKE_JELLY_PRICE) return;
        if (!story_use_cake(g,art)) {
            back(g);
            editor_message(g,"The area changed. Check the preview again.");
            return;
        }
        g->cake.until = g->clock.ticks + CAKE_BURST_TICKS;
        g->clear_kind = KIND_COUNT;
    }
}

void editor_save_failed(Game *game, bool switching)
{
    bool retry = game->panel == SAVE_ERROR_PANEL;
    if (!retry) game->save_return = game->panel;
    game->panel = SAVE_ERROR_PANEL;
    game->save_switch = switching;
    game->confirm_discard = false;
    game->leave = game->quit = false;
    game->dirty = true;
    game->message_time = 0;
    if (retry && !story_save_conflict(game)) editor_message(game,"Couldn't save yet. Your town is still open.");
}

static void save_error_action(Game *g, Action action)
{
    bool conflict = story_save_conflict(g);
    if (action.type == ACT_CLOSE) {
        if (g->confirm_discard) g->confirm_discard = false;
        else {
            g->panel = g->save_return;
            g->save_switch = false;
            editor_message(g,conflict ? "Town changed or deleted. This window can't save edits." :
                                        "Changes still unsaved. Autosave will retry.");
        }
    } else if (action.type == ACT_RETRY_SAVE && !g->confirm_discard && !conflict) {
        g->leave = g->save_switch;
        g->quit = !g->save_switch;
    } else if ((action.type == ACT_DISCARD_QUIT && !g->save_switch) ||
               (action.type == ACT_DISCARD_SWITCH && g->save_switch && conflict)) {
        // A second click on the original button must never discard changes.
        if (action.value == 0) g->confirm_discard = true;
        else if (action.value == 1 && g->confirm_discard) {
            if (g->save_switch) g->leave = true;
            else g->quit = true;
        }
    }
}

void editor_action(Game *game, Action action)
{
    if (game->panel == SOUND_ERROR_PANEL) {
        if (action.type == ACT_CLOSE) game->confirm_discard = false;
        else if (action.type == ACT_RETRY_SAVE && !game->confirm_discard) game->quit = true;
        else if (action.type == ACT_DISCARD_QUIT) {
            if (!action.value) game->confirm_discard = true;
            else if (action.value == 1 && game->confirm_discard) game->quit = true;
        }
        return;
    }
    if ((game->following || game->house_follow) && action.type != ACT_BLOCK && action.type != ACT_NONE &&
        action.type != ACT_SPEED && action.type != ACT_MUTE && action.type != ACT_FULLSCREEN &&
        action.type != ACT_GRID && action.type != ACT_ZOOM) {
        game->following = 0;
        game->house_follow = 0;
        if (action.type == ACT_CLOSE && game->panel == NO_PANEL && game->tool == BROWSE) return;
    }
    if (action.type == ACT_FULLSCREEN) {
        game->toggle_fullscreen = true;
        game->cue = CUE_TAP;
        return;
    }
    if (action.type == ACT_MUTE && game->panel != NAME_PANEL) {
        game->sound.muted = !game->sound.muted;
        game->cue = CUE_TAP;
        return;
    }
    if (game->panel == SAVE_ERROR_PANEL) {
        save_error_action(game,action);
        return;
    }
    if (game->panel == TALK_PANEL) {
        int *line = story_saved_line(&game->day,game->talk_scene);
        if (action.type == ACT_TALK_NEXT && story_line(game->talk_scene,game->talk_index+1)) {
            ++game->talk_index;
            if (line) {
                *line = game->talk_index+1;
                game->dirty = true;
            }
            game->cue = CUE_TAP;
        } else if (action.type == ACT_CLOSE || action.type == ACT_TALK_SKIP || action.type == ACT_TALK_NEXT) {
            if (line) {
                // Nothing else in the town tells that a newcomer has had their say.
                *line = game->talk_scene >= TALK_BILL ? LINES_DONE : 0;
                game->dirty = true;
            }
            if (game->talk_scene == season_scene(&game->day)) {
                season_told(&game->day);
                game->dirty = true;
            }
            int owed = game->day.snow.owed;
            if (game->talk_scene >= TALK_SNOW && game->talk_scene <= TALK_SNOW_FAREWELL &&
                game->talk_scene == snow_scene(&game->day) && snow_told(&game->day,snow_dialogue(&game->day))) {
                game->dirty = true;
                int held = game->day.snow.owed & ~owed;
                if (held) editor_message(game,TextFormat("Prize storage full. %s is still owed. You can continue.",
                                                         held & 1 ? "Pink Coral Tree" : "Silver Tree"));
            }
            game->panel = game->talk_return;
            game->talk_pause = TALK_PAUSE;
            if (game->panel == SNOW_PANEL) {
                game->snow_pick = 0;
                if (!snow_open(&game->day) || snow_dialogue(&game->day)) game->panel = NO_PANEL;
            }
            game->cue = CUE_CLOSE;
        }
        return;
    }
    if (action.type == ACT_SOUND) {
        if (game->panel == TITLE_PANEL || game->panel == PAUSE_PANEL) {
            game->sound_return = game->panel;
            open_panel(game, SOUND_PANEL);
        }
        return;
    }
    if (game->panel == SOUND_PANEL) {
        if (action.type == ACT_CLOSE) {
            game->panel = game->sound_return;
            game->cue = CUE_CLOSE;
        } else if (action.type == ACT_RETRY_SAVE && game->sound_unsaved) {
            game->retry_sound = true;
        } else if ((action.type == ACT_QUIETER || action.type == ACT_LOUDER) &&
                   action.value >= 0 && action.value < MIX_COUNT) {
            int *level = &game->sound.level[action.value];
            int next = *level + (action.type == ACT_LOUDER ? 10 : -10);
            next = next < 0 ? 0 : next > 100 ? 100 : next;
            if (next != *level) game->cue = CUE_TAP;
            *level = next;
        }
        return;
    }
    if (game->panel == NAME_PANEL || game->panel == DELETE_PANEL) {
        if (action.type == ACT_CLOSE) {
            game->panel = TITLE_PANEL;
            game->cue = CUE_CLOSE;
        }
        if (game->panel == NAME_PANEL && action.type == ACT_CREATE) {
            game->launch = game->new_game = true;
            game->next_mode = STORY;
            game->cue = CUE_TAP;
        }
        if (game->panel == DELETE_PANEL && action.type == ACT_DELETE_YES) {
            game->erase_save = true;
            game->cue = CUE_TAP;
        }
        return;
    }
    if (game->panel == TITLE_PANEL) {
        if (action.type == ACT_QUIT) game->quit = true;
        if (action.type == ACT_CONTACT) {
            game->cue = CUE_TAP;
            OpenURL("https://merckel.dev");
            return;
        }
        if (action.type == ACT_SANDBOX) {
            game->launch = true;
            game->next_mode = SANDBOX;
            game->cue = CUE_TAP;
        }
        if ((action.type == ACT_PLAY || action.type == ACT_DELETE) &&
            action.value >= 0 && action.value < SAVE_COUNT) {
            game->town_slot = action.value;
            SlotState state = game->saves[action.value].state;
            if (state == SLOT_INVALID) return;
            if (action.type == ACT_DELETE) {
                if (state == SLOT_SAVED) open_panel(game, DELETE_PANEL);
            } else if (state == SLOT_FREE) {
                memset(game->new_name, 0, sizeof game->new_name);
                open_panel(game, NAME_PANEL);
            } else {
                game->launch = true;
                game->new_game = false;
                game->next_mode = STORY;
                game->cue = CUE_TAP;
            }
        }
        return;
    }
    if (action.type == ACT_TITLE) {
        game->leave = true;
        game->cue = CUE_CLOSE;
        return;
    }
    if (game->panel == DESTINATION_PANEL) {
        destination_action(game,action);
        return;
    }
    if (action.type == ACT_SKY && game->panel == NO_PANEL) {
        int t = game->sky_ticks;
        bool night = t >= DAYLIGHT_TICKS;
        int seconds = ((night ? SKY_TICKS : DAYLIGHT_TICKS)-t+SIM_HZ-1)/SIM_HZ;
        editor_message(game,TextFormat("%s in %d:%02d   /   10 min day, 5 min night   /   System clock",
                                      night ? "Sunrise" : "Sunset",seconds/60,seconds%60));
        game->cue = CUE_TAP;
        return;
    }
    if (action.type == ACT_LIGHT_PANEL && game->mode == SANDBOX && game->panel == NO_PANEL &&
        game->selected >= 0 && game->selected < game->town.count &&
        light_type(game->town.objects[game->selected].kind) >= 0) {
        game->decor_index = game->selected;
        open_panel(game,DECOR_PANEL);
        return;
    }
    if (game->panel == DECOR_PANEL) {
        int index = game->decor_index;
        if (index < 0 || index >= game->town.count) {
            back(game);
            return;
        }
        int kind = game->town.objects[index].kind;
        if (action.type == ACT_LIGHT_MODE && light_type(kind) >= 0) {
            int mode = action.value;
            if (mode < 0 || mode > 10 || game->town.light_mode[index] == mode) return;
            if (game->mode == STORY) {
                if (!day_set_light(&game->day,&game->town,index,mode)) return;
                game->dirty = true;
            } else {
                Town next = game->town;
                next.light_mode[index] = (unsigned char)mode;
                commit(game,&next);
            }
            game->cue = CUE_TAP;
            return;
        }
        if (action.type == ACT_POSTER_FLIP && kind == WANTED_POSTER) {
            game->poster_flipped = !game->poster_flipped;
            game->cue = CUE_TAP;
            return;
        }
    }
    if (action.type == ACT_FLIP || action.type == ACT_TURN_BACK) {
        turn_preview(game, action.type == ACT_FLIP ? 1 : -1);
        return;
    }
    if (game->mode == STORY) {
        if (action.type == ACT_RESET || action.type == ACT_RESET_YES) return;
        if ((action.type == ACT_LAND || action.type == ACT_ROADS || action.type == ACT_BRUSH) &&
            (game->panel == NO_PANEL || (game->panel == LAND_PANEL && game->city) ||
             (game->panel == BRUSH_PANEL && game->tool == CLEAR_BRUSH) ||
             (game->panel == BUILD_PANEL && action.type == ACT_ROADS))) {
            story_land_tool(game,action.type);
            return;
        }
        if (action.type == ACT_GARY) {
            if (game->panel == NO_PANEL && game->tool == BROWSE && game->drag_food < 0 &&
                game->gary.visible) {
                story_deselect(game);
                gary_greet(game);
            }
            return;
        }
        if (action.type == ACT_QUEST_PAGE && action.value == KELP_PAGE) {
            if (game->panel == TASK_PANEL && day_built(&game->day,NET_LOT)) {
                game->quest_page = KELP_PAGE;
                game->cue = CUE_TAP;
            }
            return;
        }
        if (action.type == ACT_KELP_CLAIM) {
            Payout paid;
            if (game->panel != TASK_PANEL || game->quest_page != KELP_PAGE ||
                !day_kelp_claim(&game->day,&paid)) return;
            pickup_reward(game,game->pointer,paid);
            editor_message(game,TextFormat("Best Frenemies!   +%d coins   +%d XP   +%d jelly",
                                           paid.coins,paid.xp,paid.jelly));
            game->cue = CUE_COLLECT;
            game->dirty = true;
            return;
        }
        if (game->tool == ROADS && action.type == ACT_ERASER) {
            game->erasing = !game->erasing;
            game->cue = CUE_TAP;
            return;
        }
        if (game->tool == ROADS && action.type == ACT_UNDO) {
            if (!game->history_count) {
                editor_message(game,"No asphalt strokes to undo.");
                return;
            }
            FirstDay next = game->day;
            Town town = game->town;
            int last = game->history_count-1;
            if (day_roads_restore(&next,&town,game->road_history[last]) &&
                (!game->city || city_validate_layout(game->city,&town)) &&
                (!game->city || city_undo_roads(game->city,game->road_marks[last]))) {
                game->town = town;
                game->day = next;
                --game->history_count;
                game->dirty = true;
                game->cue = CUE_TAP;
                story_layout_changed(game,-1);
            } else {
                game->history_count = 0;
                city_forget_roads(game->city,city_road_mark(game->city));
                editor_message(game,"The town has changed. This street no longer fits.");
            }
            return;
        }
        if (action.type == ACT_HOME) {
            story_camera(&game->camera);
            if (game->panel == LAND_PANEL && game->city) {
                game->land_selected = false;
                game->camera.zoom = ZOOM_MIN;
            }
            game->cue = CUE_TAP;
            return;
        }
        if (action.type == ACT_MOVE || action.type == ACT_BUILD ||
            action.type == ACT_CONFIRM || action.type >= ACT_SPEED) {
            story_action(game, action);
            if ((action.type == ACT_EXPAND || action.type == ACT_CLEAR_JOB || action.type == ACT_CLAIM_FIND) &&
                day_reserve_campus(&game->day,&game->town)) story_layout_changed(game,BOATING_SCHOOL);
            if (game->panel != NO_PANEL || game->tool != BROWSE) story_deselect(game);
            return;
        }
        if (action.type >= ACT_BUILD && action.type <= ACT_UNDO) return;
    }
    int selected = game->selected;
    switch (action.type) {
    case ACT_NONE:
    case ACT_BLOCK: break;
    case ACT_CLOSE: back(game); break;
    case ACT_PAUSE: open_panel(game, PAUSE_PANEL); break;
    case ACT_HELP: open_panel(game, HELP_PANEL); break;
    case ACT_RESET: open_panel(game, RESET_PANEL); break;
    case ACT_RESET_YES:
        starter_town(&game->town);
        game->history_count = 0;
        game->dirty = true;
        enter_tool(game, BROWSE);
        camera_home(&game->camera);
        game->cue = CUE_CLOSE;
        break;
    case ACT_QUIT: game->quit = true; break;
    case ACT_HOME: camera_home(&game->camera); game->cue = CUE_TAP; break;
    case ACT_ZOOM: {
        int zoom = game->camera.zoom;
        if (game->city && game->mode == STORY)
            story_zoom(&game->camera,action.value,view_center);
        else camera_zoom(&game->camera, action.value, view_center);
        if (game->camera.zoom != zoom) game->cue = CUE_TAP;
        break;
    }
    case ACT_GRID: game->grid = !game->grid; game->cue = CUE_TAP; break;
    case ACT_BUBBLES: game->bubbles = !game->bubbles; game->cue = CUE_TAP; break;
    case ACT_BUILD:
        enter_tool(game, BROWSE);
        open_panel(game, BUILD_PANEL);
        break;
    case ACT_TAB:
        if (action.value >= 0 && action.value < TAB_COUNT) {
            game->tab = action.value;
            game->cue = CUE_TAP;
        }
        break;
    case ACT_SEASON_SHEET:
        if (action.value >= 0 && action.value < season_first(season_count)) {
            game->season_sheet = action.value;
            game->cue = CUE_TAP;
        }
        break;
    case ACT_PICK:
        if (!catalog_placeable(action.value)) break;
        enter_tool(game, PLACE);
        game->preview.kind = action.value;
        editor_preview_at(game, view_center);
        game->cue = CUE_TAP;
        break;
    case ACT_ROADS:
        enter_tool(game, game->tool == ROADS ? BROWSE : ROADS);
        game->cue = CUE_TAP;
        break;
    case ACT_ERASER: game->erasing = !game->erasing; game->cue = CUE_TAP; break;
    case ACT_CONFIRM: confirm(game); break;
    case ACT_MOVE: move_selected(game); break;
    case ACT_REMOVE: {
        Town next = game->town;
        if (town_remove(&next, selected)) {
            commit(game, &next);
            enter_tool(game, BROWSE);
            game->cue = CUE_STASH;
        }
        break;
    }
    case ACT_UNDO:
        if (game->history_count == 0) {
            editor_message(game, "Nothing to undo.");
            break;
        }
        game->town = game->history[--game->history_count];
        game->cue = CUE_TAP;
        game->dirty = true;
        if (game->tool != ROADS) enter_tool(game, BROWSE);
        break;
    default: break;
    }
}
