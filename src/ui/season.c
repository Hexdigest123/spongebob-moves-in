/* The panel of an event and its button in the town (HEX-285, HEX-305): the counter and the current
 * goal, the jobs of everyone who helps, and the track of gifts. */
#include "ui/season.h"
#include "core/boardwalk.h"
#include "core/level.h"
#include "core/outfits.h"
#include "core/prizes.h"
#include "dialogue.h"
#include "render/outfit_art.h"
#include "render/rides.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

UiImage season_unit(const FirstDay *day) { return season_looks[day->season.id].unit; }

static const Rectangle board = {62,52,1156,624};
static const Rectangle goal_box = {92,106,1096,116};
static const Rectangle track_box = {92,486,1096,170};
enum { HELPERS = 3, HELPER_WIDTH = 356, HELPER_HEIGHT = 240, HELPER_TOP = 234, HELPER_ROWS = 4 };

static void label(const Ui *ui, const char *s, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    ui_text(ui,f,s,(Vector2){x,y},ui_fit(f,s,size,width),ink);
}

static void label_left(const Ui *ui, const char *s, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    size = ui_fit(f,s,size,width);
    ui_text(ui,f,s,(Vector2){x+ui_measure(f,s,size).x/2,y},size,ink);
}

static void box(const Ui *ui, Rectangle r, Color edge, float line)
{
    if (!ui->draw) return;
    float round = 24/fminf(r.width,r.height);
    DrawRectangleRounded((Rectangle){r.x,r.y+4,r.width,r.height},round,12,UI_BARK);
    DrawRectangleRounded(r,round,12,UI_SEA);
    DrawRectangleRoundedLinesEx(r,round,12,line,edge);
}

static void meter(const Ui *ui, Rectangle r, float part)
{
    if (!ui->draw) return;
    DrawRectangleRounded(r,1,8,UI_INK);
    r.width *= fminf(1,fmaxf(0,part));
    if (r.width >= r.height) DrawRectangleRounded(r,1,8,UI_KELP);
}

/* ---- the goal ------------------------------------------------------------- */

typedef struct { const char *hint, *button; Action action; } Step;

static const char *treat_names(const SeasonDef *def)
{
    static char text[160];
    int last = -1, used = 0;
    for (int i = 0; i < FOOD_COUNT; ++i) if (def->treats[i]) last = i;
    *text = '\0';
    for (int i = 0; i < FOOD_COUNT && used < (int)sizeof text; ++i)
        if (def->treats[i])
            used += snprintf(text+used,sizeof text-used,"%s%s",!used ? "" : i == last ? " or " : ", ",recipes[i].name);
    return text;
}

// The jobs of a goal are waiting to be started, under way, or done and not collected yet.
static const char *job_hint(const FirstDay *d, const SeasonGoal *goal)
{
    const SeasonDef *def = season_def(d);
    int open = 0;
    bool ready = false;
    for (int i = 0; i < GOAL_JOBS && goal->tasks[i]; ++i) {
        const SeasonTask *task = &def->tasks[goal->tasks[i]-1];
        if (season_task(d,task->who) == task) ready |= day_job(d,task->who).phase == WORK_READY;
        else open += season_task_open(d,goal->tasks[i]-1);
    }
    if (d->season.id != SEASON_WINTER) {
        if (ready) return "Collect the finished story job.";
        if (open) return goal->outfit ? TextFormat("Finish the story jobs to earn %s.",outfit_defs[goal->outfit-1].name) :
                                       "Choose the green story jobs on the helper cards.";
        return "Story jobs in progress. Collect them when they're ready.";
    }
    if (open && goal->outfit)
        return TextFormat("Start the green job below. It earns an outfit: %s!",outfit_defs[goal->outfit-1].name);
    if (open) return open > 1 ? "Start the green jobs below." : "Start the green job below.";
    return ready ? "All done! Collect the reward below." : "The job is under way. The story goes on after it.";
}

