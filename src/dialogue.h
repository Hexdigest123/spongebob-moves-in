#ifndef TOWN_DIALOGUE_H
#define TOWN_DIALOGUE_H

#include "core/season.h"
#include "render/mood.h"

enum { TALK_INTRO, TALK_PINEAPPLE, TALK_COOK, TALK_DAVE, TALK_LUNCH,
       TALK_BAKERY, TALK_LAND, TALK_CLEAR, TALK_KAREN, TALK_PEARL,
       // One for each goal of the winter event, one after the last goal and two farewells.
       TALK_WINTER, TALK_WINTER_WON = TALK_WINTER+17, TALK_WINTER_END, TALK_WINTER_SHORT,
       TALK_GAMES_STORE, TALK_GAMES_CANS, TALK_GAMES_SITE, TALK_GAMES_OPEN,
       TALK_GAMES_WIN, TALK_GAMES_END, TALK_GAMES_BOTH, TALK_GAMES_MISSED,
       TALK_EVENT, // The event chooses its lines when this conversation opens.
       TALK_BILL, TALK_SQUILLIAM, TALK_COUNT }; // From Bill on in resident order.
enum { STORY_PAGES = 20 };
enum { KAREN_SPEAKER = RESIDENT_COUNT, STAN_SPEAKER };
typedef struct { int who, face; const char *text; } StoryLine;
const StoryLine *story_line(int scene, int index);
// Resolve speakers and the actual winner at the point of delivery.
enum { STORY_WORDS = 256 };
StoryLine story_spoken(const FirstDay *day, int scene, int index, char words[STORY_WORDS]);
int season_scene(const FirstDay *day); // What the event has to say next, or -1
bool season_scene_done(FirstDay *day, int scene);
int *story_saved_line(FirstDay *day, int scene); // NULL if a town doesn't remember this scene

#endif
