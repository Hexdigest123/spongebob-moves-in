#include "core/games.h"
#include "core/daily.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"

#include <limits.h>
#include <string.h>

/* Recipes.csv 184-186 and Resources.csv 45-47. The doorknobs are drawn by lot there
 * (BonusPaytables.csv 550-552). These are the ones that come up half of the time, which is
 * about the average. With a lot nobody could say what the next can changes in the ranking. */
const CanDef can_defs[CAN_COUNT] = {
    [CAN_MILK]   = {"Canned Milk",  5, 240, {20,1,0}},
    [CAN_BREAD]  = {"Canned Bread", 7, 240, {25,1,0}},
    [CAN_FLAKES] = {"Squidflakes", 10, 420, {32,1,0}}
};

const char *const games_names[GAMES_DAYS] = {
    "Jelly Juggling", "Suckerpunch Boxing", "High Brow Diving", "Cephalopod Sailing"
};

/* ---- the store ------------------------------------------------------------ */

int games_cans(const FirstDay *day)
{
    int count = 0;
    for (int i = 0; i < CAN_COUNT; ++i) count += day->games.cans[i];
    return count;
}

// It fills them in turn, so there are always some of each.
static void fill(Games *g)
{
    ++g->cans[g->next];
    g->next = (g->next+1)%CAN_COUNT;
}

bool games_can_open(const FirstDay *day)
{
    return day->games.round < GAMES_OVER;
}

static bool shop(const FirstDay *day)
{
    return day && day->season.id == SEASON_GAMES && day->season.placed &&
           !day->season.closed && !day->season.over;
}

void games_open(FirstDay *day)
{
    if (!shop(day) || !games_can_open(day) || day->games.eaten || games_cans(day)) return;
    while (games_cans(day) < CAN_LIMIT) fill(&day->games);
    day->games.intro = 1;
    // If the date already passed while waiting for a site, 2301 still comes first.
    if (day->games.round) day->season.goal = GAMES_COMPETE;
}

static void close_store(FirstDay *day)
{
    Games *g = &day->games;
    memset(g->cans,0,sizeof g->cans);
    g->filling = g->next = 0;
    for (int who = 0; who < RESIDENT_COUNT; ++who) g->eaters[who].full = 0;
}

bool games_run(FirstDay *day, int ticks)
{
    if (!shop(day)) return false;
    Games *g = &day->games;
    if (ticks <= 0 || (!g->filling && !games_cans(day))) return false;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        int *full = &g->eaters[who].full;
        *full = ticks < *full ? *full-ticks : 0;
    }
    // Without a store there's nothing to wait for, and with full shelves neither.
    while (g->filling && ticks >= g->filling) {
        ticks -= g->filling;
        fill(g);
        g->filling = games_cans(day) < CAN_LIMIT ? CAN_TICKS : 0;
        if (!g->filling) return true;
    }
    if (g->filling) g->filling -= ticks;
    return false;
}

/* ---- eating --------------------------------------------------------------- */

bool games_eater(const FirstDay *day, int who)
{
    return (unsigned)who < RESIDENT_COUNT && who != SQUILLIAM && day_present(day,who);
}

bool games_can_eat(const FirstDay *day, int who)
{
    return shop(day) && !day->games.intro && games_eater(day,who) &&
           !day->games.eaters[who].full && !day_away(day,who) && day->visits[who] <= 0;
}

bool games_eat(FirstDay *day, int who, int can, int today, SeasonPay *paid)
{
    if (!shop(day) || !daily_date(today) || today < day->season.opened ||
        today > day->season.opened-GAMES_OPENING+GAMES_CLOSING ||
        games_round(day->season.opened,today) != day->games.round) return false;
    Games *g = &day->games;
    if ((unsigned)can >= CAN_COUNT || !g->cans[can] || g->eaten >= INT_MAX/can_defs[CAN_FLAKES].knobs ||
        !games_can_eat(day,who) || !day_credit(day,can_defs[can].reward)) return false;
    const CanDef *def = &can_defs[can];
    Eater *e = &g->eaters[who];
    if (games_cans(day) == CAN_LIMIT) g->filling = CAN_TICKS; // There's room again.
    --g->cans[can];
    e->total += def->knobs;
    if (games_racing(day,who)) e->today += def->knobs;
    e->last = ++g->eaten;
    e->full = def->seconds*SIM_HZ;
    season_earn(day,def->knobs);
    if (paid) *paid = (SeasonPay){def->reward,def->knobs};
    return true;
}

