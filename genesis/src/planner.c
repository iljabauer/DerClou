// Live editing of one handler against the other handlers' recorded streams.
#include "planner.h"
#include "editor.h"
#include "mission.h"
#include "panel.h"
#include "replay_effects.h"
#include "investigate_data.h" // surveyItems: same German names as the floor map
#include "karate_text.h"
#ifdef __m68k__
#include "audio.h"
#include "investigate.h"
#else
#define audioPlay(track) ((void)0)
#endif

static Editor editor;
// Only immutable ROM pointers survive in editor. Never retain a Mission,
// preview, campaign pointer, or RNG state across visits.
static struct {
    CampaignCrew crew;
    uint32_t tools;
    uint8_t slot;
} draft;
#ifdef __m68k__
_Static_assert(sizeof editor + sizeof draft <= 8192, "one session plan");
#endif

const CampaignCrew *plannerCrew(void)
{
    return draft.crew.building ? &draft.crew : 0;
}

enum { READY, SEEK, STUCK, REVIEW, PLAY };
enum { NO_MENU, COMMAND_MENU, CHOICE_MENU, ESCAPE_MENU, RADIO_MENU, DISCARD_MENU, CLEAR_MENU, WAIT_MENU, COMMIT_MENU };
enum { SWITCH, WAIT, SEND, RECEIVE, CLOSE, DROP, CLEAR, COMMANDS };
static const uint16_t waits[] = {1, 3, 15, 30, 90, 180, 540};
static const char *const durations[] = {"1/3 Sek.", "1 Sek.", "5 Sek.", "10 Sek.", "30 Sek.", "1 Min.", "3 Min."};

typedef struct
{
    const JobPlan *config;
    Job *job;
    const char *message;
    CrewAction suggested, choice;
    uint32_t musicTick, cursor, actionStart;
    uint16_t phase, waitTicks, adjusted;
    uint8_t slot, editSlot, mode, menu, command, peer, wait, other, noise;
    uint8_t actionIndex, actionCount, releaseDirection, unfinished;
    uint8_t warningFrames, speaker, exhausted, pendingFatigue, pendingInjury;
} Planner;

static int editable(const Planner *p, unsigned slot)
{
    return !p->config->tracks || !p->config->tracks[slot].size;
}

static unsigned cycle(unsigned n, unsigned count, int left)
{
    if (left) return n ? n - 1 : count - 1;
    return n + 1 == count ? 0 : n + 1;
}

static uint8_t partner(const Planner *p, unsigned from, int left, int writable)
{
    for (unsigned i = 0; i < editor.burglars; ++i)
    {
        from = cycle(from, editor.burglars, left);
        if (from != p->slot && (!writable || editable(p, from))) return (uint8_t)from;
    }
    return p->slot;
}

// jobInit owns its descriptors. Guards stay in the suffix, unmodified by
// editorTracks. The editor normally expects Matt live; allow a fixed lead too.
static void bind(Planner *p)
{
    editorTracks(&editor, p->job->tracks);
    if (!editable(p, 0))
    {
        p->job->tracks[0].data = p->config->tracks[0].data;
        p->job->tracks[0].size = p->config->tracks[0].size;
    }
}

static void live(Planner *p)
{
    CrewTrack *track = p->job->tracks + p->slot;
    track->size = 0;
    track->data = 0;
    p->job->crew.actors[p->slot].next = 0;
}

// Reset selection after movement, work, undo or a track change. Browsing
// actions works on a copy, so cancellation preserves the X/Y selection.
static void ready(Planner *p)
{
    p->mode = READY;
    if (!jobSuggest(p->job, p->slot, &p->suggested)) p->suggested.type = 0;
}

static int restart(Planner *p, int mode)
{
    JobPlan plan = *p->config;
    plan.preview = mode != PLAY;
    bind(p);
    plan.tracks = p->job->tracks;
    if (mode != PLAY)
    {
        plan.rng = 0;
        plan.randomBelow = 0;
    }
    if (!jobInit(p->job, &plan)) return 0;
    p->job->selected = p->slot;
    if (mode == PLAY)
    {
        p->mode = PLAY;
        // plPlayer measures the longest burglar track, excluding guards.
        // plPlayerAction switches on the first tick strictly beyond 20%.
        int final = plan.building == CAMPAIGN_STARFORD;
        uint32_t longest = 0;
        for (unsigned i = 0; i < editor.burglars; ++i)
            if (editor.actors[i].ticks > longest) longest = editor.actors[i].ticks;
        p->musicTick = final ? 0 : longest / 5 + 1;
        audioPlay(final ? MUSIC_FINAL : MUSIC_BRUCH1);
    }
    else if (mode == REVIEW) p->mode = REVIEW;
    else if (!editable(p, p->slot)) p->mode = STUCK;
    else if (p->job->tracks[p->slot].size) p->mode = SEEK;
    else ready(p);
    p->menu = 0;
    p->warningFrames = 0;
    p->pendingFatigue = p->pendingInjury = 0;
    p->phase = 0;
    p->message = 0;
    return 1;
}

// A fixed lead is bound directly in bind(), outside the editor pool.
static uint32_t trackTicks(Planner *p, unsigned slot)
{
    if (slot || editable(p, 0)) return editor.actors[slot].ticks;
    return editorActionAt(p->job->tracks, UINT32_MAX, &p->suggested);
}

// Remember a complete preview across review seeks. Do not fast-forward a
// long or stalled track just to open the question. The live test is final.
static int previewEnded(const Job *j)
{
    for (unsigned i = 0; i < j->plan.burglars; ++i)
    {
        const CrewActor *a = j->crew.actors + i;
        if (!a->ended && (a->next < j->tracks[i].size || a->elapsed < a->action.ticks)) return 0;
    }
    return 1;
}

