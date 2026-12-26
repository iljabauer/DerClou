// Compare the cartridge's ROM data and playback with desktop/spots.py.
#include "mission.h"
#include "panel.h"
#include "password.h"
#define REPLAY_EFFECTS_TEST
#include "replay_effects.h"
#include <assert.h>
#include <stdio.h>

// Neither the unwired power panel nor a spotlight contact sounds an alarm.
void effectsPlay(Effect cue) { (void)cue; assert(0); }
void cueWC(void) { assert(0); }

void panelClear(void) { assert(0); }
void panelShow(void) { assert(0); }
unsigned short padRead(void) { assert(0); return 0; }
unsigned short nextFrame(void) { assert(0); return 0; }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
    assert(0);
}

enum { TATE = 509106, TUSSAUD = 509102, JUSTIN = 9840 };
static Job job;
static int trace;

static void inventory(void)
{
    unsigned buildings = 0, paths = 0, points = 0, live = 0, dangerous = 0;
    for (unsigned n = 0; n < buildingCount(); ++n)
    {
        const BuildingDef *b = buildingAt(n);
        assert(!buildingSpot(b, b->spotCount));
        if (!b->spotCount) continue;
        ++buildings;
        assert(jobInit(&job, &(JobPlan){.building = b->id}));
        for (unsigned i = 0; i < b->spotCount; ++i)
        {
            const BuildingSpot *s = buildingSpot(b, i);
            const BuildingFloor *f = buildingFloor(b, s->floor);
            ++paths;
            if (s->contact) ++dangerous;
            assert((f && buildingObjectIndex(f, s->controller) >= 0) ||
                   (!f && s->controller == 486257 && !s->contact));
            if (trace) printf("spot %u %u %u %u %u %u", b->id, s->controller,
                              s->contact ? f->id : 0, s->size, s->seconds, s->count);
            for (unsigned k = 0; k < s->count; ++k)
            {
                const BuildingPoint *p = buildingPoint(s, k);
                if (trace) printf(" %u %u", p->x, p->y);
                ++points;
            }
            if (trace) puts("");
            assert(!buildingPoint(s, s->count));
            if (!f || !s->count) { assert(!jobSpot(&job, i)); continue; }
            ++live;
            // Select each floor, then run a complete ping-pong and wrap.
            assert(jobInit(&job, &(JobPlan){.building = b->id}));
            job.crew.actors[0].area = f->id;
            unsigned end = (2 * s->count + 1) * s->seconds * 3;
            assert(jobStart(&job, 0, (CrewAction){CREW_WAIT,end,0,0}));
            unsigned k = 0;
            int direction = 1;
            for (unsigned t = 1; t <= end; ++t)
            {
                assert(jobTick(&job) == CREW_RUNNING);
                if (s->count > 1 && t % (3 * s->seconds) == 0)
                {
                    k += direction;
                    if (!k || k + 1 == s->count) direction = -direction;
                }
                assert(jobSpot(&job, i) == buildingPoint(s, k));
            }
        }
    }
    assert(buildings == 12 && paths == 115 && points == 220 && live == 109 && dangerous == 31);
}

static void boundaries(void)
{
    // At t=1 the moving 32px Tussaud lamp is still at (57,79).
    for (unsigned x = 2; x <= 26; ++x)
        for (unsigned y = 2; y <= 26; ++y)
        {
            assert(jobInit(&job, &(JobPlan){.building = TUSSAUD}));
            job.crew.actors[0].x = 57 + x;
            job.crew.actors[0].y = 79 + y;
            assert(jobStart(&job, 0, (CrewAction){CREW_WAIT,2,0,0}));
            assert(jobTick(&job) == CREW_RUNNING && jobTick(&job) == CREW_RUNNING);
            assert(!job.spotTouches[0] && jobTick(&job) == CREW_FINISHED);
            assert(job.spotTouches[0] == (x > 2 && x < 26 && y > 2 && y < 26));
            assert(jobTick(&job) == CREW_FINISHED && job.spotTouches[0] <= 1);
        }
    // Unsigned byte rollover on the stationary lamp, then reset on restart.
    assert(jobInit(&job, &(JobPlan){.building = TUSSAUD}));
    job.crew.actors[0].x = 143;
    job.crew.actors[0].y = 174;
    assert(jobStart(&job, 0, (CrewAction){CREW_WAIT,771,0,0}));
    for (unsigned t = 1; t <= 771; ++t)
        assert(jobTick(&job) == CREW_RUNNING && job.spotTouches[0] == (uint8_t)(t / 3));
    // In Profi the British Museum duplicate pair lights the floor but
    // lsGetAreaForSpot gives both an area ID of zero.
    assert(jobInit(&job, &(JobPlan){.building = 509013}));
    job.crew.actors[0].x = 50;
    job.crew.actors[0].y = 170;
    assert(jobStart(&job, 0, (CrewAction){CREW_WAIT,3,0,0}));
    for (unsigned t = 1; t <= 3; ++t) assert(jobTick(&job) == CREW_RUNNING);
    assert(jobSpot(&job, 0) && jobSpot(&job, 7) && !job.spotTouches[0]);

    // Synthetic daylight: PD.isItDark is captured from the starting area.
    assert(jobInit(&job, &(JobPlan){.building = TUSSAUD}));
    BuildingFloor day = *job.start;
    day.darkness = 0;
    job.start = &day;
    job.crew.actors[0].x = 143;
    job.crew.actors[0].y = 174;
    assert(jobStart(&job, 0, (CrewAction){CREW_WAIT,3,0,0}));
    for (unsigned t = 1; t <= 3; ++t) assert(jobTick(&job) == CREW_RUNNING);
    assert(jobSpot(&job, 3) && !job.spotTouches[0]);
}

