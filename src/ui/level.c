#include "ui/widgets.h"
#include "core/level.h"
#include "core/daily.h"

#include <math.h>
#include <stddef.h>

LevelProgress level_progress(const FirstDay *day)
{
    LevelProgress result = {.xp=day->kitchen.xp};
    for (int i = 0; i < LEVEL_JOB_COUNT; ++i)
        if (day_level_job(day,i)) result.slots |= 1u << i;
    return result;
}

void level_feedback(Game *g, LevelProgress before)
{
    LevelProgress after = level_progress(&g->day);
    Payout bonus = level_rewards(before.xp,after.xp);
    // A station or resident can arrive well after its XP threshold.
    unsigned slots = after.slots & ~before.slots;
    if (!bonus.coins && !bonus.jelly && !slots) return;
    if (bonus.coins && (!g->level_ticks || !g->level_bonus.coins))
        g->level_first = town_level(before.xp).number+1;
    if (g->level_ticks) {
        bonus.coins += g->level_bonus.coins;
        bonus.jelly += g->level_bonus.jelly;
        slots |= g->level_slots;
    }
    g->level_slots = slots;
    g->level_bonus = bonus;
    g->level_ticks = 4*SIM_HZ;
}

static void reward(const Ui *ui, UiImage icon, int amount, const char *unit,
                   float x, float y, float width, float alpha)
{
    const char *label = TextFormat("+%d%s",amount,unit);
    Font title = ui->art->title;
    float size = ui_fit(title,label,27,width-44);
    ui_image(ui,ui->art->ui[icon],(Rectangle){x,y-19,38,38},ColorAlpha(WHITE,alpha),true);
    ui_text(ui,title,label,(Vector2){x+42+ui_measure(title,label,size).x/2,y},
            size,ColorAlpha(UI_CREAM,alpha));
}

void level_banner(Ui *ui, float y)
{
    const Game *g = ui->game;
    if (!g->level_ticks || (!ui->draw && g->panel != NO_PANEL)) return;
    float a = fminf(1, g->level_ticks/(.4f*SIM_HZ));
    float half = y > 640 ? 20 : 26;
    int number = town_level(g->day.kitchen.xp).number;
    int count = 0;
    const char *station = NULL;
    for (int i = 0; i < LEVEL_JOB_COUNT; ++i) {
        if (!(g->level_slots & (1u << i))) continue;
        station = catalog[level_jobs[i].kind].name;
        ++count;
    }
    const char *slot = count > 1 ? TextFormat("+%d job slots",count) :
                       count ? TextFormat("%s: +1 job slot",station) : NULL;
    if (!slot && number >= PASSPORT_FIRST && g->level_bonus.coins) {
        int first = g->level_first;
        if (first < number && first > 0) {
            slot = first <= FLOWER_RECIPE_LEVEL && number >= FLOWER_RECIPE_LEVEL ?
                   TextFormat("Lv %d-%d + Flower recipe",first,number) :
                   TextFormat("Passport: levels %d-%d",first < PASSPORT_FIRST ? PASSPORT_FIRST : first,number);
        } else if (number == FLOWER_RECIPE_LEVEL) slot = "Flower recipe earned!";
        else slot = TextFormat("Passport: %s",passport_goal(number)->name);
    }
    if (slot && !g->level_bonus.coins && !g->level_bonus.jelly) {
        Rectangle box = {422,y-half,436,2*half};
        ui_block_notice(ui,box,3);
        if (!ui->draw) return;
        DrawRectangleRounded(box,1,16,ColorAlpha(UI_SEA,.96f*a));
        DrawRectangleRoundedLinesEx(box,1,16,3,ColorAlpha(UI_KELP,a));
        ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){430,y-19,38,38},ColorAlpha(WHITE,a),true);
        ui_text(ui,ui->art->title,slot,(Vector2){654,y},
                ui_fit(ui->art->title,slot,30,356),ColorAlpha(UI_CREAM,a));
        return;
    }
    float x = slot ? 224 : 350;
    Rectangle strip = {x,y-half,1280-2*x,2*half};
    Rectangle star = {x+14-half,y-half-3,2*half+6,2*half+6};
    ui_block_notice(ui,strip,3);
    ui_block_notice(ui,star,0);
    if (!ui->draw) return;
    DrawRectangleRounded(strip,1,16,ColorAlpha(UI_SEA,.96f*a));
    DrawRectangleRoundedLinesEx(strip,1,16,3,ColorAlpha(UI_HONEY,a));
    ui_image(ui,ui->art->ui[UI_XP],star,ColorAlpha(WHITE,a),true);
    ui_text(ui,ui->art->title,"Level up!",(Vector2){x+122,y},32,ColorAlpha(UI_HONEY,a));
    ui_text(ui,ui->art->title,TextFormat("Lv %d",number),(Vector2){x+230,y},27,ColorAlpha(UI_AQUA,a));
    reward(ui,UI_COINS,g->level_bonus.coins," coins",x+278,y,154,a);
    reward(ui,UI_JELLY,g->level_bonus.jelly," jelly",x+440,y,128,a);
    if (slot)
        ui_text(ui,ui->art->title,slot,(Vector2){x+694,y},
                ui_fit(ui->art->title,slot,25,238),ColorAlpha(UI_KELP,a));
}

