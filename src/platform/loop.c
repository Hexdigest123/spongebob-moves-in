#include "core/day_codec.h"
#include "core/counter.h"
#include "core/elapsed.h"
#include "city_menu.h"
#include "dialogue.h"
#include "editor.h"
#include "platform/intro.h"
#include "platform/mixer.h"
#include "platform/storage.h"
#include "platform/wall_clock.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/hunt.h"
#include "render/outfit_art.h"
#include "render/party.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int64_t utc_ticks(void) {
  struct timespec now;
  if (!wall_time(&now))
    now = (struct timespec){.tv_sec = time(NULL)};
  if (now.tv_sec <= 0 || now.tv_sec > (INT64_MAX - SIM_HZ) / SIM_HZ)
    return 0;
  return (int64_t)now.tv_sec * SIM_HZ +
         (int64_t)now.tv_nsec * SIM_HZ / 1000000000;
}

static void catch_up(Game *game, int64_t now) {
  if (!now || now == game->day.saved_at)
    return;
  LevelProgress progress = level_progress(&game->day);
  int stage = story_stage(&game->day);
  if (game->day.saved_at > 0 && now > game->day.saved_at) {
    BranchSites building = game->day.branch_sites;
    city_houses_away(game->city,now-game->day.saved_at,game->day.saved_fast);
    restaurant_queue_openings(game,building);
  }
  uint64_t completed = day_elapsed(&game->day, now);
  story_build_feedback(game, completed, progress, stage);
  game->dirty = true;
}

// Each local quarter-hour starts with ten minutes of daylight. Read wall
// time even on the first frame after a load, movie or focus change.
static void local_clock(Game *g) {
  struct timespec now;
  g->local_date = 0;
  g->sky_ticks = DAYLIGHT_TICKS / 2;
  if (!wall_time(&now))
    return;
  const struct tm *local = localtime(&now.tv_sec);
  if (!local)
    return;
  g->sky_ticks = sky_phase(local->tm_min, local->tm_sec, now.tv_nsec);
  // Calendar boundaries follow local midnight, including short and long
  // daylight-saving days. Only the sky wraps every fifteen minutes.
  if (local->tm_year >= 70 && local->tm_year <= 8099)
    g->local_date = (local->tm_year + 1900) * 10000 +
                    (local->tm_mon + 1) * 100 + local->tm_mday;
}

typedef struct {
  char sandbox[4096], towns[SAVE_COUNT][4096];
  uint64_t revisions[SAVE_COUNT]; // Selector snapshots, rechecked before deletion.
  City *city; // Owns only the active Story slot's expansion.
} SavePaths;

static bool front_end(const Game *game) {
  return game->panel == TITLE_PANEL || game->panel == NAME_PANEL ||
         game->panel == DELETE_PANEL || game->panel == SOUND_ERROR_PANEL ||
         (game->panel == SOUND_PANEL && game->sound_return == TITLE_PANEL);
}

static void recover_sound_path(Mixer *mixer, Game *game, const SavePaths *paths) {
  if (*mixer->settings_path)
    return;
  // A failed startup lookup must not bind a running Sandbox to a new file.
  char layout[sizeof paths->sandbox];
  if (*paths->sandbox)
    mixer_restore_path(mixer, &game->sound, paths->sandbox);
  else if (layout_path(layout, sizeof layout))
    mixer_restore_path(mixer, &game->sound, layout);
}

static void sound_save_notice(Game *game, bool pending) {
  // The message can outlive Settings. Only replace our own live notice.
  if (game->message_time > 0 && game->sound_notice == NO_SOUND_NOTICE)
    return;
  if (pending && game->panel != SAVE_ERROR_PANEL) {
    editor_message(game, "Sound settings not saved. Retrying shortly.");
    game->sound_notice = SOUND_SAVE_PENDING;
  } else if (!pending && game->panel == SOUND_PANEL) {
    editor_message(game, "Sound settings saved.");
    game->sound_notice = SOUND_SAVE_SUCCESS;
  } else if (game->sound_notice != NO_SOUND_NOTICE) {
    game->message_time = 0;
    game->sound_notice = NO_SOUND_NOTICE;
  }
}

static void reset_session(Game *game) {
  AudioSettings settings = game->sound;
  AudioCue cue = game->cue;
  game_init(game);
  game->sound = settings;
  game->cue = cue;
}