static Step prize_step(const FirstDay *d, int key)
{
    const SeasonDef *def = season_def(d);
    SeasonReward reward = def->rewards[key];
    int kind = reward.kind, stored = prizes_stored(d,kind);
    const char *name = catalog[kind].name;
    if (prize_count(d,kind) > stored)
        return (Step){TextFormat("%s is already in town.",name),"Find",{ACT_SEASON_FIND,kind}};
    if (stored)
        return (Step){TextFormat("Place %s from prize storage.",name),"Storage",{ACT_SEASON_STORAGE,kind}};
    int left = reward.count-d->season.count;
    if (left > 0) return (Step){.hint=TextFormat("%d more %s to earn %s.",left,def->units[left != 1],name)};
    if (prize_count(d,-1) == PRIZE_LIMIT)
        return (Step){.hint="Storage is full. Your prize will wait. The story can continue."};
    return (Step){.hint=TextFormat("Take %s below, then place it from Storage.",name)};
}

static Step next_step(const Game *g, const SeasonGoal *goal)
{
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    const bool winter = d->season.id == SEASON_WINTER;
    const Step shooter = {"Launch the bottles and send everyone on jobs. Each one counts.","Find shooter",{ACT_SEASON_FIND,0}};
    int missing = season_missing(d);
    if (missing >= 0) {
        const char *hint = TextFormat("The story goes on once %s lives here.%s",resident_mention(missing),
                                      winter ? " Until then every bottle counts." : "");
        return (Step){hint,d->season.placed ? winter ? "Find shooter" : "Find" : NULL,{ACT_SEASON_FIND,0}};
    }
    if (season_untold(d)) {
        if (!winter && season_scene(d) < 0)
            return (Step){"Return to town for the next goal.","Continue",{ACT_CLOSE,1}};
        return (Step){"Everyone has something to say about this.","Listen",{ACT_CLOSE,1}};
    }
    if (!goal && winter && d->season.placed)
        return (Step){"You reached every goal! The gifts stay after the holidays.","Find shooter",{ACT_SEASON_FIND,0}};
    if (!goal) return (Step){.hint=def->aim ? def->aim : "Your prizes stay in town after the event."};
    int total, done = season_progress(d,&total);
    if (!winter && total && done == total && !day_can_credit(d,goal->reward))
        return (Step){.hint="Wallet full. Your reward will wait until there is room."};
    switch (goal->type) {
    case GOAL_PRIZE: return prize_step(d,goal->prize-1);
    case GOAL_TREATS: {
        for (int food = 0; food < FOOD_COUNT; ++food) if (def->treats[food]) {
            int kind = recipe_source(food);
            return (Step){TextFormat("Pick up %s.",treat_names(def)),TextFormat("Find %s",catalog[kind].name),{ACT_FIND,kind}};
        }
        break;
    }
    case GOAL_WOOD:
        return (Step){"A new piece washes up every few minutes. Pick it up on the sand.","Town finds",{ACT_FINDS,0}};
    case GOAL_PLACE:
        if (!season_can_place(d)) return (Step){.hint="The building is no longer available."};
        return (Step){"It's free. Choose any clear spot, and move it whenever you like.","Choose spot",{ACT_SEASON_PLACE,0}};
    case GOAL_LAUNCH:
        if (winter) return (Step){"Click the shooter to launch the first bottle.","Find shooter",{ACT_SEASON_FIND,0}};
        return (Step){TextFormat("Collect from %s.",catalog[def->prop].name),"Find",{ACT_SEASON_FIND,0}};
    case GOAL_TOTAL:
        if (winter) return shooter;
        if (def->places) {
            int free = season_free_places(d);
            return (Step){free ? TextFormat("%d of %d places free for shifts.",free,def->places) :
                                 "All places taken. Collect a finished shift to make room.","Find",{ACT_SEASON_FIND,0}};
        }
        break;
    case GOAL_TASKS: return (Step){.hint=job_hint(d,goal)};
    case GOAL_DATE: return (Step){.hint=TextFormat("Next on %02d/%02d (month/day).",goal->date/100,goal->date%100)};
    default: break;
    }
    const SeasonLook *look = &season_looks[d->season.id];
    if (look->menu_label) return (Step){.hint=TextFormat("Open %s to continue.",look->menu_label)};
    return (Step){.hint=def->aim ? def->aim : "Keep collecting prizes below."};
}

