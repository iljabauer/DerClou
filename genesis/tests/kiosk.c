// Host regression against the SDL plPlayer trace in SCRATCHPAD.md.
#include <assert.h>
#include <stdio.h>
#include "plan.h"

static const struct
{
    unsigned short action, count, ticks, x, y, state, loot;
} route[] = {
    {GO_RIGHT, 23, 23, 90, 174, LOCKED, 0},
    {GO_UP, 5, 28, 90, 164, LOCKED, 0},
    {OPEN_DOOR, 1, 73, 90, 164, INSIDE, 0},
    {GO_UP, 32, 105, 90, 100, INSIDE, 0},
    {GO_RIGHT, 5, 110, 100, 100, INSIDE, 0},
    {OPEN_TILL, 1, 140, 100, 100, REGISTER_OPEN, 0},
    {TAKE_CASH, 1, 149, 100, 100, REGISTER_OPEN, 190},
    {GO_LEFT, 5, 154, 90, 100, REGISTER_OPEN, 190},
    {GO_DOWN, 37, 191, 90, 174, REGISTER_OPEN, 190},
    {GO_LEFT, 23, 214, 44, 174, REGISTER_OPEN, 190},
};

static void check(const Burglar *actor, int i)
{
    assert(actor->ticks == route[i].ticks);
    assert(actor->x == route[i].x && actor->y == route[i].y);
    assert(actor->landscape == route[i].state && actor->loot == route[i].loot);
}

static void playback(const Plan *plan, int hz, int complete)
{
    Replay replay;
    replayStart(&replay);
    int step = 0, frames = 0;
    while (1)
    {
        ++frames;
        assert(frames < 4400);
        if (replayFrame(&replay, plan, hz)) break;
        if (step < 10 && replay.actor.ticks == route[step].ticks) check(&replay.actor, step++);
    }
    assert(step == (complete ? 10 : 7));
    assert(replay.actor.ticks == (complete ? 215 : 150));
    assert(frames == (replay.actor.ticks * hz + 2) / 3);
    assert(atCar(&replay.actor) == complete);
}

int main(void)
{
    Plan plan;
    planReset(&plan);
    assert(plan.end.x == 44 && plan.end.y == 174);
    assert(!planRecord(&plan, OPEN_DOOR));
    for (int i = 0; i < 10; ++i)
    {
        for (int n = 0; n < route[i].count; ++n) assert(planRecord(&plan, route[i].action));
        if (i == 1) assert(!planRecord(&plan, GO_UP));
        if (i == 6) playback(&plan, 60, 0);
        check(&plan.end, i);
    }
    unsigned char data[sizeof(plan.actions) + 1];
    unsigned short size = planPack(&plan, data, sizeof(data));
    assert(size == 12 && !planPack(&plan, data, size - 1));
    planReset(&plan);
    assert(planUnpack(&plan, data, size));
    check(&plan.end, 9);
    data[size - 1] = OPEN_DOOR;
    assert(!planUnpack(&plan, data, size));
    assert(!planUnpack(&plan, data, 0));
    playback(&plan, 50, 1);
    playback(&plan, 60, 1);
    for (int i = 9; i >= 0; --i)
    {
        for (int n = 0; n < route[i].count; ++n) planUndo(&plan);
        if (i) check(&plan.end, i - 1);
    }
    assert(!plan.count && !plan.end.ticks);
    for (unsigned i = 0; i < sizeof(plan.actions); ++i)
        assert(planRecord(&plan, i & 1 ? GO_LEFT : GO_RIGHT));
    assert(!planRecord(&plan, GO_RIGHT));
    assert(planPack(&plan, data, sizeof(data)) == sizeof(data));
    planReset(&plan);
    assert(planUnpack(&plan, data, sizeof(data)));
    data[sizeof(data)-1] |= 8;
    assert(!planUnpack(&plan, data, sizeof(data)));
    assert(plan.count == sizeof(plan.actions));
    puts("SDL kiosk trace matched at 50/60 Hz; escape, collision, undo, capacity and plan codec passed");
}
