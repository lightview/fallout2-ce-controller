"""Isolate actual movement entry points and RunToTile for a headless check."""
from pathlib import Path
import re
import sys


def function(source, name):
    match = re.search(r"^int " + name + r"\([^)]*\)\n\{", source, re.M)
    assert match, name
    end, depth = match.end(), 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[match.start():end]


prelude = r'''
#include <cassert>
#include <cstdio>
#include "animation.h"
#include "critter.h"
#include "perk_defs.h"
#include "cache.h"
namespace fallout {
static Object dude;
Object* gDude = &dude;
static bool sneaking;
static int silentRunning;
static int destination = 200;
static int walkCalls;
static int beginCalls;
static int endCalls;
static bool encumbered;
static const int ANIM_KIND_MOVE_TO_TILE = 1;
struct AnimationDescription {
    int kind;
    Object* owner;
    int tile, elevation, anim, actionPoints, delay;
    CacheEntry* artCacheKey;
};
static struct { AnimationDescription animations[8]; } gAnimationSequences[1];
static int gAnimationSequenceCurrentIndex;
static int gAnimationDescriptionCurrentIndex;
int _check_move(int*) { return destination; }
int _check_registry(Object*) { return 0; }
void _anim_cleanup() { }
bool critterIsEncumbered(Object*) { return encumbered; }
bool objectIsPartyMember(Object*) { return false; }
void reportOverloaded(Object*) { }
bool dudeHasState(int state) { assert(state == DUDE_STATE_SNEAKING); return sneaking; }
void dudeDisableState(int) { sneaking = false; }
int perkGetRank(Object* owner, int perk) {
    assert(owner == gDude && perk == PERK_SILENT_RUNNING);
    return silentRunning;
}
int buildFid(int, int, int, int, int) { return 0; }
bool artExists(int) { return true; }
int _anim_preload(Object*, int, CacheEntry**) { return 0; }
int reg_anim_begin(int) { beginCalls++; return 0; }
int reg_anim_end() { endCalls++; return 0; }
int animationRegisterMoveToTile(Object*, int, int, int, int) {
    walkCalls++;
    gAnimationSequences[0].animations[gAnimationDescriptionCurrentIndex++].anim = ANIM_WALK;
    return 0;
}
'''
checks = r'''
static void setup(bool sneak, int perk) {
    sneaking = sneak;
    silentRunning = perk;
    dude.fid = OBJ_TYPE_CRITTER << 24;
    dude.tile = 100;
    dude.elevation = 0;
    dude.data.critter.combat.results = 0;
    gAnimationDescriptionCurrentIndex = walkCalls = beginCalls = endCalls = 0;
    encumbered = false;
    destination = 200;
}
} // namespace fallout
int main() {
    using namespace fallout;
    setup(true, 0);
    assert(_dude_run(-1) == 0);
    assert(sneaking && gAnimationSequences[0].animations[0].anim == ANIM_WALK);
    setup(true, 1);
    assert(_dude_run(-1) == 0);
    assert(sneaking && gAnimationSequences[0].animations[0].anim == ANIM_RUNNING);
    setup(false, 0);
    assert(_dude_run(-1) == 0);
    assert(!sneaking && gAnimationSequences[0].animations[0].anim == ANIM_RUNNING);
    setup(true, 1);
    dude.data.critter.combat.results = DAM_CRIP_LEG_LEFT;
    _dude_run(-1);
    assert(sneaking && gAnimationSequences[0].animations[0].anim == ANIM_WALK);
    setup(true, 0);
    encumbered = true;
    _dude_run(-1);
    assert(sneaking && walkCalls == 1);
    setup(true, 0);
    destination = -1;
    assert(_dude_run(-1) == -1 && sneaking && beginCalls == 0);
    setup(true, 0);
    _dude_move(-1);
    _dude_move(-1); // The second click takes the native run path.
    assert(sneaking && gAnimationDescriptionCurrentIndex == 2);
    assert(gAnimationSequences[0].animations[0].anim == ANIM_WALK);
    assert(gAnimationSequences[0].animations[1].anim == ANIM_WALK);
    assert(beginCalls == 2 && endCalls == 2);
    puts("PASS: actual movement bodies; sneak walks, Silent Running runs, ordinary run, double click, cripple/weight/invalid destination preserved.");
}
'''
source = Path(sys.argv[1]).read_text()
Path(sys.argv[2]).write_text(prelude + function(source, "animationRegisterRunToTile")
                            + "\n" + function(source, "_dude_run")
                            + "\n" + function(source, "_dude_move") + checks)
