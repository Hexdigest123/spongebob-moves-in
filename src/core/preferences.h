#ifndef PREFERENCES_H
#define PREFERENCES_H

/* Units.csv DID, or -1 for an unknown resident. */
int resident_unit(int who);

/* Relative ordinary wish odds before recipe unlocks. Zero excludes the food. */
unsigned preference_weight(int who, int food);

#endif