static void experience(Ui *ui, const FirstDay *d)
{
    int xp = d->kitchen.xp;
    TownLevel level = town_level(xp);
    Font title = ui->art->title;
    Rectangle strip = {126,123,1028,88};
    DrawRectangleRounded(strip,.65f,12,UI_SEA);
    DrawRectangleRoundedLinesEx(strip,.65f,12,3,UI_AQUA);
    ui_image(ui,ui->art->ui[UI_XP],(Rectangle){119,115,102,102},WHITE,true);
    ui_text(ui,title,TextFormat("Level %d",level.number),(Vector2){321,166},41,UI_HONEY);
    const char *total = level.next_xp ? TextFormat("%d / %d XP",xp,level.next_xp)
                                      : TextFormat("%d XP",xp);
    ui_text(ui,title,total,(Vector2){615,141},26,UI_CREAM);
    Rectangle track = {445,162,340,12};
    DrawRectangleRounded(track,1,12,ColorAlpha(WHITE,.25f));
    track.width *= level.progress;
    if (track.width > 0) DrawRectangleRounded(track,1,12,UI_AQUA);
    if (!level.next_xp) {
        int stamps = passport_count(d,STAMP_TAKEN);
        const char *garden = ui->game->city && day_housing_status(d) == HOUSING_READY ?
                             garden_goal(ui->game) : NULL;
        ui_text(ui,title,"Maximum level",(Vector2){615,190},23,UI_AQUA);
        ui_text(ui,title,stamps == STAMP_COUNT ? "Passport complete!" :
                TextFormat("%d / %d stamps",stamps,STAMP_COUNT),(Vector2){972,garden ? 146 : 166},30,UI_HONEY);
        if (garden)
            ui_text(ui,title,garden,(Vector2){972,185},ui_fit(title,garden,24,326),UI_CREAM);
        return;
    }
    ui_text(ui,title,TextFormat("%d XP to go",level.next_xp-xp),(Vector2){615,190},23,UI_AQUA);
    Payout bonus = level_rewards(xp,level.next_xp);
    ui_text(ui,title,TextFormat("Level %d reward",level.number+1),(Vector2){972,143},26,UI_HONEY);
    reward(ui,UI_COINS,bonus.coins," coins",825,181,160,1);
    reward(ui,UI_JELLY,bonus.jelly," jelly",991,181,128,1);
}

