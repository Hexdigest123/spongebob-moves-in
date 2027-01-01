/* HEX-309: Squilliam's standings, the Full of Health counter and the results.
 * The menu owns only the selection. The calendar owns every finish and payment. */
#include "ui/games.h"
#include "core/games.h"
#include "core/level.h"
#include "core/prizes.h"
#include "editor.h"

enum {
    ROWS = GAMES_PLACES, RESULTS = 1, CONTINUE,
    DINER = CONTINUE+GAMES_OVER+1, CAN = DINER+RESIDENT_COUNT, SERVE = CAN+CAN_COUNT
};

typedef struct {
    GamesPlace rows[RESIDENT_COUNT];
    int ranked, count, page;
} Standings;

static Standings standings(const Game *g)
{
    const FirstDay *d = &g->day;
    Standings s = {0};
    s.ranked = s.count = games_ranking(d,s.rows);
    // Eliminated contestants and late arrivals can still earn town prizes.
    if (games_places(d->games.round))
        for (int who = 0; who < RESIDENT_COUNT; ++who)
            if (games_eater(d,who) && !games_racing(d,who))
                s.rows[s.count++] = (GamesPlace){.who=who};
    for (int i = 0; i < s.count; ++i)
        if (s.rows[i].who+1 == g->games_panel.diner) s.page = i/ROWS;
    return s;
}

static const GamesReport *displayed(const Game *g)
{
    if (g->games_panel.replay.round) return &g->games_panel.replay;
    return g->day.games.reading.round ? &g->day.games.reading : NULL;
}

bool games_menu_ready(const FirstDay *d)
{
    return d->season.placed && !d->games.intro;
}

void games_enter(Game *g)
{
    if (displayed(g) == NULL && games_read(&g->day)) g->dirty = true;
    g->games_panel.notified = g->day.games.round;
}

static int anchor(const Standings *s, int direction)
{
    int row = (s->page+direction)*ROWS;
    return row >= 0 && row < s->count ? DINER+s->rows[row].who : 0;
}

int games_page(const Game *g, int direction)
{
    if (displayed(g)) return 0;
    Standings s = standings(g);
    return anchor(&s,direction);
}

// capture_ui compares the whole request on release. The pointer can still
// be over Serve after a new round, a page change or a change of can.
static int request(const Game *g)
{
    int who = g->games_panel.diner-1;
    return SERVE+(g->day.games.round*RESIDENT_COUNT+who)*CAN_COUNT+g->games_panel.can;
}

static bool on_date(const Game *g)
{
    int start = g->day.season.opened;
    return g->local_date >= start && g->local_date <= start-GAMES_OPENING+GAMES_CLOSING &&
           games_round(start,g->local_date) == g->day.games.round;
}

void games_option(Game *g, int value)
{
    FirstDay *d = &g->day;
    GamesPanel *panel = &g->games_panel;
    const GamesReport *news = displayed(g);
    if (news) {
        if (value != CONTINUE+news->round) return;
        if (panel->replay.round) panel->replay = (GamesReport){0};
        else if (games_seen(d,news->round)) g->dirty = true;
        games_enter(g); // A later report may have arrived while this one was open.
    } else if (value == RESULTS && d->games.round && d->games.first != GAMES_OVER) {
        panel->replay = games_latest(d);
    } else if (value >= DINER && value < CAN && games_eater(d,value-DINER)) {
        panel->diner = value-DINER+1;
    } else if (value >= CAN && value < SERVE) {
        panel->can = value-CAN;
    } else if (panel->diner && value == request(g)) {
        SeasonPay paid;
        if (!games_eat(d,panel->diner-1,panel->can,g->local_date,&paid)) return;
        g->dirty = true;
        g->cue = CUE_COLLECT;
        editor_message(g,TextFormat("%s   +%d Gilded Doorknobs   +%d coins   +%d XP",
                                    resident_names[panel->diner-1],paid.count,paid.pay.coins,paid.pay.xp));
        return;
    } else return;
    g->cue = CUE_TAP;
}