static const char *building_status(const FirstDay *d, const SeasonDef *def)
{
    const Season *s = &d->season;
    const char *name = catalog[def->prop].name;
    if (s->closed) return s->id == SEASON_WINTER ? "Shooter closed" : TextFormat("%s closed",name);
    if (!s->placed) return TextFormat("%s: %s",name,season_can_place(d) ? "Choose spot" : "Not built");
    if (!def->load_limit) return TextFormat("%s open",name);
    if (def->rent) return TextFormat("%s: rent %s",name,s->loaded ? "ready" : ui_countdown(s->loading));
    if (s->id == SEASON_WINTER) name = "Shooter";
    if (s->loaded == def->load_limit) return TextFormat("%s full",name);
    return TextFormat("%s %d / %d   next %s",name,s->loaded,def->load_limit,ui_countdown(s->loading));
}

static void goal_card(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    const bool winter = d->season.id == SEASON_WINTER;
    const SeasonGoal *goal = !winter && d->season.closed ? NULL : season_goal(d);
    const float left = goal_box.x, top = goal_box.y;
    box(ui,goal_box,UI_BARK,4);
    if (ui->draw) {
        ui_image(ui,ui->art->ui[season_unit(d)],(Rectangle){left+18,top+10,46,96},WHITE,true);
        const char *count = TextFormat("%d",d->season.count);
        const bool site = winter ? d->season.placed : def->prop;
        label(ui,count,left+172,top+(site ? 34 : 44),196,46,UI_HONEY);
        label(ui,def->units[d->season.count != 1],left+172,top+(site ? 66 : 80),196,21,UI_CREAM);
        if (site)
            label(ui,building_status(d,def),left+172,top+92,202,18,
                  d->season.placed && d->season.loaded == def->load_limit ? UI_KELP : UI_AQUA);
        DrawRectangle((int)left+286,(int)top+16,2,84,ColorAlpha(UI_AQUA,.4f));
    }
    Step step = d->season.closed ? (Step){"Your last rewards are safe. Close to return to town.","Close",{ACT_CLOSE,2}} :
                                   next_step(g,goal);
    const float middle = left+(step.button ? 584 : 688), width = step.button ? 550 : 760;
    if (ui->draw) {
        int total, done = season_progress(d,&total);
        bool waiting = season_waiting(d);
        const char *name = goal ? goal->name : winter && def->goal_count ? "All the holiday decorations!" : def->name;
        const char *title = !winter && d->season.closed ? "Collect your rewards" :
                            waiting ? "Waiting for the next goal" : def->goal_count ? "Every goal reached" : "Event";
        label(ui,goal ? TextFormat("Goal %d of %d",d->season.goal+1,def->goal_count) : title,
              middle,top+19,width,18,UI_AQUA);
        label(ui,name,middle,top+43,width,29,UI_CREAM);
        if (goal && total > 1) {
            meter(ui,(Rectangle){middle-176,top+66,270,13},(float)done/total);
            label(ui,TextFormat("%d / %d",done,total),middle+142,top+72,84,21,UI_HONEY);
        }
        label(ui,step.hint,middle,top+(goal && total > 1 ? 97 : 84),width,20,UI_CREAM);
    }
    // The story waits for a green one.
    const bool wanted = step.action.type == ACT_CLOSE || step.action.type == ACT_SEASON_PLACE;
    if (step.button)
        ui_bar_button(ui,wanted ? UI_GREEN : UI_BLUE,(Rectangle){left+876,top+27,202,62},step.button,step.action,true);
}

/* ---- the jobs ------------------------------------------------------------- */

typedef struct { int who, tasks[HELPER_ROWS], count; bool shifts; } Helper;
typedef struct { Helper cards[SEASON_TASKS]; int count, page; } Roster;

// Keep the familiar winter trio even before they move in. On longer lists
// show pickups first, then work in progress, story jobs and other shifts.
static void helpers(const Game *g, Roster *list)
{
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    int last[RESIDENT_COUNT] = {0};
    list->count = list->page = 0;
    if (d->season.id == SEASON_WINTER) {
        const int trio[] = {SPONGEBOB,PATRICK,SQUIDWARD};
        for (int i = 0; i < HELPERS; ++i) {
            list->cards[i] = (Helper){.who=trio[i]};
            last[trio[i]] = ++list->count;
        }
    }
    int rank[SEASON_TASKS];
    for (int i = 0; i < def->task_count; ++i) {
        const SeasonTask *t = &def->tasks[i], *job = season_task(d,t->who);
        if (job) rank[i] = job != t ? -1 : day_job(d,t->who).phase == WORK_READY ? 0 : 1;
        else rank[i] = !season_task_open(d,i) ? -1 : t->opens ? 3 : 2;
    }
    for (int group = 0; group < 4; ++group) {
        for (int i = 0; i < def->task_count; ++i) {
            if (rank[i] != group) continue;
            int who = def->tasks[i].who;
            if (!last[who] || list->cards[last[who]-1].count == HELPER_ROWS) {
                list->cards[list->count] = (Helper){.who=who};
                last[who] = ++list->count;
            }
            int card = last[who]-1;
            Helper *h = &list->cards[card];
            h->tasks[h->count++] = i;
            h->shifts |= def->tasks[i].opens && def->tasks[i].place == AT_EVENT;
            if (g->season_focus == i+1) list->page = card/HELPERS;
        }
    }
}

