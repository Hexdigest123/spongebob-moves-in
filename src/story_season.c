/* An event in the running town: its calendar, its scenes, the visitor at the building and what the
 * player can do about it (HEX-285, HEX-305). The rules are in core/season.c, the numbers and names
 * of each event in core/season_table.c, its words in dialogue_lines.c. */
#include "dialogue.h"
#include "editor.h"
#include "core/prizes.h"
#include "ui/widgets.h"

#include <math.h>

/* ---- the calendar --------------------------------------------------------- */

// Both the start and the end can change what stands in town.
static void turn_page(Game *g)
{
    FirstDay *d = &g->day;
    int stored = prizes_stored(d,-1);
    int goal = d->season.goal;
    Payout before = {d->kitchen.coins,d->kitchen.xp,d->jelly};
    SeasonChange change = season_date(d,g->local_date);
    // An old completed goal can turn into a debt without changing the wallet.
    if (d->season.goal != goal) g->dirty = true;
    if (d->kitchen.coins != before.coins || d->kitchen.xp != before.xp || d->jelly != before.jelly)
        g->dirty = true;
    int won = prizes_stored(d,-1)-stored;
    const SeasonDef *def = season_def(d);
    // An opening can collect last winter's work. Tell the player where the gift went.
    if (won > 0) editor_message(g,TextFormat("%s%d %s in Build > Decor > Storage.",
                                            change == SEASON_ENDED ? "The event is over! " : "",won,
                                            won == 1 ? "gift is" : "gifts are"));
    else if (change == SEASON_STARTED) editor_message(g,def->opening);
    else if (change == SEASON_ENDED) editor_message(g,"The event is over!");
    if (change != SEASON_ENDED) {
        g->dirty |= change != SEASON_SAME || won;
        return;
    }
    // The building is gone, so everything after it has moved up in the list.
    day_town(d,&g->town);
    g->selected = g->hovered = g->decor_index = g->find_index = -1;
    g->find_left = 0;
    g->dirty = true;
    story_layout_changed(g,def->prop);
}

// Wait for free hands before changing the layout. Production has its own cutoff.
static bool calm(const Game *g, bool waiting)
{
    return g->tool == BROWSE && g->panel == NO_PANEL && !g->pressed && !g->panning && g->drag_food < 0 &&
           !g->arrivals && !waiting;
}

/* ---- the visitor ---------------------------------------------------------- */

typedef struct { Vector2 at; bool left; } Post;

static Cell cell_at(Vector2 p) { return (Cell){(int)roundf(p.x),(int)roundf(p.y)}; }

static bool open_cell(const Game *g, Cell c)
{
    return town_land(g,c) && !city_at(g->city,c) && !(g->city && city_obstacle(g->city,c)) &&
           town_at(&g->town,footprints,c) < 0;
}

static bool find_post(const Game *g, Object shooter, Post *post)
{
    const int x = shooter.x, y = shooter.y;
    // At the crank he hides nothing. Behind the machine he's still close to it.
    if (open_cell(g,(Cell){x-1,y}) && open_cell(g,(Cell){x-1,y+1})) {
        *post = (Post){{x-1.1f,y+.6f},false};
        return true;
    }
    if (open_cell(g,(Cell){x,y-1}) && open_cell(g,(Cell){x+1,y-1})) {
        *post = (Post){{x+.6f,y-1.1f},true};
        return true;
    }
    static const Cell around[] = {{-1,0},{0,1},{-1,1},{1,0},{0,-1},{1,1},{1,-1},{-1,-1}};
    for (int i = 0; i < (int)(sizeof around/sizeof *around); ++i) {
        Cell c = {x+around[i].x,y+around[i].y};
        if (!open_cell(g,c)) continue;
        *post = (Post){{c.x,c.y},around[i].x > around[i].y};
        return true;
    }
    // Decorations can surround all eight sides. Prefer a nearby spot in
    // front of the ring, where Stan can still be clicked beside the shooter.
    for (int r = 2; r <= 5; ++r) {
        for (int offset = 0; offset <= r; ++offset) {
            const Cell edge[] = {{r,offset},{offset,r},{r,-offset},{-offset,r},
                                 {-r,offset},{offset,-r},{-r,-offset},{-offset,-r}};
            for (int i = 0; i < (int)(sizeof edge/sizeof *edge); ++i) {
                Cell c = {x+edge[i].x,y+edge[i].y};
                if (!open_cell(g,c)) continue;
                *post = (Post){{c.x,c.y},edge[i].x > edge[i].y};
                return true;
            }
        }
    }
    return false;
}