// Review scrolls the recorded actions, even if a missed signal or an
// early arrest prevents the simulated team from completing the plan.
// The simulation always uses the selected burglar's floor from tick zero.
static int review(Planner *p, unsigned keys)
{
    Job *j = p->job;
    unsigned slot = p->slot;
    uint32_t tick = p->cursor;
    if (p->mode != REVIEW)
    {
        p->editSlot = slot;
        p->unfinished = p->mode == READY && previewEnded(j) && !jobAtCar(j);
        tick = 0;
    }
    else if (keys & PAD_B)
    {
        p->slot = p->editSlot;
        return restart(p, READY);
    }
    else if (keys == PAD_START)
    {
        if (previewEnded(j)) p->unfinished = !jobAtCar(j);
        p->menu = COMMIT_MENU;
        return 1;
    }
    else if (keys & PAD_A) p->slot = cycle(slot, editor.burglars, 0);
    else if (keys & PAD_C) tick = 0;
    else if (keys & PAD_Z) tick = trackTicks(p, slot);
    else if (keys & PAD_X)
    {
        tick = p->actionStart;
        if (tick && tick == p->cursor)
            tick = editorActionAt(j->tracks + slot, tick - 1, &p->choice);
    }
    else if (keys & PAD_Y)
    {
        if (p->choice.type) tick = p->actionStart + p->choice.ticks;
    }
    else if (keys & (PAD_LEFT | PAD_UP))
    {
        unsigned step = keys & PAD_LEFT ? 1 : 3;
        tick = tick > step ? tick - step : 0;
    }
    else if (keys & (PAD_RIGHT | PAD_DOWN))
    {
        unsigned step = keys & PAD_RIGHT ? 1 : 3;
        if (tick <= UINT32_MAX - step) tick += step;
    }
    int reset = p->mode != REVIEW || slot != p->slot;
    if ((reset || tick < j->crew.ticks) && !restart(p, REVIEW)) return 0;
    for (unsigned n = 0; n < 16 && j->crew.ticks < tick; ++n)
        if (jobTick(j) != CREW_RUNNING) break;
    if (j->crew.result != CREW_RUNNING && tick > j->crew.ticks)
    {
        uint32_t limit = j->crew.ticks;
        for (unsigned i = 0; i < editor.burglars; ++i)
        {
            uint32_t end = trackTicks(p, i);
            if (end > limit) limit = end;
        }
        if (tick > limit) tick = limit;
    }
    if (reset || tick < p->actionStart || (p->choice.type && tick - p->actionStart >= p->choice.ticks))
        p->actionStart = editorActionAt(j->tracks + p->slot, tick, &p->choice);
    p->cursor = tick;
    return 1;
}

// Run a bounded slice each frame, never blocking input on a missed radio cue.
// Stop *before* the terminal tick so jobStart can continue the selected track.
static void seek(Planner *p)
{
    Job *j = p->job;
    CrewActor *a = &j->crew.actors[p->slot];
    for (unsigned n = 0; n < 16; ++n)
    {
        if (jobTick(j) != CREW_RUNNING || a->ended)
        {
            p->mode = STUCK;
            p->message = "Plan gescheitert. B zur" UE "ck.";
            return;
        }
        if (a->next == j->tracks[p->slot].size && a->elapsed == a->action.ticks)
        {
            live(p);
            ready(p);
            return;
        }
        if (a->action.type == CREW_WAIT_SIGNAL && !a->elapsed)
            for (unsigned i = 0; i < editor.burglars; ++i)
                if (a->action.target == j->tracks[i].id && j->crew.actors[i].ended)
                {
                    p->mode = STUCK;
                    p->message = "Signal fehlt. Partner wechseln!";
                    return;
                }
    }
}

static void record(Planner *p, CrewAction a)
{
    Job *j = p->job;
    if (p->mode != READY || !editable(p, p->slot)) return;
    if (a.type == CREW_GO && !jobCanMove(j, p->slot, a.target))
    {
        p->message = "Weg versperrt";
        return;
    }
    uint16_t used = editor.used;
    if (!editorAppend(&editor, p->slot, a)) { p->message = "Plan voll oder ung" UE "ltig"; return; }
    if (!jobStart(j, p->slot, a))
    {
        editorUndo(&editor, p->slot); // GO input is always exactly one step
        p->message = "Nicht m" OE "glich";
        return;
    }
    // Inserting a record can move later editable streams. The byte offsets of
    // their playback cursors stay valid. A longer GO run moves nothing.
    if (editor.used != used && p->slot + 1 < editor.burglars) { bind(p); live(p); }
    p->mode = SEEK;
    p->message = 0;
}

// Close only the selected object, or put the first carried loot type
// in an empty bag. A can pick up a bag again, including with another burglar.
static int extra(const Planner *p, CrewAction *a)
{
    Job *j = p->job;
    if (p->command == CLOSE)
    {
        uint32_t id = p->suggested.target;
        uint16_t ticks = p->suggested.type ? jobWorkTicks(j, p->slot, CREW_CLOSE, id, 0) : 0;
        if (ticks) { *a = (CrewAction){CREW_CLOSE, ticks, id, 0}; return 1; }
    }
    else for (unsigned i = 0; i < JOB_BAGS; ++i)
    {
        if (j->bags[i].loot || j->bags[i].busy) continue;
        for (unsigned n = 0; n < j->building->floorCount; ++n)
        {
            const BuildingFloor *f = buildingFloor(j->building, n);
            for (unsigned k = 0; k < f->linkCount; ++k)
            {
                if (j->owner[f->firstLink - j->start->firstLink + k] != p->slot + 1) continue;
                uint32_t loot = buildingLink(f, k)->target;
                uint16_t ticks = jobWorkTicks(j, p->slot, CREW_DROP, JOB_FIRST_BAG + i, loot);
                if (ticks) { *a = (CrewAction){CREW_DROP, ticks, JOB_FIRST_BAG + i, loot}; return 1; }
            }
        }
        break;
    }
    return 0;
}

// Drop all carried links of the selected type into one bag. Cycle by ID
// so two cash links only produce a single choice.
static void cycleLoot(Planner *p, int left)
{
    CrewAction *a = &p->choice;
    const Job *j = p->job;
    uint16_t best = MARKET_LOOTS, next = a->param;
    for (unsigned n = 0; n < j->building->floorCount; ++n)
    {
        const BuildingFloor *f = buildingFloor(j->building, n);
        for (unsigned k = 0; k < f->linkCount; ++k)
        {
            const BuildingLink *l = buildingLink(f, k);
            if (l->kind != BUILDING_LOOT || l->target == a->param) continue;
            if (j->owner[f->firstLink - j->start->firstLink + k] != p->slot + 1) continue;
            int delta = (int)l->target - (int)a->param;
            if (left) delta = -delta;
            if (delta < 0) delta += MARKET_LOOTS;
            if (delta < best && jobWorkTicks(j, p->slot, a->type, a->target, l->target))
            {
                best = delta;
                next = l->target;
            }
        }
    }
    a->param = next;
}