static void floors(void)
{
    // Buckingham: the moving lamp on floor 1 is frozen after leaving the
    // floor. Only the burglar there should accumulate further exposure.
    CrewTrack tracks[] = {{.id = MARKET_MATT}, {.id = JUSTIN}};
    assert(jobInit(&job, &(JobPlan){.building = 509107, .tracks = tracks, .burglars = 2}));
    const BuildingFloor *upstairs = buildingFloor(job.building, 1);
    assert(upstairs && !jobSpot(&job, 13));
    job.crew.actors[1].area = upstairs->id;
    job.selected = 1;
    assert(jobStart(&job, 0, (CrewAction){CREW_WAIT,30,0,0}));
    for (unsigned t = 1; t <= 15; ++t) assert(jobTick(&job) == CREW_RUNNING);
    const BuildingSpot *s = buildingSpot(job.building, 13);
    const BuildingPoint *p = jobSpot(&job, 13);
    assert(p == buildingPoint(s, 1));
    job.selected = 0;
    for (unsigned i = 0; i < 2; ++i)
    {
        job.crew.actors[i].x = p->x + 5;
        job.crew.actors[i].y = p->y + 5;
    }
    for (unsigned t = 16; t <= 30; ++t) assert(jobTick(&job) == CREW_RUNNING);
    assert(jobSpot(&job, 13) == p && !job.spotTouches[0] && job.spotTouches[1] == 5);
    job.selected = 1;
    assert(jobTick(&job) == CREW_FINISHED && jobSpot(&job, 13) == buildingPoint(s, 0));
}

#define GO(dir,n) {CREW_GO,n,CREW_##dir,0}
static const CrewAction tate[] = {
    GO(LEFT,44), GO(DOWN,7), GO(LEFT,1), GO(DOWN,1), GO(LEFT,1), GO(DOWN,2), GO(LEFT,14),
    {CREW_WAIT,6,0,0}
};
static const CrewAction panel[] = {
    GO(RIGHT,6), GO(UP,3), GO(RIGHT,1), GO(UP,1), GO(RIGHT,11), GO(UP,37),
    {CREW_OPEN,24,540189,0}, {CREW_USE,114,540189,9520}, {CREW_USE,114,540189,9520},
    {CREW_WAIT,15,0,0}
};
static const CrewAction justin[] = {
    {CREW_WAIT,149,0,0}, GO(LEFT,2), GO(UP,3), GO(LEFT,1), GO(UP,1), GO(RIGHT,29),
    GO(UP,8), GO(RIGHT,1), GO(UP,17)
};

static void encode(CrewTrack *track, uint8_t *bytes, const CrewAction *actions, unsigned count)
{
    track->data = bytes;
    for (unsigned i = 0; i < count; ++i)
    {
        unsigned n = crewWrite(bytes + track->size, 128 - track->size, actions[i]);
        assert(n);
        track->size += n;
    }
}

static void frame(void)
{
    if (!trace) return;
    printf("frame %u %u %u %u %u", job.crew.ticks, job.plan.rng, job.practice[0].uses[4],
           job.spotTouches[0], job.spotTouches[1]);
    for (unsigned i = 0; i < job.building->spotCount; ++i) printf(" %u", job.spotPhase[i]);
    puts("");
}

