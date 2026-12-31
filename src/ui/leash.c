#include "ui/widgets.h"
#include "core/level.h"

#include <stddef.h>

const char *leash_title(int kind)
{
    return kind == LEASH_GARY ? "Walk Gary" : "Walk a jellyfish";
}

void leash_portrait(const Ui *ui, int kind, Vector2 center, float size, Color tint)
{
    if (kind == LEASH_GARY) {
        Rectangle box = {center.x-size/2,center.y-size/2,size,size};
        ui_image(ui,ui->art->gary_portrait,box,tint,true);
    } else {
        center.y -= size*.15f;
        draw_shaded_jelly(center,size*.73f,12,2,JELLY_PINK,1,tint.g/255.f);
    }
}

static const char *blocked(const Game *g)
{
    const FirstDay *d = &g->day;
    if (d->leash.kind == LEASH_GARY)
        return d->leash.ticks ? "SpongeBob is walking Gary" : "Collect Gary's walk reward first";
    if (d->leash.kind == LEASH_JELLY)
        return d->leash.ticks ? "SpongeBob is walking a jellyfish" : "Collect the jellyfish walk reward first";
    if (g->meals[SPONGEBOB].left) return "SpongeBob is eating";
    if (g->receiving[SPONGEBOB].left) return "SpongeBob is enjoying a gift";
    if (g->celebration_left[SPONGEBOB]) return "SpongeBob is blowing bubbles";
    if (d->visits[SPONGEBOB]) return "SpongeBob is visiting home";
    if (contest_member(d,SPONGEBOB)) return "Finish the grill contest first";
    if (season_task(d,SPONGEBOB)) return season_busy(g,SPONGEBOB);
    if (day_job(d,SPONGEBOB).phase == WORK_READY)
        return day_outfit_job(d,SPONGEBOB) >= 0 ? "Collect SpongeBob's reward first" : "Collect the dance reward first";
    int trip = day_trip(d,SPONGEBOB);
    if (trip >= 0) return d->trips[trip].ticks ? "SpongeBob is fishing" : "Collect the catch first";
    if (!ui_activity_available(g,SPONGEBOB)) return "SpongeBob is busy";
    return NULL;
}

void leash_panel(Ui *ui)
{
    const Game *g = ui->game;
    int kind = g->companion;
    if (!day_leash_unlocked(&g->day,kind)) return;
    const LeashJob *job = &g->day.leash;
    bool running = job->kind == kind && job->ticks;
    bool ready = job->kind == kind && !job->ticks;
    int speed = g->fast ? 20 : 1;
    int cooldown = (job->cooldown[kind-1]+speed-1)/speed;
    Rectangle panel = {268,151,744,430};
    ui_block(ui,panel);
    ui_panel(ui,panel);
    ui_plank(ui,(Rectangle){409,112,462,84});
    if (ui->draw) {
        Font f = ui->art->title;
        ui_text(ui,f,leash_title(kind),(Vector2){640,152},43,UI_CREAM);
        Rectangle card = {310,216,660,224};
        DrawRectangleRounded(card,.2f,12,UI_SEA);
        DrawRectangleRoundedLinesEx(card,.2f,12,3,UI_BARK);
        DrawCircleV((Vector2){428,328},91,UI_AQUA);
        DrawCircleV((Vector2){428,328},86,UI_CREAM);
        leash_portrait(ui,kind,(Vector2){428,328},143,WHITE);
        const char *line = ready ? "Walk complete!" : running ? "Out for a walk" : "Free town walk";
        ui_text(ui,f,line,(Vector2){739,257},35,ready ? UI_KELP : UI_CREAM);
        int ticks = running ? job->ticks : LEASH_TICKS;
        const char *time = ui_countdown((ticks+speed-1)/speed);
        ui_text(ui,f,TextFormat("%s %s at %dx",running ? "Time left:" : "Duration:",time,speed),
                (Vector2){739,302},26,UI_AQUA);
        ui_text(ui,f,TextFormat("+%d coins     +%d XP",leash_reward.coins,leash_reward.xp),
                (Vector2){739,350},30,UI_HONEY);
        if (running) {
            Rectangle bar = {557,391,364,15};
            DrawRectangleRounded(bar,1,8,UI_INK);
            bar.width *= 1-job->ticks/(float)LEASH_TICKS;
            if (bar.width > 0) DrawRectangleRounded(bar,1,8,UI_KELP);
        } else {
            const char *hint = kind == LEASH_GARY ? "SpongeBob waits for Gary." : "A stroll together, not a catch.";
            ui_text(ui,f,hint,(Vector2){739,399},ui_fit(f,hint,24,380),UI_CREAM);
        }
    }
    Rectangle button = {391,466,498,75};
    if (running) {
        ui_bar_button(ui,UI_BLUE,button,"Back to town",(Action){ACT_CLOSE,0},true);
    } else if (ready) {
        bool room = day_can_credit(&g->day,leash_reward);
        ui_bar_button(ui,UI_GREEN,button,room ? "Collect reward" : "Balance full",
                      (Action){ACT_LEASH_CLAIM,kind},room);
    } else {
        const char *reason = blocked(g);
        ui_activity_button(ui,UI_GREEN,button,reason ? reason : "Start walk",
                           (Action){ACT_LEASH_START,kind},!reason,cooldown);
    }
    ui_icon_button(ui,UI_CANCEL,GLYPH_NONE,(Vector2){987,167},76,NULL,(Action){ACT_CLOSE,0},true);
}
