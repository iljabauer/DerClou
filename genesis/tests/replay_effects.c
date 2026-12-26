#define REPLAY_EFFECTS_TEST
#include "replay_effects.h"
#include "panel.h"
#include <assert.h>
#include <stdio.h>

static Job job;
static Effect played = SFX_COUNT;

void effectsPlay(Effect cue)
{
    assert(played == SFX_COUNT);
    played = cue;
}

void cueWC(void) { effectsPlay(SFX_WC); } // force the successful draw

void panelClear(void) {}
void panelShow(void) {}
void label(unsigned short x, unsigned short y, const char *s, unsigned short color)
{
    (void)x; (void)y; (void)s; (void)color;
}
unsigned short padRead(void) { return 0; }
unsigned short nextFrame(void) { return PAD_A; }

static void expect(unsigned tick, Effect cue)
{
    while (job.crew.ticks < tick)
    {
        assert(played == SFX_COUNT && job.crew.result == CREW_RUNNING);
        int result = replayTick(&job);
        assert(result == job.crew.result);
    }
    assert(played == cue);
    played = SFX_COUNT;
}

static uint8_t microphone(void *context, const CrewActor *actor)
{
    (void)context; (void)actor;
    return 0;
}

static int panel(void *context, Crew *crew, uint8_t slot)
{
    Job *j = context;
    CrewActor *actor = &crew->actors[slot];
    if (actor->elapsed != actor->action.ticks) return CREW_OK;
    if (!slot) return CREW_POWER_CUT;
    ++j->openedWC;
    return CREW_OK;
}

static void power(void)
{
    // Controlled work completions. A wired power cut trips after dispatch,
    // then the next tick's alarm must take precedence over a WC opening.
    uint8_t bytes[2][11];
    CrewTrack tracks[] = {{.id = MARKET_MATT, .data = bytes[0]}, {.id = 9840, .data = bytes[1]}};
    tracks[0].size = crewWrite(bytes[0], 11, (CrewAction){CREW_USE, 3, 440114, 9501});
    tracks[1].size = crewWrite(bytes[1], 11, (CrewAction){CREW_OPEN, 4, 100141, 0});
    CrewJob plan = {.tracks = tracks, .burglars = 2, .maxVolume = 255,
                    .policeSeconds = 240, .context = &job, .work = panel};
    assert(crewInit(&job.crew, &plan));
    expect(3, SFX_COUNT);
    assert(job.crew.flags == (CREW_ALARM | CREW_POWER) && !job.crew.alarmSecond);
    expect(4, SFX_ALARM);
    assert(job.openedWC == 1 && job.crew.alarmSecond == 1);
    expect(5, SFX_COUNT);
    assert(job.crew.result == CREW_FINISHED && !job.openedWC);
}

static void kiosk(void)
{
    // Justin works the door and register. A redundant second TAKE is silent.
    static const CrewAction actions[] = {
        {CREW_GO, 13, CREW_RIGHT, 0}, {CREW_GO, 5, CREW_UP, 0},
        {CREW_USE, 93, 20032, 9504}, {CREW_CLOSE, 9, 20032, 0}, {CREW_OPEN, 9, 20032, 0},
        {CREW_GO, 32, CREW_UP, 0}, {CREW_GO, 5, CREW_RIGHT, 0},
        {CREW_USE, 45, 20039, 9503}, {CREW_TAKE, 9, 20039, GAME_CASH},
        {CREW_TAKE, 9, 20039, GAME_CASH}
    };
    uint8_t bytes[128];
    CrewTrack tracks[] = {{.id = MARKET_MATT}, {.id = 9840, .data = bytes}};
    for (unsigned i = 0; i < sizeof actions / sizeof *actions; ++i)
    {
        unsigned size = tracks[1].size;
        unsigned n = crewWrite(bytes + size, sizeof bytes - size, actions[i]);
        assert(n);
        tracks[1].size += n;
    }
    JobPlan plan = {.building = GAME_KIOSK, .tracks = tracks, .burglars = 2,
                    .tools = (1UL << (9504 - MARKET_TOOL)) | (1UL << (9503 - MARKET_TOOL))};
    assert(jobInit(&job, &plan));
    expect(222, SFX_COUNT);
    assert(job.skipped == 1 && job.crew.result == CREW_FINISHED);
}