static bool open_way(const Game *g, Vector2 from, Vector2 to)
{
    float far = hypotf(to.x-from.x,to.y-from.y);
    if (far > 8) return false;
    int steps = 1+(int)(far*5);
    for (int i = 0; i <= steps; ++i) {
        float t = (float)i/steps;
        if (!open_cell(g,cell_at((Vector2){from.x+t*(to.x-from.x),from.y+t*(to.y-from.y)}))) return false;
    }
    return true;
}

// Up to five cells away, along the longest open lane.
static Vector2 walk_in(const Game *g, Vector2 post)
{
    static const Cell ways[] = {{-1,0},{0,1},{1,0},{0,-1}};
    Vector2 from = post;
    int best = 1;
    for (int i = 0; i < 4; ++i) {
        int n = 0;
        while (n < 5 && open_cell(g,cell_at((Vector2){post.x+(n+1)*ways[i].x,post.y+(n+1)*ways[i].y}))) ++n;
        if (n <= best) continue;
        best = n;
        from = (Vector2){post.x+n*ways[i].x,post.y+n*ways[i].y};
    }
    return from;
}

// A new building can change the walk to an existing post. Refresh the
// space the workers leave for Stan without sending him there again.
void season_layout_changed(Game *g)
{
    Winter *w = &g->winter;
    if (w->guided) w->entrance = walk_in(g,w->post);
}

// True once in every period, however many ticks a frame takes.
static bool every(const Game *g, int ticks, int period, int shift)
{
    unsigned long long now = g->clock.ticks+shift;
    return now/period != (now-ticks)/period;
}

static void street(Game *g, int ticks)
{
    const FirstDay *d = &g->day;
    Winter *w = &g->winter;
    const SeasonDef *def = season_def(d);
    bool winter = season_running(d) && d->season.id == SEASON_WINTER;
    int index = winter ? season_index(d,&g->town) : -1;
    w->snow = winter;
    w->loading = index >= 0 && !d->season.closed && d->season.loaded < def->load_limit;
    if (index < 0) w->due = 0;
    Post post;
    if (index < 0 || !find_post(g,g->town.objects[index],&post)) w->leaving = w->visitor;
    else if (!w->visitor || w->leaving || post.at.x != w->post.x || post.at.y != w->post.y) {
        bool walks = w->visitor && !w->leaving && open_way(g,w->position,post.at);
        // Keep the worker placement independent of the previous shooter
        // location. On reload Stan is already at the end of this walk.
        w->entrance = walk_in(g,post.at);
        stan_send(w,walks ? w->position : w->entrance,post.at,post.left);
    }
    if (index >= 0 && every(g,ticks,12*SIM_HZ,0) && (!w->loading || season_gift_ready(g))) stan_act(w,STAN_WISH);

    // Whoever spreads the spirit in the street cheers now and then. Squidward plays instead.
    static const int cheerful[] = {SPONGEBOB,PATRICK};
    for (int i = 0; i < 2; ++i) {
        int who = cheerful[i];
        if (every(g,ticks,8*SIM_HZ,i*3*SIM_HZ) && season_task(d,who) && resident_available(g,who) &&
            day_job(d,who).phase == WORK_OUTSIDE && g->walkers[who].phase == STROLL && !reacting(g,who))
            g->celebration_left[who] = CELEBRATION_TICKS;
    }
}

/* ---- the story ------------------------------------------------------------ */

static void speak(Game *g)
{
    int scene = season_scene(&g->day);
    if (scene < 0) {
        // A goal without words begins right away.
        if (season_untold(&g->day)) {
            season_told(&g->day);
            g->dirty = true;
        }
        scene = snow_scene(&g->day);
        if (scene < 0) return;
    }
    if (g->talk_pause || g->activity_open || g->message_time > 0 || g->level_ticks || g->discovery_ticks > 0 ||
        g->pending_talk || cake_airborne(g)) return;
    if (g->winter.due || g->winter.firing || g->winter.flight) return; // Watch the bottles first.
    story_deselect(g);
    story_talk(g,scene);
    if (scene >= TALK_SNOW && scene <= TALK_SNOW_FAREWELL) {
        if (g->panel == TALK_PANEL && scene < TALK_SNOW_END) g->talk_return = SNOW_PANEL;
        return;
    }
    // The panel then shows what comes next. The first launch is a click on the shooter.
    const SeasonGoal *goal = season_goal(&g->day);
    if (g->panel == TALK_PANEL && season_running(&g->day) && !(goal && goal->type == GOAL_LAUNCH))
        g->talk_return = SEASON_PANEL;
}