/* ---- the ranking ---------------------------------------------------------- */

int games_places(int round)
{
    return round > 0 && round <= GAMES_DAYS ? GAMES_DAYS+1-round : 0;
}

bool games_racing(const FirstDay *day, int who)
{
    const Games *g = &day->games;
    // Whoever moves in later has missed a round.
    return games_places(g->round) && games_eater(day,who) && g->eaters[who].rounds == g->round-g->first;
}

// For two residents who never had a can, use their order in the cast.
static bool better(const Eater *a, const Eater *b, bool results)
{
    if (results) {
        if (a->before != b->before) return a->before > b->before;
        if (a->prior_total != b->prior_total) return a->prior_total > b->prior_total;
        if (a->prior_last != b->prior_last) return a->prior_last < b->prior_last;
    } else {
        if (a->today != b->today) return a->today > b->today;
        if (a->total != b->total) return a->total > b->total;
        if (a->last != b->last) return a->last < b->last;
    }
    return a < b; // Both rows belong to the same eaters array.
}

int games_ranking(const FirstDay *day, GamesPlace list[RESIDENT_COUNT])
{
    const Games *g = &day->games;
    const int places = games_places(g->round);
    int count = 0;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (places ? !games_racing(day,who) : !games_eater(day,who)) continue;
        const Eater *e = &g->eaters[who];
        int at = count++;
        for (; at; --at) {
            const Eater *other = &g->eaters[list[at-1].who];
            // At the end it counts first how far they got. Until then that's the same for all of them.
            if (e->rounds != other->rounds ? e->rounds < other->rounds : !better(e,other,false)) break;
            list[at] = list[at-1];
        }
        list[at] = (GamesPlace){who,false,0};
    }
    for (int i = 0; places && i < count; ++i) {
        list[i].ahead = i < places;
        if (count <= places) continue;
        const Eater *e = &g->eaters[list[i].who], *other = &g->eaters[list[i < places ? places : places-1].who];
        int gap = other->today-e->today;
        // A tie is enough for whoever has more in all. The other one was there first.
        list[i].gap = i < places ? -gap : gap+!(gap && e->total+gap > other->total);
    }
    return count;
}

int games_target(const FirstDay *day, int gap)
{
    if (gap <= 0) return 0;
    const int *cans = day->games.cans;
    int best = INT_MAX;
    for (int milk = 0; milk <= cans[CAN_MILK]; ++milk)
        for (int bread = 0; bread <= cans[CAN_BREAD]; ++bread)
            for (int flakes = 0; flakes <= cans[CAN_FLAKES]; ++flakes) {
                int score = milk*can_defs[CAN_MILK].knobs + bread*can_defs[CAN_BREAD].knobs +
                            flakes*can_defs[CAN_FLAKES].knobs;
                if (score >= gap && score < best) best = score;
            }
    return best == INT_MAX ? -1 : best;
}

GamesLine games_line(const FirstDay *day)
{
    GamesPlace list[RESIDENT_COUNT];
    int places = games_places(day->games.round);
    if (!places || games_ranking(day,list) <= places) return LINE_NONE;
    const Eater *in = &day->games.eaters[list[places-1].who], *out = &day->games.eaters[list[places].who];
    if (in->today != out->today) return LINE_TODAY;
    return in->total != out->total ? LINE_TOTAL : in->last ? LINE_FIRST : LINE_CAST;
}

/* ---- the rounds ----------------------------------------------------------- */

int games_round(int opened, int today)
{
    int first = opened/10000*10000+GAMES_FIRST_DAY;
    return today < first ? 0 : today < first+GAMES_DAYS ? today-first+1 : GAMES_OVER;
}

int games_roster_date(const FirstDay *day)
{
    const Games *g = &day->games;
    // Only the first scored finish uses the open roster. Every subsequent
    // competition draws its entrants exclusively from the previous qualifiers.
    if (!g->eaten || g->round != g->first || g->round == GAMES_OVER) return 0;
    return day->season.opened-GAMES_OPENING+GAMES_FIRST_DAY+(g->first ? g->first : 1);
}

