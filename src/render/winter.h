#ifndef TOWN_RENDER_WINTER_H
#define TOWN_RENDER_WINTER_H

#include <raylib.h>
#include <stdbool.h>

/* What the winter event shows in the street (HEX-305). All zero is a town without
 * an event. The rules set the first fields and send Stan to his post; animate_steps()
 * then moves it all by a tick. Drawing only reads. The shooter itself is a town object, BOTTLE_SHOOTER. */
typedef enum { STAN_IDLE, STAN_WALK, STAN_CHEER, STAN_WISH, STAN_EAT, STAN_DENY, STAN_CLIPS } StanClip;

typedef struct {
    bool snow;
    bool visitor;     // Stan is in the street.
    Vector2 position; // His feet in cells, like Walker.position. Move him a little each tick.
    bool loading;     // The shooter pumps while a bottle is in the making.
    int due;          // Bottles still to fly. They wait until Stan is at his post.

    // Kept by the functions below.
    float flurry;                   // How thick the snow falls, 0 to 1.
    StanClip act, next;             // What he does while he stands, and right after it.
    int act_ticks, idle_ticks;
    int cut;                        // Ticks until a gesture that was broken off is gone.
    Vector2 last, step;             // Cells
    float stride, speed, weight;    // Frames of his walk, and how much of it shows.
    bool left, firing;              // Where he looks can be changed while he stands.
    bool guided, post_left, leaving; // He has a post, looks left there, or takes his leave.
    Vector2 post;
    Vector2 entrance;              // Usual walk to this post, even when Stan takes a shortcut.
    float faint;                    // From 0, solid, to 1 when he comes or goes.
    int stroke, flight;             // Frame of the shooter's clip, and ticks since the bottle left.
} Winter;

// From a shooter at rest to the bottle leaving it. One that is loading ends its pump
// first, which takes up to 29 ticks more.
enum { SHOT_TICKS = 60 };

void winter_step(Winter *w); // Called by animate_steps(), once a tick.
void stan_act(Winter *w, StanClip clip); // Once, then he stands again. Not while he walks.
// He walks to his post in a straight line. Unless he starts from where he is, he fades in there.
void stan_send(Winter *w, Vector2 from, Vector2 post, bool left);
bool stan_ready(const Winter *w);        // At his post, or without one.
void shooter_fire(Winter *w);
static inline bool shooter_launched(const Winter *w) { return w->flight == 1; } // For one tick.

#endif
