#ifndef TOWN_JENKINS_H
#define TOWN_JENKINS_H

#include "core/city.h"
#include "render/walk.h"
#include <raylib.h>

/* HEX-339: Old Man Jenkins crawls down a street and holds up the traffic.
 * Only the picture changes. Everybody really walks on as if the street were
 * free, so jobs, wishes, rent and all random streams stay the same. Whoever
 * is held up is shown further back on his own trail and hurries along it
 * until he has caught up. Real streets are quiet, so a few strollers nearby
 * are shown joining the line as well, and hurry back afterwards. Dropping a
 * trail shows a figure where it really is: nobody can get stuck. Nothing
 * here is saved. */
enum {
    JENKINS_FIGURES = 24, // Shown on their own trail at the same time.
    JENKINS_TRAIL = 48,   // Corners on one trail.
    JENKINS_QUEUE = 4,    // A fifth in line makes him turn off.
    JENKINS_STRIPS = 6,   // Slices of the boat, each with its own depth.
    JENKINS_PUFFS = 8
};
#define JENKINS_SCALE 9.12f // His pixels per model unit at normal zoom.
typedef enum { JENKINS_AWAY, JENKINS_ARRIVING, JENKINS_DRIVING, JENKINS_LEAVING } JenkinsPhase;

// Coordinates are fractional grid cells, times are live ticks.
typedef struct {
    int who;        // Resident + 1, or zero for a fish.
    CityId fish;
    Vector2 at;     // Shown here, plus the sidestep.
    Vector2 trail[JENKINS_TRAIL]; // Corners ahead, nearest first.
    int corners;    // Except on an errand, the last one is the real position.
    Vector2 real;
    Cell cell;      // The real one. A change marks a corner.
    bool errand;    // On the way into the line and past him, not to the real position.
    Vector2 heading;
    float pace;     // Cells per tick on his real walk.
    float side;     // Sidestep across the street, positive to Jenkins' right.
    int lane;       // The sidestep he is taking: -1, 0 or 1.
    int place;      // In the queue from zero, or -1.
    int wait;       // Time spent in the queue.
    int rest;       // Before he sets off once the street is clear.
    bool held;      // Standing until a gap opens.
    bool left, uphill;
    Gait gait;
} JenkinsFigure;

typedef struct {
    JenkinsPhase phase;
    int ticks;      // In this phase.
    int next;       // Until he is due, then until the next look at the streets.
    int looks;      // Since he was due.
    unsigned random; // His own stream. No other roll may depend on him.
    Cell from, dir;
    int length;     // Cells he may use, counted from the first.
    float at, step; // Cells driven, and in the last tick.
    int stopped;    // Time he has braked for someone in front.
    int gap;        // Until the next one may pull out.
    bool passing;   // The line has lost its patience.
    int count;
    JenkinsFigure figures[JENKINS_FIGURES];
    float stride[RESIDENT_COUNT]; // Keeps the shown step after catching up, until he stands.
    struct { Vector2 at; int left; } puffs[JENKINS_PUFFS];
} Jenkins;

#endif