static void neighbors(Ui *ui, const FirstDay *day)
{
    enum { COLUMNS = 5 };
    int pages = 1+(RESIDENT_COUNT-1)/RESIDENTS_PER_PAGE;
    int page = ui->game->level_page < pages ? ui->game->level_page : pages-1;
    Rectangle sheet = {126,222,763,176};
    if (ui->draw) {
        DrawRectangleRounded(sheet,.2f,12,UI_PARCH);
        DrawRectangleRoundedLinesEx(sheet,.2f,12,3,UI_BARK);
        ui_text(ui,ui->art->title,TextFormat("Population   %d / %d",day_population(day),RESIDENT_COUNT),
                (Vector2){262,241},26,UI_CREAM);
        ui_text_left(ui,ui->art->body,"Click a resident to follow them",
                     (Vector2){403,227},24,UI_SEA);
    }
    if (pages > 1) ui_pager(ui,(Vector2){sheet.x+sheet.width-9,239},ACT_LEVEL_PAGE,0,page,pages);
    // Names sit beside the portraits. Below them, or in a sixth row, the
    // longest would shrink too far to read in the smallest window.
    float width = (sheet.width-14)/COLUMNS, height = 28;
    int first = page*RESIDENTS_PER_PAGE;
    for (int i = first; i < RESIDENT_COUNT && i < first+RESIDENTS_PER_PAGE; ++i) {
        bool here = day_present(day,i);
        int at = i-first;
        Rectangle cell = {sheet.x+7+width*(at%COLUMNS),255+height*(at/COLUMNS),width,height};
        float x = cell.x+17, y = cell.y+height*.5f;
        bool hot = here && ui_hover(ui,cell);
        if (hot) ui->act = (Action){ACT_FOLLOW,i};
        if (!ui->draw) continue;
        int lot = day_home_lot(i);
        int kind = lot < 0 ? KRUSTY_KRAB : lot_kinds[lot];
        DrawCircleV((Vector2){x,y},hot ? 15 : 13.5f,hot ? UI_HONEY : here ? UI_SEA : UI_TEAK);
        DrawCircleV((Vector2){x,y},12.5f,here ? UI_AQUA : UI_CREAM);
        ui_image(ui,here ? ui_person(ui,i) : ui->art->objects[kind],(Rectangle){x-12,y-12,24,24},
                 here ? WHITE : ColorAlpha(UI_SEA,.38f),here);
        if (here)
            ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x+5,y,15,15},WHITE,true);
        Font f = ui->art->title;
        float size = ui_fit(f,resident_names[i],20,width-43), half = ui_measure(f,resident_names[i],size).x/2;
        ui_text(ui,f,resident_names[i],(Vector2){x+22+half,y-1},size,here ? UI_HONEY : UI_CREAM);
    }
}

static void capacity(Ui *ui, int kind, float y, float step, const char *label)
{
    float height = fminf(32,step-2);
    ui_image(ui,ui->art->objects[kind],(Rectangle){912,y-height/2,48,height},WHITE,true);
    ui_text(ui,ui->art->title,label,(Vector2){1050,y},
            ui_fit(ui->art->title,label,fminf(26,step-4),176),UI_CREAM);
}

static void job_unlocks(Ui *ui, const FirstDay *day)
{
    Font title = ui->art->title;
    int level = town_level(day->kitchen.xp).number, population = day_population(day);
    bool found_next = false;
    for (int i = 0; i < LEVEL_JOB_COUNT; ++i) {
        const LevelJob *job = &level_jobs[i];
        bool available = day_level_job(day,i);
        bool next = !available && !found_next;
        if (next) found_next = true;
        float x = 225+207.5f*i;
        Rectangle card = {x-99,410,198,112};
        Color edge = available ? UI_KELP : next ? UI_HONEY : UI_BARK;
        DrawRectangleRounded(card,.25f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(card,.25f,12,3,edge);
        ui_text(ui,title,TextFormat("Level %d",job->level),(Vector2){x-48,428},22,
                level >= job->level ? UI_KELP : UI_CREAM);
        DrawRectangle(x-3,419,2,18,ColorAlpha(WHITE,.4f));
        ui_text(ui,title,TextFormat("Pop. %d",job->population),(Vector2){x+46,428},22,
                population >= job->population ? UI_KELP : UI_CREAM);

        const char *name = catalog[job->kind].name;
        ui_image(ui,ui->art->objects[job->kind],(Rectangle){x-91,441,54,49},WHITE,true);
        ui_text(ui,title,name,(Vector2){x+29,453},ui_fit(title,name,23,124),UI_CREAM);
        ui_text(ui,title,"+1 job slot",(Vector2){x+29,477},22,UI_HONEY);

        const char *status = next ? "Next goal" : "Locked";
        if (available) {
            status = "Unlocked";
            ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x-59,491,24,24},WHITE,true);
        } else if (job->station == CHUM_GRILL && !day_built(day,CHUMINATOR_LOT) &&
                   (next || level >= job->level)) {
            status = day_built(day,CHUM_LOT) ? "Open Chuminator" : "Open Chum Bucket";
        } else if (population < job->population && level >= job->level) {
            int left = job->population - population;
            status = TextFormat("%d more %s",left,left == 1 ? "resident" : "residents");
        } else if (!day_slots(day,job->station) && level >= job->level) {
            status = TextFormat("Open %s",name);
        }
        ui_text(ui,title,status,(Vector2){x+(available ? 12 : 0),504},ui_fit(title,status,21,180),
                available ? UI_KELP : next ? UI_HONEY : UI_AQUA);
    }
}