static void choose_town(Game *game, SavePaths *paths) {
  city_free(paths->city);
  paths->city = NULL;
  reset_session(game);
  game->panel = TITLE_PANEL;
  if (!layout_path(paths->sandbox, sizeof paths->sandbox)) {
    editor_message(game, "Save folder unavailable.");
    for (int i = 0; i < SAVE_COUNT; i++)
      game->saves[i].state = SLOT_INVALID;
    return;
  }
  for (int i = 0; i < SAVE_COUNT; i++) {
    SaveSlot *slot = &game->saves[i];
    char *path = paths->towns[i];
    int n = snprintf(path, sizeof paths->towns[i], "%s.town%d", paths->sandbox,
                     i + 1);
    slot->state = SLOT_INVALID;
    if (n <= 0 || (size_t)n + 4 >= sizeof paths->towns[i])
      continue;
    StoryFileState state = city_slot_preview(&slot->day, path, &paths->revisions[i], &slot->newer);
    if (state == STORY_SAVED)
      slot->state = SLOT_SAVED;
    else if (state == STORY_ABSENT && !FileExists(path))
      slot->state = SLOT_FREE;
  }
}

static bool paused(const Game *game) {
  return front_end(game) || game->panel == PAUSE_PANEL ||
         game->panel == HELP_PANEL || game->panel == RESET_PANEL ||
         game->panel == SOUND_PANEL || game->panel == FILMS_PANEL ||
         game->panel == SAVE_ERROR_PANEL;
}

static bool open_layout(Game *game, const char *path) {
  if (!path[0]) {
    editor_message(game,
                   "Save folder unavailable. This session won't be saved.");
    return false;
  }
  if (!FileExists(path) || town_load(&game->town, footprints, path))
    return true;

  // Keep an unreadable or newer save intact. Editing the starter layout
  // in this session must never overwrite that file.
  TraceLog(LOG_WARNING, "Cannot read layout: %s", path);
  editor_message(game, "Couldn't load your layout. Autosave is off.");
  return false;
}

static bool save_game(Game *game, const SavePaths *paths) {
  const char *path =
      game->mode == STORY ? paths->towns[game->town_slot] : paths->sandbox;
  if (game->mode == STORY ? city_slot_update(paths->city, path)
                          : town_save(&game->town, path)) {
    game->dirty = false;
    return true;
  }
  TraceLog(LOG_WARNING, "Could not save layout: %s", path);
  if (game->mode == STORY && city_slot_busy(paths->city))
    editor_message(game, "Another window is saving this town. Try again shortly.");
  else if (game->mode == STORY && city_slot_conflict(paths->city))
    editor_message(game, "Another window changed this slot. Your edits are unsaved.");
  else if (game->mode == STORY && city_slot_lock_error(paths->city))
    editor_message(game, "Can't lock the town. Check the save folder and .lck file.");
  else
    editor_message(game, "Couldn't save changes. Retrying shortly.");
  return false;
}

