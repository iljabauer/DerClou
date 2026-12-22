#ifndef CLOU_REPLAY_EFFECTS_H
#define CLOU_REPLAY_EFFECTS_H

#include "job.h"

#if defined(__m68k__) || defined(REPLAY_EFFECTS_TEST)
#include "effects.h"
#include "followup.h"

// Use only for playback, never the editor's seek. plPlayerAction checks
// time clocks before dispatch, but guards and work can trip alarms after it.
static inline int replayTick(Job *job)
{
    const Crew *c = &job->crew;
    if (c->result != CREW_RUNNING) return jobTick(job);
    uint16_t flags = c->flags;
    uint32_t dispatched = c->alarmSecond;
    int result = jobTick(job);
    if (result == CREW_CAUGHT) effectsPlay(SFX_POLICE);
    else if (c->alarmSecond && ((flags & CREW_ALARM) || (c->flags & CREW_TIMECLOCK)))
    {
        // One attack per SDL reminder second (119, 239, ...), even at 32x.
        if (!dispatched || (c->ticks - 3 * dispatched) % 360 == 357)
            effectsPlay(SFX_ALARM);
    }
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