static const char *goal(const Game *g)
{
    const FirstDay *day = &g->day;
    if (!town_level(day->kitchen.xp).next_xp) {
        if (passport_count(day,STAMP_TAKEN) == STAMP_COUNT)
            return "All 25 stamps collected! Keep the town busy with Lunch for Two in the journal.";
        int next = passport_next(day);
        if (passport_state(day,next) == STAMP_READY)
            return TextFormat("Town Passport   -   Level %d: %s is ready to stamp!",next,passport_goal(next)->name);
        return TextFormat("Town Passport   -   Level %d: %s",next,passport_goal(next)->task);
    }
    for (int lot = 0; lot < LOT_COUNT; ++lot)
        if (day->construction[lot])
            return TextFormat("Building %s   %s   -   Click the construction sign for options.",
                              catalog[lot_kinds[lot]].name,ui_countdown(lot_eta(g,lot)));
    if (day_police_ready(day)) return "First shift complete! Claim your gift at the Police Station.";
    if (day_neptune_ready(day)) return "King Neptune is ready! Welcome him at the Fry Cook Museum.";
    if (day_built(day,CINEMA_LOT) && !day_present(day,GENE))
        return "Click the Reef Cinema to welcome the critic.";
    if (day_present(day,MAN_RAY) && (!day->wishes[MAN_RAY].served || !day->work_done[MAN_RAY]))
        return "Visiting hours: click the Jail to check Man Ray's first meal and visit.";
    if (day_unlocked(day,PERFUME_LOT)) return "Level 30: open Build > Gifts for the Perfume Shop.";
    if (day_unlocked(day,FLOWER_LOT)) return "Level 27: open Build > Gifts for the Flower Shop.";
    if (day_unlocked(day,FIRST_POT)) return "Click the Flower Shop to place a free pot and grow Flowers.";
    if (day_unlocked(day,ICE_CREAM_LOT)) return "Level 23: open Build > Places for the Ice Cream Shop.";
    if (day_unlocked(day,JAIL_LOT) && day->kitchen.coins >= JAIL_PRICE)
        return "Open Build > Services and place the Jail to welcome Man Ray.";
    if (!day_present(day,SPONGEBOB)) return "Build the Pineapple to get the garden and grill going.";
    if (!day_present(day,DAVE))
        return day_unlocked(day,DAVE_LOT) ? "Build Dave's house to welcome him to town."
                                          : "Harvest lettuce and tomato and start a Krabby Patty for Dave.";
    if (!day->wishes[DAVE].served) return "Serve Dave his first Krabby Patty to unlock the bakery.";
    if (!day_built(day,BAKERY_LOT)) return "Build the Bakery to make fresh buns and Toast.";
    if (!day_expansions(day)) return "Buy a parcel of land, then clear a plant, rock or shell.";
    if (!day_has_cleared(day)) return "Clear one piece of debris to unlock both new homes.";
    bool patrick = day_present(day,PATRICK), squidward = day_present(day,SQUIDWARD);
    if (!patrick && !squidward) return "Welcome Patrick or Squidward for a 4th plot and an extra grill slot.";
    if (!patrick || !squidward)
        return TextFormat("Welcome %s for a 5th plot and an extra slot at both the grill and Bakery.",
                          patrick ? "Squidward" : "Patrick");
    if (day_unlocked(day,ANCHOR_LOT) && day->kitchen.coins >= ANCHOR_PRICE)
        return "Open Build > Places > Homes and place the Anchor House to welcome Pearl.";

    int next = day_next_plot_wishes(day);
    if (next) {
        FirstDay preview = *day;
        preview.growth_orders = next;
        bool extra_slots = day_slots(&preview,GRILL) > day_slots(day,GRILL);
        return TextFormat("%d / %d new wishes served   -   Next: +1 garden plot%s",
                          day->growth_orders,next,
                          extra_slots ? " and an extra slot at both the grill and Bakery" : "");
    }
    if (day_slots(day,FARM) < city_plot_limit(g->city,day))
        return TextFormat("Add another garden plot in Build for %d coins.",city_plot_price(g->city,day));
    if (!day_built(day,NET_LOT)) return "Build the Net Store to open the Pineapple kitchen and grow kelp.";
    if (!day_present(day,PLANKTON))
        return day_unlocked(day,CHUM_LOT) ? "Build the Chum Bucket in Places to welcome Plankton."
                                         : "Collect a Krabby Patty to unlock the Chum Bucket.";
    if (!day_built(day,KELPSHAKE_LOT))
        return day->kelp_harvests ? "Build KelpShake under Services to blend your harvest into shakes."
                                  : "Plant kelp at the Seed Shop and harvest it to unlock KelpShake.";
    if (!day_built(day,LAGOON_LOT)) return "Build the Goo Lagoon sign in Places to meet Larry.";
    if (!day->larry_met) return "Visit Goo Lagoon to meet Larry the Lobster.";
    if (!day_present(day,LARRY)) return "Build the Gym to welcome Larry to town.";
    if (!day->larry_reward) return "Visit Larry at Goo Lagoon for his welcome quest.";
    if (!day_present(day,OFFICER_TALL)) return "Level 4 + Bakery: build the Police Station under Services to welcome two officers.";
    if (!day->police_reward) return "Serve both officers and claim either officer's job reward for a gift at the Police Station.";
    if (!day_built(day,SCHOOL_LOT)) return "Build the Boating School under Services to invite Mrs. Puff.";
    if (!day_present(day,PUFF)) return "Open the Boating School to place Mrs. Puff's house.";
    if (!day->puff_reward) return "Serve Mrs. Puff a meal and collect a driving lesson at school.";
    if (!day_present(day,BOT_RED)) return "Open Build > Services to see Plankton's Workshop goals.";
    if (!day->jelly_toast_made) return "Collect Jellied Toast at the Pineapple to unlock Jelly Patty.";
    if (day_slots(day,HOME_KITCHEN) < HOME_COUNT) return "Welcome more neighbors for extra Pineapple slots.";
    return "Click the Net Store to go jellyfishing.";
}

