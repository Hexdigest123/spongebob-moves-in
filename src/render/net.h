#ifndef RENDER_NET_H
#define RENDER_NET_H

#include <raylib.h>

typedef struct { Color ink, skin, light; } HandColors;
typedef struct { Vector2 grip, rim; float z, turn; int who; HandColors hand; } JellyNet; // Zero is a bare hand.

void net_back(JellyNet net);
void net_front(JellyNet net);
void net_snag(JellyNet net, float caught, bool front);
Vector2 net_pocket(JellyNet net);
bool net_hit(JellyNet net, Vector2 point);

#endif