static void end_round(FirstDay *day)
{
    Games *g = &day->games;
    GamesPlace list[RESIDENT_COUNT];
    int count = games_ranking(day,list);
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        Eater *e = &g->eaters[who];
        e->before = e->today;
        e->today = e->place = e->prior_total = e->prior_last = 0;
    }
    for (int i = 0; i < count; ++i) {
        Eater *e = &g->eaters[list[i].who];
        e->place = i+1;
        e->prior_total = e->total;
        e->prior_last = e->last;
        e->rounds += list[i].ahead;
    }
}

static void turn(FirstDay *day, int round)
{
    Games *g = &day->games;
    while (g->round < round) {
        if (g->round && g->eaten) end_round(day);
        ++g->round;
        // As long as nobody has had a can, nobody has missed anything either.
        if (!g->first || !g->eaten) g->first = g->round;
    }
}

bool games_news(const FirstDay *day)
{
    const Games *g = &day->games;
    // On a first visit on the 23rd there's only the short farewell.
    return g->reading.round || (g->shown < g->round && g->first != GAMES_OVER);
}

GamesReport games_latest(const FirstDay *day)
{
    GamesReport news = {.round=day->games.round};
    int who[RESIDENT_COUNT], count = games_results(day,who);
    int lines = games_places(news.round-1)+1;
    for (int i = 0; i < count && i < lines; ++i) {
        const Eater *e = &day->games.eaters[who[i]];
        news.rows[i] = (GamesResult){who[i]+1,e->before,e->prior_total};
    }
    return news;
}

const GamesReport *games_read(FirstDay *day)
{
    if (!games_news(day)) return NULL;
    if (!day->games.reading.round) day->games.reading = games_latest(day);
    return &day->games.reading;
}

bool games_seen(FirstDay *day, int round)
{
    if (!round || day->games.reading.round != round) return false;
    day->games.shown = round;
    day->games.reading = (GamesReport){0};
    return true;
}

int games_results(const FirstDay *day, int who[RESIDENT_COUNT])
{
    int count = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        int place = day->games.eaters[i].place;
        if (!place) continue;
        who[place-1] = i;
        ++count;
    }
    return count;
}

int games_winner(const FirstDay *day)
{
    const Games *g = &day->games;
    if (g->round != GAMES_OVER || g->first == GAMES_OVER) return -1;
    for (int who = 0; who < RESIDENT_COUNT; ++who)
        if (g->eaters[who].rounds == GAMES_OVER-g->first) return who;
    return -1;
}

/* ---- annual calendar ------------------------------------------------------- */

bool games_torch(const FirstDay *day) { return day->games.torch == 1; }

void games_rules(FirstDay *day, int today, SeasonChange change)
{
    Games *g = &day->games;
    Season *s = &day->season;
    int round = change == SEASON_ENDED ? GAMES_OVER : games_round(s->opened,today);
    if (round > g->round) {
        turn(day,round);
        if (round == GAMES_OVER) {
            g->intro = 0;
            s->told = 0; // Even if the building never went up, 2306 is due.
            g->torch = games_winner(day) >= 0;
        }
    }
    // If full, the prize remains claimable. Expiry moves it to the same
    // counted debts as the facilities, even when June 23 was missed.
    if (g->torch) season_claim(day,GAMES_TORCH);
    if (change == SEASON_ENDED) close_store(day);
}

void games_told(FirstDay *day)
{
    Games *g = &day->games;
    if (day->season.over) return;
    if (g->intro) {
        g->intro = 0;
        if (g->round == 1) day->season.told = 0; // Still time for 2303, lines 5–13.
    } else if (g->round == GAMES_OVER) g->announced = 1;
}

void games_leave(FirstDay *day)
{
    day->games = (Games){0};
}

/* ---- checks --------------------------------------------------------------- */