static void chooseAction(Planner *p, unsigned pressed)
{
    if (p->menu != CHOICE_MENU)
    {
        if (!p->suggested.type) { p->message = "Stell dich direkt vor das Ziel."; return; }
        p->message = 0;
        p->menu = CHOICE_MENU;
        p->actionIndex = 0;
        p->actionCount = 1;
        while (jobActionAt(p->job, p->slot, p->suggested.target, p->actionCount, &p->choice, 0))
            ++p->actionCount;
    }
    else if (pressed & (PAD_B | PAD_C)) { p->menu = NO_MENU; return; }
    else if (pressed & (PAD_LEFT | PAD_RIGHT | PAD_UP | PAD_DOWN))
        p->actionIndex = cycle(p->actionIndex, p->actionCount, pressed & (PAD_LEFT | PAD_UP));
    else if (pressed & PAD_A)
    {
        p->menu = NO_MENU;
        record(p, p->choice);
        return;
    }
    jobActionAt(p->job, p->slot, p->suggested.target, p->actionIndex, &p->choice, &p->noise);
}

// Zero selects the team. In a pair plPlayer addresses the other burglar
// relative to the camera. Larger crews always choose from everyone but Matt.
static unsigned recipient(const Planner *p)
{
    return p->peer && editor.burglars == 2 ? !p->slot : p->peer;
}

static void radio(Planner *p, unsigned keys)
{
    unsigned count = p->peer ? CALL_COUNT - CALL_HURRY : CALL_HURRY;
    if (keys & (PAD_B | PAD_C | PAD_START)) p->menu = NO_MENU;
    else if (keys & (PAD_LEFT | PAD_RIGHT))
    {
        p->peer = cycle(p->peer, editor.burglars, keys & PAD_LEFT);
        p->command = 0;
    }
    else if (keys & (PAD_UP | PAD_DOWN))
        p->command = cycle(p->command, count + 1, keys & PAD_UP);
    else if (keys & PAD_A)
    {
        if (p->command < count)
            lookoutCall(&p->job->lookout, &p->job->crew,
                        (p->peer ? CALL_HURRY : CALL_PRAISE) + p->command, recipient(p));
        p->menu = NO_MENU;
    }
}

static int command(Planner *p, unsigned keys)
{
    int left = keys & PAD_LEFT;
    if (keys & (PAD_C | PAD_B)) p->menu = 0;
    else if (keys & (PAD_UP | PAD_DOWN))
    {
        p->command = (uint8_t)cycle(p->command, COMMANDS, keys & PAD_UP);
        if (p->command == DROP && (p->mode != READY || !extra(p, &p->choice))) p->choice.type = 0;
    }
    else if (keys & (PAD_LEFT | PAD_RIGHT))
    {
        if (p->command == SWITCH) p->other = partner(p, p->other, left, 1);
        if (p->command == WAIT)
        {
            p->wait = (uint8_t)cycle(p->wait, sizeof waits / sizeof *waits, left);
            p->waitTicks = waits[p->wait];
        }
        if (p->command == DROP && p->choice.type) cycleLoot(p, left);
        if (p->command == SEND || p->command == RECEIVE) p->peer = partner(p, p->peer, left, 0);
    }
    else if (p->command == WAIT && p->mode == READY && (keys & PAD_Z))
    {
        p->menu = WAIT_MENU;
        p->adjusted = p->waitTicks;
    }
    else if (keys & PAD_A)
    {
        p->menu = 0;
        if (p->command == SWITCH)
        {
            if (p->other == p->slot) return 1;
            p->slot = p->other;
            return restart(p, READY);
        }
        if (p->command == CLEAR && editable(p, p->slot))
        {
            if (plannerCrew() && editor.actors[p->slot].size) { p->menu = CLEAR_MENU; return 1; }
            editorBacktrack(&editor, p->slot, 0);
            return restart(p, READY);
        }
        if (p->mode != READY) return 1;
        CrewAction a;
        if (p->command == WAIT) a = (CrewAction){CREW_WAIT, p->waitTicks, 0, 0};
        else if (p->command == SEND || p->command == RECEIVE)
        {
            if (p->peer == p->slot || !p->job->lookout.radio)
            {
                p->message = "Partner und Funkger" AE "t n" OE "tig";
                return 1;
            }
            int send = p->command == SEND;
            a = (CrewAction){send ? CREW_SIGNAL : CREW_WAIT_SIGNAL,
                             send ? CREW_RADIO_TICKS : 1, editor.actors[p->peer].id, 0};
        }
        else if (p->command == DROP && p->choice.type) a = p->choice;
        else if (!extra(p, &a)) { p->message = "Nicht m" OE "glich"; return 1; }
        record(p, a);
    }
    return 1;
}

static void adjustWait(Planner *p, unsigned keys)
{
    if (keys & (PAD_B | PAD_C)) p->menu = COMMAND_MENU;
    else if (keys & PAD_A)
    {
        p->waitTicks = p->adjusted;
        p->menu = NO_MENU;
        record(p, (CrewAction){CREW_WAIT, p->waitTicks, 0, 0});
    }
    else
    {
        unsigned step = keys & (PAD_LEFT | PAD_RIGHT) ? 1 : 3;
        if (keys & (PAD_LEFT | PAD_DOWN))
            p->adjusted = p->adjusted > step ? p->adjusted - step : 1;
        else if (keys & (PAD_RIGHT | PAD_UP))
            p->adjusted = p->adjusted <= UINT16_MAX - step ? p->adjusted + step : UINT16_MAX;
    }
}

static void number(unsigned short x, unsigned short y, uint32_t value)
{
    char text[11];
    unsigned n = 10;
    text[n] = 0;
    do { text[--n] = (char)('0' + value % 10); value /= 10; } while (value);
    label(x, y, text + n, PAPER);
}

// Right-align minutes:seconds, including plans longer than 99 minutes.
static void timeLabel(unsigned short y, uint32_t seconds, int plus)
{
    char text[13];
    unsigned n = sizeof text - 1, s = seconds % 60;
    uint32_t minutes = seconds / 60;
    text[n] = 0;
    text[--n] = (char)('0' + s % 10);
    text[--n] = (char)('0' + s / 10);
    text[--n] = ':';
    do { text[--n] = (char)('0' + minutes % 10); minutes /= 10; } while (minutes);
    if (seconds < 600) text[--n] = '0';
    if (plus) text[--n] = '+';
    label(40 - sizeof text + n, y, text + n, PAPER);
}

static unsigned short shortName(unsigned short x, unsigned short y, const char *s)
{
    char text[18];
    unsigned n = 0;
    while (s[n] && n < 17) { text[n] = s[n]; ++n; }
    if (s[n]) text[n - 1] = '.';
    text[n] = 0;
    label(x, y, text, PAPER);
    return x + n;
}

static const char *facing(unsigned direction)
{
    switch (direction)
    {
        case CREW_LEFT: return "links";
        case CREW_RIGHT: return "rechts";
        case CREW_UP: return "oben";
        default: return "unten";
    }
}

