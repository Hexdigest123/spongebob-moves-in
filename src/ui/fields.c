/* The same posed hunters, hoop and swimmer drive drawing and picking. */
#include "ui/widgets.h"
#include "core/level.h"

#include <math.h>

static void ripple(Vector2 p, float u, float z)
{
    float r = (12+42*u)*z;
    DrawRing(p,r-2*z,r,0,360,40,ColorAlpha(WHITE,1-u));
    for (int i = 0; i < 7; ++i) {
        float a = i*(2*PI/7);
        float b = (3+i%3*2)*z;
        Vector2 q = {p.x+r*cosf(a),p.y+r*sinf(a)-u*u*(25+i*5)*z};
        DrawCircleV(q,b,ColorAlpha(UI_AQUA,.5f*(1-u)));
        DrawRing(q,b-z,b,0,360,16,ColorAlpha(WHITE,1-u));
        DrawCircleV((Vector2){q.x-b*.3f,q.y-b*.35f},b*.23f,ColorAlpha(WHITE,1-u));
    }
}

static void shadow(FieldJelly j, float opacity)
{
    DrawEllipseV(j.ground,j.width*.46f,j.width*.14f,ColorAlpha((Color){37,63,64,255},.27f*opacity));
}

static void swimmers(Ui *ui, TownCamera camera, bool live)
{
    const Game *g = ui->game;
    unsigned taken = fields_taken(g);
    Rectangle v = view_bounds();
    for (int i = 0; i < FIELD_SWIMMERS; ++i) {
        if (taken & (1u<<i)) continue;
        FieldJelly j = field_swimmer(g,camera,i);
        Vector2 p = j.bell;
        float size = j.width;
        unsigned long long back = g->field_return[i];
        float rise = back ? fminf(1,(g->clock.ticks-back+g->clock.remainder)/SIM_HZ) : 1;
        p.y += size*(1-rise);
        if (p.x < v.x-size || p.x > v.x+v.width+size ||
            j.ground.y < v.y || p.y > v.y+v.height+size) continue;
        bool hover = live && rise == 1 && ui_hover_circle(ui,p,size*.55f);
        if (hover) ui->act = (Action){ACT_FIELD_JELLY,i};
        if (!ui->draw) continue;
        shadow(j,rise);
        if (hover || g->field_jelly == i+1) {
            DrawCircleV(p,size*.7f,ColorAlpha(UI_CREAM,.42f));
            DrawRing(p,size*.66f,size*.72f,0,360,36,WHITE);
        }
        if (g->field_jelly == i+1 && g->clock.ticks-g->field_tap < SIM_HZ) {
            float u = (g->clock.ticks-g->field_tap+g->clock.remainder)/SIM_HZ;
            Vector2 origin = cell_screen(camera,g->field_aim.x,g->field_aim.y);
            float z = zoom_scale(camera.zoom);
            origin.y -= (57+i%3*8+9*sinf(j.pulse-u*4*PI/5))*z;
            ripple(origin,u,z);
        }
        draw_jelly(p,size,j.tilt,j.pulse,j.color,.97f*rise);
    }
}

static bool hunter_hit(Ui *ui, Hunter h)
{
    Vector2 p = ui->game->pointer;
    return ui_hover(ui,h.body) || net_hit(h.net,p) ||
           CheckCollisionPointCircle(p,net_pocket(h.net),24*h.net.z) ||
           CheckCollisionPointLine(p,h.net.grip,h.net.rim,(int)(6*h.net.z));
}

static void draw_hunter(const Art *art, Hunter h)
{
    DrawEllipseV(h.feet,h.body.width*.46f,7*h.net.z,(Color){72,74,43,82});
    draw_actor(art,h.net.who,h.body,h.left,WHITE);
    net_back(h.net);
}