void level_panel(Ui *ui)
{
    if (ui->draw) {
        const FirstDay *day = &ui->game->day;
        ui_panel(ui,(Rectangle){86,54,1108,610});
        ui_plank(ui,(Rectangle){413,24,454,80});
        ui_text(ui,ui->art->title,"Town progress",(Vector2){640,62},45,UI_CREAM);
        experience(ui,day);
        Rectangle slots = {901,222,253,176};
        DrawRectangleRounded(slots,.2f,12,UI_PARCH);
        DrawRectangleRoundedLinesEx(slots,.2f,12,3,UI_BARK);
        const City *city = ui->game->city;
        int plots = city_plot_limit(city,day), pots = city_pot_limit(city,day);
        int trees = day_built(day,MARKET_LOT) ? city_orchard_capacity(city,day) : 0;
        float step = (slots.height-8)/(4+(pots > 0)+(trees > 0)), y = slots.y+4+step/2;
        capacity(ui,GARDEN,y,step,TextFormat("Plots placed  %d / %d",day_slots(day,FARM),plots));
        capacity(ui,KRUSTY_KRAB,y+step,step,TextFormat("Grill slots  %d",city_slots(city,day,GRILL)));
        capacity(ui,BAKERY,y+2*step,step,TextFormat("Bakery slots  %d",city_slots(city,day,OVEN)));
        capacity(ui,PINEAPPLE,y+3*step,step,TextFormat("Home  %d / %d",day_slots(day,HOME_KITCHEN),HOME_COUNT));
        if (pots) capacity(ui,FLOWER_POT,y+4*step,step,
                           TextFormat(pots == POT_COUNT ? "Free pots  %d/%d" : "Pots  %d / %d",day_slots(day,POTS),pots));
        if (trees)
            capacity(ui,APPLE_TREE,y+(pots ? 5 : 4)*step,step,TextFormat("Trees  %d / %d",day_trees(day,-1),trees));
        job_unlocks(ui,day);
        const char *line = goal(ui->game);
        ui_text(ui,ui->art->body,line,(Vector2){640,548},ui_fit(ui->art->body,line,27,1010),UI_CREAM);
    }
    neighbors(ui,&ui->game->day);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1176,72},82,NULL,(Action){ACT_CLOSE,0},true);
    const FirstDay *d = &ui->game->day;
    bool ready = daily_available(d,ui->game->local_date);
    ui_bar_button(ui,ready ? UI_GREEN : UI_BLUE,(Rectangle){130,46,242,65},
                  ready ? "Daily bonus!" : "Daily bonus",(Action){ACT_DAILY,0},true);
    if (day_neptune_ready(d))
        ui_bar_button(ui,UI_GREEN,(Rectangle){887,46,242,65},"Fry Cook Museum",(Action){ACT_MUSEUM,NEPTUNE},true);
    else if (town_level(d->kitchen.xp).number >= PASSPORT_FIRST)
        ui_bar_button(ui,UI_BLUE,(Rectangle){887,46,242,65},
                      day_housing_status(d) == HOUSING_READY ? "Civilian homes" : "Full house",
                      (Action){ACT_HOUSES,0},true);
    bool show_store = !day_built(d,NET_LOT) && day_unlocked(d,NET_LOT);
    bool city = ui->game->city && day_housing_status(d) == HOUSING_READY;
    float x = show_store || city ? 135 : 265;
    ui_bar_button(ui,UI_BLUE,(Rectangle){x,572,230,62},"Journal",(Action){ACT_GUIDE,0},true);
    ui_bar_button(ui,UI_GREEN,(Rectangle){x+260,572,230,62},"Build",(Action){ACT_BUILD,0},true);
    int stamps = passport_count(d,STAMP_READY);
    ui_bar_button(ui,stamps ? UI_GREEN : UI_BLUE,(Rectangle){x+520,572,230,62},
                  stamps ? TextFormat("Town Passport (%d)",stamps) : "Town Passport",
                  (Action){ACT_PASSPORT,0},true);
    if (city)
        ui_bar_button(ui,UI_GREEN,(Rectangle){x+780,572,230,62},"City",(Action){ACT_CITY,0},true);
    else if (show_store)
        ui_bar_button(ui,UI_GREEN,(Rectangle){x+780,572,230,62},TextFormat("Net Store: %d coins",NET_PRICE),
                      (Action){ACT_LOT,NET_LOT},d->kitchen.coins >= NET_PRICE);
}