static void replay(unsigned id, int mask)
{
    Campaign c;
    Mission m;
    PoliceReport report;
    uint8_t bytes[2][128];
    assert(campaignCheckpoint(&c, 1, 0, CAMPAIGN_LONDON, 0, 1));
    marketSet(&c.shop.owned, 15, 1);
    marketSet(&c.shop.stock, 15, 0);
    marketSet(&c.shop.owned, 9518, 1);
    marketSet(&c.shop.owned, 9520, 1);
    marketSet(&c.shop.owned, 9508, mask);
    marketContact(&c.contacts, JUSTIN)->flags |= MARKET_JOIN;
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_GIVE, .value = id});
    campaignOpening(&c, &(NarrativeEvent){.kind = NARRATIVE_EXACT, .value = id, .amount = 255});
    if (trace)
    {
        char code[PASSWORD_MAX+1];
        assert(passwordEncode(&c, code));
        printf("case %u %d %s\n", id, mask, code);
    }
    CampaignCrew crew = {id, {MARKET_MATT, JUSTIN}, JUSTIN, 15, 0};
    assert(missionPrepare(&m, &c, &crew));
    if (id == TATE) encode(&m.slots[0], bytes[0], tate, sizeof tate / sizeof *tate);
    else
    {
        encode(&m.slots[0], bytes[0], panel, sizeof panel / sizeof *panel);
        encode(&m.slots[1], bytes[1], justin, sizeof justin / sizeof *justin);
    }
    assert(jobInit(&job, &m.plan) && job.start->darkness == 255);
    assert(missionCommit(&m, &c, &job));
    frame();
    unsigned end = id == TATE ? 77 : 327;
    for (unsigned tick = 1; tick <= end; ++tick)
    {
        unsigned x = job.crew.actors[0].x, y = job.crew.actors[0].y;
        int result = replayTick(&job);
        frame();
        assert(result == (tick == end ? CREW_FINISHED : CREW_RUNNING));
        int off = id == TUSSAUD && tick >= 197 && tick < 311;
        if (id == TUSSAUD)
        {
            // Both uses take live work rolls and award electronics practice
            // on the first tick. Their recorded duration remains the minimum.
            assert(job.practice[0].uses[4] == (tick >= 84) + (tick >= 198));
            assert(!!(jobState(&job, 540189) & CREW_OFF) == off);
            for (unsigned i = 0; i < 6; ++i) assert((jobSpot(&job, i) == NULL) == off);
        }
        assert(job.spotTouches[0] == (id == TATE ? (tick >= 69) + (tick >= 72) : 0));
        assert(job.spotTouches[1] == (id == TUSSAUD && tick >= 312 ? tick / 3 - 103 : 0));
        if (trace && !(tick % 3))
        {
            const BuildingPoint *p = jobSpot(&job, id == TATE ? 5 : 0);
            printf("light %u %u %u %u %u %u %u %u\n", tick, x, y, p ? p->x : 0,
                   p ? p->y : 0, 1 + off, job.spotTouches[0], job.spotTouches[1]);
        }
    }
    assert(!job.skipped && !job.crew.flags);
    missionFinish(&m, &c, &job, &report);
    if (trace) printf("settled %u\n", c.rng);
    assert(!m.ready && report.escape == POLICE_ESCAPED && report.flags == POLICE_EMERGENCY);
    for (unsigned i = 0; i < 2; ++i)
    {
        const uint32_t *e = report.people[i].trail;
        assert(c.recognition[crew.people[i]-MARKET_MATT] == report.people[i].knownToPolice);
        int hit = i == (id == TUSSAUD);
        assert(e[POLICE_PHOTO] == (hit ? mask ? 170 : 255 : 0));
        if (hit)
        {
            assert(report.people[i].status && !campaignResident(&c, crew.people[i]));
            if (!trace)
                printf("D7: %u actor %u mask %d contacts %u photo %u recognition %u status %u confession %u\n",
                       id,crew.people[i],mask,job.spotTouches[i],e[POLICE_PHOTO],report.people[i].knownToPolice,
                       report.people[i].status,report.people[i].confessed);
        }
        if (hit) assert(e[POLICE_WALK] == 255 && e[POLICE_WAIT] == (id == TATE ? 346 : 6061));
        if (trace)
        {
            printf("evidence %u %u", crew.people[i], job.spotTouches[i]);
            for (unsigned k = 0; k < POLICE_TRAILS; ++k) printf(" %u", e[k]);
            puts("");
        }
    }
}

int main(int argc, char **argv)
{
    (void)argv;
    trace = argc > 1;
    inventory();
    boundaries();
    floors();
    for (int mask = 0; mask <= 1; ++mask)
    {
        replay(TATE, mask);
        replay(TUSSAUD, mask);
    }
    puts("Spotlights: 115 paths, 220 positions, 109 drawable, 31 contact-enabled; power and evidence passed");
    return 0;
}
