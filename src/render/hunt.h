#ifndef TOWN_HUNT_H
#define TOWN_HUNT_H

#include "game.h"
#include "render/net.h"

typedef struct {
    Vector2 ground, bell;
    float width, tilt, pulse;
    JellyColor color;
} FieldJelly;

typedef struct {
    Rectangle body, shape; // The shape includes what an outfit adds.
    Vector2 feet;
    JellyNet net;
    bool left;
} Hunter;

typedef struct {
    FieldJelly target;
    Hunter leader, partner;
    bool pair, caught;
    float contact, inside, release;
} FieldHunt;

typedef struct {
    float age, windup, strike, land, rest;
} HuntingPose;

Vector2 field_jelly_spot(const Game *g, int id);
FieldJelly field_swimmer(const Game *g, TownCamera camera, int id);
Vector2 fields_clearing(const Game *g, int index);
unsigned fields_taken(const Game *g);
void fields_restore(Game *g);
void fields_end(Game *g, const FirstDay *before);
bool fields_start(Game *g, int who, bool pair);
void fields_speed_change(Game *g);
HuntingPose hunting_pose(const Game *g, int slot, int who);
void rig_hunt(const RigData *rig, RigMatrix *pose, int who, HuntingPose movement);
FieldHunt field_hunt(const Game *g, const Art *art, TownCamera camera, int slot);

#endif