static int page_anchor(const Roster *list, int direction)
{
    int page = list->page+direction;
    return page >= 0 && page*HELPERS < list->count ? list->cards[page*HELPERS].tasks[0]+1 : 0;
}

int season_helper_page(const Game *g, int direction)
{
    if (g->panel != SEASON_PANEL || g->season_menu || !season_running(&g->day) ||
        (direction != 1 && direction != -1)) return 0;
    Roster list;
    helpers(g,&list);
    return page_anchor(&list,direction);
}

// Why they can't start a job of the event now.
static const char *occupied(const Game *g, int who)
{
    const FirstDay *d = &g->day;
    if (g->meals[who].left) return "Enjoying a meal";
    if (g->receiving[who].left) return "Enjoying a gift";
    if (g->celebration_left[who]) return "Celebrating";
    int trip = day_trip(d,who);
    if (trip >= 0) return d->trips[trip].ticks ? "Out jellyfishing" : "Collect the catch first";
    if (day_job(d,who).phase == WORK_READY) return "Collect the reward first";
    if (tiki_busy(d,who)) return "At Ticki Tacka Town";
    if (lagoon_busy(d,who)) return "At Goo Lagoon";
    if (school_busy(d,who)) return "With Mrs. Puff";
    if (outing_busy(d,who)) return outing_defs[d->outing.kind].name;
    if (who == SPONGEBOB && d->leash.kind) return "Out on a walk";
    if (who == PATRICK && d->builder) return "Helping at a building site";
    if (day_job(d,who).phase != WORK_IDLE) return "Busy with other work";
    if (d->visits[who]) return "Visiting home";
    return !day_idle(d,who) || !resident_available(g,who) || reacting(g,who) ? "Busy for a moment" : NULL;
}

static void pay_strip(const Ui *ui, const SeasonTask *task, UiImage unit, float x, float y, bool clock)
{
    if (!ui->draw) return;
    const struct { UiImage icon; const char *text; } items[] = {
        {UI_TIMER,!clock ? NULL : task->seconds < 60 ? TextFormat("%d sec",task->seconds) :
                  task->seconds >= 7200 && !(task->seconds%3600) ? TextFormat("%d hr",task->seconds/3600) :
                  TextFormat("%d min",task->seconds/60)},
        {unit,task->count ? TextFormat("+%d",task->count) : NULL},
        {UI_COINS,task->reward.coins ? TextFormat("+%d",task->reward.coins) : NULL},
        {UI_XP,task->reward.xp ? TextFormat("+%d",task->reward.xp) : NULL}
    };
    Font f = ui->art->title;
    const float size = 17, icon = 20, gap = 14;
    float width = -gap;
    for (int i = 0; i < 4; ++i) if (items[i].text) width += icon+3+ui_measure(f,items[i].text,size).x+gap;
    x -= width/2;
    for (int i = 0; i < 4; ++i) {
        if (!items[i].text) continue;
        ui_image(ui,ui->art->ui[items[i].icon],(Rectangle){x,y-icon/2,icon,icon},WHITE,false);
        float w = ui_measure(f,items[i].text,size).x;
        ui_text(ui,f,items[i].text,(Vector2){x+icon+3+w/2,y},size,UI_HONEY);
        x += icon+3+w+gap;
    }
}

