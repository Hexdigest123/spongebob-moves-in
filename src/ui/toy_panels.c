#include "ui/toy_panels.h"
#include "ui/widgets.h"

void toy_panels_interrupt(ToyPanels *p, ToyQuests *q, Game *g)
{
    if (p->reader.row) toy_reader_close(&p->reader,q,g);
    else toy_menu_interrupt(&p->menu,q,g);
    p->down = TOY_DISCARD;
    g->pressed = false;
}

void toy_panels_close(ToyPanels *p, ToyQuests *q, Game *g)
{
    toy_panels_interrupt(p,q,g);
    *p = (ToyPanels){0};
}

void toy_panels_step(const ToyPanels *p, ToyQuests *q, ToyWorld *w, int64_t ticks, bool away)
{
    bool free_map = !away && !p->suspended && !p->menu.open && !p->reader.row;
    toy_quest_step(q,w,ticks,free_map);
}

static bool earlier(const ToyWorld *w)
{
    return w->priority || season_untold(w->day);
}

static ToyDispatch dispatch(ToyPanels *p, ToyQuests *q, const ToyWorld *w,
                            Game *g, const Art *art, ToyReadInput edges)
{
    // Keep a receipt, Listen and the exit controls usable until the player
    // leaves. Only the free map can open an exchange, including the timeout.
    if (!p->menu.open) {
        if (toy_reader_update(&p->reader,q,w,g,art,edges)) {
            if (p->menu.held.control) toy_menu_interrupt(&p->menu,q,g);
            return (ToyDispatch){.owner=TOY_READER_INPUT};
        }
        // A press on the entry button stays ours through a drag off the bar.
        if (p->down != TOY_MENU_INPUT &&
            !(edges.press && toy_menu_panel(&p->menu,q,w,g,art,false).control))
            return (ToyDispatch){.owner=TOY_MAP_INPUT};
    }
    ToyMenuInput input = {edges.press,edges.release,edges.key == KEY_ESCAPE};
    ToyReply reply = toy_menu_update(&p->menu,q,w,g,art,input);
    return (ToyDispatch){TOY_MENU_INPUT,reply};
}

ToyDispatch toy_panels_update(ToyPanels *p, ToyQuests *q, const ToyWorld *w,
                              Game *g, const Art *art, ToyFrame frame)
{
    toy_sync(q,w);
    g->pointer = viewport_pointer(frame.view,frame.pixel);
    bool resized = p->width && (p->width != frame.view.width || p->height != frame.view.height);
    p->width = frame.view.width;
    p->height = frame.view.height;
    bool hidden = !frame.focused || frame.view.scale <= 0 || w->covered;
    bool suspend = hidden || earlier(w);
    if (resized || suspend != p->suspended) toy_panels_interrupt(p,q,g);
    p->suspended = suspend;
    if (hidden) {
        p->down = TOY_DISCARD;
        return (ToyDispatch){0};
    }

    ToyReadInput edges = frame.edges;
    ToyDispatch result = suspend ? (ToyDispatch){.owner=TOY_OTHER_INPUT} :
                         dispatch(p,q,w,g,art,edges);
    if (edges.press) p->down = result.owner;
    else if (p->down != result.owner) p->down = TOY_DISCARD;
    if (edges.release) {
        // A modal can both open and close by key during one held map press.
        // Never forward the abandoned release, even back to the original map.
        if ((result.owner == TOY_MAP_INPUT || result.owner == TOY_OTHER_INPUT) &&
            p->down != result.owner) result.owner = TOY_DISCARD;
        p->down = TOY_DISCARD;
    }
    return result;
}

void toy_panels_draw(const ToyPanels *p, const ToyQuests *q, const ToyWorld *w,
                     const Game *g, const Art *art)
{
    if (p->suspended || w->covered || earlier(w)) return;
    if (p->reader.row) {
        toy_dialogue_panel(q,g,art,NULL,true);
        return;
    }
    if (!p->menu.open) {
        toy_objective(q,g,art);
        const char *hint = NULL;
        if (q->phase == TOY_TIMEOUT || q->phase == TOY_CAPTURED || (q->phase == TOY_ACTIVE && q->line))
            hint = q->quiet ? TextFormat("Conversation in %s",ui_countdown(q->quiet)) : "Conversation waiting";
        else if (q->phase == TOY_ACTIVE && q->goal == 2102 && !toy_orders_finished(q,NULL))
            hint = "Finish your orders before the chase.";
        if (hint) {
            Ui ui = {.game=g,.art=art,.draw=true};
            ui_plank(&ui,(Rectangle){342,532,596,68});
            ui_text(&ui,art->title,hint,(Vector2){640,565},30,UI_CREAM);
        }
    }
    toy_menu_panel(&p->menu,q,w,g,art,true);
}