static bool shelves_valid(const Games *g, int64_t total)
{
    int stock = 0;
    for (int i = 0; i < CAN_COUNT; ++i) {
        if ((unsigned)g->cans[i] > CAN_LIMIT) return false;
        stock += g->cans[i];
    }
    if (stock > CAN_LIMIT || g->filling < 0 || g->filling > CAN_TICKS || (unsigned)g->next >= CAN_COUNT) return false;
    if (!stock && !g->filling) {
        for (int who = 0; who < RESIDENT_COUNT; ++who) if (g->eaters[who].full) return false;
        return !g->next;
    }
    // Nothing goes to waste until the store closes. Its fixed rotation tells us exactly
    // how many of each kind have been eaten, even when two residents ate at once.
    int made = g->eaten+stock;
    if (made < CAN_LIMIT || g->next != made%CAN_COUNT || (stock == CAN_LIMIT) != !g->filling) return false;
    for (int i = 0; i < CAN_COUNT; ++i) {
        int eaten = made/CAN_COUNT+(i < g->next)-g->cans[i];
        if (eaten < 0) return false;
        total -= (int64_t)eaten*can_defs[i].knobs;
    }
    return !total;
}

// How many got through each round, and who came in which place on the last one.
static bool rounds_valid(const Games *g)
{
    const int passed = g->round-g->first;
    const Eater *places[RESIDENT_COUNT+1] = {NULL};
    int survivors[GAMES_OVER+1] = {0}, last = 0;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        const Eater *e = &g->eaters[who];
        if (e->rounds < 0 || e->rounds > passed || e->place < 0 || e->place > RESIDENT_COUNT) return false;
        for (int i = 1; i <= e->rounds; ++i) ++survivors[i];
        if (e->place > last) last = e->place;
        if (e->place && places[e->place]) return false;
        if (e->place) places[e->place] = e;
        // The best of the last round, and nobody else, are the ones who got through it.
        if (passed && (e->rounds == passed) != (e->place && e->place <= games_places(g->round-1))) return false;
        if (!passed && e->place) return false;
        if (passed > 1 && (e->rounds >= passed-1) != !!e->place) return false;
    }
    for (int i = 1; i <= last; ++i)
        if (!places[i] || (i > 1 && !better(places[i-1],places[i],true))) return false;
    // Even the smallest town with Squilliam has four contestants.
    if (passed == 1 && last < games_places(1)) return false;
    for (int i = 1; i <= passed; ++i)
        if (survivors[i] != games_places(g->first+i-1)) return false;
    return true;
}

static bool eater_valid(const FirstDay *day, int who)
{
    static const Eater none;
    const Games *g = &day->games;
    const Eater *e = &g->eaters[who];
    if (!games_eater(day,who)) return !memcmp(e,&none,sizeof none);
    if (e->total < 0 || e->today < 0 || e->before < 0 || e->today > e->total || e->before > e->total-e->today ||
        !e->total != !e->last || e->last < 0 || e->last > g->eaten || e->full < 0 || (e->full && !e->total)) return false;
    if (!e->place && (e->before || e->prior_total || e->prior_last)) return false;
    if (e->prior_total < e->before || e->prior_total > e->total-e->today ||
        !e->prior_total != !e->prior_last || e->prior_last < 0 || e->prior_last > e->last ||
        (e->prior_total == e->total) != (e->prior_last == e->last)) return false;
    if (games_racing(day,who)) {
        if (e->place && e->total-e->today != e->prior_total) return false;
    } else if (e->today) return false;
    // Both the live list and the results use the same sequence of cans.
    for (int i = 0; e->last && i < who; ++i) {
        const Eater *other = &g->eaters[i];
        if ((e->last && (other->last == e->last || other->prior_last == e->last)) ||
            (e->prior_last && (other->last == e->prior_last || other->prior_last == e->prior_last))) return false;
    }
    return e->full <= can_defs[CAN_FLAKES].seconds*SIM_HZ;
}

