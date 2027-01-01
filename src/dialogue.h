#ifndef TOWN_DIALOGUE_H
#define TOWN_DIALOGUE_H

#include "core/season.h"
#include "core/snow.h"
#include "render/mood.h"

enum { TALK_INTRO, TALK_PINEAPPLE, TALK_COOK, TALK_DAVE, TALK_LUNCH,
       TALK_BAKERY, TALK_LAND, TALK_CLEAR, TALK_KAREN, TALK_PEARL,
       // One for each goal of the winter event, one after the last goal and two farewells.
       TALK_WINTER, TALK_WINTER_WON = TALK_WINTER+17, TALK_WINTER_END, TALK_WINTER_SHORT,
       TALK_SNOW, TALK_SNOW_EUREKA = TALK_SNOW+SNOW_STEPS, TALK_SNOW_END, TALK_SNOW_FAREWELL,
       TALK_BILL, TALK_SQUILLIAM, TALK_COUNT }; // From Bill on in resident order.
enum { KAREN_SPEAKER = RESIDENT_COUNT, STAN_SPEAKER, TUNA_SPEAKER };
enum { TALK_PAUSE = 5 * SIM_HZ };
typedef struct { int who, face; const char *text; } StoryLine;
const StoryLine *story_line(int scene, int index);
int season_scene(const FirstDay *day); // What the event has to say next, or -1
int snow_scene(const FirstDay *day); // Next Snow Wars scene, or -1
int *story_saved_line(FirstDay *day, int scene); // NULL if a town doesn't remember this scene

#endif