static void helper_card(Ui *ui, const Helper *h, Rectangle r, bool all_busy)
{
    int who = h->who;
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    const UiImage unit = season_unit(d);
    const bool here = day_present(d,who);
    const SeasonTask *task = season_task(d,who);
    const char *busy = here && !task ? occupied(g,who) : NULL;
    if (here && !busy && !task && all_busy) busy = "All helpers busy";
    bool full = h->shifts && !season_free_places(d);
    const float middle = r.x+r.width/2;
    box(ui,r,UI_BARK,3);
    if (ui->draw) {
        float height = 60, width = height*(who == PATRICK ? .84f : who == SQUIDWARD ? .43f : .8f);
        if (d->season.id == SEASON_WINTER)
            ui_figure(ui,who,(Rectangle){r.x+38-width/2,r.y-14,width,height},here ? WHITE : (Color){30,60,80,255});
        else ui_image(ui,ui_person(ui,who),(Rectangle){r.x+6,r.y-14,62,height},WHITE,false);
        label_left(ui,resident_names[who],r.x+72,r.y+23,120,24,here ? UI_CREAM : UI_AQUA);
        if (busy) label(ui,busy,r.x+r.width-80,r.y+24,144,16,UI_CORAL);
        else if (full && !task) label(ui,"Shifts full",r.x+r.width-80,r.y+24,144,18,UI_CORAL);
    }
    if (!here) {
        label(ui,TextFormat("%s doesn't live here yet.",resident_names[who]),middle,r.y+124,r.width-40,21,UI_CREAM);
        label(ui,"Build a home first.",middle,r.y+152,r.width-40,19,UI_AQUA);
        return;
    }
    if (task) {
        IndoorJob job = day_job(d,who);
        const bool ready = job.phase == WORK_READY;
        label(ui,task->name,middle,r.y+78,r.width-32,24,UI_CREAM);
        pay_strip(ui,task,unit,middle,r.y+110,false);
        if (ready) {
            ui_bar_button(ui,UI_GREEN,(Rectangle){middle-110,r.y+144,220,64},"Collect",(Action){ACT_SEASON_CLAIM,who},true);
            return;
        }
        meter(ui,(Rectangle){middle-120,r.y+144,240,14},1-(float)job.ticks/(task->seconds*SIM_HZ));
        label(ui,ui_countdown(job.ticks),middle,r.y+185,200,36,UI_HONEY);
        const char *where = "In the streets";
        if (task->indoors) {
            if (task->place) where = heading_home(g,who) ? "On the way" : "At work";
            else where = heading_home(g,who) ? "On the way home" : "At home";
        }
        label(ui,where,middle,r.y+216,200,18,UI_AQUA);
        return;
    }
    int count = h->count;
    if (!count) {
        label(ui,"Nothing to do right now.",middle,r.y+124,r.width-40,21,UI_CREAM);
        label(ui,d->season.closed || d->season.goal >= def->goal_count ? "" : "The next goals bring new jobs.",middle,r.y+152,r.width-40,19,UI_AQUA);
        return;
    }
    // One job of the story gets more room than a full list.
    const float step = count == 1 ? 92 : 48, first = r.y+44+(HELPER_HEIGHT-44-6-step*count)/2;
    for (int i = 0; i < count; ++i) {
        int key = h->tasks[i];
        const SeasonTask *t = &def->tasks[key];
        bool disabled = busy || (full && t->opens && t->place == AT_EVENT);
        Rectangle row = {r.x+10,first+i*step,r.width-20,step-3};
        ui_bar_button(ui,t->opens ? UI_BLUE : UI_GREEN,row,NULL,(Action){ACT_SEASON_START,key},!disabled);
        const char *name = t->name;
        for (int j = 0; j < count; ++j)
            if (j != i && !strcmp(t->name,def->tasks[h->tasks[j]].name))
                name = TextFormat("%s: %s",t->opens ? "Shift" : "Story",t->name);
        label(ui,name,middle,row.y+row.height*(count == 1 ? .33f : .30f),row.width-56,count == 1 ? 24 : 19,
              disabled ? (Color){220,210,190,230} : UI_CREAM);
        pay_strip(ui,t,unit,middle,row.y+row.height*(count == 1 ? .68f : .72f),true);
    }
}