void season_opened(Game *g)
{
    turn_page(g);
    Winter *w = &g->winter;
    street(g,0);
    // It has been snowing all along, and Stan has been standing there.
    w->flurry = w->snow;
    if (!w->visitor) return;
    w->position = w->last = w->post;
    w->left = w->post_left;
    w->faint = 0;
}

void season_live(Game *g, int ticks, bool waiting)
{
    if (g->mode != STORY || ticks <= 0) return;
    g->dirty |= season_close(&g->day,g->local_date,0);
    editor_expire_season_preview(g);
    if (calm(g,waiting)) {
        if (!g->activity_open && g->talk_pause)
            g->talk_pause = g->talk_pause > ticks ? g->talk_pause-ticks : 0;
        turn_page(g);
    }
    street(g,ticks);
    if (calm(g,waiting)) speak(g);
}

/* ---- the player ----------------------------------------------------------- */

bool season_became_ready(const FirstDay *before, const FirstDay *now)
{
    if (before->snow.rent && !now->snow.rent) return true;
    for (int i = 0; i < SEASON_HANDS; ++i)
        if (before->season.jobs[i].job.ticks && !now->season.jobs[i].job.ticks) return true;
    const SeasonDef *def = season_def(now);
    return def && now->season.placed && before->season.loaded < now->season.loaded &&
           now->season.loaded == def->load_limit;
}

bool season_gift_ready(const Game *g)
{
    const SeasonDef *def = season_def(&g->day);
    for (int i = 0; def && i < def->reward_count; ++i)
        if (season_can_claim(&g->day,i)) return true;
    return false;
}

const char *season_busy(const Game *g, int who)
{
    int phase = snow_job(&g->day,who).phase;
    if (phase) return phase == WORK_READY ? "Collect the Snow Wars reward" : "Playing Snow Wars";
    const SeasonTask *task = season_task(&g->day,who);
    return !task ? NULL : day_job(&g->day,who).phase == WORK_READY ? "Collect the event reward first" : task->name;
}

static void start_task(Game *g, int task)
{
    FirstDay *d = &g->day;
    if (g->panel != SEASON_PANEL || !season_task_open(d,task)) return;
    int who = season_def(d)->tasks[task].who;
    if (!resident_available(g,who) || reacting(g,who) || !season_task_start(d,task)) return;
    Walker *w = &g->walkers[who];
    w->rest = w->outing_wait = w->outing_delay = 0;
    g->message_time = 0;
    g->cue = CUE_TAP;
    g->dirty = true;
}

static void collect_task(Game *g, int who)
{
    FirstDay *d = &g->day;
    const SeasonTask *task = season_task(d,who);
    if (!task || (g->panel != SEASON_PANEL && g->panel != NO_PANEL)) return;
    SeasonPay paid;
    int stored = prizes_stored(d,-1);
    if (!season_task_claim(d,who,&paid)) {
        if (day_job(d,who).phase == WORK_READY) editor_message(g,"No room for the coins. The reward is waiting.");
        return;
    }
    pickup_reward(g,g->pointer,paid.pay);
    const char *unit = season_def(d)->units[paid.count != 1];
    // The last pickups of an event that is over can still reach a gift.
    if (prizes_stored(d,-1) > stored)
        editor_message(g,TextFormat("+%d %s and a new gift in Build > Decor > Storage!",paid.count,unit));
    else editor_message(g,paid.count ? TextFormat("+%d %s   +%d coins   +%d XP",paid.count,unit,paid.pay.coins,paid.pay.xp) :
                                       TextFormat("%s   +%d coins   +%d XP",task->name,paid.pay.coins,paid.pay.xp));
    if (who == SPONGEBOB) g->speech |= SPEECH_FINISH;
    story_deselect(g);
    // Make way for the scene of the next goal.
    if (season_untold(d)) g->panel = NO_PANEL;
    g->cue = paid.count && d->season.id == SEASON_WINTER ? CUE_BOTTLES : CUE_COLLECT;
    g->dirty = true;
}