static bool report_valid(const FirstDay *day)
{
    const Games *g = &day->games;
    const GamesReport *r = &g->reading;
    if (!r->round || r->round == g->round) {
        GamesReport expected = r->round ? games_latest(day) : (GamesReport){0};
        return (!r->round || (r->round > g->shown && g->first != GAMES_OVER)) &&
               !memcmp(r,&expected,sizeof expected);
    }
    if (r->round <= g->shown || r->round > g->round) return false;
    int places = games_places(r->round-1);
    int passed = r->round-g->first;
    for (int i = 0; i < GAMES_PLACES; ++i) {
        GamesResult row = r->rows[i];
        if (!row.resident) {
            if (row.total || row.score || (passed > 0 && i <= places && i < games_places(1))) return false;
            continue;
        }
        if (passed <= 0 || i > places || row.resident < 1 || row.resident > RESIDENT_COUNT ||
            !games_eater(day,row.resident-1) || row.score < 0 || row.total < row.score) return false;
        const Eater *e = &g->eaters[row.resident-1];
        if (row.total > (e->place ? e->prior_total-e->before : e->total) ||
            (i < places ? e->rounds < passed : e->rounds != passed-1)) return false;
        // A qualifier's next competition starts at exactly the total that
        // was printed here. Only the most recent finish still has both sums.
        if (i < places && r->round+1 == g->round && row.total != e->prior_total-e->before) return false;
        if (i && (!r->rows[i-1].resident || r->rows[i-1].score < row.score ||
                  (r->rows[i-1].score == row.score && r->rows[i-1].total < row.total))) return false;
        for (int j = 0; j < i; ++j) if (r->rows[j].resident == row.resident) return false;
    }
    return true;
}

static bool story_valid(const FirstDay *day)
{
    const Season *s = &day->season;
    const Games *g = &day->games;
    if ((unsigned)g->intro > 1 || (unsigned)g->announced > 1) return false;
    if (g->intro && (!s->placed || s->told || g->eaten || g->round == GAMES_OVER)) return false;
    if (g->round == GAMES_OVER) {
        if (!s->over && g->announced != s->told) return false;
    } else if (s->over || g->announced) return false;
    if (s->goal == GAMES_STORE) return !g->eaten && !s->placed;
    if (g->round) return s->goal == (g->round == GAMES_OVER ? GAMES_FINAL : GAMES_COMPETE);
    if (s->goal == GAMES_CANS) return s->count < COLISEUM_COST && g->intro == !s->told;
    return (s->goal == GAMES_SITE || s->goal == GAMES_WAIT) && s->count >= COLISEUM_COST;
}

static bool rewards_valid(const FirstDay *day)
{
    const Season *s = &day->season;
    const SeasonDef *def = season_def(day);
    if (!def || day->games.torch != (games_winner(day) >= 0)) return false;
    // The Torch is automatic. A missing claim bit must never award it a
    // second time on the next visit. Only a full store can delay delivery.
    if (day->games.torch && !season_claimed(day,GAMES_TORCH) && prize_count(day,-1) < PRIZE_LIMIT) return false;
    for (int i = 0; i < def->reward_count; ++i) {
        if (!season_claimed(day,i)) continue;
        const SeasonReward *reward = &def->rewards[i];
        if (reward->outfit) {
            if (!outfit_owned(day,reward->outfit-1)) return false;
        } else if (!prize_count(day,reward->kind) && !(s->over && s->owed[SEASON_GAMES][i])) return false;
    }
    return true;
}

bool games_valid(const FirstDay *day)
{
    static const Games none;
    const Games *g = &day->games;
    const Season *s = &day->season;
    if (s->id != SEASON_GAMES || season_defs[SEASON_GAMES].rules != games_rules)
        return !memcmp(g,&none,sizeof none);
    if (!day_present(day,SQUILLIAM) || (unsigned)g->round > GAMES_OVER ||
        g->first < !!g->round || g->first > g->round || (unsigned)g->shown > (unsigned)g->round ||
        g->eaten < 0 || g->eaten > INT_MAX/can_defs[CAN_FLAKES].knobs ||
        (g->round > g->first && !g->eaten) || (unsigned)g->torch > 1) return false;
    int64_t total = 0;
    int last = 0;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!eater_valid(day,who)) return false;
        total += g->eaters[who].total;
        if (g->eaters[who].last > last) last = g->eaters[who].last;
    }
    // Every doorknob came out of a can, and somebody had the last one.
    if (last != g->eaten || total < (int64_t)g->eaten*can_defs[CAN_MILK].knobs ||
        total > (int64_t)g->eaten*can_defs[CAN_FLAKES].knobs || !shelves_valid(g,total) || !rounds_valid(g)) return false;
    return s->count == (total < SEASON_TOP ? total : SEASON_TOP) &&
           !!s->placed == !!(games_cans(day) || g->filling) &&
           story_valid(day) && rewards_valid(day) && report_valid(day);
}