static void wc(void)
{
    // Pink Villa: place Matt facing the WC in the first room under test.
    // A duplicate OPEN, a CLOSE and an editor seek cannot request a sample.
    uint8_t bytes[21];
    CrewTrack track = {.id = MARKET_MATT, .data = bytes};
    for (unsigned i = 0; i < 3; ++i)
    {
        unsigned n = crewWrite(bytes + track.size, sizeof bytes - track.size,
            (CrewAction){i == 2 ? CREW_CLOSE : CREW_OPEN, 9, 100141, 0});
        assert(n == 7);
        track.size += n;
    }
    for (int live = 0; live <= 1; ++live)
    {
        assert(jobInit(&job, &(JobPlan){.building = 509004, .tracks = &track, .burglars = 1}));
        CrewActor *matt = job.crew.actors;
        matt->x = 303;
        matt->y = 190;
        matt->facing = CREW_DOWN;
        assert(jobWorkTicks(&job, 0, CREW_OPEN, 100141, 0));
        if (live) expect(9, SFX_WC);
        else for (int i = 0; i < 9; ++i) assert(jobTick(&job) == CREW_RUNNING);
        assert(job.openedWC == 1 && played == SFX_COUNT);
        while (job.crew.result == CREW_RUNNING)
        {
            replayTick(&job);
            assert(!job.openedWC && played == SFX_COUNT && job.crew.ticks < 32);
        }
        assert(!(jobState(&job, 100141) & CREW_OPENED));
    }
}

int main(void)
{
    wc();
    kiosk();
    // Isolate synthetic scheduler cases from the previous live job.
    assert(jobInit(&job, &(JobPlan){.building = GAME_KIOSK}));
    power();
    uint8_t bytes[3];
    assert(crewWrite(bytes, sizeof bytes, (CrewAction){CREW_WAIT, 900, 0, 0}) == 3);
    CrewTrack tracks[] = {{.id = 1, .data = bytes, .size = 3}, {.id = 2, .data = bytes, .size = 3}};
    CrewClock clock = {.period = 2};
    CrewJob plan = {.tracks = tracks, .burglars = 2, .clocks = &clock, .clockCount = 1,
                    .maxVolume = 255, .policeSeconds = 240};
    assert(crewInit(&job.crew, &plan));
    expect(6, SFX_ALARM);
    expect(363, SFX_ALARM);
    expect(723, SFX_ALARM);
    expect(726, SFX_POLICE);
    assert(replayTick(&job) == CREW_CAUGHT && played == SFX_COUNT);

    plan.clockCount = 0;
    plan.microLimit = microphone;
    assert(crewInit(&job.crew, &plan));
    expect(3, SFX_COUNT); // Microphone trips after this tick's dispatch check.
    assert(job.crew.flags & CREW_MICRO);
    expect(4, SFX_ALARM);

    plan.microLimit = 0;
    plan.maxVolume = 0; // Loudness triggers a silent alarm at second 5.
    assert(crewInit(&job.crew, &plan));
    expect(735, SFX_POLICE);

    plan.clockCount = 1;
    clock.period = 7; // Already dispatched quietly: only the reminders sound.
    plan.policeSeconds = 239;
    assert(crewInit(&job.crew, &plan));
    expect(372, SFX_ALARM);
    expect(732, SFX_POLICE); // Horn wins over the simultaneous reminder.

    replayCarEffect(&(PoliceReport){.escape = POLICE_ESCAPED}); // Tower / Starford
    assert(played == SFX_COUNT);
    replayCarEffect(&(PoliceReport){.headStart = 2000, .escape = POLICE_NOT_ESCAPED});
    assert(played == SFX_CAR);
    played = SFX_COUNT;

    puts("Replay: live WC, silent kiosk work, wired power, siren, reminders, police and chase passed");
    return 0;
}
