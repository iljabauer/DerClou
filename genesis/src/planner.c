// Live editing of one handler against the other handlers' recorded streams.
#include "planner.h"
#include "mission.h"
#include "panel.h"
#include "planfile.h"
#include "storage.h"

static Editor editor;

enum { READY, SEEK, STUCK, PLAY };
enum { NO_MENU, COMMAND_MENU, TOOL_MENU };
enum { SWITCH, WAIT, SEND, RECEIVE, CLOSE, DROP, CLEAR, SAVE, LOAD, COMMANDS };
static const uint16_t waits[] = {1, 3, 15, 30, 90, 180, 540};
static const char *const durations[] = {"1 Schritt", "1 Sek.", "5 Sek.", "10 Sek.", "30 Sek.", "1 Min.", "3 Min."};

typedef struct
{
    const JobPlan *config;
    Job *job;
    const char *message;
    CrewAction tool;
    uint16_t phase;
    uint8_t slot, mode, menu, command, peer, wait, other, file, confirm, noise;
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

static int restart(Planner *p, int replay)
{
    JobPlan plan = *p->config;
    bind(p);
    plan.tracks = p->job->tracks;
    if (!replay) plan.randomBelow = 0; // editing must not consume campaign rolls
    if (!jobInit(p->job, &plan)) return 0;
    p->job->selected = p->slot;
    if (replay) p->mode = PLAY;
    else if (!editable(p, p->slot)) p->mode = STUCK;
    else p->mode = p->job->tracks[p->slot].size ? SEEK : READY;
    p->menu = 0;
    p->phase = 0;
    p->message = 0;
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
            p->mode = READY;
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

// Close the first reachable open object, or put the first carried loot type
// in an empty bag. A can pick up a bag again, including with another burglar.
static int extra(const Planner *p, CrewAction *a)
{
    Job *j = p->job;
    if (p->command == CLOSE)
    {
        const CrewActor *actor = &j->crew.actors[p->slot];
        const BuildingFloor *f = buildingArea(actor->area);
        for (unsigned n = f->objectCount; n; --n)
        {
            const BuildingObject *o = buildingObject(f, n - 1);
            uint32_t id = f->base + o->offset;
            if (!buildingInReach(o, actor->x, actor->y, actor->facing)) continue;
            uint16_t ticks = jobWorkTicks(j, p->slot, CREW_CLOSE, id, 0);
            if (ticks) { *a = (CrewAction){CREW_CLOSE, ticks, id, 0}; return 1; }
        }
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

static int fileCommand(Planner *p)
{
    int save = p->command == SAVE;
    int result = planFile(&editor, p->config, p->file, save, p->confirm);
    p->confirm = result == PLANFILE_CONFIRM;
    p->menu = p->confirm;
    switch (result)
    {
        case PLANFILE_CONFIRM: break;
        case PLANFILE_OK:
            if (!save && !restart(p, 0)) return 0;
            p->message = save ? "Plan gespeichert" : "Plan geladen";
            break;
        case PLANFILE_EMPTY: p->message = "Kein Plan gefunden"; break;
        case PLANFILE_PROTECTED: p->message = "Speicherplatz gesch" UE "tzt"; break;
        case PLANFILE_MISMATCH: p->message = "Falsches Ziel oder andere Bande"; break;
        case PLANFILE_TOOLS: p->message = "Werkzeug fehlt"; break;
        case PLANFILE_FULL: p->message = "Plan zu gross"; break;
        default: p->message = "Speicherfehler"; break;
    }
    return 1;
}

static void chooseTool(Planner *p, unsigned pressed)
{
    if (p->menu != TOOL_MENU)
    {
        p->confirm = 0;
        if (jobSuggest(p->job, p->slot, &p->tool) &&
            jobToolChoice(p->job, p->slot, &p->tool, 0, &p->noise)) p->menu = TOOL_MENU;
        else { p->menu = NO_MENU; p->message = "Kein Werkzeug einsetzbar"; }
    }
    else if (pressed & (PAD_B | PAD_C)) p->menu = NO_MENU;
    else if (pressed & (PAD_LEFT | PAD_RIGHT))
        jobToolChoice(p->job, p->slot, &p->tool, pressed & PAD_LEFT ? -1 : 1, &p->noise);
    else if (pressed & PAD_A)
    {
        p->menu = NO_MENU;
        record(p, p->tool);
    }
}

static int command(Planner *p, unsigned keys)
{
    int left = keys & PAD_LEFT;
    if (keys & (PAD_C | PAD_B | PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT)) p->confirm = 0;
    if (keys & (PAD_C | PAD_B)) p->menu = 0;
    else if (keys & (PAD_UP | PAD_DOWN))
    {
        // Keep the original Up shortcut to Clear. Continue Down to Save/Load.
        if (p->command == SWITCH && (keys & PAD_UP)) p->command = CLEAR;
        else p->command = (uint8_t)cycle(p->command, COMMANDS, keys & PAD_UP);
    }
    else if (keys & (PAD_LEFT | PAD_RIGHT))
    {
        if (p->command == SWITCH) p->other = partner(p, p->other, left, 1);
        if (p->command == WAIT) p->wait = (uint8_t)cycle(p->wait, sizeof waits / sizeof *waits, left);
        if (p->command == SEND || p->command == RECEIVE) p->peer = partner(p, p->peer, left, 0);
        if (p->command == SAVE || p->command == LOAD) p->file = (uint8_t)cycle(p->file, STORAGE_SLOTS, left);
    }
    else if (keys & PAD_A)
    {
        if (p->command == SAVE || p->command == LOAD) return fileCommand(p);
        p->menu = 0;
        if (p->command == SWITCH)
        {
            if (p->other == p->slot) return 1;
            p->slot = p->other;
            return restart(p, 0);
        }
        if (p->command == CLEAR && editable(p, p->slot))
        {
            editorBacktrack(&editor, p->slot, 0);
            return restart(p, 0);
        }
        if (p->mode != READY) return 1;
        CrewAction a;
        if (p->command == WAIT) a = (CrewAction){CREW_WAIT, waits[p->wait], 0, 0};
        else if (p->command == SEND || p->command == RECEIVE)
        {
            if (p->peer == p->slot || !(p->config->tools & (1UL << (9527 - MARKET_TOOL))))
            {
                p->message = "Partner und Funkger" AE "t n" OE "tig";
                return 1;
            }
            int send = p->command == SEND;
            a = (CrewAction){send ? CREW_SIGNAL : CREW_WAIT_SIGNAL,
                             send ? CREW_RADIO_TICKS : 1, editor.actors[p->peer].id, 0};
        }
        else if (!extra(p, &a)) { p->message = "Nicht m" OE "glich"; return 1; }
        record(p, a);
    }
    return 1;
}

static void number(unsigned short x, unsigned short y, uint32_t value)
{
    char text[11];
    unsigned n = 10;
    text[n] = 0;
    do { text[--n] = (char)('0' + value % 10); value /= 10; } while (value);
    label(x, y, text + n, PAPER);
}

static void name(const Planner *p, unsigned short x, unsigned short y, unsigned slot)
{
    const char *s = p->job->plan.people[slot]->name;
    char text[18];
    unsigned n = 0;
    while (s[n] && n < 17) { text[n] = s[n]; ++n; }
    text[n] = 0;
    label(x, y, text, PAPER);
}

static void draw(const Planner *p, int fast)
{
    static const char *const options[] = {"Wechseln", "Warten", "Funken an", "Signal von",
                                         "Schliessen", "Beute ablegen", "Spur l" OE "schen",
                                         "Plan speichern", "Plan laden"};
    const Job *j = p->job;
    int playing = p->mode == PLAY;
    plannerDraw(j, p->slot);
    panelClear();
    label(1, 0, playing ? "Einbruch" : "Planung", GOLD);
    name(p, 11, 0, p->slot);
    label(29, 0, "s", GOLD);
    number(30, 0, j->crew.ticks / 3);
    label(1, 1, "Beute $", GOLD);
    number(8, 1, jobLoot(j, 0));
    if (j->crew.flags & (CREW_ALARM | CREW_QUIET)) label(20, 1, "Alarm!", GOLD);
    if (jobAtCar(j)) label(30, 1, "Am Auto", PAPER);
    if (p->menu == TOOL_MENU)
    {
        label(1, 2, "Werkzeug", GOLD);
        label(12, 2, marketTool((uint16_t)p->tool.param)->name, PAPER);
        label(1, 3, "Dauer (s)", GOLD);
        number(12, 3, p->tool.ticks / 3);
        label(20, 3, "Lautst" AE "rke", GOLD);
        number(32, 3, p->noise);
        label(1, 4, "Links/Rechts: Auswahl", PAPER);
        label(1, 5, "A Best" AE "tigen   B Abbruch", GOLD);
    }
    else if (p->menu)
    {
        label(1, 2, options[p->command], GOLD);
        if (p->command == WAIT) label(20, 2, durations[p->wait], PAPER);
        if (p->command == SAVE || p->command == LOAD)
        {
            label(20, 2, "Platz", PAPER);
            number(26, 2, p->file + 1);
        }
        if (p->command <= RECEIVE && p->command != WAIT)
        {
            unsigned i = p->command == SWITCH ? p->other : p->peer;
            if (i == p->slot) label(20, 2, "Kein Partner", PAPER);
            else name(p, 20, 2, i);
        }
        label(1, 3, p->confirm ? UE "berschreiben? A erneut dr" UE "cken" : "Oben/Unten: Befehl", PAPER);
        label(1, 4, p->command == CLEAR ? "Unten: Speichern und Laden" : "Links/Rechts: Auswahl", PAPER);
        label(1, 5, "A Best" AE "tigen   B Abbruch", GOLD);
    }
    else
    {
        const CrewActor *a = &j->crew.actors[p->slot];
        if (p->message) label(1, 2, p->message, GOLD);
        else if (a->action.type == CREW_WAIT_SIGNAL && !a->elapsed) label(1, 2, "Warte auf Funksignal", GOLD);
        else if (p->mode == SEEK) label(1, 2, "Vorschau ...", PAPER);
        else if (!playing && !editable(p, p->slot)) label(1, 2, "Pflichtplan", PAPER);
        for (unsigned i = 0; i < editor.burglars; ++i)
        {
            const CrewActor *b = &j->crew.actors[i];
            if (b->action.type != CREW_WAIT_SIGNAL || b->elapsed || b->action.target != j->tracks[p->slot].id) continue;
            name(p, 1, 3, i);
            label(19, 3, "wartet auf Funk", GOLD);
            break;
        }
        if (playing)
        {
            label(1, 4, fast ? "Tempo x32" : "C halten: Tempo x32", PAPER);
            label(1, 5, "B Zur" UE "ck zur Planung", GOLD);
        }
        else
        {
            label(1, 4, "Kreuz: Gehen   A Aktion   C+A Werkzeug", PAPER);
            label(1, 5, editor.actors[p->slot].size ? "B Zur" UE "ck" : "B Ende", GOLD);
            label(12, 5, "C Befehle    Start Einbruch", GOLD);
        }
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

int playPlan(const JobPlan *configuration, unsigned short hz, Job *world)
{
    if ((hz != 50 && hz != 60) || !jobInit(world, configuration)) return 0;
    Planner p = {.config = configuration, .job = world, .wait = 1};
    world->tracks[0].size = 0;
    if (!editorInit(&editor, configuration->building, world->tracks, world->plan.burglars)) return 0;
    if (!editable(&p, 0)) p.slot = partner(&p, 0, 0, 1);
    if (!restart(&p, 0)) return 0;
    unsigned held = padRead(), repeat = 0;
    draw(&p, 0);
    for (;;)
    {
        unsigned keys = nextFrame(), pressed = keys & ~held;
        unsigned dir = direction(keys);
        if (!dir || dir != direction(held)) repeat = 0;
        held = keys;
        // C+A together, or hold C while pressing A. A alone remains automatic.
        if (p.mode == READY && (p.menu == TOOL_MENU ||
            ((keys & PAD_C) && (pressed & PAD_A) && !(pressed & (PAD_B | PAD_START)))))
        {
            if (!pressed) continue;
            chooseTool(&p, pressed);
        }
        else if (p.menu)
        {
            if (!pressed) continue;
            if (!command(&p, pressed)) return 0;
        }
        else if (pressed & PAD_B)
        {
            if (p.mode != PLAY && !editorUndo(&editor, p.slot)) return 0;
            if (!restart(&p, 0)) return 0;
        }
        else if (p.mode == PLAY)
        {
            p.phase += keys & PAD_C ? 96 : 3;
            if (p.phase < hz) continue;
            while (p.phase >= hz)
            {
                p.phase -= hz;
                int result = jobTick(world);
                if (result == CREW_CAUGHT) return -1;
                if (result == CREW_FINISHED)
                {
                    // The final missions resolve their own objectives. Starford
                    // explicitly requires Matt to stay away from the car.
                    if (world->building->id == 509018UL || world->building->id == 509019UL) return 1;
                    int atCar = jobAtCar(world);
                    if (atCar && missionHasLoot(world)) return 1;
                    if (!restart(&p, 0)) return 0;
                    p.message = atCar ? "Keine Beute!" : "Nicht alle am Auto!";
                    break;
                }
            }
        }
        else if (pressed & PAD_START)
        {
            if (!restart(&p, 1)) return 0;
        }
        else if (pressed & PAD_C)
        {
            p.menu = COMMAND_MENU;
            p.peer = partner(&p, p.slot, 0, 0);
            p.other = partner(&p, p.slot, 0, 1);
            p.command = p.slot == p.other ? WAIT : SWITCH;
        }
        else if (p.mode == READY && (pressed & PAD_A))
        {
            CrewAction a;
            if (jobSuggest(world, p.slot, &a)) record(&p, a);
            else p.message = "Keine Aktion in Reichweite";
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
    }
}
