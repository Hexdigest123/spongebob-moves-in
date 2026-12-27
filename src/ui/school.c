#include "ui/widgets.h"
#include "core/level.h"

#include <stddef.h>

static const int pupils[] = {DAVE,PATRICK,JUDY,HARRY,SANDY,SPONGEBOB,SQUIDWARD,LARRY,FRANK,MARTHA,TOMMY,
                             BILL,SQUILLIAM,KEVIN,REG,JOHN,SUSIE,TYLER,SOPHIE,LENNY,BOB};
enum { PUPILS = sizeof pupils/sizeof *pupils };

int school_roster_pages(void)
{
    return 1+(PUPILS-1)/PUPILS_PER_PAGE;
}

static void caption(const Ui *ui, float x, float y, const char *text, float size, float width, Color color)
{
    if (!ui->draw) return;
    Font f = ui->art->title;
    ui_text(ui,f,text,(Vector2){x,y},ui_fit(f,text,size,width),color);
}

static void prize(const Ui *ui, float x, float y, Payout pay)
{
    if (!ui->draw) return;
    const UiImage icons[] = {UI_COINS,UI_XP,UI_JELLY};
    int amount[] = {pay.coins,pay.xp,pay.jelly};
    x -= 50*((pay.coins > 0)+(pay.xp > 0)+(pay.jelly > 0)-1);
    for (int i = 0; i < 3; ++i) {
        if (!amount[i]) continue;
        ui_image(ui,ui->art->ui[icons[i]],(Rectangle){x-44,y-18,36,36},WHITE,true);
        caption(ui,x+19,y,TextFormat("+%d",amount[i]),24,55,UI_HONEY);
        x += 100;
    }
}

static void welcome(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    bool ready = day_puff_ready(d);
    bool fed = d->wishes[PUFF].served > 0, taught = d->school.done[DRIVING-1] > 0;
    if (ui->draw) {
        Rectangle card = {163,513,954,125};
        DrawRectangleRounded(card,.25f,10,UI_SEA);
        DrawRectangleRoundedLinesEx(card,.25f,10,3,ready ? UI_KELP : UI_BARK);
        ui_image(ui,ui->art->objects[PUFF_HOME],(Rectangle){179,526,108,97},WHITE,true);
        caption(ui,464,543,"Welcome Mrs. Puff!",29,327,UI_CREAM);
        caption(ui,464,574,day_built(d,PUFF_LOT) ? "School and separate home open!" :
                "After school opens, build her own home.",21,335,UI_AQUA);
        for (int i = 0; i < 2; ++i) {
            bool done = i ? taught : fed;
            float x = i ? 446 : 301;
            DrawCircleLinesV((Vector2){x,607},9,done ? UI_KELP : UI_AQUA);
            if (done) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x-11,596,22,22},WHITE,false);
            const char *goal = i ? "Claim driving lesson" : "Serve first meal";
            Font f = ui->art->body;
            float size = ui_fit(f,goal,21,i ? 199 : 114);
            ui_text_left(ui,f,goal,(Vector2){x+15,607-size/2},size,done ? UI_KELP : UI_CREAM);
        }
        prize(ui,883,546,puff_gift);
    }
    bool find = !fed && day_hungry(d,PUFF) && resident_available(g,PUFF);
    bool room = day_can_credit(d,puff_gift);
    const char *label = d->puff_reward ? "Gift collected!" :
                        ready ? (room ? "Claim welcome gift" : "Balance full") :
                        find ? "Find Mrs. Puff's wish" : "Welcome gift locked";
    ui_bar_button(ui,find ? UI_BLUE : UI_GREEN,(Rectangle){718,571,330,55},label,
                  find ? (Action){ACT_RESIDENT,PUFF} : (Action){ACT_PUFF_CLAIM,0},
                  !d->puff_reward && (find || (ready && room)));
}