static Rectangle daily_box(int i, bool active)
{
    float width = active ? 144 : 128, height = width*200/178;
    return (Rectangle){640+(i-4)*146-width/2,340-height/2,width,height};
}

static void daily_slot(const Ui *ui, int i, int current, int level, bool claimed, bool rollback)
{
    bool active = i == current;
    bool done = i < current || (active && claimed);
    Rectangle box = daily_box(i,active);
    float x = box.x+box.width*.5f, y = box.y+box.height*.5f;
    Font title = ui->art->title;
    if (active) {
        ui_image(ui,ui->art->ui[UI_TODAY],box,WHITE,true);
    } else {
        DrawRectangleRounded(box,.23f,12,done ? (Color){24,99,102,255} : UI_SEA);
        DrawRectangleRoundedLinesEx(box,.23f,12,3,done ? UI_KELP : UI_BARK);
    }
    const char *label = active && !rollback ? "Today" : TextFormat("Day %d",i);
    ui_text(ui,title,label,(Vector2){x,y-50},active ? 29 : 24,active ? UI_HONEY : UI_CREAM);
    if (done) {
        ui_image(ui,ui->art->ui[UI_TICK],(Rectangle){x-31,y-32,62,62},WHITE,true);
        ui_text(ui,title,"Claimed",(Vector2){x,y+48},23,UI_KELP);
        return;
    }
    Payout offer = daily_reward(level,i);
    int amount = offer.coins ? offer.coins : offer.jelly;
    UiImage icon = offer.coins ? UI_COINS : UI_JELLY;
    float r = active ? 36 : 29;
    ui_image(ui,ui->art->ui[icon],(Rectangle){x-r,y-r,2*r,2*r},WHITE,true);
    ui_text(ui,title,TextFormat("+%d",amount),(Vector2){x,y+50},active ? 31 : 26,UI_HONEY);
}

