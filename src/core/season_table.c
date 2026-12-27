#include "core/outfits.h"
#include "core/rides.h"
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
enum { BOTTLES_OPEN = 9, SQUID_OPEN = 16 }; // Goals from which the repeated jobs are on offer.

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

/* Valentine's Day Carnival (HEX-307). Event 4, 2015. The first pair of jobs
 * builds the Ticket Booth. Only shifts after that take a factory place.
 * Job numbers are saved, so keep the order of the story and shift rows. */
enum {
    SOLDER, BOLT, UPGRADE, RED_LOVE, GREEN_LOVE, BLUE_LOVE, KNOTS, GIRDERS,
    SPONGE_MARATHON, STAKE_OUT, STAR_MARATHON
};
enum { FACTORY_OPEN = 3 };
static const SeasonTask carnival_tasks[] = {
    [SOLDER]          = {"Solder Sweet Nothings",       SPONGEBOB,  4*60, true,  {0,14,0}, 65, 0, AT_EVENT},
    [BOLT]            = {"Bolt Together Broken Hearts", PATRICK,    4*60, true,  {0,14,0}, 65, 0, AT_EVENT},
    [UPGRADE]         = {"Upgrade Robots",              PLANKTON,   2*60, true,  {50,11,0}, 0, 0, WORKSHOP_LOT+1},
    [RED_LOVE]        = {"Spread the Love",             BOT_RED,    2*60, false, {50,11,0}},
    [GREEN_LOVE]      = {"Spread the Love",             BOT_GREEN,  2*60, false, {50,11,0}},
    [BLUE_LOVE]       = {"Spread the Love",             BOT_BLUE,   2*60, false, {50,11,0}},
    [KNOTS]           = {"Tie Knots in Heartstrings",   PATRICK,   24*60, true,  {0,30,0}, 120, 0, AT_EVENT},
    [GIRDERS]         = {"Forklift Giggly Girders",     SPONGEBOB, 24*60, true,  {0,30,0}, 120, 0, AT_EVENT},
    [SPONGE_MARATHON] = {"Watch Mermaidman Marathon",   SPONGEBOB, 24*60, true,  {120,30,0}},
    [STAKE_OUT]       = {"Stake Out the Chum Bucket",   PATRICK,    6*60, true,  {70,18,0}, 0, 0, CHUM_LOT+1},
    [STAR_MARATHON]   = {"Watch Mermaidman Marathon",   PATRICK,   24*60, true,  {120,30,0}},
#define SHIFT(who, job, minutes, hearts, xp) {job, who, (minutes)*60, true, {0,xp,0}, hearts, FACTORY_OPEN, AT_EVENT}
#include "core/carnival_shifts.inc"
#undef SHIFT
};

// Keep the LoveBytes story together. The first goal can wake up mid-month.
#define LOVE_BYTES .cast=CAST(PLANKTON)|CAST(BOT_RED)|CAST(BOT_GREEN)|CAST(BOT_BLUE)|CAST(SANDY)|CAST(SQUIDWARD), \
                   .building=CHUM_LOT+1, .waits=true
#define CARNIVAL_AIM "Get all the carnival prizes!"
static const SeasonGoal carnival_goals[] = {
    {"Build the Fun Factory", GOAL_PLACE},
    {"Try Out the Fun Factory!", GOAL_TASKS, .tasks={SOLDER+1,BOLT+1}, .outfit=OUTFIT_CUPID+1},
    {"Move the Ticket Booth to the town", GOAL_PRIZE, .prize=1},
    [FACTORY_OPEN] = {"Get everyone working", GOAL_TOTAL, .amount=600},
    {"Have Plankton upgrade his robots", GOAL_TASKS, .tasks=JOB(UPGRADE), LOVE_BYTES},
    {"Spread the love!", GOAL_TASKS, .tasks={RED_LOVE+1,GREEN_LOVE+1,BLUE_LOVE+1}, LOVE_BYTES},
    {"Have Patrick tie knots in heartstrings", GOAL_TASKS, .tasks=JOB(KNOTS), LOVE_BYTES},
    {"Have SpongeBob forklift giggly girders", GOAL_TASKS, .tasks=JOB(GIRDERS), LOVE_BYTES},
    {"Have SpongeBob watch the marathon", GOAL_TASKS, .tasks=JOB(SPONGE_MARATHON), LOVE_BYTES},
    {"Have Patrick stake out the Chum Bucket", GOAL_TASKS, .tasks=JOB(STAKE_OUT), LOVE_BYTES},
    {"Make a better carnival", GOAL_TOTAL, .amount=1500, LOVE_BYTES},
    {"Have Patrick watch the marathon", GOAL_TASKS, .tasks=JOB(STAR_MARATHON), LOVE_BYTES},
    {"Work extra hard", GOAL_TOTAL, .amount=2700, LOVE_BYTES},
    {"Make a Krabby Klone at the Chum Bucket", GOAL_TREATS, .amount=1, LOVE_BYTES},
    {CARNIVAL_AIM, GOAL_TOTAL, .amount=5000}
};
#undef LOVE_BYTES