/* ---- shared board --------------------------------------------------------- */

static void text(const Ui *ui, const char *s, float x, float y, float width, float size, Color ink)
{
    if (!ui->draw) return;
    Font font = ui->art->title;
    ui_text(ui,font,s,(Vector2){x,y},ui_fit(font,s,size,width),ink);
}

static void pane(const Ui *ui, Rectangle r, Color fill, Color edge)
{
    if (!ui->draw) return;
    DrawRectangleRounded(r,.18f,8,fill);
    DrawRectangleRoundedLinesEx(r,.18f,8,3,edge);
}

static void portrait(const Ui *ui, int who, float x, float y, float height)
{
    if (!ui->draw) return;
    float width = height*ui_figure_aspect(who);
    ui_figure(ui,who,(Rectangle){x-width/2,y-height/2,width,height},WHITE);
}

static const char *torch_status(const FirstDay *d)
{
    if (!season_claimed(d,GAMES_TORCH)) return "Storage full. Prize pending.";
    return prizes_stored(d,GILDED_TORCH) ? "In prize storage" : "In town";
}

void games_cards(const Ui *ui, Rectangle left, Rectangle right)
{
    const FirstDay *d = &ui->game->day;
    int round = d->games.round, winner = games_winner(d);
    float x = left.x+left.width/2, y = left.y;
    portrait(ui,SQUILLIAM,x,y+76,130);
    text(ui,"Judge: Squilliam",x,y+165,324,29,UI_HONEY);
    text(ui,games_places(round) ? games_names[round-1] : round ? "Games over" : "June 19 to 22",
         x,y+205,326,25,UI_CREAM);
    x = right.x+right.width/2;
    if (winner >= 0) {
        portrait(ui,winner,x-54,y+77,128);
        ui_image(ui,ui->art->objects[GILDED_TORCH],(Rectangle){x+20,y+18,100,124},WHITE,true);
        text(ui,TextFormat("Winner: %s",resident_names[winner]),x,y+165,324,29,UI_HONEY);
        text(ui,torch_status(d),x,y+205,326,24,UI_CREAM);
    } else if (round == GAMES_OVER) {
        ui_image(ui,ui->art->ui[UI_STADIUM],(Rectangle){x-110,y+10,220,130},WHITE,true);
        text(ui,"No winner",x,y+165,324,29,UI_HONEY);
        text(ui,"No cans served in time",x,y+205,326,24,UI_CREAM);
    } else {
        ui_image(ui,ui->art->objects[GILDED_TORCH],(Rectangle){x-70,y+14,140,126},WHITE,true);
        text(ui,"Gilded Torch",x,y+165,324,29,UI_HONEY);
        text(ui,"For the winner on June 23",x,y+205,326,24,UI_CREAM);
    }
}

static void title(const Ui *ui, const char *name)
{
    ui_plank(ui,(Rectangle){308,20,664,78});
    text(ui,name,640,58,618,37,UI_CREAM);
}

static void columns(const Ui *ui, const char *daily, const char *status)
{
    text(ui,"Bottomite",294,160,192,24,UI_AQUA);
    if (daily) text(ui,daily,449,160,100,24,UI_AQUA);
    text(ui,"Total",554,160,92,24,UI_AQUA);
    text(ui,status,702,160,180,24,UI_AQUA);
}

static Rectangle row_box(int pos)
{
    return (Rectangle){102,184+pos*72,686,62};
}

static void row(const Ui *ui, int pos, int rank, int who, int score, int total, const char *status,
                const char *detail, Color ink, bool selected, bool hot)
{
    Rectangle r = row_box(pos);
    float y = r.y+r.height/2;
    pane(ui,r,selected ? (Color){18,104,121,255} : (Color){20,72,105,255},
         selected ? UI_HONEY : hot ? UI_AQUA : (Color){30,95,126,255});
    if (rank) text(ui,TextFormat("%d",rank),127,y,40,28,UI_HONEY);
    portrait(ui,who,175,y,56);
    text(ui,resident_names[who],294,detail ? y-11 : y,182,26,UI_CREAM);
    if (detail) text(ui,detail,294,y+15,182,20,UI_AQUA);
    if (score >= 0) text(ui,TextFormat("%d",score),449,y,98,30,UI_CREAM);
    text(ui,TextFormat("%d",total),554,y,98,28,UI_HONEY);
    text(ui,status,695,y,174,25,ink);
}

