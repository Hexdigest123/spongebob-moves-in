#ifndef TOWN_TALK_H
#define TOWN_TALK_H

#include "core/day.h"

// Intro through Clear follow the opening milestones. Keep Bill onward in resident order.
enum { TALK_INTRO, TALK_PINEAPPLE, TALK_COOK, TALK_DAVE, TALK_LUNCH,
       TALK_BAKERY, TALK_LAND, TALK_CLEAR, TALK_KAREN, TALK_PEARL,
       TALK_TOAST, TALK_ROCK, TALK_MOAI, TALK_POLICE, TALK_CINEMA, TALK_JAIL,
       TALK_TUNA, TALK_CRICKET, TALK_CUSTOMER, TALK_CAUGHT,
       TALK_JELLYSPOTTERS, TALK_SPITOON,
       // 3600 stops for the quest line offer. 3613 is silent.
       TALK_NAVY_3600, TALK_NAVY_3600_HALL, TALK_NAVY_3602, TALK_NAVY_3604,
       TALK_NAVY_3606, TALK_NAVY_3608, TALK_NAVY_3610, TALK_NAVY_3612,
       TALK_NAVY_3614, TALK_NAVY_3616, TALK_NAVY_3617,
       // 3722 pauses for the quest line completion. 3730 is the unfinished event close.
       TALK_MARS_3700, TALK_MARS_3702, TALK_MARS_3704, TALK_MARS_3706,
       TALK_MARS_3708, TALK_MARS_3710, TALK_MARS_3712, TALK_MARS_3714,
       TALK_MARS_3716, TALK_MARS_3718, TALK_MARS_3720, TALK_MARS_3722,
       TALK_MARS_3722_ROCKET, TALK_MARS_3724, TALK_MARS_3726,
       TALK_MARS_3728, TALK_MARS_3729, TALK_MARS_3730,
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