static void helper_cards(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const SeasonLook *look = &season_looks[d->season.id];
    Roster list;
    helpers(g,&list);
    int pages = (list.count+HELPERS-1)/HELPERS;
    if (pages > 1) {
        int prev = page_anchor(&list,-1), next = page_anchor(&list,1);
        ui_bar_button(ui,UI_BLUE,(Rectangle){85,57,98,44},"Prev",(Action){ACT_SEASON_PAGE,prev},prev != 0);
        label(ui,TextFormat("%d / %d",list.page+1,pages),211,79,56,22,UI_CREAM);
        ui_bar_button(ui,UI_BLUE,(Rectangle){239,57,98,44},"Next",(Action){ACT_SEASON_PAGE,next},next != 0);
    }
    bool all_busy = true;
    for (int i = 0; i < SEASON_HANDS; ++i) all_busy &= d->season.jobs[i].task != 0;
    int first = list.page*HELPERS;
    int cards = list.count-first < HELPERS ? list.count-first : HELPERS;
    bool menu = season_menu_ready(d);
    float width = HELPER_WIDTH+14;
    int slots = cards+(menu && cards < HELPERS);
    float left = goal_box.x+(HELPERS-slots)*width/2;
    for (int i = 0; i < cards; ++i)
        helper_card(ui,&list.cards[first+i],(Rectangle){left+i*width,HELPER_TOP,HELPER_WIDTH,HELPER_HEIGHT},all_busy);
    if (!cards || (menu && cards < HELPERS)) {
        const SeasonDef *def = season_def(d);
        float x = cards ? left+cards*width+HELPER_WIDTH/2 : 640;
        Rectangle r = {x-HELPER_WIDTH/2,HELPER_TOP,HELPER_WIDTH,HELPER_HEIGHT};
        if (ui->draw && !cards && look->sides) {
            Rectangle a = r, b = r;
            a.x -= width;
            b.x += width;
            box(ui,a,UI_BARK,3);
            box(ui,b,UI_BARK,3);
            look->sides(ui,a,b);
        }
        box(ui,r,UI_BARK,3);
        Texture2D image = def->prop ? ui->art->objects[def->prop] : ui->art->ui[look->button];
        ui_image(ui,image,(Rectangle){x-86,r.y+12,172,108},WHITE,true);
        label(ui,def->prop ? catalog[def->prop].name : def->name,x,r.y+144,r.width-30,24,UI_CREAM);
        if (!menu) label(ui,d->season.closed ? "Event over" : look->menu ? "Follow the goal above" :
                         "No jobs available",x,r.y+194,300,21,UI_AQUA);
    }
    if (menu) {
        Rectangle r = cards < HELPERS ? (Rectangle){left+cards*width+36,HELPER_TOP+168,284,60} :
                                        (Rectangle){928,10,224,50};
        ui_bar_button(ui,UI_GREEN,r,look->menu_label,(Action){ACT_SEASON_MENU,d->season.id},true);
    }
}

/* ---- the gifts ------------------------------------------------------------ */

SeasonAward season_award(const FirstDay *d, int key)
{
    const SeasonLook *look = &season_looks[d->season.id];
    SeasonReward r = season_def(d)->rewards[key];
    if (r.ride) {
        const char *name = r.ride == FERRIS_WHEEL+1 ? "Ferris Wheel" : "Fiery Fist O' Pain";
        return (SeasonAward){.name=name,.ride=r.ride,.coins=season_coins(d,key)};
    }
    if (look->outfit_key == key+1) {
        int coins = !season_claimed(d,key) && outfit_owned(d,look->outfit) ? r.coins : 0;
        return (SeasonAward){.name=outfit_defs[look->outfit].name,.outfit=look->outfit+1,.coins=coins};
    }
    return (SeasonAward){.name=catalog[r.kind].name,.kind=r.kind};
}

static bool secret(const FirstDay *d, int key)
{
    return d->season.id == SEASON_WINTER && key == season_def(d)->reward_count-1 &&
           !season_claimed(d,key) && !season_can_claim(d,key);
}

typedef struct {
    int keys[SEASON_REWARDS], size, ready, next;
    float reached;
} Track;

static Track reward_track(const FirstDay *d)
{
    const SeasonDef *def = season_def(d);
    const int *order = season_looks[d->season.id].track;
    Track t = {.ready=-1,.next=-1};
    int from = 0;
    for (int i = 0; i < def->reward_count; ++i) {
        int key = order ? order[i] : i;
        int to = def->rewards[key].count;
        if (to > SEASON_TOP) continue;
        t.keys[t.size++] = key;
        if (season_can_claim(d,key) && t.ready < 0) t.ready = key;
        if (d->season.count >= to) ++t.reached;
        else if (t.next < 0) {
            // Only the first unreached interval interpolates. Equal marks
            // light together and each keeps its own claim.
            t.next = key;
            if (to > from) t.reached += (float)(d->season.count-from)/(to-from);
        }
        from = to;
    }
    return t;
}