static void cutoff(int pos)
{
    int y = (int)row_box(pos).y-5;
    DrawRectangle(94,y-2,702,4,UI_HONEY);
}

/* ---- live ranking and store ---------------------------------------------- */

static const char *availability(const Game *g, int who)
{
    const FirstDay *d = &g->day;
    if (d->games.eaters[who].full) return TextFormat("Full  %s",ui_countdown(d->games.eaters[who].full));
    if (d->visits[who] > 0) return "Visiting home";
    if (day_away(d,who)) {
        IndoorJob job = day_job(d,who);
        if (job.phase == WORK_INSIDE) return TextFormat("At work  %s",ui_countdown(ui_job_eta(g,job.ticks)));
        return "Away";
    }
    return NULL;
}

static const char *position(const FirstDay *d, const GamesPlace *p, int ranked)
{
    int round = d->games.round;
    if (round == GAMES_OVER && games_winner(d) == p->who) return "Winner!";
    if (!games_racing(d,p->who)) return "Town only";
    if (ranked <= games_places(round)) return "Advancing";
    if (p->ahead) return p->gap ? TextFormat("%d ahead",p->gap) : "In on tie";
    int target = games_target(d,p->gap);
    return target < 0 ? TextFormat("Need %d: refill",p->gap) : TextFormat("+%d to pass",target);
}

static const char *boundary(const FirstDay *d, const Standings *s)
{
    int round = d->games.round, places = games_places(round);
    if (!round) return "Jelly Juggling starts June 19. Totals break ties.";
    if (!places) return "Cans still earn town prizes through June 23.";
    GamesLine line = games_line(d);
    if (line == LINE_NONE) return "Everyone competing can advance.";
    int who = s->rows[places-1].who, score = d->games.eaters[who].today;
    if (line == LINE_TODAY)
        return TextFormat("Cutoff: %s, %d today. Gaps use cans in stock.",resident_names[who],score);
    const char *reason = line == LINE_TOTAL ? "has the higher total" :
                         line == LINE_FIRST ? "reached that total first" : "comes first in cast order";
    return TextFormat("Tie at %d. %s %s.",score,resident_names[who],reason);
}

static void table(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    Standings s = standings(g);
    int round = d->games.round, places = games_places(round), first = s.page*ROWS;
    pane(ui,(Rectangle){90,138,710,442},UI_SEA,UI_BARK);
    if (ui->draw) columns(ui,places ? "Today" : NULL,places ? "Cutoff" : round ? "Prizes" : "Status");
    for (int i = first; i < first+ROWS && i < s.count; ++i) {
        const GamesPlace *p = &s.rows[i];
        int who = p->who, pos = i-first;
        bool hot = ui_hover(ui,row_box(pos));
        if (hot) ui->act = (Action){ACT_SEASON_OPTION,DINER+who};
        if (!ui->draw) continue;
        const Eater *e = &d->games.eaters[who];
        bool racing = places && i < s.ranked;
        const char *detail = availability(g,who);
        Color ink = p->ahead || games_winner(d) == who ? UI_KELP : racing ? UI_CORAL : UI_AQUA;
        if (!detail) detail = "Ready";
        row(ui,pos,racing || !round ? i+1 : 0,who,places ? e->today : -1,e->total,
            round ? position(d,p,s.ranked) : detail,round ? detail : NULL,ink,g->games_panel.diner == who+1,hot);
        if (racing && i+1 == places && s.count > places) cutoff(pos+1);
    }
    if (ui->draw) text(ui,boundary(d,&s),445,556,674,23,UI_CREAM);
    int prev = anchor(&s,-1), next = anchor(&s,1);
    if (s.count > ROWS) {
        ui_bar_button(ui,UI_BLUE,(Rectangle){88,592,146,58},"Prev",(Action){ACT_SEASON_OPTION,prev},prev != 0);
        text(ui,TextFormat("%d / %d",s.page+1,(s.count+ROWS-1)/ROWS),293,620,104,28,UI_CREAM);
        ui_bar_button(ui,UI_BLUE,(Rectangle){350,592,146,58},"Next",(Action){ACT_SEASON_OPTION,next},next != 0);
    }
    text(ui,TextFormat("Town: %d",d->season.count),645,620,276,28,UI_HONEY);
}

