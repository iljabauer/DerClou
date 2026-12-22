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

static int story(void *ctx, const NarrativeEvent *event)
{
    unsigned *page = ctx;
    replayStoryEffect(event);
    assert(played == (*page ? SFX_BLAST : SFX_COUNT));
    ++*page;
    return 0;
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
    expect(19, SFX_TOOL);
    expect(111, SFX_DOOR);
    expect(120, SFX_DOOR);
    expect(129, SFX_DOOR);
    expect(167, SFX_TOOL);
    expect(211, SFX_TILL);
    expect(220, SFX_LOOT);
    expect(222, SFX_COUNT);
    assert(job.skipped == 1 && job.crew.result == CREW_FINISHED);
}

int main(void)
{
    kiosk();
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

    unsigned page = 0;
    FollowupView view = {story, &page, 0};
    assert(followupPlay(&(Campaign){0}, 40108032UL, &view) == 0 && page == 2);
    puts("Replay: kiosk tools, door, till, loot, siren, police, chase and Jaguar explosion passed");
    return 0;
}
