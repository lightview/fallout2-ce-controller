"""Generate a harness from actual native animation pass/wrapper/compaction.

Usage: python tests/animation_speed_native_test.py src/animation.cc /tmp/animation-speed-native.cc
Link with animation_speed.cc and section GC. Art/world operations use doubles.
"""
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()

def function(signature):
    start = source.index(signature + '\n{')
    end = source.index('\n}\n', start) + 3
    return source[start:end]

prelude = r'''
#include "animation_speed.h"
#include "animation.h"
#include "art.h"
#include "object.h"
#include <cassert>
#include <cstdio>
#include <cstring>
namespace fallout {
constexpr int ANIMATION_SEQUENCE_LIST_CAPACITY = 32;
constexpr int ANIM_SEQ_0x20 = 0x20;
constexpr int ANIM_SAD_REVERSE = 1, ANIM_SAD_STRAIGHT = 2, ANIM_SAD_HIDE_ON_END = 0x40, ANIM_SAD_FOREVER = 0x80;
struct AnimationSequence { int flags = 0; };
struct AnimationSad {
    int flags = 0; Object* obj = nullptr; int fid = 1;
    unsigned int animationTimestamp = 1000, ticksPerFrame = 100;
    int animationSequenceIndex = 0, field_1C = 0, field_20 = 0;
};
static AnimationSequence gAnimationSequences[32];
static AnimationSad gAnimationSads[24];
static int gAnimationCurrentSad = 0;
static bool _anim_in_bk = false;
static unsigned int now = 1000;
static Object actor;
int gElevation = 0;
static int frames = 0, completions = 0, moves = 0, spatial = 0, hides = 0;
unsigned int getTicks() { return now; }
static int animationRunSequence(int) { return 0; }
static int _anim_set_continue(int, int) { completions++; return 0; }
static int _anim_hide(Object*, int) { hides++; return 0; }
static void _object_move(int index) {
    auto& sad = gAnimationSads[index];
    assert(actor.data.critter.combat.ap > 0);
    actor.tile++; actor.data.critter.combat.ap--; moves++;
    if (actor.data.critter.combat.ap == 0) { sad.field_20 = -1000; _anim_set_continue(0, 1); }
}
static void _object_straight_move(int index) { _object_move(index); }
bool scriptsExecSpatialProc(Object*, int, int) { spatial++; return true; }
void objectGetRect(Object*, Rect* out) { *out = {0, 0, 10, 10}; }
int objectSetFid(Object* obj, int fid, Rect*) { obj->fid = fid; return 0; }
int objectSetFrame(Object* obj, int frame, Rect*) { obj->frame = frame; return 0; }
int objectSetNextFrame(Object* obj, Rect*) { obj->frame = (obj->frame + 1) % 4; frames++; return 0; }
int objectSetPrevFrame(Object* obj, Rect*) { obj->frame--; frames++; return 0; }
int _obj_offset(Object*, int, int, Rect*) { return 0; }
void rectUnion(const Rect*, const Rect*, Rect*) { }
void tileWindowRefreshRect(Rect*, int) { }
Art* artLock(int, CacheEntry** handle) { *handle = nullptr; static Art art = {}; return &art; }
int artUnlock(CacheEntry*) { return 0; }
int artGetFrameCount(Art*) { return 4; }
int artGetFrameOffsets(Art*, int, int, int* x, int* y) { *x = *y = 0; return 0; }
int artGetRotationOffsets(Art*, int, int* x, int* y) { *x = *y = 0; return 0; }
static void _object_anim_compact();
static void prepare(int flags = 0, bool moving = false) {
    actor = {}; actor.fid = 1; actor.data.critter.combat.ap = 3;
    gAnimationSads[0] = {}; gAnimationSads[0].obj = &actor;
    gAnimationSads[0].flags = flags; gAnimationSads[0].field_1C = moving ? 3 : 0;
    gAnimationCurrentSad = 1; frames = completions = moves = spatial = hides = 0;
}
static void setSpeed(int speed) {
    animationSpeedQueueSelection(speed); animationSpeedApplyPending();
}
'''
ending = r'''
}
int main() {
    using namespace fallout;
    prepare(); now = 1080;
    _object_animate(); assert(frames == 0);
    for (unsigned int t = 1100; t <= 1400; t += 100) { now = t; _object_animate(); }
    assert(frames == 3 && completions == 1 && gAnimationCurrentSad == 0);
    setSpeed(5); prepare(ANIM_SAD_HIDE_ON_END); now = 1080;
    _object_animate(); assert(frames == 3 && completions == 1 && hides == 1 && gAnimationCurrentSad == 0);
    now = 1200; _object_animate(); assert(completions == 1); // No duplicate callback.
    prepare(ANIM_SAD_REVERSE); actor.frame = 3; now = 1080;
    _object_animate(); assert(frames == 3 && completions == 1 && actor.frame == 0);
    prepare(ANIM_SAD_FOREVER); now = 1100;
    _object_animate(); assert(frames == 5 && completions == 0); // Bounded catch-up, no skipped frames.
    prepare(); now = 2000;
    _object_animate(); assert(frames == 1); // No burst on returning from a long pause.
    prepare(0, true); now = 1060;
    _object_animate(); assert(moves == 3 && spatial == 3 && completions == 1 && actor.data.critter.combat.ap == 0);
    setSpeed(1); prepare(0, true); now = 1300;
    _object_animate(); assert(moves == 1 && actor.data.critter.combat.ap == 2);
    now = 1400; _object_animate(); now = 1500; _object_animate();
    assert(moves == 3 && spatial == 3 && completions == 1 && actor.data.critter.combat.ap == 0);
    assert(!_anim_in_bk);
    puts("native animation: original 1x, full forward/reverse frames, one completion, bounded catch-up and movement callbacks/AP OK");
}
'''
Path(sys.argv[2]).write_text(prelude + function('static bool animationTickPass()') + '\n'
                           + function('void _object_animate()') + '\n'
                           + function('static void _object_anim_compact()') + ending)
