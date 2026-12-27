#ifndef TOWN_DIALOGUE_H
#define TOWN_DIALOGUE_H

#include "core/snow.h"
#include "render/mood.h"

enum { TALK_INTRO, TALK_PINEAPPLE, TALK_COOK, TALK_DAVE, TALK_LUNCH,
       TALK_BAKERY, TALK_LAND, TALK_CLEAR, TALK_KAREN, TALK_PEARL,
       TALK_SNOW, TALK_SNOW_EUREKA = TALK_SNOW+SNOW_STEPS, TALK_SNOW_END, TALK_SNOW_FAREWELL,
       TALK_BILL, TALK_SQUILLIAM, TALK_COUNT }; // From Bill on in resident order.
enum { KAREN_SPEAKER = RESIDENT_COUNT, TUNA_SPEAKER };
typedef struct { int who, face; const char *text; } StoryLine;
const StoryLine *story_line(int scene, int index);
int snow_scene(const FirstDay *day); // Next Snow Wars scene, or -1
int *story_saved_line(FirstDay *day, int scene); // NULL if a town doesn't remember this scene

#endif
