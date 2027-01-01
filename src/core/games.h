#ifndef TOWN_GAMES_H
#define TOWN_GAMES_H

#include "core/season.h"

/* The Bikini Bottom Games (HEX-309): the cans in the Full of Health, who eats them, and the
 * four competitions at the end. A can brings Gilded Doorknobs, for the town's prizes and for
 * whoever ate it.
 *
 * One rule ranks everybody on every day: more doorknobs today, at a tie more since the event
 * began, at a tie again whoever got there first. So a day on which nobody comes needs no rule
 * of its own. All of them have zero then, and the doorknobs from before decide.
 *
 * Any number of residents can eat at the same time. A can never touches their normal wish. */

typedef struct {
    const char *name;
    int knobs, seconds; // Doorknobs, and how long it keeps someone full
    Payout reward;
} CanDef;
extern const CanDef can_defs[CAN_COUNT];
enum { CAN_LIMIT = 16, CAN_TICKS = 70*60*SIM_HZ }; // Room on the shelves, time to fill one

enum { GAMES_STORE, GAMES_CANS, GAMES_SITE, GAMES_WAIT, GAMES_COMPETE, GAMES_FINAL };
enum { GAMES_ARMS = 7, GAMES_COLISEUM = 9, GAMES_TORCH };
enum { GAMES_OPENING = 523, GAMES_FIRST_DAY = 619, GAMES_CLOSING = 623, COLISEUM_COST = 3000 };
void games_rules(FirstDay *day, int today, SeasonChange change);
int games_roster_date(const FirstDay *day);
bool games_can_open(const FirstDay *day);
void games_open(FirstDay *day);
void games_told(FirstDay *day);
void games_leave(FirstDay *day);
bool games_torch(const FirstDay *day);
bool games_run(FirstDay *day, int ticks); // Real ticks. True when the shelves got full.
int games_cans(const FirstDay *day);      // On the shelves

bool games_eater(const FirstDay *day, int who);   // Everyone who lives here but Squilliam. He's the judge.
bool games_can_eat(const FirstDay *day, int who); // In town and not full. There may be no can left.
// Run season_date first. A stale selection across midnight must be made again.
bool games_eat(FirstDay *day, int who, int can, int today, SeasonPay *paid);

// Rounds 1 to 4 are the competitions, a day each. After them there's a winner.
enum { GAMES_DAYS = 4, GAMES_OVER };
extern const char *const games_names[GAMES_DAYS];
int games_round(int opened, int today);        // By the calendar. Zero before the first one.
int games_places(int round);                   // How many go on when it ends
bool games_racing(const FirstDay *day, int who); // Is in today's competition

typedef struct {
    int who;
    bool ahead; // Goes on if the day ended now
    int gap;    // Ahead: doorknobs more than the best one who's out. Otherwise: how many are missing to go on.
} GamesPlace;
// Best first: today's competition, everybody before the first one, the final standing after the last one.
int games_ranking(const FirstDay *day, GamesPlace list[RESIDENT_COUNT]);
// Smallest score that covers a positive gap using the cans on hand, or -1
// if a refill is needed. Fullness still limits when a resident can eat again.
int games_target(const FirstDay *day, int gap);

typedef enum {
    LINE_NONE,  // Everyone goes on, or it isn't a day of the Games
    LINE_TODAY, // Today's doorknobs
    LINE_TOTAL, // A tie, so all of them count. Also while nobody has eaten today.
    LINE_FIRST, // A tie there, too: who got there first
    LINE_CAST   // Neither ever had a can, so it's the order of the cast. One can is enough to go on.
} GamesLine;
GamesLine games_line(const FirstDay *day);     // What separates the last one who goes on from the next

bool games_news(const FirstDay *day);          // The player hasn't seen this round yet, nor the results before it.
GamesReport games_latest(const FirstDay *day); // Revisit the latest finish without changing the saved news.
const GamesReport *games_read(FirstDay *day); // Saves the displayed results until acknowledged
bool games_seen(FirstDay *day, int round);     // Only acknowledge the report that was displayed
int games_results(const FirstDay *day, int who[RESIDENT_COUNT]); // The competition before, best first
int games_winner(const FirstDay *day);         // -1 until the end, or if nobody took part
bool games_valid(const FirstDay *day);

#endif