static void launch(Game *g)
{
    FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    if (g->panel != NO_PANEL || !season_running(d) || d->season.closed || !d->season.placed) return;
    story_deselect(g);
    const SeasonGoal *goal = season_goal(d);
    if (goal && goal->type == GOAL_LAUNCH && season_untold(d)) { // Its scene comes first.
        g->message_time = 0;
        speak(g);
        return;
    }
    if (!d->season.loaded) {
        editor_message(g,TextFormat("The next %s is ready in %s.",def->units[0],ui_countdown(d->season.loading)));
        stan_act(&g->winter,STAN_DENY);
        g->cue = CUE_TAP;
        return;
    }
    SeasonPay paid;
    if (!season_launch(d,&paid)) {
        editor_message(g,"No room for the coins. The bottles are safe.");
        return;
    }
    pickup_reward(g,g->pointer,paid.pay);
    editor_message(g,TextFormat("+%d %s   +%d coins   +%d XP",paid.count,def->units[paid.count != 1],
                                paid.pay.coins,paid.pay.xp));
    if (d->season.id == SEASON_WINTER) g->winter.due += paid.count;
    g->cue = d->season.id == SEASON_WINTER ? CUE_BOTTLES : CUE_COLLECT;
    g->dirty = true;
}

static void claim_gift(Game *g, int reward)
{
    FirstDay *d = &g->day;
    if (g->panel != SEASON_PANEL || !season_can_claim(d,reward)) return;
    if (!season_claim(d,reward)) {
        editor_message(g,TextFormat("You own %d prizes, and a town can't hold more. This one stays here.",PRIZE_LIMIT));
        return;
    }
    editor_message(g,TextFormat("New in your prize storage: %s!",
                                catalog[season_def(d)->rewards[reward].kind].name));
    g->cue = CUE_COLLECT;
    g->dirty = true;
}

/* ---- Snow Wars ------------------------------------------------------------ */

bool snow_pay_waiting(const FirstDay *d)
{
    if (!d->snow.step) return false;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (snow_job(d,i).phase == WORK_READY) return true;
    return false;
}

bool snow_can_send(const Game *g, int who)
{
    return day_idle(&g->day,who) && resident_available(g,who) && !reacting(g,who) && !snow_assigned(g,who);
}

static void snow_collect(Game *g, int who)
{
    FirstDay *d = &g->day;
    if ((g->panel != NO_PANEL && g->panel != SNOW_PANEL) || snow_job(d,who).phase != WORK_READY) return;
    int coins = d->kitchen.coins, xp = d->kitchen.xp;
    Payout job;
    if (!snow_claim(d,who,&job)) {
        editor_message(g,"No room for the reward. Come back to collect it.");
        return;
    }
    Payout total = {d->kitchen.coins-coins,d->kitchen.xp-xp,0};
    pickup_reward(g,g->pointer,total);
    editor_message(g,TextFormat("%s   +%d coins   +%d XP",
                   total.xp > job.xp ? "Goal complete!" : resident_names[who],total.coins,total.xp));
    if (snow_dialogue(d) || (!snow_open(d) && !snow_pay_waiting(d))) g->panel = NO_PANEL;
    g->dirty = true;
    g->cue = CUE_COLLECT;
}

static void fort_action(Game *g, bool store)
{
    FirstDay *d = &g->day;
    int index = snow_fort_index(d,&g->town);
    if (index < 0 || ((store || g->panel != NO_PANEL) &&
        (g->panel != DECOR_PANEL || g->decor_index != index))) return;
    if (store) {
        FirstDay before = *d;
        Town town = g->town;
        if (!snow_fort_store(d,&g->town)) return;
        if (!story_layout_changed(g,FORT_SQUIDWARD)) {
            *d = before;
            g->town = town;
            return;
        }
        g->decor_index = g->hovered = g->moving = -1;
        g->find_left = 0;
        editor_message(g,"Fort Squidward is in Build > Decor > Storage. Rent is paused.");
        g->cue = CUE_STASH;
    } else {
        Payout paid;
        if (!snow_fort_collect(d,&paid)) {
            if (!d->snow.rent) editor_message(g,"No room for the rent. It will wait here.");
            return;
        }
        pickup_reward(g,g->pointer,paid);
        editor_message(g,TextFormat("Fort Squidward   +%d coins   +%d XP",paid.coins,paid.xp));
        g->cue = CUE_COLLECT;
    }
    story_deselect(g);
    g->panel = NO_PANEL;
    g->dirty = true;
}