void daily_panel(Ui *ui)
{
    const Game *g = ui->game;
    const FirstDay *d = &g->day;
    int step = daily_step(d,g->local_date);
    int level = town_level(d->kitchen.xp).number;
    bool ready = daily_available(d,g->local_date);
    bool rollback = g->local_date < d->daily.date;
    Payout pay = daily_reward(ready ? level : d->daily.level,step);
    bool room = day_can_credit(d,pay);
    Action claim = {ACT_DAILY_CLAIM,g->local_date};
    bool hot = ready && room && ui_hover(ui,daily_box(step,true));
    if (hot) ui->act = claim;
    if (ui->draw) {
        Font title = ui->art->title;
        ui_panel(ui,(Rectangle){76,130,1128,474});
        ui_plank(ui,(Rectangle){415,87,450,87});
        ui_text(ui,title,"Daily bonus",(Vector2){640,129},48,UI_CREAM);
        const char *headline = "Local date unavailable";
        const char *hint = "Check your computer's calendar, then reopen this card.";
        if (step) {
            for (int i = 1; i <= 7; ++i) daily_slot(ui,i,step,level,!ready,rollback);
            if (hot) DrawRectangleRoundedLinesEx(daily_box(step,true),.2f,12,4,WHITE);
            const char *prize = pay.jelly ? "1 jelly" : TextFormat("%d coins",pay.coins);
            headline = TextFormat("Day %d of 7    /    %s%s",step,ready ? "" : "Collected ",prize);
            if (ready) {
                hint = room ? "Claim each day to keep going. Miss a day and you start again at Day 1."
                            : "Spend some of this currency to make room for your reward.";
            } else {
                int next = daily_next_date(d->daily.date);
                static const char *const months[] = {"Jan","Feb","Mar","Apr","May","Jun",
                                                     "Jul","Aug","Sep","Oct","Nov","Dec"};
                hint = next ? TextFormat("Next bonus: %s %d, %d at midnight, local time.",
                                         months[next/100%100-1],next%100,next/10000)
                            : "No later date is available.";
            }
        }
        ui_text(ui,title,headline,(Vector2){640,215},36,UI_HONEY);
        ui_text(ui,ui->art->body,hint,(Vector2){640,463},ui_fit(ui->art->body,hint,26,1020),UI_CREAM);
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1184,146},82,NULL,(Action){ACT_CLOSE,0},true);
    if (ready)
        ui_bar_button(ui,UI_GREEN,(Rectangle){475,498,330,74},"Collect bonus",claim,room);
    else
        ui_bar_button(ui,UI_BLUE,(Rectangle){475,498,330,74},"Town progress",(Action){ACT_CLOSE,0},true);
}