static void actionLine(const Planner *p)
{
    const Job *j = p->job;
    const CrewActor *actor = &j->crew.actors[p->slot];
    int preview = p->mode == READY;
    int timeline = p->mode == REVIEW;
    const CrewAction *a = timeline ? &p->choice : preview ? &p->suggested : &actor->action;
    if (!preview && !timeline && actor->ended) { label(1, 3, "Spur beendet", PAPER); return; }
    if (!a->type)
    {
        if (preview) hudHint(1, 3, "A:", "Keine Aktion in Reichweite");
        else label(1, 3, "Bereit", PAPER);
        return;
    }
    if (a->type == CREW_SIGNAL || a->type == CREW_WAIT_SIGNAL)
    {
        label(1, 3, a->type == CREW_SIGNAL ? "Funkt an" : !timeline && actor->elapsed ? "Signal von" : "Wartet auf Funk von", GOLD);
        for (unsigned i = 0; i < editor.burglars; ++i)
            if (j->tracks[i].id == a->target) shortName(21, 3, j->plan.people[i]->name);
        return; // A missed signal has no finite countdown.
    }
    const char *verb, *detail = 0;
    switch (a->type)
    {
        case CREW_GO: verb = "Geht nach"; detail = facing(a->target); break;
        case CREW_WAIT: verb = "Wartet"; break;
        case CREW_OPEN: verb = preview ? "Ziel " OE "ffnen" : OE "ffnet"; break;
        case CREW_CLOSE: verb = preview ? "Ziel schliessen" : "Schliesst"; break;
        case CREW_TAKE: case CREW_DROP:
        {
            const MarketLoot *loot = marketLoot((uint16_t)a->param);
            verb = a->type == CREW_DROP ? "Legt ab" : preview ? "nehmen" : "Nimmt";
            detail = loot ? loot->name : "Beute";
            break;
        }
        case CREW_USE: // Tool, source floor, or zero (window).
            if (a->param - MARKET_TOOL < MARKET_TOOLS)
            {
                verb = preview ? "einsetzen" : "Benutzt";
                detail = marketTool((uint16_t)a->param)->name;
            }
            else if (a->param) verb = preview ? "Treppe benutzen" : "Benutzt die Treppe";
            else verb = preview ? "Durchs Fenster klettern" : "Klettert durchs Fenster";
            break;
        default: return;
    }
    if (preview)
    {
        hudHint(1, 3, "A:", "");
        unsigned short x = detail ? shortName(4, 3, detail) + 1 : 4;
        label(x, 3, verb, GOLD);
    }
    else
    {
        label(1, 3, verb, GOLD);
        if (detail) shortName(14, 3, detail);
    }
    if (!timeline) timeLabel(3, (a->ticks - (preview ? 0 : actor->elapsed) + 2UL) / 3, preview);
}

static void timeline(const Planner *p)
{
    const Crew *crew = &p->job->crew;
    label(1, 2, "Plan ab", GOLD);
    number(9, 2, p->actionStart);
    if (p->choice.type)
    {
        label(20, 2, "Dauer", GOLD);
        number(26, 2, p->choice.ticks);
        label(32, 2, "Ticks", PAPER);
        actionLine(p);
    }
    else label(1, 3, p->actionStart ? "Spurende" : "Leere Spur", PAPER);
    label(1, 4, "Ziel", GOLD);
    number(6, 4, p->cursor);
    label(17, 4, "Ist", GOLD);
    number(21, 4, crew->ticks);
    if (crew->result == CREW_CAUGHT) label(31, 4, "Gefasst!", GOLD);
    else if (crew->result == CREW_FINISHED) label(31, 4, "Ende", PAPER);
    else if (crew->ticks < p->cursor) label(31, 4, "Suche...", PAPER);
    hudHint(1, 5, "<>", " Tick");
    hudHint(19, 5, "^v", " Sek.");
    hudHint(28, 5, "X/Y", " Aktion");
    hudHint(1, 6, "A", " Spur");
    hudHint(12, 6, "C", " Anfang");
    hudHint(25, 6, "Z", " Spurende");
    hudHint(1, 7, "B", " Bearbeiten");
    hudHint(22, 7, "S", " Einbruch");
}

static void waitDuration(const Planner *p)
{
    uint16_t ticks = p->menu == WAIT_MENU ? p->adjusted : p->waitTicks;
    if (ticks == waits[p->wait]) label(20, 2, durations[p->wait], PAPER);
    else
    {
        number(20, 2, ticks / 3);
        label(26, 2, ticks % 3 == 2 ? "+ 2/3 Sek." : ticks % 3 ? "+ 1/3 Sek." : "Sek.", PAPER);
    }
    number(20, 3, ticks);
    label(26, 3, "Ticks", PAPER);
}

static const char *commandHint(const Planner *p)
{
    if (p->mode != READY && p->command >= WAIT && p->command <= DROP)
        return "Zurzeit nicht m" OE "glich";
    switch (p->command)
    {
        case SWITCH: return p->other == p->slot ? "Keine weitere freie Spur" : "Einbrecher w" AE "hlen";
        case SEND: case RECEIVE:
            if (p->peer == p->slot || !p->job->lookout.radio) return "Partner und Funkger" AE "t n" OE "tig";
            return p->command == SEND ? "Empf" AE "nger w" AE "hlen" : "Sender w" AE "hlen";
        case CLOSE: return "Gew" AE "hltes Ziel schliessen";
        case DROP: return "Beute in einem Sack ablegen";
        default: return "Alle Schritte dieser Spur entfernen";
    }
}

static void radioMenu(const Planner *p)
{
    // PLAND.TXT PLAYER_RADIO_1 and PLAYER_RADIO_2, in tcCalcCallValue order.
    static const char *const messages[CALL_COUNT] = {
        "Es l" AE "uft hervorragend!",
        "Strengt Euch mehr an!",
        "Komm schon, tu etwas f" UE "r Dein Geld!",
        "Bleib ruhig, Du hast genug Zeit!",
        "Du arbeitest ja schon wie Gludo!"
    };
    unsigned first = p->peer ? CALL_HURRY : CALL_PRAISE;
    unsigned end = p->peer ? CALL_COUNT : CALL_HURRY;
    label(1, 1, "Funken an", GOLD);
    shortName(11, 1, p->peer ? p->job->plan.people[recipient(p)]->name : "alle");
    for (unsigned i = first; i < end; ++i) label(3, 2 + i - first, messages[i], PAPER);
    label(3, 2 + end - first, "Lieber nicht funken.", PAPER);
    hudSelect(2 + p->command);
    if (editor.burglars > 1) hudHint(1, 7, "<>", " Empf" AE "nger");
    hudHint(23, 7, "^v", " Funkspruch");
}