static const SeasonReward carnival_rewards[] = {
    {130,TICKET_BOOTH}, {300,BALLOON_CART}, {600,CARNIVAL_TENT_1}, {900,KISSING_BOOTH},
    {1200,TOSS_A_CLAM}, {1500,THE_MITTEN}, {1800,FUN_HOUSE}, {2100,BUDDY_BOUNCE},
    {2400,SAUCER_RIDE}, {2700,MERRY_GO_ROUND}, {3000,.ride=FERRIS_WHEEL+1,.coins=3600},
    {4000,HEART_A_WHIRL}, {5000,HEART_COASTER}
};

// Event 0, 2014. The same shifts open with the second goal, with room for three.
enum { SWEETHEARTS_OPEN = 1 };
#define SWEETHEARTS_AIM "Earn Hearts by doing jobs in the Fun Factory to unlock these Carnival Prizes!"
static const SeasonGoal sweethearts_goals[] = {
    {"Build the Fun Factory", GOAL_PLACE, .outfit=OUTFIT_CUPID+1},
    [SWEETHEARTS_OPEN] = {SWEETHEARTS_AIM, GOAL_TOTAL, .amount=8000}
};
static const SeasonTask sweethearts_tasks[] = {
#define SHIFT(who, job, minutes, hearts, xp) {job, who, (minutes)*60, true, {0,xp,0}, hearts, SWEETHEARTS_OPEN, AT_EVENT}
#include "core/carnival_shifts.inc"
#undef SHIFT
};

// Keep separate claims for the two tents at the same price as the cart.
// The three community rides have local targets; the Fiery Fist closes the track.
static const SeasonReward sweethearts_rewards[] = {
    {60,THE_MITTEN}, {150,BALLOON_CART}, {150,CARNIVAL_TENT_2}, {150,CARNIVAL_TENT_3},
    {270,LOVE_APPLES}, {390,KISSING_BOOTH}, {600,TOSS_A_CLAM}, {1200,GLOVEY_GLOVE},
    {1800,FUN_HOUSE}, {2400,BUDDY_BOUNCE}, {3300,SAUCER_RIDE}, {3600,.ride=FERRIS_WHEEL+1,.coins=3600},
    {4500,MERRY_GO_ROUND}, {7200,HEART_A_WHIRL}, {8000,.ride=ROLLERCOASTER+1,.coins=4000}
};

#define LIST(list) (int)(sizeof (list)/sizeof *(list))
const SeasonDef season_defs[SEASON_COUNT] = {
    [SEASON_WINTER] = {
        .name = "Patrick's Holiday Decorations", .currency = "Holiday Spirit Bottles",
        .opens = 1201, .closes = 106, .resident = PATRICK,
        .tasks = winter_tasks, .goals = winter_goals, .rewards = winter_rewards,
        .task_count = WINTER_TASKS, .goal_count = LIST(winter_goals), .reward_count = LIST(winter_rewards),
        // Tasks.csv 294 onward: one bottle, 6 gold and 1 XP.
        .prop = BOTTLE_SHOOTER, .load_seconds = 10*60, .load_limit = 8, .load_reward = {6,1,0},
        .treats = {[TOAST]=true, [JELLIED_TOAST]=true, [SPONGE_CAKE]=true, [BANANA_BREAD]=true}
    },
    [SEASON_CARNIVAL] = {
        .name = "Valentine's Day Carnival", .currency = "Hearts", .aim = CARNIVAL_AIM,
        .opens = 201, .closes = 229, .resident = PATRICK, .turns = SEASON_SWEETHEARTS,
        .tasks = carnival_tasks, .goals = carnival_goals, .rewards = carnival_rewards,
        .task_count = LIST(carnival_tasks), .goal_count = LIST(carnival_goals), .reward_count = LIST(carnival_rewards),
        .mandatory_story = true,
        .prop = FUN_FACTORY, .places = 2, .rent = true, .load_seconds = 75*60, .load_limit = 1, .load_reward = {75,4,0},
        .gift = BOUQUET, .gift_count = 15, .gift_seconds = 8*3600,
        .treats = {[CHUM_BURGER]=true} // Quest 3134: replace with Krabby Klone when joining dishes (66e347d).
    },
    [SEASON_SWEETHEARTS] = {
        .name = "Valentine's Day Carnival", .currency = "Hearts", .aim = SWEETHEARTS_AIM,
        .opens = 201, .closes = 229, .resident = PATRICK, .turns = SEASON_CARNIVAL,
        .tasks = sweethearts_tasks, .goals = sweethearts_goals, .rewards = sweethearts_rewards,
        .task_count = LIST(sweethearts_tasks), .goal_count = LIST(sweethearts_goals),
        .reward_count = LIST(sweethearts_rewards),
        .mandatory_story = true,
        .prop = FUN_FACTORY, .places = 3, .rent = true, .load_seconds = 75*60, .load_limit = 1, .load_reward = {75,4,0},
        .gift = BOUQUET, .gift_count = 15, .gift_seconds = 8*3600
    }
};
