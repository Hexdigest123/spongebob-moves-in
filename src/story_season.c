/* An event in the running town: its calendar, its scenes, the visitor at the building and what the
 * player can do about it (HEX-285, HEX-305). The rules are in core/season.c, the numbers and names
 * of each event in core/season_table.c, its words in dialogue_lines.c. */
#include "dialogue.h"
#include "editor.h"
#include "core/games.h"
#include "core/prizes.h"
#include "core/boardwalk.h"
#include "ui/season.h"

#include <math.h>

/* ---- the calendar --------------------------------------------------------- */

// Both the start and the end can change what stands in town.
static void turn_page(Game *g)
{
    FirstDay *d = &g->day;
    int stored = prizes_stored(d,-1);
    int goal = d->season.goal, count = d->season.count, claimed = d->season.claimed;
    uint32_t rides = d->season_kept.rides, outfits = d->outfits;
    int round = d->games.round;
    Payout before = {d->kitchen.coins,d->kitchen.xp,d->jelly};
    SeasonChange change = season_date(d,g->local_date);
    // A held town button or a zero-tick refocus can delay this visit until
    // the board opens. Reading the clock alone hasn't advanced the goals.
    if (g->local_date) g->season_panel_date = season_running(d) ? g->local_date : 0;
    // A date, rules award or deferred goal can advance without changing the wallet.
    if (d->season.goal != goal || d->season.count != count || d->season.claimed != claimed ||
        d->season_kept.rides != rides || d->outfits != outfits || d->games.round != round ||
        d->kitchen.coins != before.coins ||
        d->kitchen.xp != before.xp || d->jelly != before.jelly)
        g->dirty = true;
    int won = prizes_stored(d,-1)-stored;
    const SeasonDef *def = season_def(d);
    // An opening can collect last winter's work. Tell the player where the gift went.
    if (won > 0) editor_message(g,TextFormat("%s%d %s in Build > Decor > Storage.",
                                            change == SEASON_ENDED ? "The event is over! " : "",won,
                                            won == 1 ? "gift is" : "gifts are"));
    else if (change == SEASON_STARTED) {
        // A direct return in May can still be showing the previous gifts.
        // Squilliam's opening scene waits for that message to finish.
        if (d->season.id != SEASON_GAMES || g->message_time <= 0)
            editor_message(g,def->opening ? def->opening : def->name);
    } else if (change == SEASON_ENDED) editor_message(g,"The event is over!");
    if (change != SEASON_SAME) {
        g->season_focus = 0;
        g->season_menu = false;
        g->games_panel = (GamesPanel){0};
    } else if (g->season_menu && season_running(d)) {
        const SeasonLook *look = &season_looks[d->season.id];
        if (look->enter && season_menu_ready(d)) look->enter(g);
    }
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

// While a panel owns the map, the regular close check has already stopped
// production. Only visit a still-open date here; removal waits for calm().
bool season_refresh_panel(Game *g)
{
    if (g->panel != SEASON_PANEL || !season_running(&g->day)) return false;
    int date = g->day.season.closed ? -1 : g->local_date;
    if (!date || date == g->season_panel_date) return false;
    if (date < 0 || g->day.season.id == SEASON_WINTER) {
        // Winter has no dated goals. Still retire any held control.
        g->season_panel_date = date;
        if (date < 0) g->season_menu = false;
    } else {
        if (!season_days_left(&g->day,date)) return false;
        turn_page(g);
        // A new round can update only the event's own counters.
        if (season_def(&g->day)->rules) g->dirty = true;
    }
    if (g->pressed) g->pressed_action = (Action){ACT_BLOCK,0};
    return date < 0 || g->day.season.id != SEASON_WINTER;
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
    if (d->season.id != SEASON_WINTER) {
        *w = (Winter){0};
        if (def && season_looks[d->season.id].street) season_looks[d->season.id].street(g,ticks);
        return;
    }
    bool winter = season_running(d);
    int index = winter ? season_index(d,&g->town) : -1;
    w->snow = winter;
    w->loading = index >= 0 && !d->season.closed && d->season.loaded < def->load_limit;
    if (index < 0) w->due = 0;
    Post post;
    if (index < 0 || !find_post(g,g->town.objects[index],&post)) w->leaving = w->visitor;
    else if (!w->visitor || w->leaving || post.at.x != w->post.x || post.at.y != w->post.y) {
        bool walks = w->visitor && !w->leaving && open_way(g,w->position,post.at);
        stan_send(w,walks ? w->position : walk_in(g,post.at),post.at,post.left);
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

void season_finish_scene(Game *g)
{
    FirstDay *d = &g->day;
    const SeasonGoal *goal = season_goal(d);
    season_told(d);
    g->dirty = true;
    // At capacity the placement goal can advance without leaving a copy
    // in Storage. The prize remains claimable, even on a later goal.
    if (goal && goal->type == GOAL_PRIZE && season_can_claim(d,goal->prize-1) && !g->message_time) {
        SeasonAward award = season_award(d,goal->prize-1);
        editor_message(g,TextFormat("Storage full. %s is still owed to you.",award.name));
    }
}

static void speak(Game *g)
{
    int scene = season_scene(&g->day);
    if (scene < 0) {
        // A goal without words begins right away.
        if (season_untold(&g->day)) season_finish_scene(g);
        return;
    }
    if (g->message_time > 0 || g->level_ticks || g->discovery_ticks > 0 || g->pending_talk || cake_airborne(g)) return;
    if (g->day.season.id == SEASON_WINTER && (g->winter.due || g->winter.firing || g->winter.flight)) return;
    story_deselect(g);
    story_talk(g,scene);
    // The panel then shows what comes next. The first launch is a click on the shooter.
    const SeasonGoal *goal = season_goal(&g->day);
    // On June 19, let the second half of 2303 follow 2301 before offering the board.
    if (scene == TALK_GAMES_MISSED || (scene == TALK_GAMES_CANS && g->day.games.round == 1)) return;
    if (g->panel == TALK_PANEL && season_running(&g->day) && season_looks[g->day.season.id].label &&
        !(goal && goal->type == GOAL_LAUNCH)) {
        g->season_focus = 0;
        g->season_menu = false;
        g->talk_return = SEASON_PANEL;
    }
}

static void offer_results(Game *g, int ticks)
{
    const FirstDay *d = &g->day;
    if (d->season.id != SEASON_GAMES || !season_running(d) || !season_menu_ready(d) ||
        !games_news(d) || d->games.round == g->games_panel.notified || season_untold(d) ||
        g->message_time > 0 || g->pending_talk || g->level_ticks || g->discovery_ticks ||
        g->activity_open || cake_airborne(g)) return;
    // Give the returning player a second on the free map. Esc leaves an
    // unread report available on the board without forcing it open again.
    g->games_panel.quiet += ticks;
    if (g->games_panel.quiet < SIM_HZ) return;
    g->games_panel.quiet = 0;
    season_action(g,(Action){ACT_SEASON,0});
    season_action(g,(Action){ACT_SEASON_MENU,SEASON_GAMES});
}

static bool farewell_due(const FirstDay *d)
{
    return d->season.id == SEASON_GAMES && d->season.over && season_scene(d) >= 0;
}

void season_opened(Game *g)
{
    if (!farewell_due(&g->day)) turn_page(g);
    Winter *w = &g->winter;
    street(g,0);
    // It has been snowing all along, and Stan has been standing there.
    w->flurry = w->snow;
    if (!w->visitor) return;
    w->position = w->last = w->post;
    w->left = w->post_left;
    w->faint = 0;
}

// An open panel can postpone a layout change, never the finish of a competition.
// Check on refocus before input as well as on a live tick.
void season_round(Game *g)
{
    const FirstDay *d = &g->day;
    if (d->season.id == SEASON_GAMES && season_def(d)->rules == games_rules && !d->season.closed && !d->season.over &&
        g->local_date <= d->season.opened-GAMES_OPENING+GAMES_CLOSING &&
        games_round(d->season.opened,g->local_date) > d->games.round) {
        if (g->panel == SEASON_PANEL && g->pressed) g->pressed_action = (Action){ACT_BLOCK,0};
        turn_page(g);
    }
}

void season_live(Game *g, int ticks, bool waiting)
{
    if (g->mode != STORY || ticks <= 0) return;
    g->dirty |= season_close(&g->day,g->local_date,0);
    if (!calm(g,waiting)) season_round(g);
    // Let input retire the old date on the first frame back from a preview.
    // A held Confirm or Return must not also close the panel underneath it.
    if (!editor_expire_season_preview(g)) season_refresh_panel(g);
    if (calm(g,waiting) && !farewell_due(&g->day)) turn_page(g);
    street(g,ticks);
    if (calm(g,waiting)) speak(g);
    if (calm(g,waiting)) offer_results(g,ticks);
    else g->games_panel.quiet = 0;
}

/* ---- the player ----------------------------------------------------------- */

bool season_became_ready(const FirstDay *before, const FirstDay *now)
{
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
    const SeasonTask *task = season_task(&g->day,who);
    return !task ? NULL : day_job(&g->day,who).phase == WORK_READY ? "Collect the event reward first" : task->name;
}

static void start_task(Game *g, int task)
{
    FirstDay *d = &g->day;
    if (g->panel != SEASON_PANEL || !season_task_open(d,task)) return;
    int who = season_def(d)->tasks[task].who;
    if (!resident_available(g,who) || reacting(g,who) || !season_task_start(d,task)) return;
    g->season_focus = task+1;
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
        if (day_job(d,who).phase == WORK_READY) editor_message(g,"Wallet full. Your job reward is waiting.");
        return;
    }
    if (g->panel == SEASON_PANEL) g->season_focus = (int)(task-season_def(d)->tasks)+1;
    pickup_reward(g,g->pointer,paid.pay);
    const char *unit = season_def(d)->units[paid.count != 1];
    // The last pickups of an event that is over can still reach a gift.
    if (prizes_stored(d,-1) > stored)
        editor_message(g,TextFormat("+%d %s and a new gift in Build > Decor > Storage!",paid.count,unit));
    else if (paid.count && !paid.pay.coins)
        editor_message(g,TextFormat("+%d %s   +%d XP",paid.count,unit,paid.pay.xp));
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
    if (g->panel != NO_PANEL || !season_running(d) || d->season.closed || !d->season.placed || !def->load_limit) return;
    story_deselect(g);
    const SeasonGoal *goal = season_goal(d);
    if (goal && goal->type == GOAL_LAUNCH && season_untold(d)) { // Its scene comes first.
        g->message_time = 0;
        speak(g);
        return;
    }
    if (!d->season.loaded) {
        if (def->rent) editor_message(g,TextFormat("%s rent in %s.",catalog[def->prop].name,ui_countdown(d->season.loading)));
        else editor_message(g,TextFormat("The next %s is ready in %s.",def->units[0],ui_countdown(d->season.loading)));
        if (d->season.id == SEASON_WINTER) stan_act(&g->winter,STAN_DENY);
        g->cue = CUE_TAP;
        return;
    }
    SeasonPay paid;
    if (!season_launch(d,&paid)) {
        editor_message(g,d->season.id == SEASON_WINTER ? "No room for the coins. The bottles are safe." :
                         def->rent ? "Wallet full. Your rent is waiting." : "Wallet full. Your reward is waiting.");
        return;
    }
    pickup_reward(g,g->pointer,paid.pay);
    if (def->rent)
        editor_message(g,TextFormat("%s rent   +%d coins   +%d XP",catalog[def->prop].name,paid.pay.coins,paid.pay.xp));
    else editor_message(g,TextFormat("+%d %s   +%d coins   +%d XP",paid.count,def->units[paid.count != 1],
                                     paid.pay.coins,paid.pay.xp));
    if (d->season.id == SEASON_WINTER) g->winter.due += paid.count;
    g->cue = d->season.id == SEASON_WINTER ? CUE_BOTTLES : CUE_COLLECT;
    g->dirty = true;
}

static void claim_gift(Game *g, int reward)
{
    FirstDay *d = &g->day;
    if (g->panel != SEASON_PANEL || !season_can_claim(d,reward)) return;
    SeasonAward award = season_award(d,reward);
    const SeasonLook *look = &season_looks[d->season.id];
    bool claimed = award.outfit ? look->claim_outfit && look->claim_outfit(d,reward) : season_claim(d,reward);
    if (!claimed) {
        if (award.coins) editor_message(g,TextFormat("Wallet full. %d coins for %s are waiting.",award.coins,award.name));
        else editor_message(g,TextFormat("You own %d prizes. Storage full. %s will wait.",PRIZE_LIMIT,award.name));
        return;
    }
    if (award.coins) {
        pickup_reward(g,g->pointer,(Payout){.coins=award.coins});
        editor_message(g,TextFormat("You already have %s. +%d coins!",award.name,award.coins));
    } else if (award.ride) {
        editor_message(g,TextFormat("%s is yours! %s",award.name,city_boardwalk(g->city).count ?
                                   "Build it free on the boardwalk." : "Build it free when you have a boardwalk."));
    } else if (award.outfit) editor_message(g,TextFormat("New in your wardrobe: %s!",award.name));
    else editor_message(g,TextFormat("New in your prize storage: %s!",award.name));
    g->cue = CUE_COLLECT;
    g->dirty = true;
}

static void open_storage(Game *g, int kind)
{
    int page = 0;
    if (kind) {
        int slots[PRIZE_LIMIT], n = prize_cards(&g->day,slots), i = 0;
        while (i < n && g->day.prizes[slots[i]].kind != kind) ++i;
        if (i == n) return;
        page = (day_storage_count(&g->day)+i)/STORED_PER_PAGE;
    }
    g->panel = BUILD_PANEL;
    g->build_page = STORAGE_PAGE;
    g->storage_page = page;
    g->message_time = 0;
    g->cue = CUE_OPEN;
}

void season_action(Game *g, Action action)
{
    FirstDay *d = &g->day;
    if (g->mode != STORY || g->tool != BROWSE || g->drag_food >= 0 || !season_def(d)) return;
    const SeasonLook *look = &season_looks[d->season.id];
    if (!look->label) return;
    bool open = g->panel == SEASON_PANEL;
    if (open && season_refresh_panel(g)) return;
    if (open && g->season_menu) {
        if (action.type == ACT_SEASON_OPTION && look->option && season_running(d) && season_menu_ready(d))
            look->option(g,action.value);
        return;
    }
    switch (action.type) {
    case ACT_SEASON: case ACT_STAN:
        if (g->panel != NO_PANEL || !season_running(d)) return;
        if (action.type == ACT_STAN && (d->season.id != SEASON_WINTER || !g->winter.visitor || g->winter.leaving)) return;
        story_deselect(g);
        g->panel = SEASON_PANEL;
        g->season_menu = false;
        g->season_focus = 0;
        g->message_time = g->find_left = 0;
        season_refresh_panel(g);
        g->cue = CUE_OPEN;
        break;
    case ACT_SEASON_MENU:
        if (open && season_menu_ready(d) && action.value == d->season.id && season_running(d)) {
            g->season_menu = true;
            if (look->enter) look->enter(g);
            g->cue = CUE_OPEN;
        }
        break;
    case ACT_SEASON_PAGE:
        if (action.value && (action.value == season_helper_page(g,1) || action.value == season_helper_page(g,-1))) {
            g->season_focus = action.value;
            g->cue = CUE_TAP;
        }
        break;
    case ACT_SEASON_START: start_task(g,action.value); break;
    case ACT_SEASON_CLAIM: collect_task(g,action.value); break;
    case ACT_SEASON_REWARD: claim_gift(g,action.value); break;
    case ACT_SEASON_LAUNCH: launch(g); break;
    case ACT_SEASON_PLACE:
        if (open && season_can_place(d)) story_place_season(g);
        break;
    case ACT_SEASON_FIND:
        if (!open) return;
        if (!action.value) story_show(g,season_index(d,&g->town));
        else for (int i = 0; i < PRIZE_LIMIT; ++i)
            if (d->prizes[i].kind == action.value && d->prizes[i].placed) {
                story_show(g,prize_index(d,&g->town,i));
                break;
            }
        break;
    case ACT_SEASON_STORAGE:
        if (!open || !prize_count(d,-1)) return;
        open_storage(g,action.value);
        break;
    default: break;
    }
}