const char *ui_resident_busy(const Game *g, int who)
{
    const FirstDay *d = &g->day;
    if (!day_present(d,who)) return "Not in town";
    if (g->meals[who].left) return "Eating";
    if (g->receiving[who].left) return "Enjoying a gift";
    if (g->celebration_left[who]) return "Celebrating";
    if (beach_busy(d,who)) return d->beach.travel == BEACH_APPROACH ? "Walking to sign" : "At the beach";
    if (outing_busy(d,who)) return outing_defs[d->outing.kind].name;
    if (contest_member(d,who)) return "Grill contest";
    if (school_busy(d,who)) return "In class";
    if (ride_busy(d,who)) return "On a ride";
    if (critic_busy(d,who)) return "Inspecting";
    if (who == JUDY && d->museum_visit) return "Museum visit";
    if (d->visits[who]) return "Visiting home";
    if (tiki_busy(d,who)) return "At Ticki Tacka";
    if (lagoon_busy(d,who)) return "At Goo Lagoon";
    if (who == SPONGEBOB && d->leash.ticks) return "Out on a walk";
    int trip = day_trip(d,who);
    if (trip >= 0) return d->trips[trip].ticks ? "Fishing" : "Claim catch";
    if (who == PATRICK && d->builder) return "Building";
    int phase = day_job(d,who).phase;
    if (phase == WORK_READY || phase == WORK_SPAR_READY)
        return "Claim job";
    return !resident_available(g,who) || day_working(d,who) ? "Busy" : NULL;
}

static const char *busy(const Game *g, int who)
{
    const char *reason = ui_resident_busy(g,who);
    return reason || who == PUFF || school_guest(&g->day,who) ? reason : "Busy";
}

static int pupil_count(uint64_t members)
{
    int count = 0;
    for (int i = 0; i < PUPILS; ++i)
        if (members & resident_bit(pupils[i])) ++count;
    return count;
}

static void roster(Ui *ui, int kind, uint64_t members, bool current)
{
    bool trip = kind == FIELD_TRIP;
    int count = pupil_count(members);
    int pages = trip ? school_roster_pages() : 1;
    int page = ui->game->class_page < pages ? ui->game->class_page : pages-1;
    bool paged = pages > 1;
    caption(ui,paged ? 780 : 856,197,trip ? TextFormat(current ? "Mrs. Puff's class  %d/3" : "Pick 1-3 pupils  %d/3",count) :
            kind == DRIVING ? "Mrs. Puff + SpongeBob" : "Mrs. Puff + Squidward",30,paged ? 310 : 466,UI_CREAM);
    if (paged) ui_pager(ui,(Vector2){1097,197},ACT_CLASS_PAGE,0,page,pages);
    if (!trip) {
        if (!ui->draw) return;
        int partner = kind == DRIVING ? SPONGEBOB : SQUIDWARD;
        ui_image(ui,ui->art->people[PUFF],(Rectangle){701,232,133,126},WHITE,true);
        ui_image(ui,ui_person(ui,partner),(Rectangle){878,232,133,126},WHITE,true);
        caption(ui,856,295,"+",34,38,UI_HONEY);
        return;
    }
    int first = page*PUPILS_PER_PAGE;
    for (int i = 0; i < PUPILS_PER_PAGE && first+i < PUPILS; ++i) {
        int who = pupils[first+i];
        bool chosen = members & resident_bit(who);
        const char *reason = current ? NULL : busy(ui->game,who);
        // A pupil who became busy after selection must still be removable.
        bool enabled = !current && (chosen || (!reason && count < 3));
        Rectangle r = {615+98*(i%5),216+58*(i/5),92,54};
        bool hover = enabled && ui_hover(ui,r);
        if (hover) ui->act = (Action){ACT_CLASS_GUEST,who};
        if (!ui->draw) continue;
        DrawRectangleRounded(r,.3f,8,chosen ? (Color){24,114,94,255} : (Color){20,79,113,255});
        if (hover || chosen)
            DrawRectangleRoundedLinesEx(r,.3f,8,3,hover ? UI_HONEY : UI_KELP);
        if (reason) caption(ui,r.x+(chosen ? 35 : 46),r.y+18,reason,18,chosen ? 62 : 86,UI_HONEY);
        else ui_image(ui,ui_person(ui,who),(Rectangle){r.x+23,r.y+2,46,33},
                      chosen || enabled ? WHITE : ColorAlpha(WHITE,.48f),false);
        if (chosen) ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){r.x+66,r.y+5,23,23},WHITE,false);
        caption(ui,r.x+46,r.y+43,resident_names[who],19,86,chosen || enabled ? UI_CREAM : LIGHTGRAY);
    }
}