static void reward_picture(const Ui *ui, int key, Rectangle picture, Color tint)
{
    const FirstDay *d = &ui->game->day;
    if (secret(d,key)) {
        ui_image(ui,ui->art->ui[UI_MYSTERY],picture,WHITE,false);
        return;
    }
    SeasonAward award = season_award(d,key);
    if (award.ride) {
        Ride ride = {.kind=award.ride-1};
        Rectangle box = ride_box(ui->game,&ride);
        float scale = fminf(picture.width/box.width,picture.height/box.height);
        box.width *= scale;
        box.height *= scale;
        box.x = picture.x+(picture.width-box.width)/2;
        box.y = picture.y+(picture.height-box.height)/2;
        draw_ride(ui->art,&ride,box,false);
    } else if (award.outfit) {
        ui_image(ui,outfit_picture(ui->art,award.outfit-1),picture,tint,true);
    } else ui_image(ui,ui->art->objects[award.kind],picture,tint,true);
}

static const char *reward_text(const Game *g, const Track *t, int hover)
{
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    int key = hover >= 0 ? hover : t->ready >= 0 ? t->ready : t->next;
    if (key < 0) return t->size ? "Every gift is yours!" : "No track prizes in this event.";
    SeasonAward award = season_award(d,key);
    const char *name = secret(d,key) ? "The big Secret Decoration" : award.name;
    bool boardwalk = award.ride && city_boardwalk(g->city).count;
    if (season_claimed(d,key)) {
        if (award.ride && !boardwalk && (d->season_kept.rides & (1u << (award.ride-1))))
            return TextFormat("%s   /   Yours! Build free when you have a boardwalk.",name);
        return TextFormat("%s   /   Yours for good",name);
    }
    int left = def->rewards[key].count-d->season.count;
    if (left > 0) return TextFormat("%s%s   /   %d more %s",hover < 0 ? "Next: " : "",name,left,def->units[left != 1]);
    if (award.coins) {
        if (!day_can_credit(d,(Payout){.coins=award.coins}))
            return TextFormat("%s   /   Wallet full. %d coins are waiting.",name,award.coins);
        return TextFormat("%s   /   Already yours. Collect %d coins.",name,award.coins);
    }
    if (award.ride) return TextFormat("%s   /   %s",name,boardwalk ?
                                     "Claim a free boardwalk ride." : "Claim now. Build free when you have a boardwalk.");
    if (award.outfit) return TextFormat("%s   /   Add to %s's wardrobe.",name,resident_names[outfit_defs[award.outfit-1].who]);
    if (prize_count(d,-1) == PRIZE_LIMIT) return TextFormat("%s   /   Storage full. Your prize will wait.",name);
    if (hover < 0 && d->season.id == SEASON_WINTER) return "A gift is ready! Click it to take it.";
    return TextFormat("%s   /   Click to take it!",name);
}