static void send_snow(Game *g, int task)
{
    FirstDay *d = &g->day;
    if (g->panel != SNOW_PANEL || !snow_task_open(d,task)) return;
    int who = snow_tasks[task].who;
    if (!snow_can_send(g,who) || !snow_task_start(d,task)) return;
    g->walkers[who].rest = 0;
    if (g->snow_pick == who+1) g->snow_pick = 0;
    g->dirty = true;
    g->message_time = 0;
    g->cue = CUE_TAP;
    // Keep multi-job lists open so the player can send everyone together.
    const SnowGoal *goal = snow_goal(d);
    if (snow_dialogue(d) || !goal || !goal->tasks[1]) g->panel = NO_PANEL;
}

static void choose_fighter(Game *g, Action action)
{
    FirstDay *d = &g->day;
    int who = action.value, first = g->snow_pick-1;
    if (g->panel != SNOW_PANEL || !snow_fights_open(d) || d->snow.fighters || d->snow.fight_pause ||
        !snow_fighter(d,who)) return;
    if (action.type == ACT_SNOW_PICK) {
        if (first == who) g->snow_pick = 0;
        else if (snow_can_send(g,who)) g->snow_pick = who+1;
        else return;
    } else {
        if (!snow_can_send(g,first) || !snow_can_send(g,who) || !snow_fight_start(d,first,who)) return;
        g->walkers[first].rest = g->walkers[who].rest = 0;
        g->snow_pick = 0;
        g->panel = NO_PANEL;
        g->dirty = true;
    }
    g->cue = CUE_TAP;
    g->message_time = 0;
}

void season_action(Game *g, Action action)
{
    FirstDay *d = &g->day;
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0) return;
    bool open = g->panel == SEASON_PANEL;
    switch (action.type) {
    case ACT_SNOW:
        if ((!open && g->panel != NO_PANEL) || (!snow_open(d) && !snow_pay_waiting(d))) return;
        story_deselect(g);
        g->panel = SNOW_PANEL;
        g->snow_pick = 0;
        g->message_time = g->find_left = 0;
        g->cue = CUE_OPEN;
        break;
    case ACT_SNOW_START: send_snow(g,action.value); break;
    case ACT_SNOW_CLAIM: snow_collect(g,action.value); break;
    case ACT_SNOW_PICK: case ACT_SNOW_FIGHT: choose_fighter(g,action); break;
    case ACT_SNOW_PLACE:
        if (g->panel == SNOW_PANEL || (g->panel == BUILD_PANEL && g->build_page == STORAGE_PAGE))
            story_place_snow(g,action.value);
        break;
    case ACT_FORT_STORE: case ACT_FORT_RENT: fort_action(g,action.type == ACT_FORT_STORE); break;
    case ACT_SEASON: case ACT_STAN:
        if ((g->panel != NO_PANEL && (g->panel != SNOW_PANEL || action.type != ACT_SEASON)) ||
            !season_running(d) || (action.type == ACT_STAN && !g->winter.visitor)) return;
        story_deselect(g);
        g->panel = SEASON_PANEL;
        g->message_time = g->find_left = 0;
        g->cue = CUE_OPEN;
        break;
    case ACT_SEASON_START: start_task(g,action.value); break;
    case ACT_SEASON_CLAIM: collect_task(g,action.value); break;
    case ACT_SEASON_REWARD: claim_gift(g,action.value); break;
    case ACT_SEASON_LAUNCH: launch(g); break;
    case ACT_SEASON_PLACE:
        if (open && season_can_place(d)) story_place_season(g);
        break;
    case ACT_SEASON_FIND:
        if (open) story_show(g,season_index(d,&g->town));
        break;
    case ACT_SEASON_STORAGE:
        if (!open || !prize_count(d,-1)) return;
        g->panel = BUILD_PANEL;
        g->build_page = STORAGE_PAGE;
        g->storage_page = 0;
        g->message_time = 0;
        g->cue = CUE_OPEN;
        break;
    default: break;
    }
}
