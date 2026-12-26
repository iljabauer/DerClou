#ifndef CLOU_REPLAY_EFFECTS_H
#define CLOU_REPLAY_EFFECTS_H

#include "job.h"

#if defined(__m68k__) || defined(REPLAY_EFFECTS_TEST)
#include "effects.h"
#include "followup.h"
#include "game.h"

// Keep the kiosk's work cues until the original effects pass (E4).
// Only completed work ticks count: an occupied target can cause a wait,
// and an action made redundant by a partner can be skipped entirely.
static inline void kioskSound(const Crew *crew, const uint32_t *before)
{
    for (unsigned i = 0; i < crew->job->burglars; ++i)
    {
        const CrewActor *actor = &crew->actors[i];
        if (actor->workTicks == before[i] ||
            (crew->job->fatigue && (crew->job->fatigue->ignored & (1u << i)))) continue;
        const CrewAction *a = &actor->action;
        if (actor->elapsed == 1 && a->type == CREW_USE) effectsPlay(SFX_TOOL);
        else if (actor->elapsed != a->ticks) continue;
        else if (a->type == CREW_TAKE || a->type == CREW_DROP) effectsPlay(SFX_LOOT);
        else if (a->target == 20032) effectsPlay(SFX_DOOR);
        else if (a->target == 20036 || a->target == 20039) effectsPlay(SFX_TILL);
        else continue;
        return; // the PCM channel plays one sample at a time
    }
}

// Use only for playback, never the editor's seek. plPlayerAction checks
// time clocks before dispatch, but guards and work can trip alarms after it.
static inline int replayTick(Job *job)
{
    const Crew *c = &job->crew;
    if (c->result != CREW_RUNNING) return jobTick(job);
    uint16_t flags = c->flags;
    uint32_t dispatched = c->alarmSecond;
    uint32_t work[CREW_BURGLARS];
    int kiosk = c->job->building == GAME_KIOSK;
    if (kiosk)
        for (unsigned i = 0; i < c->job->burglars; ++i) work[i] = c->actors[i].workTicks;
    int result = jobTick(job);
    if (result == CREW_CAUGHT) effectsPlay(SFX_POLICE);
    else if (c->alarmSecond && ((flags & CREW_ALARM) || (c->flags & CREW_TIMECLOCK)) &&
             (!dispatched || (c->ticks - 3 * dispatched) % 360 == 357))
    {
        // One attack per SDL reminder second (119, 239, ...), even at 32x.
        effectsPlay(SFX_ALARM);
    }
    else if (kiosk) kioskSound(c, work);
    return result;
}

static inline void replayCarEffect(const PoliceReport *report)
{
    // tcCalcCarEscape plays FLUCHT even when the chase ends in capture.
    if (report->headStart) effectsPlay(SFX_CAR);
}

static inline void replayStoryEffect(const NarrativeEvent *event)
{
    // tcDoneTerror: the Jaguar explodes between the two narration pages.
    if (event->kind == NARRATIVE_SAY && event->text == followupText("ST_17_OLD_1"))
        effectsPlay(SFX_BLAST);
}
#else
#define replayTick jobTick
#define replayCarEffect(report) ((void)0)
#define replayStoryEffect(event) ((void)0)
#endif

#endif