static void draw_hunt(const Art *art, FieldHunt h)
{
    FieldJelly j = h.target;
    JellyNet net = h.leader.net;
    shadow(j,1-h.inside+h.release);
    if (h.pair) {
        draw_hunter(art,h.partner);
        net_front(h.partner.net);
    }
    draw_hunter(art,h.leader);
    // The bell passes between the two rims, then stays behind the front
    // mesh. An escaping rare swimmer comes back out in front of the hoop.
    bool contained = h.contact >= 0 && h.release < .07f;
    if (!contained) net_front(net);
    draw_jelly(j.bell,j.width,j.tilt,j.pulse,j.color,1);
    if (contained) net_front(net);
    if (h.contact >= 0 && h.contact < .46f)
        ripple(net.rim,h.contact/.46f,net.z);
    if (h.caught && h.contact > .48f && h.contact < 1.9f) {
        float u = (h.contact-.48f)/1.42f;
        for (int i = 0; i < 5; ++i) {
            float a = 2*PI*i/5+u*.85f;
            float x = j.bell.x+net.z*34*cosf(a), y = j.bell.y+net.z*(34*sinf(a)-12*u);
            float r = net.z*(4+2*sinf(u*PI*5+i))*sinf(PI*u);
            Color c = i%2 ? WHITE : UI_HONEY;
            DrawLineEx((Vector2){x-r,y},(Vector2){x+r,y},2*net.z,c);
            DrawLineEx((Vector2){x,y-r},(Vector2){x,y+r},2*net.z,c);
            DrawCircleV((Vector2){x,y},r*.43f,WHITE);
        }
    }
}

void fields_chase(Ui *ui, TownCamera camera)
{
    const Game *g = ui->game;
    bool live = ui->live && g->destination.mode == DEST_BROWSE && !g->destination.grid;
    if (!ui->draw && !live) return;
    if (!g->destination.grid && g->destination.mode != DEST_PLACE) swimmers(ui,camera,live);
    for (int i = 0; i < TRIP_COUNT; ++i) {
        if (!g->day.trips[i].fields || !g->day.trips[i].ticks) continue;
        FieldHunt h = field_hunt(g,ui->art,camera,i);
        if (live && (ui_hover_circle(ui,h.target.bell,h.target.width*.62f) ||
            hunter_hit(ui,h.leader) || (h.pair && hunter_hit(ui,h.partner))))
            ui->act = (Action){ACT_FIELDS,i ? PATRICK : SPONGEBOB};
        if (ui->draw) draw_hunt(ui->art,h);
    }
}

static void participant(Ui *ui, int who, float x)
{
    const Game *g = ui->game;
    bool selected = g->fisher == who;
    Rectangle box = {x,593,269,87};
    bool hover = ui_hover(ui,box);
    if (hover) ui->act = (Action){ACT_FISH_PANEL,who};
    if (!ui->draw) return;
    int id = day_trip(&g->day,who);
    const char *status = selected ? "Leader" : "Available";
    if (id >= 0) {
        FishingTrip trip = g->day.trips[id];
        int left = g->fast ? (trip.ticks+19)/20 : trip.ticks;
        status = TextFormat("%s   %s",trip.fields ? "Fields" : "Town",left ? ui_countdown(left) : "Ready!");
    } else if (who == SPONGEBOB && day_sparring(&g->day)) status = "Sparring";
    else if (tiki_busy(&g->day,who)) status = "At Ticki Tacka";
    else if (lagoon_busy(&g->day,who)) status = "At Goo Lagoon";
    else if (who == SPONGEBOB && g->day.leash.ticks) status = "Out on a walk";
    else if (who == PATRICK && g->day.builder) status = "Building";
    else if (outing_busy(&g->day,who)) status = outing_defs[g->day.outing.kind].name;
    else if (contest_member(&g->day,who)) status = "Grill contest";
    else if (day_working(&g->day,who)) status = work_name(who);
    else if (g->meals[who].left) status = "Eating";
    else if (g->receiving[who].left) status = "Enjoying a gift";
    else if (g->celebration_left[who]) status = "Celebrating";
    else if (!ui_activity_available(g,who)) status = "Visiting home";
    DrawRectangleRounded(box,.45f,10,selected ? UI_SEA : UI_PARCH);
    DrawRectangleRoundedLinesEx(box,.45f,10,4,hover ? WHITE : selected ? UI_AQUA : UI_BARK);
    ui_image(ui,ui->art->people[who],(Rectangle){x+11,599,60,75},WHITE,false);
    ui_text(ui,ui->art->title,resident_names[who],(Vector2){x+164,618},31,
            selected ? UI_HONEY : UI_CREAM);
    ui_text(ui,ui->art->body,status,(Vector2){x+164,654},ui_fit(ui->art->body,status,23,190),
            selected ? UI_AQUA : WHITE);
}

