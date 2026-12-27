#ifndef TOWN_TALK_H
#define TOWN_TALK_H

#include "core/day.h"

// Intro through Clear follow the opening milestones. Keep Bill onward in resident order.
enum { TALK_INTRO, TALK_PINEAPPLE, TALK_COOK, TALK_DAVE, TALK_LUNCH,
       TALK_BAKERY, TALK_LAND, TALK_CLEAR, TALK_KAREN, TALK_PEARL,
       TALK_TOAST, TALK_ROCK, TALK_MOAI, TALK_POLICE, TALK_CINEMA, TALK_JAIL,
       TALK_TUNA, TALK_CRICKET, TALK_CUSTOMER, TALK_CAUGHT,
       TALK_JELLYSPOTTERS, TALK_SPITOON,
       TALK_BILL, TALK_SQUILLIAM, TALK_COUNT };

enum { TALK_PAUSE = 5 * SIM_HZ, TALK_HOME_PENDING = 1u << 29, TALK_BUN_PENDING = 1u << 30 };

uint32_t talk_bit(int scene); // Zero for a scene outside the TALK part.
int talk_resume(const FirstDay *day); // Saved moment -> current scene, or -1.
void talk_placed(FirstDay *day, int lot); // Retire a suspended offer for this site.
int talk_pages(const FirstDay *day, int scene);
uint32_t talk_past(const FirstDay *day); // Legacy baseline, before advancing time away.
bool talk_track(FirstDay *day, uint32_t past); // Save a newly earned offer through a delay.
bool talks_valid(const FirstDay *day);
int talk_next(const FirstDay *day, uint32_t past); // -1 when nobody is due

#endif