static void targetLine(const Planner *p)
{
    const Job *j = p->job;
    uint32_t id = p->suggested.target;
    unsigned x, y;
    const char *name;
    if (id - JOB_FIRST_BAG < JOB_BAGS)
    {
        const JobBag *b = &j->bags[id - JOB_FIRST_BAG];
        name = "Beutesack";
        x = b->x;
        y = b->y;
    }
    else
    {
        const BuildingFloor *f = buildingArea(j->crew.actors[p->slot].area);
        int index = buildingObjectIndex(f, id);
        if (index >= 0)
        {
            const BuildingObject *o = buildingObject(f, index);
            unsigned item = buildingItem(o)->id;
            name = surveyItems[item < 9201 ? item - 290 : item - 9201 + 6];
            x = o->x;
            y = o->y;
        }
        else
        {
            unsigned i = j->plan.burglars;
            while (i < j->plan.burglars + j->plan.guards && j->tracks[i].id != id) ++i;
            if (i == j->plan.burglars + j->plan.guards) return;
            name = "Wache";
            x = j->crew.actors[i].x;
            y = j->crew.actors[i].y;
        }
    }
    label(1, 7, "Ziel:", GOLD);
    shortName(7, 7, name);
    label(26, 7, "X", GOLD);
    number(28, 7, x);
    label(33, 7, "Y", GOLD);
    number(35, 7, y);
}

// Show the highlighted action and up to two following choices. Never
// materialize an entire list of possible tools or loot links in work RAM.
static void actionMenu(const Planner *p)
{
    hudHint(1, 1, "<>^v", " Aktion");
    number(24, 1, p->actionIndex + 1);
    label(28, 1, "von", GOLD);
    number(32, 1, p->actionCount);
    CrewAction a = p->choice;
    for (unsigned i = 0; i < 3 && i < p->actionCount; ++i)
    {
        unsigned row = 2 + i;
        if (i) jobActionAt(p->job, p->slot, p->choice.target,
                           (p->actionIndex + i) % p->actionCount, &a, 0);
        if (a.type == CREW_TAKE)
        {
            label(3, row, "Nehmen", GOLD);
            shortName(12, row, marketLoot(a.param)->name);
        }
        else if (a.type == CREW_OPEN) label(3, row, OE "ffnen", GOLD);
        else if (a.type == CREW_CLOSE) label(3, row, "Schliessen", GOLD);
        else if (a.param - MARKET_TOOL < MARKET_TOOLS)
        {
            label(3, row, "Werkzeug", GOLD);
            shortName(12, row, marketTool(a.param)->name);
        }
        else label(3, row, a.param ? "Treppe benutzen" : "Durchs Fenster klettern", GOLD);
    }
    hudSelect(2);
    label(3, 5, "Dauer (s)", GOLD);
    number(12, 5, p->choice.ticks / 3);
    if (p->choice.type == CREW_USE && p->choice.param - MARKET_TOOL < MARKET_TOOLS)
    {
        label(20, 5, "Lautst" AE "rke", GOLD);
        number(32, 5, p->noise);
    }
}