static void track(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    const int count = d->season.count;
    Track t = reward_track(d);
    const float pitch = (track_box.width-24)/(t.size ? t.size : 1), top = track_box.y+44;
    const float first = track_box.x+12+pitch/2;
    box(ui,track_box,UI_BARK,4);
    int hover = -1;
    for (int i = 0; i < t.size; ++i) {
        Rectangle cell = {first+i*pitch-pitch/2+3,top,pitch-6,78};
        if (!ui_hover(ui,cell)) continue;
        hover = t.keys[i];
        if (season_can_claim(d,hover)) ui->act = (Action){ACT_SEASON_REWARD,hover};
    }
    if (ui->draw && t.size) {
        float reached = t.reached;
        Rectangle line = {track_box.x+14,top+90,track_box.width-28,12};
        DrawRectangleRounded(line,1,8,UI_INK);
        // The first mark is half a gift from the start, the last one as far from the end.
        if (reached < t.size) line.width = pitch*(reached < 1 ? .5f*reached : reached-.5f);
        if (line.width >= line.height) DrawRectangleRounded(line,1,8,UI_KELP);
        const float beat = .5f+.5f*sinf((g->clock.ticks%(2*SIM_HZ))*PI/SIM_HZ);
        for (int i = 0; i < t.size; ++i) {
            int key = t.keys[i], price = def->rewards[key].count;
            const bool can = season_can_claim(d,key), taken = season_claimed(d,key);
            const float x = first+i*pitch;
            Rectangle cell = {x-pitch/2+3,top-(can ? 4*beat : 0),pitch-6,78};
            DrawRectangleRounded(cell,.2f,8,can ? (Color){255,250,220,255} : taken ? (Color){196,232,236,255} : (Color){112,150,168,255});
            DrawRectangleRoundedLinesEx(cell,.2f,8,can || hover == key ? 4 : 2,can ? UI_HONEY : hover == key ? WHITE : UI_BARK);
            Rectangle picture = {cell.x+6,cell.y+6,cell.width-12,cell.height-12};
            Color tint = can || taken ? WHITE : (Color){150,160,175,255};
            reward_picture(ui,key,picture,tint);
            if (taken) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){cell.x+cell.width-24,cell.y+cell.height-24,28,28},WHITE,true);
            DrawCircleV((Vector2){x,top+96},9,UI_INK);
            DrawCircleV((Vector2){x,top+96},6,count >= price ? UI_KELP : UI_SEA);
            label(ui,TextFormat("%d",price),x,top+113,pitch-6,18,count >= price ? UI_KELP : UI_CREAM);
        }
    }
    if (ui->draw)
        label_left(ui,reward_text(g,&t,hover),track_box.x+20,track_box.y+(t.size ? 23 : 85),810,22,
                   t.ready >= 0 && hover < 0 ? UI_HONEY : UI_CREAM);
    if (prize_count(d,-1))
        ui_bar_button(ui,UI_BLUE,(Rectangle){track_box.x+track_box.width-222,track_box.y+4,210,38},
                      TextFormat("Prize storage (%d)",prizes_stored(d,-1)),(Action){ACT_SEASON_STORAGE,0},true);
}

/* ---- together ------------------------------------------------------------- */

void season_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const SeasonDef *def = season_def(d);
    if (!def) return;
    const SeasonLook *look = &season_looks[d->season.id];
    ui_panel(ui,board);
    if (g->season_menu && look->menu && !d->season.closed) {
        look->menu(ui);
        ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1192,70},78,NULL,(Action){ACT_CLOSE,0},true);
        return;
    }
    ui_plank(ui,(Rectangle){356,16,568,82});
    if (ui->draw) {
        if (look->header) ui_image(ui,ui->art->ui[look->header],(Rectangle){372,-2,536,60},WHITE,false);
        label(ui,def->name,640,62,520,36,UI_CREAM);
        const int left = season_days_left(d,g->local_date);
        const char *closed = d->season.id == SEASON_WINTER ? "The holidays are over" : "Event over";
        label(ui,left > 1 ? TextFormat("%d days left",left) : left ? "Last day!" : closed,
              1012,82,176,24,left > 1 ? UI_CREAM : UI_HONEY);
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1192,70},78,NULL,(Action){ACT_CLOSE,0},true);
    goal_card(ui);
    helper_cards(ui);
    track(ui);
}

Rectangle season_button_box(void)
{
    Rectangle view = view_bounds();
    return (Rectangle){1177-view.x,104+view.y,96,108};
}

// Stan only comes with the shooter, so the event has a button of its own.
void season_button(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    if (!season_running(d) || !season_looks[d->season.id].label || g->drag_food >= 0) return;
    Rectangle r = season_button_box();
    Vector2 p = {r.x+r.width/2,r.y+44};
    bool gift = season_gift_ready(g);
    const SeasonLook *look = &season_looks[d->season.id];
    ui_icon_button(ui,look->button,GLYPH_NONE,p,84,look->label,(Action){ACT_SEASON,0},true);
    if (!ui->draw || !gift) return;
    Vector2 dot = {p.x+30,p.y-30};
    DrawCircleV(dot,15,UI_INK);
    DrawCircleV(dot,13,UI_HONEY);
    DrawCircleV(dot,10,RED);
    ui_text(ui,ui->art->title,"!",dot,20,UI_CREAM);
}
