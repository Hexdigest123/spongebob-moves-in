#include "editor.h"
#include "dialogue.h"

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
    return g->mode == STORY ? day_road(&g->day,town,cell,enabled) :
                              town_path(town,footprints,cell,enabled);
}

void editor_paint(Game *game, bool erase)
{
    if (game->tool != ROADS) return;
    Cell end = game->hover_cell;
    Vector2 previous = game->last_pointer;
    game->last_pointer = game->pointer;
    if (game->last_cell.x == end.x && game->last_cell.y == end.y) return;
    Cell at = town_inside(game->last_cell) ? game->last_cell : end;
    game->last_cell = end;
    if (!game->over_world || !town_inside(at)) return;

    // Trace the actual pointer segment through the diamonds. Snapping both
    // endpoints to cell centers first makes the route depend on frame rate.
    Vector2 start = screen_grid(game->camera, previous);
    Vector2 finish = screen_grid(game->camera, game->pointer);
    float dx = fabsf(finish.x - start.x), dy = fabsf(finish.y - start.y);
    int sx = end.x > at.x ? 1 : -1, sy = end.y > at.y ? 1 : -1;
    Town next = game->town;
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
                    memmove(game->road_history,game->road_history+1,(capacity-1)*ROAD_BYTES);
                    --game->history_count;
                }
                memcpy(game->road_history[game->history_count++],before,ROAD_BYTES);
            }
            bool expanded = !game->town.expanded_index_plus1 && next.expanded_index_plus1;
            game->town = next;
            if (expanded) story_layout_changed(game,BOATING_SCHOOL);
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
    if (game->panel == FILMS_PANEL) {
        game->panel = game->films_return;
        game->replay = 0;
        game->message_time = 0;
    } else if (game->panel == DAILY_PANEL) {
        game->panel = LEVEL_PANEL;
        game->message_time = 0;
    } else if (game->panel == LAB_PANEL) {
        game->panel = game->lab_return;
        game->message_time = 0;
    } else if (game->panel == WORK_PANEL && game->work_return != NO_PANEL) {
        game->panel = game->work_return;
        game->work_return = NO_PANEL;
        game->message_time = 0;
    } else if (game->panel == FULL_PANEL) {
        game->panel = game->full_return;
        game->message_time = 0;
    } else if (game->panel == UPGRADE_PANEL) {
        game->panel = PRODUCTION_PANEL;
        game->message_time = 0;
    } else if (game->panel == SALE_PANEL || game->panel == RECIPES_PANEL) {
        game->panel = PANTRY_PANEL;
        game->message_time = 0;
    } else if (game->panel != NO_PANEL) {
        game->panel = game->panel == HELP_PANEL || game->panel == RESET_PANEL
                    ? PAUSE_PANEL : NO_PANEL;
    } else if (game->tool == PLACE) {
        int original = game->moving;
        enter_tool(game, BROWSE);
        if (game->mode == SANDBOX) game->selected = original;
        if (original < 0 && game->mode == SANDBOX) game->panel = BUILD_PANEL;
    } else if (game->tool == ROADS || game->tool == RELOCATE || game->selected >= 0) {
        enter_tool(game, BROWSE);
    } else if (game->mode == STORY && game->activity_open && game->focus_left > 0) {
        story_deselect(game);
    } else {
        open_panel(game, PAUSE_PANEL);
    }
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

void editor_action(Game *game, Action action)
{
    if (action.type == ACT_MUTE && game->panel != NAME_PANEL) {
        game->sound.muted = !game->sound.muted;
        game->cue = CUE_TAP;
        return;
    }
    if (game->panel == TALK_PANEL) {
        bool karen = game->talk_scene == TALK_KAREN;
        if (action.type == ACT_TALK_NEXT && story_line(game->talk_scene,game->talk_index+1)) {
            ++game->talk_index;
            if (karen) {
                game->day.karen_line = game->talk_index+1;
                game->dirty = true;
            }
            game->cue = CUE_TAP;
        } else if (action.type == ACT_CLOSE || action.type == ACT_TALK_SKIP || action.type == ACT_TALK_NEXT) {
            if (karen) {
                game->day.karen_line = 0;
                game->dirty = true;
            }
            game->panel = game->talk_return;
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
        if (action.type == ACT_GARY) {
            if (game->panel == NO_PANEL && game->tool == BROWSE && game->drag_food < 0 &&
                game->gary.visible) {
                story_deselect(game);
                if (game->gary.searching) editor_message(game,"You found Gary!");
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
        if (action.type == ACT_ROADS && (game->panel == NO_PANEL || game->panel == BUILD_PANEL) &&
            (game->tool == BROWSE || game->tool == ROADS)) {
            if (!day_built(&game->day,PINEAPPLE_LOT)) {
                editor_message(game,"Place the Pineapple before paving streets.");
                return;
            }
            story_deselect(game);
            enter_tool(game,game->tool == ROADS ? BROWSE : ROADS);
            game->cue = CUE_TAP;
            game->find_left = game->message_time = 0;
            return;
        }
        if (game->tool == ROADS && action.type == ACT_ERASER) {
            game->erasing = !game->erasing;
            game->cue = CUE_TAP;
            return;
        }
        if (game->tool == ROADS && action.type == ACT_UNDO) {
            if (!game->history_count) editor_message(game,"No asphalt strokes to undo.");
            else if (day_roads_restore(&game->day,&game->town,game->road_history[game->history_count-1])) {
                --game->history_count;
                game->dirty = true;
                game->cue = CUE_TAP;
                story_layout_changed(game,-1);
            } else {
                game->history_count = 0;
                editor_message(game,"The town has changed. This street no longer fits.");
            }
            return;
        }
        if (action.type == ACT_HOME) {
            story_camera(&game->camera);
            game->cue = CUE_TAP;
            return;
        }
        if (action.type == ACT_MOVE || action.type == ACT_BUILD ||
            action.type == ACT_CONFIRM || action.type >= ACT_SPEED) {
            story_action(game, action);
            if ((action.type == ACT_EXPAND || action.type == ACT_CLEAR_JOB) &&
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
        camera_zoom(&game->camera, action.value, view_center);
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
