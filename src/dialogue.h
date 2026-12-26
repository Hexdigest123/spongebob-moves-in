#ifndef TOWN_DIALOGUE_H
#define TOWN_DIALOGUE_H

#include "core/day.h"
#include "render/mood.h"

enum { TALK_INTRO, TALK_PINEAPPLE, TALK_COOK, TALK_DAVE, TALK_LUNCH,
       TALK_BAKERY, TALK_LAND, TALK_CLEAR, TALK_KAREN, TALK_PEARL, TALK_COUNT };
enum { KAREN_SPEAKER = RESIDENT_COUNT };
typedef struct { int who, face; const char *text; } StoryLine;
const StoryLine *story_line(int scene, int index);

#endif