static void counter(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    const Games *games = &d->games;
    int who = g->games_panel.diner-1, can = g->games_panel.can;
    pane(ui,(Rectangle){816,138,372,512},UI_SEA,UI_BARK);
    if (ui->draw) {
        text(ui,TextFormat("Full of Health   %d/%d",games_cans(d),CAN_LIMIT),1002,169,342,28,UI_HONEY);
        text(ui,games->filling ? TextFormat("%s in %s",can_defs[games->next].name,ui_countdown(games->filling)) :
             "Full shelves",1002,201,342,23,UI_AQUA);
    }
    for (int i = 0; i < CAN_COUNT; ++i) {
        Rectangle r = {832,225+72*i,340,61};
        bool hot = ui_hover(ui,r);
        if (hot) ui->act = (Action){ACT_SEASON_OPTION,CAN+i};
        if (!ui->draw) continue;
        pane(ui,r,can == i ? (Color){18,104,121,255} : (Color){20,72,105,255},
             can == i ? UI_HONEY : hot ? UI_AQUA : (Color){30,95,126,255});
        text(ui,TextFormat("%dx",games->cans[i]),867,r.y+30,54,24,games->cans[i] ? UI_CREAM : UI_CORAL);
        text(ui,can_defs[i].name,998,r.y+30,196,26,UI_CREAM);
        text(ui,TextFormat("+%d",can_defs[i].knobs),1132,r.y+30,66,29,UI_HONEY);
    }
    bool chosen = games_eater(d,who);
    const char *blocked = !on_date(g) ? "Check town date" : !chosen ? "Pick a diner" :
                          !games->cans[can] ? "Out of stock" :
                          !day_can_credit(d,can_defs[can].reward) ? "Wallet full" : availability(g,who);
    if (ui->draw) {
        if (chosen) portrait(ui,who,897,505,106);
        float x = chosen ? 1054 : 1002;
        text(ui,chosen ? resident_names[who] : "Choose a Bottomite",x,480,chosen ? 224 : 334,28,UI_CREAM);
        text(ui,TextFormat("Full for %d min",can_defs[can].seconds/60),x,514,224,23,UI_AQUA);
        Payout pay = can_defs[can].reward;
        text(ui,TextFormat("+%d coins   +%d XP",pay.coins,pay.xp),x,542,224,22,UI_HONEY);
    }
    ui_bar_button(ui,UI_GREEN,(Rectangle){829,569,346,70},blocked ? blocked : "Serve",
                  (Action){ACT_SEASON_OPTION,request(g)},!blocked && games_can_eat(d,who));
}

static void live(Ui *ui)
{
    const FirstDay *d = &ui->game->day;
    int round = d->games.round, places = games_places(round);
    title(ui,places ? games_names[round-1] : round ? "June 23: Last day for prizes" : "Gilded Doorknobs");
    ui_bar_button(ui,UI_BLUE,(Rectangle){88,74,194,57},"Prizes",(Action){ACT_CLOSE,0},true);
    if (round && d->games.first != GAMES_OVER)
        ui_bar_button(ui,UI_BLUE,(Rectangle){978,74,170,57},"Results",(Action){ACT_SEASON_OPTION,RESULTS},true);
    const char *note = places == 1 ? "June 22   /   First place wins at midnight" :
                       places ? TextFormat("June %d   /   Top %d advance at midnight",18+round,places) :
                       "Serve cans to earn Gilded Doorknobs";
    text(ui,note,640,114,644,24,UI_CREAM);
    table(ui);
    counter(ui);
}

