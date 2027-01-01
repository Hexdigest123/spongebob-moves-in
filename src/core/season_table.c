#include "core/outfits.h"
#include "core/games.h"
#include "core/season.h"

#pragma GCC diagnostic ignored "-Wmissing-field-initializers" // The rows leave out whatever is zero.

/* Winter: "Patrick's Holiday Decorations", Events.csv 3 with the quests 2800-2848 (HEX-305).
 *
 * The supplied hours of a story job are minutes here, so the shooter can stand on
 * the first evening. The jobs that repeat keep the times other desktop jobs have
 * for the same pay: 45 minutes for two hours, 60 for four.
 *
 * No supplied table says how many bottles a job earns. The Valentine's jobs do, by
 * length: 50, 65, 70 and 120 for 2, 4, 6 and 24 hours. A bottle stands for ten of those. */

enum {
    ATTIC, OUTFIT, SPONGE_CHEER, STAR_CHEER, BASEMENT, IDEA, HIDE, CRAFT, FETCH, SUIT, SQUID_CHEER,
    SPONGE_COCOA, SPONGE_TV, SPONGE_SPIRIT, STAR_COCOA, STAR_TV, STAR_SPIRIT, SQUID_TIME, SQUID_TV, SQUID_SPIRIT,
    WINTER_TASKS
};
enum { BOTTLES_OPEN = 9, SQUID_OPEN = 16, SHOOTER_LIMIT = 8 };

static const SeasonTask winter_tasks[WINTER_TASKS] = {
    [ATTIC]        = {"Find Holiday Decorations in Attic",    SPONGEBOB, 2*60,  true,  {50,11,0},  0,  0},
    [OUTFIT]       = {"Make a Holiday Outfit",                PATRICK,   6*60,  true,  {70,18,0},  0,  0},
    [SPONGE_CHEER] = {"Spread Holiday Spirit!",               SPONGEBOB, 4*60,  false, {65,14,0},  0,  0},
    [STAR_CHEER]   = {"Spread Holiday Spirit!",               PATRICK,   4*60,  false, {65,14,0},  0,  0},
    [BASEMENT]     = {"Find Holiday Decorations in Basement", PATRICK,   24*60, true,  {120,30,0}, 0,  0},
    [IDEA]         = {"Work on Secret Idea",                  SPONGEBOB, 10*60, true,  {85,26,0},  0,  0},
    [HIDE]         = {"Hide from Christmas Cheer Chaos!",     SQUIDWARD, 10*60, true,  {85,26,0},  9,  0},
    [CRAFT]        = {"Craft a Special Gift for Squidward",   SPONGEBOB, 24*60, true,  {120,30,0}, 12, 0},
    [FETCH]        = {"Fetch the Special Gift for Squidward", SPONGEBOB, 6*60,  true,  {70,18,0},  7,  0},
    [SUIT]         = {"Make a Santa Suit",                    SQUIDWARD, 6*60,  true,  {70,18,0},  7,  0},
    [SQUID_CHEER]  = {"Spread Holiday Spirit!",               SQUIDWARD, 4*60,  false, {65,14,0},  7,  0},

    [SPONGE_COCOA]  = {"Enjoy Hot Cocoa in Front of TV", SPONGEBOB, 45*60, true,  {50,11,0}, 5, BOTTLES_OPEN},
    [SPONGE_TV]     = {"Watch Holiday TV Specials",      SPONGEBOB, 45*60, true,  {50,11,0}, 5, BOTTLES_OPEN},
    [SPONGE_SPIRIT] = {"Spread Holiday Spirit!",         SPONGEBOB, 60*60, false, {65,14,0}, 7, BOTTLES_OPEN},
    [STAR_COCOA]    = {"Enjoy Hot Cocoa in Front of TV", PATRICK,   45*60, true,  {50,11,0}, 5, BOTTLES_OPEN},
    [STAR_TV]       = {"Watch Holiday TV Specials",      PATRICK,   45*60, true,  {50,11,0}, 5, BOTTLES_OPEN},
    [STAR_SPIRIT]   = {"Spread Holiday Spirit!",         PATRICK,   60*60, false, {65,14,0}, 7, BOTTLES_OPEN},
    [SQUID_TIME]    = {"Enjoy Holiday Time Off",         SQUIDWARD, 45*60, true,  {50,11,0}, 5, BOTTLES_OPEN},
    [SQUID_TV]      = {"Watch Holiday TV Specials",      SQUIDWARD, 45*60, true,  {50,11,0}, 5, BOTTLES_OPEN},
    [SQUID_SPIRIT]  = {"Spread Holiday Spirit!",         SQUIDWARD, 60*60, false, {65,14,0}, 7, SQUID_OPEN}
};

