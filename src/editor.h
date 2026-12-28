#ifndef TOWN_EDITOR_H
#define TOWN_EDITOR_H

#include "game.h"

void editor_action(Game *game, Action action);
bool editor_expire_season_preview(Game *game);
void editor_save_failed(Game *game, bool switching);
void editor_cake(Game *game, const Art *art, ActionType action);
void destination_open(Game *g, int map);
void destination_action(Game *g, Action action);
void destination_camera(Game *g, Vector2 delta, int zoom, Vector2 anchor);
void story_action(Game *game, Action action);
int story_stage(const FirstDay *day);
void story_milestone(Game *g, int before);
void story_place_season(Game *g); // Pick a spot for the event's building.
void story_show(Game *g, int index);
void story_finds_step(Game *g, int ticks);
void story_outfits(Game *g); // Once per active frame, after the other cues.
// Live Story ticks due from sim_advance; the platform reports changes once per frame.
typedef struct { uint64_t refreshed; bool ready, street_ready, builder_blocked; } StreetFrame;
StreetFrame story_street_step(Game *g, int ticks);
void story_build_step(Game *g, int ticks);
void story_build_feedback(Game *g, uint64_t completed, LevelProgress progress, int before);
void story_talk(Game *g, int scene);
void story_deselect(Game *game);
void story_click(Game *game, int index);
void story_camera(TownCamera *camera);
void story_neighbors(Game *game);
void story_follow_camera(Game *game);
void story_house_select(Game *game, CityId address, bool from_list);
void restaurant_select(Game *game, CityId address);
void pennant_select(Game *game, CityId id);
void pennant_action(Game *game, Action action);
void pennant_confirm(Game *game);
void restaurant_action(Game *game, Action action);
void counter_action(Game *game, Action action);
void restaurant_confirm(Game *game);
int restaurant_ready_count(const City *city);
void restaurant_ready_cue(Game *game, int before);
int restaurant_order_pause(const Game *game); // Live ticks of quiet after a call.
// Run once per step after CUE_READY is settled. Openings and welcomes pass always = true.
void restaurant_order_call(Game *game, int ticks, bool always);
void restaurant_open_notice(Game *game);
void story_feed_fish(Game *game, CityId fish, uint64_t offer);
bool story_layout_changed(Game *game, int kind);
void story_drop(Game *game, int who);
void story_locate_scenery(Game *game, const Art *art);
bool story_scenery(Game *game, const Art *art, bool click);
void story_clear(Game *game);
void story_clear_job(Game *game, int index);
CakeArea story_cake_area(const Game *g, const Art *art);
bool story_use_cake(Game *g, const Art *art);
void editor_preview_at(Game *game, Vector2 center);
void editor_paint(Game *game, bool erase);

#endif