/* ---- saved results -------------------------------------------------------- */

static void report_rows(const Ui *ui, const GamesReport *r)
{
    int places = games_places(r->round-1);
    int count = 0;
    while (count < GAMES_PLACES && r->rows[count].resident) ++count;
    columns(ui,"Round","Result");
    for (int i = 0; i < count; ++i) {
        GamesResult e = r->rows[i];
        const char *result = i >= places ? "Out" : places == 1 ? "Winner!" : "Through";
        row(ui,i,i+1,e.resident-1,e.score,e.total,result,NULL,i < places ? UI_KELP : UI_CORAL,false,false);
    }
    if (count > places) cutoff(places);
    if (count > places && r->rows[places].score == r->rows[places-1].score) {
        const GamesResult a = r->rows[places-1], b = r->rows[places];
        const char *why = a.total != b.total ? "Higher total" : a.total ? "Reached that total first" : "Cast order";
        text(ui,TextFormat("Tie at %d. %s: %s.",a.score,why,resident_names[a.resident-1]),445,563,666,25,UI_HONEY);
    }
}

static void results(Ui *ui, const GamesReport *r)
{
    const FirstDay *d = &ui->game->day;
    int round = r->round;
    bool finished = r->rows[0].resident != 0, final = round == GAMES_OVER;
    bool more = d->games.round > round && d->games.first != GAMES_OVER;
    if (ui->draw) {
        title(ui,finished ? TextFormat("%s results are in!",games_names[round-2]) : games_names[round-1]);
        text(ui,TextFormat("June %d   /   Gilded Doorknobs",18+round-finished),640,114,650,24,UI_CREAM);
        pane(ui,(Rectangle){90,138,710,504},UI_SEA,UI_BARK);
        pane(ui,(Rectangle){816,138,372,504},UI_SEA,UI_BARK);
        if (finished) report_rows(ui,r);
        else {
            ui_image(ui,ui->art->objects[FULL_OF_HEALTH],(Rectangle){306,166,278,164},WHITE,true);
            text(ui,"Make cans! Eat from cans!",445,378,652,37,UI_HONEY);
            text(ui,"Choose a Bottomite and a can, then Serve.",445,440,650,28,UI_CREAM);
            text(ui,"Ties go to the higher total, then the first",445,514,650,25,UI_AQUA);
            text(ui,"to reach it. At zero, cast order decides.",445,552,650,25,UI_AQUA);
        }
        if (final) {
            int who = r->rows[0].resident-1;
            text(ui,"June 23",445,345,650,24,UI_AQUA);
            text(ui,"The winner of the Bikini Bottom Games is...",445,390,670,29,UI_CREAM);
            text(ui,resident_names[who],445,458,638,52,UI_HONEY);
            portrait(ui,who,1002,273,188);
            ui_image(ui,ui->art->objects[GILDED_TORCH],(Rectangle){946,370,112,96},WHITE,true);
            text(ui,"Gilded Torch",1002,484,322,30,UI_HONEY);
            text(ui,torch_status(d),1002,519,344,23,UI_CREAM);
        } else {
            portrait(ui,SQUILLIAM,1002,259,194);
            text(ui,"Judge: Squilliam",1002,381,336,27,UI_HONEY);
            text(ui,TextFormat("June %d",18+round),1002,429,324,24,UI_AQUA);
            text(ui,games_names[round-1],1002,467,344,29,UI_CREAM);
            int places = games_places(round);
            text(ui,places == 1 ? "First place wins!" : TextFormat("Top %d advance!",places),
                 1002,515,332,27,UI_KELP);
        }
    }
    ui_bar_button(ui,UI_GREEN,(Rectangle){829,557,346,70},more ? "Next report" : "Standings",
                  (Action){ACT_SEASON_OPTION,CONTINUE+round},true);
}

void games_menu(Ui *ui)
{
    const GamesReport *r = displayed(ui->game);
    if (r) results(ui,r);
    else live(ui);
}
