#ifndef PIPBOY_H
#define PIPBOY_H

#include "db.h"

namespace fallout {

typedef enum PipboyOpenIntent {
    PIPBOY_OPEN_INTENT_UNSPECIFIED = 0,
    PIPBOY_OPEN_INTENT_REST = 1,
} PipboyOpenIntent;

int pipboyOpen(int intent);
// Gamepad list navigation: count and screen-space centers of the current
// tab's list buttons (quests, holodisks, rest options...).
int pipboyGetListButtonCount();
bool pipboyGetListButtonCenter(int index, int* x, int* y);
void pipboyInit();
void pipboyReset();
int pipboySave(File* stream);
int pipboyLoad(File* stream);

} // namespace fallout

#endif /* PIPBOY_H */