static void draw(const Planner *p, int fast)
{
    static const char *const options[] = {"Wechseln zu", "Warten", "Signal senden an", "Auf Funk warten:",
                                         "Schliessen", "Beute ablegen", "Spur l" OE "schen"};
    const Job *j = p->job;
    int playing = p->mode == PLAY;
    plannerDraw(j, p->slot);
    panelClear();
    hudTitle(1, playing ? "Einbruch" : p->mode == REVIEW ? "Vorschau" : "Planung");
    shortName(11, 0, j->plan.people[p->slot]->name);
    if (j->crew.ticks < 100 * 60 * 3) label(29, 0, "Zeit", GOLD);
    timeLabel(0, j->crew.ticks / 3, 0);
    if (p->mode == READY && p->suggested.type && (!p->menu || p->menu == CHOICE_MENU)) targetLine(p);
    if (p->menu != RADIO_MENU && p->menu != CHOICE_MENU)
    {
        label(1, 1, "Beute $", GOLD);
        number(8, 1, jobLoot(j, 0));
        if (j->crew.flags & (playing ? CREW_ALARM : CREW_ALARM | CREW_QUIET))
            label(20, 1, "Alarm!", GOLD);
        if (jobAtCar(j)) label(30, 1, "Am Auto", PAPER);
    }
    if (p->menu == COMMIT_MENU)
    {
        int blank = 1;
        for (unsigned i = 0; i < editor.burglars; ++i)
            if (j->tracks[i].size) blank = 0;
        label(1, 2, blank ? "Leeren Plan wirklich ausf" UE "hren?" : "Einbruch jetzt ausf" UE "hren?", GOLD);
        label(1, 3, "Danach gibt es kein Zur" UE "ck.", PAPER);
        if (j->building->id != CAMPAIGN_TOWER && j->building->id != CAMPAIGN_STARFORD)
        {
            label(1, 4, "Planung: 18 Tage, 20 Std., 33 Min.", PAPER);
            if (p->unfinished) label(1, 5, "Nicht alle am Auto! Notflucht!", GOLD);
            else label(1, 5, "Wer das Auto verfehlt, muss fliehen.", PAPER);
        }
    }
    else if (p->mode == REVIEW) timeline(p);
    else if (p->menu == RADIO_MENU) radioMenu(p);
    else if (p->menu == DISCARD_MENU || p->menu == CLEAR_MENU)
    {
        int all = p->menu == DISCARD_MENU;
        label(1, 2, all ? "Ganzen Entwurf verwerfen?" : "Diese Spur l" OE "schen?", GOLD);
        label(1, 3, all ? "Alle eigenen Spuren gehen verloren." :
                          "Andere Spuren bleiben erhalten.", PAPER);
        hudRule(4);
    }
    else if (p->menu == ESCAPE_MENU)
    {
        label(1, 2, "Einbruch abbrechen und fliehen?", GOLD);
        label(1, 3, "Die Flucht hinterl" AE "sst Spuren.", PAPER);
        hudRule(4);
    }
    else if (p->menu == CHOICE_MENU) actionMenu(p);
    else if (p->menu == WAIT_MENU)
    {
        label(3, 2, "Warten", GOLD);
        waitDuration(p);
        hudSelect(2);
        label(3, 3, "Genaue Dauer", GOLD);
        hudRule(4);
        hudHint(1, 5, "<>", " -/+ Tick");
        hudHint(24, 5, "^v", " +/- Sek.");
        label(1, 7, "3 Ticks = 1 Sekunde", PAPER);
    }
    else if (p->menu)
    {
        label(3, 2, options[p->command], GOLD);
        if (p->command == WAIT) waitDuration(p);
        if (p->command <= RECEIVE && p->command != WAIT)
        {
            unsigned i = p->command == SWITCH ? p->other : p->peer;
            if (i == p->slot) label(20, 2, p->command == SWITCH ? "Kein Wechsel" : "Kein Partner", PAPER);
            else shortName(20, 2, j->plan.people[i]->name);
        }
        if (p->command == CLEAR) shortName(20, 2, j->plan.people[p->slot]->name);
        if (p->command == DROP && p->choice.type) shortName(20, 2, marketLoot(p->choice.param)->name);
        hudSelect(2);
        hudHint(1, 3, "^v", " Befehl w" AE "hlen");
        hudRule(4);
        if (p->command == WAIT && p->mode == READY)
        {
            hudHint(1, 5, "<>", " Vorgabe");
            hudHint(22, 5, "Z", " Feinabstimmung");
        }
        else if (p->command == DROP && p->choice.type) hudHint(1, 5, "<>", " Beute w" AE "hlen");
        else if (p->command <= RECEIVE) hudHint(1, 5, "<> ", commandHint(p));
        else label(1, 5, commandHint(p), PAPER);
        if (plannerCrew())
        {
            hudHint(1, 7, "X", " Plan aufheben");
            hudHint(20, 7, "Y", " Plan verwerfen");
        }
    }
    else
    {
        const CrewActor *a = &j->crew.actors[p->slot];
        const char *waiting = 0;
        for (unsigned i = 0; i < editor.burglars; ++i)
        {
            const CrewActor *b = &j->crew.actors[i];
            if (b->action.type != CREW_WAIT_SIGNAL || b->elapsed || b->action.target != j->tracks[p->slot].id) continue;
            waiting = j->plan.people[i]->name;
            break;
        }
        if (p->warningFrames)
        {
            hudIcon(1, 2, HUD_ALARM);
            if (p->exhausted == 2)
            {
                // PLAND.TXT PLAYER_VERLETZUNG, shortened to two HUD rows.
                label(3, 2, "Aaaahhhh! Hab' mich verletzt.", GOLD);
                label(3, 3, "Vergesst mich. Ich kann nicht mehr.", PAPER);
            }
            else if (p->exhausted)
            {
                // PLAND.TXT PLAYER_UTW_EXHAUST, with MENU.FNT's ss spelling.
                label(3, 2, "Uff, ich muss eine Pause machen. Bin", GOLD);
                label(3, 3, "total fertig. Einen Moment, bitte...", PAPER);
            }
            else
            {
                // PLAYER_WATCHDOG. A lookout can also be mistaken.
                label(3, 2, "Achtung, Leute! Ich glaube,", GOLD);
                label(3, 3, "hier stimmt etwas nicht!", PAPER);
            }
            shortName(1, 4, j->plan.people[p->speaker]->name);
        }
        else if (p->message)
        {
            hudIcon(1, 2, HUD_ALARM);
            label(3, 2, p->message, GOLD);
        }
        else if (!waiting)
        {
            label(1, 2, "Blick:", GOLD);
            label(8, 2, facing(a->facing), PAPER);
            label(20, 2, "X", GOLD);
            number(22, 2, a->x);
            label(30, 2, "Y", GOLD);
            number(32, 2, a->y);
        }
        if (waiting && !p->warningFrames)
        {
            unsigned short row = p->message ? 4 : 2;
            shortName(1, row, waiting);
            label(19, row, "wartet auf Funk", GOLD);
        }
        if (!p->warningFrames && (!waiting || !p->message)) hudRule(4);
        if (p->mode == STUCK && !editable(p, p->slot)) label(1, 3, "Pflichtplan", PAPER);
        else if (!p->warningFrames) actionLine(p);
        if (playing)
        {
            hudHint(1, 5, "C", fast ? "Tempo x32" : "halten: Tempo x32");
            if (editor.burglars > 1) hudHint(22, 5, "A", " Person wechseln");
            hudHint(22, 6, "S", " Flucht");
            label(1, 7, "Stimmung", GOLD);
            number(11, 7, j->lookout.mood);
            if (j->lookout.radio)
            {
                hudHint(22, 7, "^", " Funken");
                number(33, 7, j->crew.calls);
            }
        }
        else
        {
            if (p->mode == SEEK) label(1, 5, "Vorschau ...", PAPER);
            else if (p->mode == READY)
            {
                hudHint(1, 5, "*", "Gehen");
                hudHint(11, 5, "X/Y", " Ziel");
                hudHint(25, 5, "Z", " Aktionen");
            }
            hudHint(1, 6, "B", editor.actors[p->slot].size ? "R" UE "ckg" AE "ngig" : "Ende");
            hudHint(14, 6, "C", "Befehle");
            hudHint(25, 6, "S", "Vorschau");
            // Row 7 belongs to targetLine while a target is selected.
            if (p->mode == READY && !p->suggested.type)
            {
                for (unsigned i = 0; i < j->building->spotCount; ++i)
                {
                    const BuildingSpot *s = buildingSpot(j->building, i);
                    if (s->floor >= j->building->floorCount ||
                        buildingFloor(j->building, s->floor)->id != a->area || !jobSpot(j, i)) continue;
                    label(1, 7, s->contact && j->start->darkness ?
                          "Rotes Licht: Fotogefahr" : "Weisses Licht: kein Foto", PAPER);
                    break;
                }
            }
        }
    }
    if (p->menu)
    {
        hudHint(1, 6, "A", "Best" AE "tigen");
        hudHint(23, 6, "B/C", "Abbruch");
    }
    panelShow();
}

static unsigned direction(unsigned keys)
{
    if (keys & PAD_UP) return CREW_UP;
    if (keys & PAD_DOWN) return CREW_DOWN;
    if (keys & PAD_LEFT) return CREW_LEFT;
    return keys & PAD_RIGHT ? CREW_RIGHT : 0;
}

static uint8_t firstSpeaker(uint8_t mask)
{
    uint8_t slot = 0;
    while (!(mask & (1u << slot))) ++slot;
    return slot;
}