static void preview(const Ui *ui, int kind, uint64_t members, Payout pay)
{
    if (!ui->draw) return;
    const Game *g = ui->game;
    const Art *art = ui->art;
    int venue = lot_kinds[school_lot(kind)];
    bool compact = kind == DRIVING && day_built(&g->day,SCHOOL_LOT) &&
                   !g->town.expanded_index_plus1;
    caption(ui,382,197,compact ? "Compact practice track" : catalog[venue].name,30,388,UI_CREAM);
    Rectangle box = {200,222,364,168};
    if (kind == DRIVING) {
        lesson_preview(g,art,box);
    } else {
        DrawEllipseV((Vector2){382,372},155,14,ColorAlpha(UI_AQUA,.28f));
        ui_image(ui,art->objects[venue],box,WHITE,true);
        ui_image(ui,kind == COMPLAINT ? art->ui[UI_PUFFED] : art->people[PUFF],
                 (Rectangle){221,277,109,112},WHITE,true);
        if (kind == COMPLAINT)
            ui_image(ui,ui_person(ui,SQUIDWARD),(Rectangle){439,274,107,115},WHITE,true);
    }
    int ticks = school_duration(kind);
    caption(ui,382,416,TextFormat("%ds travel  +  %s at %dx",CLASS_TRAVEL/SIM_HZ,
            ui_countdown(g->fast ? ticks/20 : ticks),g->fast ? 20 : 1),23,394,UI_AQUA);
    if (compact) {
        caption(ui,382,448,"Move to a free 6x6 lot for the full track.",21,394,UI_CREAM);
        prize(ui,382,475,pay);
    } else if (kind == FIELD_TRIP && !pupil_count(members)) {
        int extra = school_reward(kind,members | resident_bit(DAVE)).xp-pay.xp;
        caption(ui,382,459,TextFormat("%d coins, %d XP + %d XP per pupil",pay.coins,pay.xp,extra),
                23,390,UI_HONEY);
    } else prize(ui,382,459,pay);
}

static int missing_lot(const FirstDay *d, int kind)
{
    if (!day_built(d,SCHOOL_LOT)) return SCHOOL_LOT;
    if (!day_built(d,PUFF_LOT)) return PUFF_LOT;
    if (!day_built(d,school_lot(kind))) return school_lot(kind);
    if (kind == COMPLAINT && !day_present(d,SQUIDWARD)) return SQUIDWARD_LOT;
    if (kind == DRIVING && !day_present(d,SPONGEBOB)) return PINEAPPLE_LOT;
    return -1;
}