static void progress(Ui *ui, FishingTrip trip)
{
    const Game *g = ui->game;
    if (ui->draw) {
        bool expedition = (trip.members & (1 << KEVIN)) != 0;
        const char *title = trip.ticks ? (expedition ? "With Kevin in town" :
                            trip.fields ? "Fishing in the Fields" : "Fishing in town") :
                            trip.caught ? "Rare catch! +2 jelly" :
                            trip.color != JELLY_PINK ? "Rare escape! Usual catch saved" :
                            expedition ? "Kevin's catch ready!" : "Catch ready!";
        ui_text(ui,ui->art->title,title,(Vector2){922,562},32,UI_CREAM);
        ui_image(ui,ui->art->ui[UI_NET],(Rectangle){670,588,64,99},WHITE,true);
        if (trip.ticks) {
            Rectangle bar = {790,622,264,22};
            DrawRectangleRounded(bar,1,10,UI_SEA);
            bar.width *= 1-trip.ticks/(float)(trip.fields ? FIELDS_TICKS : FISH_TICKS);
            if (bar.width > 0) DrawRectangleRounded(bar,1,10,UI_AQUA);
            int left = g->fast ? (trip.ticks+19)/20 : trip.ticks;
            ui_text(ui,ui->art->title,ui_countdown(left),(Vector2){1130,631},46,UI_HONEY);
        }
    }
    if (!trip.ticks) {
        int jars = day_fish_yield(&trip);
        int xp = fish_base(trip.members,trip.fields).xp;
        bool room = day_can_credit(&g->day,(Payout){0,xp,jars});
        const char *label = room ? TextFormat("Claim %d jelly   +%d XP",jars,xp) : "Balance full";
        ui_bar_button(ui,UI_GREEN,(Rectangle){792,598,373,73},label,
                      (Action){ACT_FISH_CLAIM,g->fisher},room);
    }
}

void fields_panel(Ui *ui)
{
    const Game *g = ui->game;
    int who = g->fisher;
    ui_block(ui,(Rectangle){24,516,1232,198});
    ui_panel(ui,(Rectangle){24,516,1232,198});
    static const char *const colors[] = {"Pink","Blue","Lilac","Gold"};
    int color = g->field_jelly ? field_jelly_color(g->field_jelly-1) : JELLY_PINK;
    const char *title = g->field_jelly ? TextFormat("%s jellyfish: choose a leader",colors[color]) :
                                        "Choose a leader";
    ui_text(ui,ui->art->title,title,(Vector2){331,562},34,UI_CREAM);
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){1228,530},66,NULL,(Action){ACT_CLOSE,0},true);
    participant(ui,SPONGEBOB,57);
    participant(ui,PATRICK,342);
    int id = day_trip(&g->day,who);
    if (id >= 0) {
        progress(ui,g->day.trips[id]);
        return;
    }
    if (ui->draw) {
        const char *duration = g->fast ? "9 sec at 20x" : "3 min";
        const char *bonus = color != JELLY_PINK ? "15% chance of +2 jelly" :
                            g->field_jelly ? "Regular catch" : "Rare catch +2 jelly";
        ui_text(ui,ui->art->title,TextFormat("%s   /   %s",duration,bonus),(Vector2){925,562},30,UI_CREAM);
    }
    ui_activity_button(ui,UI_BLUE,(Rectangle){643,599,265,76},"Solo: 3 jelly +2 XP",
                       (Action){ACT_FISH_SOLO,who},ui_activity_available(g,who),
                       ui_job_eta(g,day_fish_cooldown(&g->day,who,false,true)));
    ui_activity_button(ui,UI_GREEN,(Rectangle){923,599,299,76},"Together: 7 jelly +4 XP",
                       (Action){ACT_FISH_PAIR,who},ui_activity_available(g,SPONGEBOB) && ui_activity_available(g,PATRICK),
                       ui_job_eta(g,day_fish_cooldown(&g->day,who,true,true)));
}