static void flightMessage(unsigned held, int karate)
{
    // The flight decision has already been made. Wait for a fresh press.
    panelClear();
    hudTitle(1, "Einbruch");
    label(11, 0, "Matt Stuvysunt", PAPER);
    if (karate)
    {
#ifdef __m68k__
        held = floorKarateOpa();
#endif
        for (unsigned i = 0; i < sizeof karateText / sizeof *karateText; ++i)
            label(1, i + 1, karateText[i], i ? PAPER : GOLD);
    }
    else
    {
        // PLAND.TXT PLAYER_FLUCHT
        label(1, 1, "Verdammt, alles l" AE "uft schief.", GOLD);
        label(1, 2, "Verliert jetzt nicht die Nerven.", PAPER);
        label(1, 3, "Lasst alles liegen und stehen und", PAPER);
        label(1, 4, "verschwindet sofort. Schneeeell,", PAPER);
        label(1, 5, "hauen wir ab...", PAPER);
    }
    hudHint(1, 6, "A", " Weiter");
    panelShow();
    for (;;)
    {
        unsigned keys = nextFrame();
        if (keys & ~held & (PAD_A | PAD_B | PAD_START)) return;
        held = keys;
    }
}

// The original equipment must still be available, including accessories
// and radio. Additional purchases are OK. Rebuild with current skills,
// knowledge, car condition and gameplay draws, never a saved simulation.
static int compatible(const Job *world, const CampaignCrew *crew)
{
    if (!crew || !plannerCrew() || draft.crew.building != crew->building ||
        draft.crew.car != crew->car || draft.crew.driver != crew->driver ||
        draft.crew.mandatoryPlan != crew->mandatoryPlan || (draft.tools & ~world->plan.tools) ||
        editor.burglars != world->plan.burglars) return 0;
    for (unsigned i = 0; i < editor.burglars; ++i)
    {
        const EditorActor *actor = editor.actors + i;
        const CrewTrack *track = world->tracks + i;
        if (actor->id != track->id || actor->combat != track->combat ||
            actor->script != (track->size ? track->data : 0) ||
            (actor->script && actor->size != track->size)) return 0;
    }
    return 1;
}

static int replaceDraft(const Job *world)
{
    unsigned held = padRead();
    plannerDraw(world, 0); // enables the floor display after floorBegin
    panelClear();
    hudTitle(1, "Planung");
    label(1, 2, "Bisherigen Entwurf ersetzen?", GOLD);
    label(1, 3, "Alle eigenen Spuren gehen verloren.", PAPER);
    hudRule(4);
    hudHint(1, 6, "A", "Ersetzen");
    hudHint(20, 6, "B/C", "Abbruch");
    panelShow();
    for (;;)
    {
        unsigned keys = nextFrame(), pressed = keys & ~held;
        if (pressed & (PAD_B | PAD_C)) return 0;
        if (pressed == PAD_A) return 1;
        held = keys;
    }
}

