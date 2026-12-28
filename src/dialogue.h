#ifndef TOWN_DIALOGUE_H
#define TOWN_DIALOGUE_H

#include "core/day.h"
#include "render/mood.h"

enum { TALK_INTRO, TALK_PINEAPPLE, TALK_COOK, TALK_DAVE, TALK_LUNCH,
       TALK_BAKERY, TALK_LAND, TALK_CLEAR, TALK_KAREN, TALK_PEARL,
       TALK_BILL, TALK_SQUILLIAM, TALK_COUNT }; // From Bill on in resident order.
enum { KAREN_SPEAKER = RESIDENT_COUNT,
       JENKINS_SPEAKER, FORTUNE_TENT_SPEAKER, RUSTY_SPEAKER, CASPER_SPEAKER,
       RYE_SPEAKER, SLASHER_SPEAKER, ANGLER_SPEAKER };
// A scripted portrait takes precedence over the wardrobe on this line only.
typedef enum { PORTRAIT_DEFAULT, PORTRAIT_SACRED_TEXT, PORTRAIT_KRABS_MONEYGRUBBING } StoryPortrait;
typedef struct { int who, face; const char *text; StoryPortrait portrait; } StoryLine;
const StoryLine *story_line(int scene, int index);
// Source dialogue IDs. The event scheduler will use these separately from
// the saved newcomer scenes. The Fortune Teller speaks through her tent.
const StoryLine *halloween_line(int did, int index);
const StoryLine *halloween_scene(const FirstDay *day, int index);
int *story_saved_line(FirstDay *day, int scene); // NULL if a town doesn't remember this scene

#endif