#define JOB(task) {(task)+1}
#define CHEER {SPONGE_CHEER+1,STAR_CHEER+1}
static const SeasonGoal winter_goals[] = {
    {"Find holiday decorations in the attic",    GOAL_TASKS,  .tasks=JOB(ATTIC), .outfit=OUTFIT_SANTA+1},
    {"Make a holiday outfit",                    GOAL_TASKS,  .tasks=JOB(OUTFIT), .outfit=OUTFIT_TREE+1},
    {"Dress up and cheer!",                      GOAL_TASKS,  .tasks=CHEER},
    {"Fuel the fun with tasty treats!",          GOAL_TREATS, .amount=10, .reward={250,25,0}},
    {"Dress up and cheer again!",                GOAL_TASKS,  .tasks=CHEER},
    {"Find holiday decorations in the basement", GOAL_TASKS,  .tasks=JOB(BASEMENT)},
    {"Work on a secret idea",                    GOAL_TASKS,  .tasks=JOB(IDEA)},
    {.name="Place the Bottle Shooter",           .type=GOAL_PLACE},
    {.name="Launch a Holiday Spirit Bottle",     .type=GOAL_LAUNCH},
    [BOTTLES_OPEN] =
    {"Convince Patrick with 60 bottles",         GOAL_TOTAL,  .amount=60},
    {"Hide from Christmas cheer chaos!",         GOAL_TASKS,  .tasks=JOB(HIDE)},
    {"Collect 25 driftwood",                     GOAL_WOOD,   .amount=25},
    {"Make a special gift for Squidward",        GOAL_TASKS,  .tasks=JOB(CRAFT)},
    {"Fetch the special gift for Squidward",     GOAL_TASKS,  .tasks=JOB(FETCH)},
    {"Squidward to the rescue!",                 GOAL_TASKS,  .tasks=JOB(SUIT), .outfit=OUTFIT_SQUIDWARD_SANTA+1},
    {"Have Squidward spread holiday spirit!",    GOAL_TASKS,  .tasks=JOB(SQUID_CHEER)},
    [SQUID_OPEN] =
    {"Get all the holiday decorations!",         GOAL_TOTAL,  .amount=1080}
};

// EventItems.csv: ten gifts for each player, then the four the whole community
// had to earn online. The secret one stays last.
static const SeasonReward winter_rewards[] = {
    {60,WINTER_PLANT_2}, {120,WINTER_PLANT_5}, {180,CANDY_ARCH}, {240,GIFT_STACK_2}, {300,SNOW_SNORKELER},
    {360,GARLAND_POLE}, {420,LAWN_REINDEER}, {480,SANTA_TRAP}, {540,NUTCRACKER_2}, {600,NUTCRACKER_1},
    {720,HOLIDAY_TREE}, {840,GIFT_STACK_3}, {960,SNOW_GLOBE}, {1080,NUTCRACKER_PLANKTON}
};

// Events.csv 1 and 2 share one annual track. The dates end the wait
// and the four competitions, even in towns that never earn the Coliseum.
static const SeasonGoal games_goals[] = {
    [GAMES_STORE]   = {"Build Full of Health", GOAL_PLACE},
    [GAMES_CANS]    = {"Make cans! Eat from cans!", GOAL_TOTAL, .amount=COLISEUM_COST},
    [GAMES_SITE]    = {"Put up the Coliseum", GOAL_PRIZE, .prize=GAMES_COLISEUM+1},
    [GAMES_WAIT]    = {"Wait for the Games", GOAL_DATE, .date=GAMES_FIRST_DAY},
    [GAMES_COMPETE] = {"Bikini Bottom Games!", GOAL_DATE, .date=GAMES_CLOSING}
};

static const SeasonReward games_rewards[] = {
    {50,TETHERBALL}, {100,VOLLEYBALL_COURT}, {200,SPIN_CLASS}, {300,HALF_PIPE},
    {400,DANCE_STUDIO}, {500,SWIMMING_POOL}, {1000,CLIMBING_WALL},
    [GAMES_ARMS] = {.count=1500, .outfit=OUTFIT_ANCHOR+1, .coins=450},
    {2000,KARATE_DOJO}, [GAMES_COLISEUM] = {COLISEUM_COST,COLISEUM},
    [GAMES_TORCH] = {.count=SEASON_TOP+1, .kind=GILDED_TORCH, .earned=games_torch}
};

#define LIST(list) (int)(sizeof (list)/sizeof *(list))
_Static_assert(LIST(games_goals) == GAMES_FINAL && LIST(games_goals) <= SEASON_GOALS &&
               LIST(games_rewards) <= SEASON_REWARDS, "Check the Games goals and reward keys");
_Static_assert(LIST(winter_rewards) <= SEASON_REWARDS, "Too many winter rewards");
_Static_assert(LIST(winter_tasks) <= SEASON_TASKS && LIST(winter_goals) <= SEASON_GOALS,
               "Extend the saved payout keys");
const SeasonDef season_defs[SEASON_COUNT] = {
    [SEASON_WINTER] = {
        .name = "Patrick's Holiday Decorations",
        .opening = "It's snowing in Bikini Bottom! The holidays last until January 6.",
        .units = {"Holiday Spirit Bottle","Holiday Spirit Bottles"},
        .opens = 1201, .closes = 106, .resident = PATRICK,
        .tasks = winter_tasks, .goals = winter_goals, .rewards = winter_rewards,
        .task_count = WINTER_TASKS, .goal_count = LIST(winter_goals), .reward_count = LIST(winter_rewards),
        // Tasks.csv 294 onward: one bottle, 6 gold and 1 XP.
        .prop = BOTTLE_SHOOTER, .load_seconds = 10*60, .load_limit = SHOOTER_LIMIT, .load_reward = {6,1,0},
        .treats = {[TOAST]=true, [JELLIED_TOAST]=true, [SPONGE_CAKE]=true, [BANANA_BREAD]=true},
        .launch_currency = true
    },
    [SEASON_GAMES] = {
        .name = "Bikini Bottom Games", .opening = "Bikini Bottom Games!",
        .units = {"Gilded Doorknob","Gilded Doorknobs"},
        .opens = GAMES_OPENING, .closes = GAMES_CLOSING, .resident = SQUILLIAM, .prop = FULL_OF_HEALTH, .fixed_site = true,
        .goals = games_goals, .goal_count = LIST(games_goals),
        .rewards = games_rewards, .reward_count = LIST(games_rewards),
        .rules = games_rules, .can_place = games_can_open, .placed = games_open,
        .run = games_run, .told = games_told, .leave = games_leave, .roster_date = games_roster_date
    }
};