static void controls(Ui *ui, int kind, uint64_t members, Payout pay)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    SchoolJob job = d->school;
    Rectangle button = {670,421,372,62};
    int missing = missing_lot(d,kind);
    if (missing >= 0) {
        int building = lot_kinds[missing];
        bool placed = day_placed(d,missing);
        int price = lot_prices[missing];
        bool unlocked = day_unlocked(d,missing);
        const char *detail = placed ? TextFormat("Opens in %s",ui_countdown(lot_eta(g,missing))) :
                             unlocked ? TextFormat("%d coins",price) :
                             missing == SCHOOL_LOT ? "Level 5 + Bakery" : "Locked";
        caption(ui,856,399,TextFormat("%s  -  %s",catalog[building].name,detail),22,465,UI_HONEY);
        ui_bar_button(ui,UI_BLUE,button,placed ? "Find building site" :
                      !unlocked ? "Building locked" :
                      d->kitchen.coins < price ? TextFormat("Need %d more coins",price-d->kitchen.coins) :
                      TextFormat("Build %s",catalog[building].name),
                      placed ? (Action){ACT_FIND,building} : (Action){ACT_LOT,missing},
                      placed || (unlocked && d->kitchen.coins >= price));
        return;
    }
    if (job.kind) {
        bool current = job.kind == kind;
        bool ready = !job.travel && !job.ticks;
        if (!current) {
            caption(ui,856,399,TextFormat("%s: %s",school_name(job.kind),ready ? "Reward ready" :
                    job.travel ? "Traveling" : "In progress"),22,466,UI_HONEY);
            ui_bar_button(ui,UI_BLUE,button,"View activity",(Action){ACT_CLASS_SELECT,job.kind},true);
        } else if (ready) {
            bool room = day_can_credit(d,pay);
            caption(ui,856,399,"Activity complete!",23,460,UI_KELP);
            ui_bar_button(ui,UI_GREEN,button,room ? "Claim reward" : "Balance full",
                          (Action){ACT_CLASS_CLAIM,kind},room);
        } else {
            int left = job.travel ? job.travel : job.ticks;
            int total = job.travel ? CLASS_TRAVEL : school_duration(kind);
            if (ui->draw) {
                Rectangle bar = {689,397,334,10};
                DrawRectangleRounded(bar,1,8,UI_INK);
                bar.width *= 1-left/(float)total;
                if (bar.width > 0) DrawRectangleRounded(bar,1,8,job.travel ? UI_HONEY : UI_KELP);
            }
            int eta = job.travel ? left : ui_job_eta(g,left);
            caption(ui,856,449,TextFormat("%s  %s",job.travel ? "Traveling" : "Time left",
                    ui_countdown(eta)),31,400,UI_AQUA);
        }
        return;
    }
    const char *reason = NULL;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (!(members & resident_bit(who))) continue;
        const char *why = busy(g,who);
        if (why) {
            reason = TextFormat("%s: %s",resident_names[who],why);
            break;
        }
    }
    if (kind == FIELD_TRIP && !pupil_count(members)) reason = "Choose at least one pupil";
    caption(ui,856,399,reason ? reason : school_name(kind),22,466,reason ? UI_HONEY : UI_AQUA);
    ui_activity_button(ui,UI_GREEN,button,kind == FIELD_TRIP ? "Start field trip" :
                       kind == DRIVING ? "Start lesson" : "Start visit",
                       (Action){ACT_CLASS_START,kind},!reason,ui_job_eta(g,job.cooldown[kind-1]));
}

void school_panel(Ui *ui)
{
    const Game *g = ui->game;
    SchoolJob job = g->day.school;
    int kind = g->class_kind;
    if (kind <= CLASS_NONE || kind >= CLASS_COUNT) kind = DRIVING;
    bool current = job.kind == kind;
    uint64_t guests = kind == DRIVING ? resident_bit(SPONGEBOB) :
                      kind == COMPLAINT ? resident_bit(SQUIDWARD) : g->class_guests;
    uint64_t members = current ? job.members : guests | resident_bit(PUFF);
    Payout pay = school_reward(kind,members);
    Rectangle panel = {119,55,1042,626};
    ui_block(ui,panel);
    ui_panel(ui,panel);
    ui_plank(ui,(Rectangle){395,19,490,79});
    caption(ui,640,56,"Mrs. Puff's Boating School",42,445,UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1135,74},77,NULL,(Action){ACT_CLOSE,0},true);
    for (int i = DRIVING; i < CLASS_COUNT; ++i) {
        bool ready = i == job.kind && !job.travel && !job.ticks;
        const char *label = ready ? TextFormat("%s !",school_name(i)) : school_name(i);
        ui_bar_button(ui,i == kind ? UI_GREEN : UI_BLUE,
                      (Rectangle){163+322*(i-1),105,310,45},label,
                      (Action){ACT_CLASS_SELECT,i},true);
    }
    if (ui->draw) {
        Rectangle card = {163,165,954,331};
        DrawRectangleRounded(card,.11f,10,UI_SEA);
        DrawRectangleRoundedLinesEx(card,.11f,10,3,UI_BARK);
        DrawLineEx((Vector2){600,191},(Vector2){600,470},2,ColorAlpha(UI_AQUA,.33f));
    }
    preview(ui,kind,members,pay);
    roster(ui,kind,members,current);
    controls(ui,kind,members,pay);
    welcome(ui);
}