static bool launch(Game *game, SavePaths *paths, Mixer *mixer, Art *art) {
  game->launch = false;
  if (game->next_mode == SANDBOX) {
    reset_session(game);
    return open_layout(game, paths->sandbox);
  }
  int number = game->town_slot;
  if (number < 0 || number >= SAVE_COUNT)
    return false;
  const char *path = paths->towns[number];
  FirstDay day;
  bool created = game->new_game;
  if (game->new_game) {
    day_init(&day);
    day.random = (unsigned)GetRandomValue(1, 0x7ffffffe);
    if (*game->new_name)
      memcpy(day.name, game->new_name, NAME_SIZE);
    else
      snprintf(day.name, NAME_SIZE, "Bikini Bottom %d", number + 1);
    mixer_suspend(mixer);
    game->cue = CUE_NONE;
    if (!play_intro(&game->sound, MOVIE_INTRO)) {
      game->quit = true;
      return false;
    }
    // Never replace a save that appeared while choosing a name or watching.
    day.saved_at = utc_ticks();
    if (FileExists(path) || !day_save_slot(&day, path, true)) {
      choose_town(game, paths);
      editor_message(game, game->saves[number].state == SLOT_SAVED
                               ? "Another window created a town here. Check the new list."
                               : "Couldn't create this town. Try again or check the save folder.");
      return false;
    }
  }
  // Keep the first view of unowned terrain stable across legacy reloads
  // without drawing from the town's wish or fishing streams.
  const char *name = created ? day.name : game->saves[number].day.name;
  uint64_t seed = UINT64_C(0x9e3779b97f4a7c15) + number;
  for (size_t i = 0; i < NAME_SIZE && name[i]; ++i)
    seed = (seed ^ (unsigned char)name[i]) * UINT64_C(1099511628211);
  if (!city_slot_load(&paths->city,path,seed)) {
    choose_town(game, paths);
    editor_message(game, "Couldn't open this town. The file was left intact.");
    return false;
  }
  outfit_art_sync(art,NULL);
  if (!art_sync_civilians(art,paths->city,false)) {
    art_sync_civilians(art,NULL,false);
    choose_town(game,paths);
    editor_message(game, "Couldn't load the civilian artwork. Your save is unchanged.");
    return false;
  }
  reset_session(game);
  if (!city_attach(paths->city,&game->day)) {
    art_sync_civilians(art,NULL,false);
    choose_town(game,paths);
    editor_message(game, "Couldn't load the expanded town. The file was left intact.");
    return false;
  }
  game->city = paths->city;
  game->outfits_seen = game->day.outfits;
  game->town_slot = number;
  game->mode = STORY;
  game->fast = game->day.saved_fast;
  game->films_available = available_movies();
  game->walk_seed = (unsigned)GetRandomValue(1, 0x3fffffff);
  game->lesson_seed = game->day.random ^ game->walk_seed;
  day_town(&game->day, &game->town);
  story_neighbors(game);
  story_camera(&game->camera);
  if (created)
    story_talk(game, TALK_INTRO);
  else {
    // Only resume a previously saved conversation. A newly opened Chum
    // Bucket starts its conversation after the queued movie.
    if (game->day.karen_line)
      story_talk(game, TALK_KAREN);
    catch_up(game, utc_ticks());
    city_wishes_init(game->city);
  }
  game->lesson_start = game->clock.ticks + game->day.school.travel;
  if (day_sparring(&game->day)) {
    Vector2 p;
    if (spar_position(game, &p)) {
      game->camera.center = project(p.x, p.y);
      game->camera.center.y -= 55;
    }
  }
  return true;
}

static bool previewing_home(const Game *game) {
  return game->mode == STORY && game->tool == PLACE && !game->house_moving &&
         civilian_house_kind(game->preview.kind);
}

static Viewport window_view(Game *game) {
  Viewport view = viewport_fit(GetScreenWidth(), GetScreenHeight());
  game->fullscreen = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
  game->display_width = GetRenderWidth();
  game->display_height = GetRenderHeight();
  game->pointer = viewport_pointer(view, GetMousePosition());
  return view;
}

static void draw_frame(const Game *game, const Art *art, Viewport view,
                       bool diagnostics) {
  if (!front_end(game) && game->mode == STORY)
    pose_actors(game, art);
  else if (!front_end(game))
    pose_snowballs(game, art); // The Fort also snows in Sandbox.
  BeginDrawing();
  ClearBackground((Color){10, 52, 72, 255});
  if (view.scale > 0) {
    Rectangle bounds = view_bounds();
    int x = (int)roundf(view.x + bounds.x * view.scale);
    int y = (int)roundf(view.y + bounds.y * view.scale);
    BeginScissorMode(x, y, view.width - 2*x, view.height - 2*y);
    BeginMode2D((Camera2D){.offset = {view.x, view.y}, .zoom = view.scale});
    if (!front_end(game) && game->panel != DESTINATION_PANEL) {
      draw_landscape(game, art);
      draw_boardwalk(game, boardwalk_state(game), art);
      draw_scenery(game, art);
      draw_town(game, art);
    }
    Action hovered = menus(game, art, true);
    static bool pointing;
    bool contact = hovered.type == ACT_CONTACT;
    if (pointing != contact) {
      SetMouseCursor(contact ? MOUSE_CURSOR_POINTING_HAND
                             : MOUSE_CURSOR_DEFAULT);
      pointing = contact;
    }
    if (diagnostics) {
      char text[96];
      snprintf(text, sizeof text, "%llu ticks   %d fps   (%d, %d)",
               game->clock.ticks, GetFPS(), game->hover_cell.x,
               game->hover_cell.y);
      DrawRectangle(454, 8, 372, 34, (Color){10, 52, 72, 225});
      DrawTextEx(art->body, text, (Vector2){466, 12}, 24, 0, WHITE);
    }
    EndMode2D();
    EndScissorMode();
  }
  EndDrawing();
}