static int edit(const JobPlan *configuration, unsigned short hz, Job *world, Mission *mission, Campaign *campaign)
{
    Planner p = {.config = configuration, .job = world, .wait = 1, .waitTicks = waits[1], .slot = draft.slot};
    if (!editable(&p, 0)) p.slot = partner(&p, 0, 0, 1);
    if (!restart(&p, READY)) return 0;
    audioPlay(MUSIC_HOTEL);
    unsigned held = padRead(), repeat = 0;
    uint32_t lastDraw = 0;
    draw(&p, 0);
    for (;;)
    {
        unsigned keys = nextFrame(), pressed = keys & ~held;
        unsigned dir = direction(keys);
        if (!dir) p.releaseDirection = 0;
        if (p.releaseDirection) dir = 0;
        if (!dir || dir != direction(held)) repeat = 0;
        held = keys;
        if (p.menu == COMMIT_MENU)
        {
            if (pressed & (PAD_B | PAD_C)) p.menu = NO_MENU;
            else if (pressed == PAD_A)
            {
                p.slot = p.editSlot;
                if (!restart(&p, PLAY)) return 0;
                if (mission && !missionCommit(mission, campaign, world)) return 0;
                // Invalidate only the draft; the streams remain bound for
                // playback and settlement. No branch from PLAY resets them.
                draft.crew.building = 0;
            }
            else continue;
        }
        else if (p.mode == REVIEW)
        {
            if (!pressed && (world->crew.ticks == p.cursor || world->crew.result != CREW_RUNNING)) continue;
            if (!review(&p, pressed)) return 0;
            if (p.mode != REVIEW && dir) p.releaseDirection = 1;
        }
        else if (p.menu == CHOICE_MENU)
        {
            if (!pressed) continue;
            chooseAction(&p, pressed);
        }
        else if (p.menu == ESCAPE_MENU)
        {
            if (pressed & (PAD_B | PAD_C | PAD_START)) p.menu = NO_MENU;
            else if (pressed == PAD_A)
            {
                jobFlee(world);
                if (replayTick(world) == CREW_CAUGHT) return -1;
                // A manual exit still executes the last tick, including
                // tcKarateOpa if the player confirmed at tick 599.
                if (jobKarateOpa(world)) flightMessage(keys, 1);
                return 1;
            }
            else continue;
        }
        else if (p.menu == RADIO_MENU)
        {
            if (!pressed) continue;
            radio(&p, pressed);
        }
        else if (p.menu == DISCARD_MENU || p.menu == CLEAR_MENU)
        {
            if (pressed & (PAD_B | PAD_C)) p.menu = COMMAND_MENU;
            else if (pressed != PAD_A) continue;
            else if (p.menu == DISCARD_MENU)
            {
                draft.crew.building = 0;
                return 0;
            }
            else
            {
                editorBacktrack(&editor, p.slot, 0);
                if (!restart(&p, READY)) return 0;
            }
        }
        else if (p.menu == WAIT_MENU)
        {
            if (!pressed) continue;
            adjustWait(&p, pressed);
        }
        else if (p.menu)
        {
            if (!pressed) continue;
            if (plannerCrew() && pressed == PAD_X) { draft.slot = p.slot; return 0; }
            if (plannerCrew() && pressed == PAD_Y) p.menu = DISCARD_MENU;
            else if (!command(&p, pressed)) return 0;
        }
        else if (p.mode != PLAY && (pressed & PAD_B))
        {
            if (!editorUndo(&editor, p.slot))
            {
                if (plannerCrew()) draft.slot = p.slot;
                return 0;
            }
            if (!restart(&p, READY)) return 0;
        }
        else if (p.mode == PLAY && (pressed & PAD_START)) p.menu = ESCAPE_MENU;
        else if (p.mode == PLAY && (pressed & PAD_UP) && world->lookout.radio)
        {
            p.menu = RADIO_MENU;
            p.peer = p.command = 0;
        }
        else if (p.mode == PLAY)
        {
            // The desktop player follows the selected burglar's floor. Keep
            // the editor's slot separate: even fixed partners can be viewed.
            int change = (pressed & PAD_A) && editor.burglars > 1;
            if (change) world->selected = p.slot = cycle(p.slot, editor.burglars, 0);
            if (p.warningFrames && !--p.warningFrames) change = 1;
            p.phase += keys & PAD_C ? 96 : 3;
            if (!change && p.phase < hz && world->crew.ticks == lastDraw) continue;
            while (p.phase >= hz)
            {
                p.phase -= hz;
                if (world->crew.ticks + 1 == p.musicTick) audioPlay(MUSIC_BRUCH2);
                int result = replayTick(world);
                if (result == CREW_CAUGHT) return -1;
                // One frame at 32x may consume two ticks. Keep each speaker
                // until there is room, giving lookout reports priority.
                p.pendingFatigue |= world->fatigue.exhausted;
                p.pendingInjury |= world->injuries;
                if (world->warnings)
                {
                    p.speaker = firstSpeaker(world->warnings);
                    p.exhausted = 0;
                    p.warningFrames = 2 * hz;
                    change = 1;
                }
                if (result == CREW_FINISHED)
                {
                    if (world->lookout.fled) flightMessage(keys, 0);
                    if (jobKarateOpa(world)) flightMessage(keys, 1);
                    // A loaded empty plan still reaches the inquiry. An
                    // unfinished plan has the same costs as manual flight.
                    if (!jobAtCar(world)) world->crew.flags |= CREW_EMERGENCY;
                    return 1;
                }
            }
            if (!p.warningFrames && (p.pendingFatigue || p.pendingInjury))
            {
                uint8_t *pending = p.pendingInjury ? &p.pendingInjury : &p.pendingFatigue;
                p.exhausted = p.pendingInjury ? 2 : 1;
                p.speaker = firstSpeaker(*pending);
                *pending &= (uint8_t)~(1u << p.speaker);
                p.warningFrames = 2 * hz;
                change = 1;
            }
            // At x32, scrolling and repainting on every walking step can
            // cost several VBlanks. Coalesce movement for up to one game
            // second, still polling the pad and simulating every tick.
            if (!change && p.mode == PLAY && (keys & PAD_C) && !(pressed & PAD_C) &&
                world->crew.actors[p.slot].action.type == CREW_GO && world->crew.ticks - lastDraw < 3) continue;
        }
        else if (pressed & PAD_START)
        {
            if (!review(&p, PAD_START)) return 0;
        }
        else if (pressed & PAD_C)
        {
            p.menu = COMMAND_MENU;
            p.peer = partner(&p, p.slot, 0, 0);
            p.other = partner(&p, p.slot, 0, 1);
            p.command = p.slot == p.other ? WAIT : SWITCH;
        }
        else if (p.mode == READY && (pressed & (PAD_X | PAD_Y)))
        {
            if ((pressed & (PAD_X | PAD_Y)) == (PAD_X | PAD_Y)) continue;
            if (p.suggested.type)
            {
                jobCycleTarget(world, p.slot, &p.suggested, pressed & PAD_X ? -1 : 1);
                p.message = 0;
            }
            else p.message = "Stell dich direkt vor das Ziel.";
        }
        else if (p.mode == READY && (pressed & PAD_Z)) chooseAction(&p, pressed);
        else if (p.mode == READY && (pressed & PAD_A))
        {
            if (p.suggested.type) record(&p, p.suggested);
            else p.message = "Stell dich direkt vor das Ziel.";
        }
        else if (p.mode == READY && dir)
        {
            if (repeat) { --repeat; continue; }
            repeat = hz / 10 - 1;
            record(&p, (CrewAction){CREW_GO, 1, dir, 0});
        }
        else if (p.mode != SEEK) continue;
        if (p.mode == SEEK && !p.menu) seek(&p);
        draw(&p, keys & PAD_C);
        lastDraw = world->crew.ticks;
    }
}

static int begin(const JobPlan *configuration, Mission *mission, Campaign *campaign, unsigned short hz, Job *world)
{
    const CampaignCrew *crew = mission ? &mission->crew : 0;
    if ((hz != 50 && hz != 60) || !jobInit(world, configuration)) return 0;
    if (!compatible(world, crew))
    {
        if (plannerCrew() && editor.used && !replaceDraft(world)) return 0;
        draft.crew.building = 0;
        draft.slot = 0;
        world->tracks[0].size = 0;
        if (!editorInit(&editor, configuration->building, world->tracks, world->plan.burglars)) return 0;
    }
    if (crew)
    {
        draft.crew = *crew;
        draft.tools = configuration->tools;
    }
    return edit(configuration, hz, world, mission, campaign);
}

int playDraft(Mission *mission, Campaign *campaign, unsigned short hz, Job *world)
{
    if (!mission || !campaign || mission->ready != MISSION_READY || mission->plan.rng != campaign->rng) return 0;
    const JobPlan *configuration = &mission->plan;
    const CampaignCrew *crew = &mission->crew;
    // Only the prepared roster and Starford's permanent ROM partners may
    // back a retained plan.
    if (!configuration->tracks || configuration->building != crew->building ||
        !crew->driver || !marketCar(crew->car) || crew->people[0] != MARKET_MATT ||
        !configuration->burglars || configuration->burglars > CREW_BURGLARS ||
        configuration->burglars > marketCar(crew->car)->seats ||
        crew->mandatoryPlan != (crew->building == CAMPAIGN_STARFORD)) return 0;
    const PatrolDef *rom = patrolFind(crew->building);
    if (!rom || (crew->mandatoryPlan && configuration->burglars != 1 + rom->scriptCount)) return 0;
    int driving = 0;
    for (unsigned i = 0; i < CREW_BURGLARS; ++i)
    {
        if (i >= configuration->burglars) { if (crew->people[i]) return 0; continue; }
        const CrewTrack *t = configuration->tracks + i;
        if (crew->people[i] != t->id || (i && t->id <= crew->people[i-1])) return 0;
        if (i && crew->mandatoryPlan)
        {
            const CrewTrack *script = rom->script + i - 1;
            if (t->id != script->id || t->size != script->size || t->data != script->data) return 0;
        }
        else if (t->size) return 0;
        if (i && t->id == crew->driver) driving = 1;
    }
    return driving ? begin(configuration, mission, campaign, hz, world) : 0;
}

int playPlan(const JobPlan *configuration, unsigned short hz, Job *world)
{
    return begin(configuration, 0, 0, hz, world);
}
