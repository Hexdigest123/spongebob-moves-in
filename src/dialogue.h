#ifndef TOWN_DIALOGUE_H
#define TOWN_DIALOGUE_H

#include "core/talk.h"
#include "render/mood.h"

enum { KAREN_SPEAKER = RESIDENT_COUNT, REALTOR_SPEAKER, COOK_SPEAKER,
       CUSTOMER_SPEAKER, TUNA_SPEAKER, CRICKET_SPEAKER,
       IRON_EYE_SPEAKER, TORPEDO_BELLY_SPEAKER, MARTIAN_TV_SPEAKER, SPEAKER_COUNT };
typedef struct { int who, face; const char *text; } StoryLine;
const StoryLine *story_line(int scene, int index);
bool story_has_next(const FirstDay *day, int scene, int index);
int *story_saved_line(FirstDay *day, int scene); // NULL if a town doesn't remember this scene

#endif