int run_game(void) {
  SetTraceLogLevel(LOG_WARNING);
  SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
  InitWindow(VIEW_W, VIEW_H, "SpongeBob: My Bikini Bottom");
  if (!IsWindowReady())
    return EXIT_FAILURE;
  SetWindowMinSize(VIEW_W / 2, VIEW_H / 2);
  SetExitKey(KEY_NULL);
  SetTargetFPS(60);

  Art art = {0};
  if (!art_load(&art)) {
    CloseWindow();
    return EXIT_FAILURE;
  }
  // With its undo history this is most of a megabyte. Windows gives the whole
  // stack two.
  static Game game;
  SavePaths paths = {0};
  choose_town(&game, &paths);
  Mixer mixer;
  mixer_open(&mixer, &game.sound, paths.sandbox);
  bool writable = false, timer_changed = false;
  unsigned pending_movies = 0;
  bool was_focused = false, diagnostics = false;
  double retry_after = 0, last_save = 0;
  double previous_frame = GetTime();
  double check_folder = previous_frame + 5;
  for (;;) {
    if (game.quit || WindowShouldClose()) {
      bool discard = game.quit && game.panel == SAVE_ERROR_PANEL && game.confirm_discard;
      if (discard || !writable || (game.mode != STORY && !game.dirty && !timer_changed) ||
          save_game(&game, &paths)) {
        // The town is settled. Retrying or discarding sound must never
        // repeat a town write or inherit a town discard confirmation.
        bool retry = game.panel == SOUND_ERROR_PANEL;
        if (retry && game.quit && game.confirm_discard)
          break;
        recover_sound_path(&mixer, &game, &paths);
        if (mixer_close(&mixer, &game.sound))
          break;
        editor_cancel_pointer(&game);
        city_free(paths.city);
        paths.city = NULL;
        reset_session(&game);
        writable = timer_changed = diagnostics = false;
        pending_movies = 0;
        game.panel = SOUND_ERROR_PANEL;
        game.sound_unsaved = true;
        if (retry)
          editor_message(&game, "Still couldn't save sound settings.");
      } else {
        // Another window-close request retries, never confirms discard.
        editor_cancel_pointer(&game);
        editor_save_failed(&game, false);
        retry_after = GetTime() + 5;
      }
    }
    local_clock(&game);
    bool focused = IsWindowFocused() && !IsWindowMinimized();
    bool toggle = focused && IsKeyPressed(KEY_F11);
    if (toggle)
      ToggleBorderlessWindowed();
    Viewport view = window_view(&game);
    // A held click or road stroke must never jump to a different target
    // when the OS changes the window under the pointer.
    if (toggle || IsWindowResized()) {
      editor_cancel_pointer(&game);
      if (game.activity_open && view.scale > 0)
        pin_activity_popup(&game);
    }
    bool was_paused = paused(&game);
    double frame = GetTime();
    // GetFrameTime can report a blocked event poll one frame late.
    float dt = focused && was_focused ? (float)(frame - previous_frame) : 0;
    previous_frame = frame;
    game.cue = CUE_NONE;
    game.speech = SPEECH_NONE;
    if (writable && game.mode == STORY) {
      // Freeze the checkpoint at the last simulated frame while away.
      // Even a close without another focus event then resumes from it.
      if (!focused && was_focused)
        game.dirty = true;
      if (focused) {
        int64_t now = utc_ticks();
        if (!was_focused) {
          editor_cancel_pointer(&game);
          catch_up(&game, now);
        } else if (now) {
          // A long event poll or system suspend can hide a focus
          // change. Catch up only the part the live clock drops.
          // Keep the live ticks for motion, wishes and held gestures.
          int64_t gap = now - game.day.saved_at;
          if (!was_paused && gap >= SIM_HZ && game.day.saved_at > 0) {
            int live = (int)fmin(5, dt * SIM_HZ + game.clock.remainder);
            catch_up(&game, now - live);
          }
        }
        // A refocus can accept input before the first simulation tick.
        game.dirty |= season_close(&game.day,game.local_date,was_paused ? 0 : now);
        if (was_focused && now) day_checkpoint(&game.day,now);
      }
    }
    bool welcoming = (game.arrivals || (pending_movies && !game.dirty)) &&
                     game.panel == NO_PANEL && game.tool == BROWSE &&
                     !game.pressed && game.drag_food < 0;
    if (focused && view.scale > 0 && !welcoming && !toggle) {
      if (IsKeyPressed(KEY_F3))
        diagnostics = !diagnostics;
      bool playing = game.mode == STORY && !was_paused;
      bool building = game.panel == CONSTRUCTION_PANEL;
      LevelProgress before =
          playing ? level_progress(&game.day) : (LevelProgress){0};
      int stage = playing ? story_stage(&game.day) : 0;
      bool had_preview = previewing_home(&game);
      editor_update(&game, &art, fminf(dt, 0.1f));
      // A new home reserves its occupant at confirmation. Check the sheet
      // on entering placement so missing media can never cost the player.
      bool preview = previewing_home(&game);
      if (preview != had_preview && !art_sync_civilians(&art,game.city,preview) && preview) {
        editor_cancel_pointer(&game);
        editor_action(&game,(Action){ACT_CLOSE,0});
        editor_message(&game,"Couldn't load this neighbor's artwork. No coins spent.");
      }
      if (game.toggle_fullscreen) {
        game.toggle_fullscreen = false;
        editor_cancel_pointer(&game);
        ToggleBorderlessWindowed();
        view = window_view(&game);
      }
      if (playing && game.day.saved_at && game.fast != game.day.saved_fast) {
        game.day.saved_fast = game.fast;
        game.dirty = true;
      }
      if (playing)
        story_milestone(&game, stage);
      if (playing && (game.day.kitchen.xp > before.xp || building))
        level_feedback(&game, before);
    } else {
      editor_cancel_pointer(&game);
    }
    if (game.erase_save) {
      int slot = game.town_slot;
      bool deleted = (unsigned)slot < SAVE_COUNT && game.saves[slot].state == SLOT_SAVED &&
                     city_slot_delete(paths.towns[slot],paths.revisions[slot]);
      choose_town(&game, &paths);
      if (!deleted)
        editor_message(&game, "Couldn't delete this town. Check the refreshed list.");
    }
    bool launching = game.launch;
    if (launching) {
      writable = launch(&game, &paths, &mixer, &art);
      if (game.quit)
        continue; // Closing during the intro still needs the settings check.
      local_clock(&game);
      if (writable && game.mode == STORY)
        season_opened(&game);
      focused = IsWindowFocused() && !IsWindowMinimized();
      view = window_view(&game);
      timer_changed = diagnostics = false;
      pending_movies = 0;
      retry_after = 0;
      previous_frame = last_save = GetTime();
      dt = 0;
    }
    bool flying = cake_airborne(&game);
    int ticks =
        sim_advance(&game.clock, dt, !focused || paused(&game) || was_paused);
    // Keep the landing separate from the action cue: a tap or finished
    // order on this frame must not swallow the boom.
    game.cake.impact = flying && !cake_airborne(&game);
    jelly_step(&game, ticks);
    if (game.mode == STORY && ticks && game.panel == NO_PANEL &&
        game.tool == BROWSE) {
      if (game.focus_left > 0 && !game.activity_open)
        game.focus_left -= (float)ticks / SIM_HZ;
      if (game.find_left > 0)
        game.find_left -= (float)ticks / SIM_HZ;
      if (game.house_highlight > 0)
        game.house_highlight -= (float)ticks / SIM_HZ;
    }
    if (game.mode == STORY && ticks) {
      game.level_ticks =
          game.level_ticks > ticks ? game.level_ticks - ticks : 0;
      if (game.panel == NO_PANEL && game.tool == BROWSE &&
          !(game.activity_open && (game.new_outfit || game.special_wish)))
        game.discovery_ticks =
            game.discovery_ticks > ticks ? game.discovery_ticks - ticks : 0;
      FirstDay before = game.day;
      // Walking and visits use active time, independent of production speed.
      int shore_pause = shore_reaction(&game);
      mood_step(&game, ticks);
      season_live(&game, ticks, pending_movies != 0);
      animate_steps(&game, ticks);
      if (before.builder && !game.day.builder)
        editor_message(&game, "Patrick needs an open spot beside the site. "
                              "Construction continues.");
      if (before.beach.travel == BEACH_APPROACH && !game.day.beach.kind)
        editor_message(
            &game,
            "Can't reach Goo Lagoon. Clear a path to the sign and try again.");
      if (before.outing.ticks && !game.day.outing.kind)
        editor_message(&game, before.outing.kind == MOVIE_NIGHT
                                  ? "Clear a path to the Reef Cinema and try again."
                                  : "Clear a path to Sandy's rocket and try again.");
      if (before.work[SANDY].phase == WORK_SPAR_GOING &&
          game.day.work[SANDY].phase == WORK_IDLE)
        editor_message(
            &game,
            "No room to spar. Clear a spot by the Treedome and try again.");
      for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (day_job(&before, i).phase != WORK_GOING ||
            day_job(&game.day, i).phase != WORK_IDLE)
          continue;
        editor_message(
            &game,
            allowance_member(&before, i) ? "Allowance talk stopped. Clear a path to the Krusty Krab." :
            contest_member(&before, i) ? "Grill contest stopped. Clear a path to the Krusty Krab." :
            critic_busy(&before, i) ? "Inspection stopped. Clear a path to the Krusty Krab." :
            TextFormat("%s couldn't get through. Clear a path and try again.", resident_names[i]));
        break; // A canceled pair can release both walkers on the same tick.
      }
      // The offer has five real minutes, even when hunger and production
      // run at 20x. A newly hungry resident gets the full interval.
      unsigned refreshed = day_wish_step(&game.day, ticks);
      for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!(refreshed & (1u << i)))
          continue;
        game.moods[i].hungry_ticks = 0;
        if ((game.focus_who == i && game.focus_left > 0 && !showing_gifts(&game)) ||
            (lagoon_tray(&game) && meal_target(&game, i))) {
          int food = game.day.wishes[i].food;
          if (game.drag_food < 0)
            tray_reveal(&game, food);
          editor_message(&game,
                         TextFormat("Wish expired. %s now wants %s.",
                                    resident_names[i], recipes[food].name));
        }
      }
      game.dirty |= refreshed != 0;
      // Use unscaled live time. Never put a new pickup under a placement
      // preview or a stroke in progress, or count time away from the game.
      story_finds_step(&game, ticks);
      int production = production_ticks(ticks, game.fast);
      // Process branches and homes before the clearing and Story clocks
      // change, so the shared queue sees the same starting deadlines.
      int restaurant_ready = restaurant_ready_count(game.city);
      int portions = counter_held(game.city,-1);
      const Festival *festival = portions ? festival_active(game.city) : NULL;
      int credited = festival ? festival->count : 0;
      Payout wallet = {game.day.kitchen.coins,game.day.kitchen.xp,game.day.jelly};
      bool street_ready = city_street_step(game.city,ticks,game.fast);
      if (portions && street_ready) {
        int served = portions-counter_held(game.city,-1);
        if (served > 0) {
          game.counter_meals += served;
          if (festival && festival->count > credited) game.counter_festival = true;
          game.counter_rewards.coins += game.day.kitchen.coins-wallet.coins;
          game.counter_rewards.xp += game.day.kitchen.xp-wallet.xp;
          game.counter_rewards.jelly += game.day.jelly-wallet.jelly;
        }
      }
      if (street_ready)
        restaurant_queue_openings(&game,before.branch_sites);
      bool ready = day_advance_meal(&game.day, ticks, game.fast, shore_pause);
      if (game.panel == ALLOWANCE_PANEL && before.work[PEARL].phase != WORK_READY &&
          game.day.work[PEARL].phase == WORK_READY) {
        game.allowance_line = ALLOWANCE_LINES-1;
        game.allowance_start = game.clock.ticks;
      }
      if (ready)
        fields_end(&game, &before);
      int guest = game.day.lagoon.visitor;
      if (lagoon_tray(&game) && game.drag_food < 0 &&
          meal_target(&game, guest) && day_hungry(&game.day, guest) &&
          !day_hungry(&before, guest))
        tray_reveal(&game, game.day.wishes[guest].food);
      if (lagoon_tray(&game) && before.lagoon.phase == LAGOON_STROLL &&
          game.day.lagoon.phase != LAGOON_STROLL && game.drag_food >= 0) {
        editor_cancel_pointer(&game);
        editor_message(&game, "Heading home! Your meal is back in the tray.");
      }
      companion_step(&game, ticks);
      ready |= street_ready;
      if (city_home_count(game.city)) timer_changed = true;
      story_build_step(&game, production);
      game.party_ticks = party_active(&game) ? game.party_ticks + ticks : 0;
      if (game.day.work[SANDY].phase != WORK_SPAR)
        game.spar_ticks = 0;
      else if (!enjoying_meal(&game, SANDY) && !enjoying_meal(&game, SPONGEBOB))
        game.spar_ticks += ticks;
      // Phrases and repetitions follow active seconds even at 20x.
      bool parade = parading(&game, SQUIDWARD) &&
                    !game.meals[SQUIDWARD].left && !game.clarinet_left;
      game.parade_ticks =
          parade ? (game.parade_ticks + ticks) % PARADE_PHRASE : 0;
      if (game.day.work[PLANKTON].phase != WORK_OUTSIDE)
        game.drum_ticks = 0;
      else if (!enjoying_meal(&game, PLANKTON))
        game.drum_ticks = (game.drum_ticks + ticks) % DRUM_PHRASE;
      game.lift_ticks = game.day.work[PATRICK].phase == WORK_OUTSIDE
                            ? game.lift_ticks + ticks
                            : 0;
      encounter_step(&game, ticks);
      game.dirty |= ready;
      bool opened = game.cue == CUE_READY;
      if (ready && game.cue == CUE_NONE) {
        if (before.beach.ticks && !game.day.beach.ticks)
          game.cue = CUE_READY;
        if (before.tiki.phase == TIKI_SING && game.day.tiki.phase == TIKI_READY)
          game.cue = CUE_READY;
        if (before.leash.ticks && !game.day.leash.ticks)
          game.cue = CUE_READY;
        if (before.outing.ticks && !game.day.outing.ticks && game.day.outing.kind)
          game.cue = CUE_READY;
        if (before.school.ticks && !game.day.school.ticks)
          game.cue = CUE_READY;
        if (before.lab_ticks > 0 && game.day.lab_ticks < 0)
          game.cue = CUE_READY;
        if (season_became_ready(&before, &game.day))
          game.cue = CUE_READY;
        for (int i = 0; i < JOB_COUNT; ++i)
          if (before.kitchen.jobs[i].ticks && !game.day.kitchen.jobs[i].ticks)
            game.cue = CUE_READY;
        for (int i = 0; i < CLEAR_JOB_COUNT; ++i)
          if (before.clearing[i].ticks && !game.day.clearing[i].ticks)
            game.cue = CUE_READY;
        for (int i = 0; i < TRIP_COUNT; ++i)
          if (before.trips[i].ticks && !game.day.trips[i].ticks)
            game.cue = CUE_READY;
        for (int map = 0; map < DESTINATION_COUNT; ++map)
          for (int i = 0; i < DEST_LIMIT; ++i)
            if (before.sites[map][i].ticks > 0 &&
                game.day.sites[map][i].ticks < 0)
              game.cue = CUE_READY;
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
          int phase = day_job(&game.day, i).phase;
          if (day_job(&before, i).phase != phase &&
              (phase == WORK_READY || phase == WORK_SPAR_READY))
            game.cue = CUE_READY;
        }
        if (street_ready)
          restaurant_ready_cue(&game, restaurant_ready);
      }
      restaurant_order_call(&game, ticks, opened);
      story_outfits(&game);
      if (game.panel == ALLOWANCE_PANEL && game.allowance_line == ALLOWANCE_LINES-1 &&
          game.cue == CUE_NONE) {
        unsigned long long frame = game.clock.ticks - game.allowance_start;
        if (frame >= ALLOWANCE_TILL_OPEN && frame < ALLOWANCE_TILL_OPEN + (unsigned)ticks)
          game.cue = CUE_COINS;
      }
      if (memcmp(&before, &game.day, sizeof before))
        timer_changed = true;
    }
    was_focused = focused;
    if (game.following || game.house_follow) story_follow_camera(&game);

    // Save transactions immediately and checkpoint ticking jobs periodically.
    if (timer_changed &&
        (!focused || paused(&game) || GetTime() - last_save >= 5))
      game.dirty = true;
    // A temporary write failure must not consume a new neighbor's short.
    // Several homes can finish in one frame. Save them before playing.
    pending_movies |= game.arrivals;
    if (writable && game.dirty && !game.painting && game.panel != SAVE_ERROR_PANEL &&
        (game.arrivals || GetTime() >= retry_after)) {
      if (!save_game(&game, &paths))
        retry_after = GetTime() + 5;
      else {
        retry_after = 0;
        last_save = GetTime();
        timer_changed = false;
      }
    }
    game.arrivals = 0;
    bool replay = game.panel == FILMS_PANEL && game.replay;
    unsigned arrivals = game.panel == NO_PANEL ? pending_movies : 0;
    if ((replay || (arrivals && !game.dirty && game.tool == BROWSE)) &&
        !launching && focused && !game.pressed && game.drag_food < 0 &&
        !game.leave) {
      int who = arrivals & (1u << PATRICK)     ? PATRICK
                : arrivals & (1u << SQUIDWARD) ? SQUIDWARD
                : arrivals & (1u << SANDY)     ? SANDY
                                               : PLANKTON;
      Movie movie = replay             ? (Movie)(game.replay - 1)
                    : who == PATRICK   ? MOVIE_PATRICK
                    : who == SQUIDWARD ? MOVIE_SQUIDWARD
                    : who == SANDY     ? MOVIE_SANDY
                                       : MOVIE_PLANKTON;
      if (!replay)
        pending_movies &= ~(1u << who);
      game.replay = 0;
      // The unfocused mixer path also pauses active meal voices.
      mixer_update(&mixer, &game, false, 0);
      game.cue = CUE_NONE;
      if (!play_intro(&game.sound, movie)) {
        game.quit = true;
        continue;
      }
      if (!replay && who == PLANKTON && game.day.karen_line)
        story_talk(&game, TALK_KAREN);
      if (replay)
        game.films_available = available_movies();
      // Draw before polling gameplay again to consume the skip input.
      view = window_view(&game);
      focused = IsWindowFocused() && !IsWindowMinimized();
      previous_frame = GetTime();
      // Reconcile the film interval (including time tabbed out)
      // before accepting input in the town again.
      was_focused = false;
      dt = 0;
      local_clock(&game);
    }
    if (game.leave) {
      bool discard = game.panel == SAVE_ERROR_PANEL && game.save_switch && game.confirm_discard &&
                     game.mode == STORY && city_slot_conflict(paths.city);
      if (!discard && writable && (game.mode == STORY || timer_changed || game.dirty) &&
          !save_game(&game, &paths)) {
        editor_cancel_pointer(&game);
        editor_save_failed(&game, true);
        retry_after = GetTime() + 5;
      } else {
        choose_town(&game, &paths);
        art_sync_civilians(&art,NULL,false);
        outfit_art_sync(&art,NULL);
        pending_movies = 0;
        timer_changed = writable = diagnostics = false;
      }
    }
    if (branch_sites_any(game.pending_branch_open) && focused && !paused(&game) && !pending_movies)
      restaurant_open_notice(&game);
    if (game.counter_meals && game.panel == NO_PANEL && game.tool == BROWSE && focused &&
        game.drag_food < 0 && game.message_time <= 0 && !game.level_ticks &&
        !game.discovery_ticks && !game.pending_talk && !pending_movies && !cake_airborne(&game)) {
      Payout p = game.counter_rewards;
      const char *notice = game.counter_festival ? festival_notice(game.city) : "";
      editor_message(&game,TextFormat("Counter: %d %s served   +%d coins   +%d XP%s%s",
                      game.counter_meals,game.counter_meals == 1 ? "meal" : "meals",
                      p.coins,p.xp,p.jelly ? TextFormat("   +%d jelly",p.jelly) : "",notice));
      game.counter_meals = 0;
      game.counter_festival = false;
      game.counter_rewards = (Payout){0};
    }
    if (game.panel != SOUND_ERROR_PANEL) {
      if (!*mixer.settings_path && (*paths.sandbox || game.retry_sound || frame >= check_folder)) {
        recover_sound_path(&mixer, &game, &paths);
        check_folder = frame + 5;
      }
      mixer_update(&mixer, &game, focused, dt);
      bool pending = mixer.unsaved != 0;
      if (pending != game.sound_unsaved || game.retry_sound)
        sound_save_notice(&game, pending);
      game.sound_unsaved = pending;
      game.retry_sound = false;
    }
    draw_frame(&game, &art, view, diagnostics);
  }

  editor_cancel_pointer(&game);
  city_free(paths.city);
  unload_outline();
  art_unload(&art);
  CloseWindow();
  return EXIT_SUCCESS;
}
