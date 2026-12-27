#ifndef TOWN_DIALOGUE_H
#define TOWN_DIALOGUE_H

#include "core/day.h"
#include "render/mood.h"

enum { TALK_INTRO, TALK_PINEAPPLE, TALK_COOK, TALK_DAVE, TALK_LUNCH,
       TALK_BAKERY, TALK_LAND, TALK_CLEAR, TALK_KAREN, TALK_PEARL,
       TALK_BILL, TALK_SQUILLIAM, TALK_COUNT }; // From Bill on in resident order.
enum { KAREN_SPEAKER = RESIDENT_COUNT, TUNA_SPEAKER };
typedef struct { int who, face; const char *text; } StoryLine;
const StoryLine *story_line(int scene, int index);
int *story_saved_line(FirstDay *day, int scene); // NULL if a town doesn't remember this scene

#endif
