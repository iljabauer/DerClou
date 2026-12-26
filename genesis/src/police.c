#include "police.h"
#include "campaign.h"
#include "random_game.h"

// src/data/datacalc.c: CalcValue, including both signed truncations.
static int32_t adjust(int32_t value, int32_t limit, int32_t factor, int32_t percent)
{
    value += value * (percent * (factor - 128) / 127) / 100;
    return value < 0 ? 0 : value > limit ? limit : value;
}

static uint8_t capped(uint32_t value)
{
    return value > 255 ? 255 : (uint8_t)value;
}

// CalcRandomNr's upper bound is exclusive.
static int draw(const PoliceJob *job, int lo, int hi)
{
    const CrewJob *j = job->crew->job;
    return lo + (j->randomBelow ? j->randomBelow(j->context, hi - lo) : (hi - lo) / 2);
}

static int32_t distance(int32_t a, int32_t b)
{
    return a > b ? a - b : b - a;
}

// player.c:plPlayer, support.c:plLivingsPosAtCar, dataappl.c:tcCalcEscapeTime.
// Arrival requires either axis in the band, but emergency flight uses both
// axes and the *unshifted* car origin. The slowest actor determines the time.
static uint32_t leaveBuilding(PoliceReport *r, const PoliceJob *j)
{
    const Crew *crew = j->crew;
    const BuildingDef *b = j->building;
    if (r->flags & CREW_SURROUNDED) return 0;
    uint32_t longest = 0;
    for (int i = 0; i < crew->job->burglars; ++i)
    {
        const CrewActor *a = &crew->actors[i];
        if (a->area != j->startArea || (distance(a->x, b->carX + 8L) > 16 &&
                                        distance(a->y, b->carY + 8L) > 16))
            r->flags |= POLICE_EMERGENCY;
        int32_t d = distance(a->x, b->carX) + distance(a->y, b->carY);
        uint32_t seconds = adjust(d, 65535, 255, 20) / 4 / 4;
        if (seconds > longest) longest = seconds;
    }
    if (!(r->flags & (CREW_ALARM | CREW_QUIET)))
    {
        if (!(r->flags & POLICE_EMERGENCY)) r->flags |= POLICE_STANDARD;
        return INT32_MAX;
    }
    uint32_t spent = r->seconds - crew->alarmSecond + longest;
    return spent < b->policeSeconds ? b->policeSeconds - spent : 0;
}

// scenes/evidence.c:tcCalcCarEscape. SDL uses Speed for both tyre deductions,
// and PS instead of TyreState in the second one.
static int chase(PoliceReport *r, const PoliceJob *j)
{
    static const uint8_t speedWeight[] = {32, 44, 60, 67};
    static const uint8_t driverWeight[] = {50, 40, 25, 20};
    static const uint8_t police[] = {90, 95, 103, 107};
    const MarketCar *c = j->car;
    int route = j->building->escapeRoute;
    int years = (j->carAge ? j->carAge : 1) + 1;
    int32_t kmh = adjust(c->speed, 65535, c->motor / 2, 50);
    int32_t ps = adjust(c->power, 65535, c->motor / 2, 50);
    kmh -= c->speed * 3L * years / 100 + c->speed * 2L * (255 - c->tyres) / 2500;
    ps -= c->power * 3L * years / 100 + c->speed * 2L * (255 - c->power) / 2500;
    kmh = adjust(kmh, c->speed + c->speed / 4, j->driver, driverWeight[route]);
    ps = adjust(ps, c->power + c->power / 4, j->driver, driverWeight[route]);
    int32_t speed = (kmh * speedWeight[route] + ps * (100 - speedWeight[route])) / 100;
    speed += 5 - draw(j, 0, 10);
    r->speed = speed <= 0 ? 5 : speed;
    r->policeSpeed = adjust(police[route] + 5 - draw(j, 0, 10), 255, j->building->guardRate, 25);

    uint32_t length = j->building->routeLength * 1000UL;
    // Avoid SDL's signed overflow with INT_MAX on a quiet job (no pursuit).
    uint32_t lead = r->timeLeft == INT32_MAX ? length / 2 : r->speed * r->timeLeft / 5;
    if (lead > length / 2) lead = length / 2;
    r->headStart = lead < 2000 ? 2000 : lead;
    r->pursuit = j->crew->alarmSecond != 0;
    if (!r->pursuit || r->speed >= r->policeSpeed) return POLICE_ESCAPED;

    // Constant speeds: check the smallest gap, on the finish iteration. SDL
    // starts the police at 5 m, runs at least once and catches on a 50 m tie.
    uint32_t steps = r->headStart >= length ? 1 : (length - r->headStart + r->speed - 1) / r->speed;
    return r->headStart > 55 + steps * (r->policeSpeed - r->speed) ? POLICE_ESCAPED : POLICE_NOT_ESCAPED;
}

// dataappl.c:tcGetTrail. All four measures share the panic/mood adjustment.
static int32_t trail(const MarketPerson *p, const PoliceJob *j, int type)
{
    int32_t v = (255 - p->skill) / 4;
    switch (type)
    {
        case POLICE_WALK:
            v = adjust(v, 255, 255 - p->stamina, 20);
            v = adjust(v, 255, 255 - p->health, 10);
            break;
        case POLICE_WAIT:
            v = p->panic / 4;
            break;
        case POLICE_WORK:
            v = adjust(v, 255, 255 - p->stamina, 15);
            v = adjust(v, 255, 255 - p->health, 15);
            v = adjust(v, 255, 255 - p->strength, 5);
            if (!j->gloves) v = adjust(v, 255, 255, 50);
            break;
        case POLICE_KILL:
            v = adjust((255 - p->strength) / 4, 255, 255 - p->stamina, 10);
            v = adjust(v, 255, 255 - p->health, 10);
            v = adjust(v, 255, 255 - p->skill, 20);
            break;
    }
    return adjust(v, 255, p->panic, (255 - j->teamMood) / 7);
}

static void evidence(PoliceReport *r, const PoliceJob *j, int i)
{
    PoliceEvidence *e = &r->people[i];
    const MarketPerson *p = j->people[i];
    const CrewActor *a = &j->crew->actors[i];
    // Search.KillTime alone is in seconds; the others count plan ticks.
    uint16_t ticks[] = {(uint16_t)a->walkTicks, (uint16_t)a->waitTicks,
                        (uint16_t)a->workTicks, j->killSeconds[i]};
    int guarded = capped(j->building->guardRate + j->buildingStrike / 7);
    int divisor = j->spots[i] ? 1 : 380;
    for (int k = POLICE_WALK; k <= POLICE_KILL; ++k)
    {
        uint32_t value = trail(p, j, k);
        value *= ticks[k];
        value *= guarded == 255 ? 1 : 255 - guarded;
        value /= r->seconds + 1;
        e->trail[k] = k == POLICE_KILL ? value : value / divisor;
    }
    e->trail[POLICE_CALL] = capped((uint32_t)j->crew->calls * j->building->radioGuarding / 5);
    e->trail[POLICE_PAPER] = (uint32_t)p->knownToPolice * (guarded ? guarded : 1) / (divisor * 3);
    e->trail[POLICE_PHOTO] = capped((uint32_t)draw(j, 200, 255) * j->spots[i]);
    for (int k = 0; k < POLICE_TRAILS; ++k)
        if (e->trail[k] && e->trail[k] < 5) e->trail[k] = 5;
    if (j->mask) e->trail[POLICE_PHOTO] = e->trail[POLICE_PHOTO] * 2 / 3;
    if (r->flags & POLICE_EMERGENCY)
    {
        uint32_t minimum = draw(j, 80, 120);
        uint32_t walk = adjust(e->trail[POLICE_WALK], 255, 255, 50);
        e->trail[POLICE_WALK] = walk < minimum ? minimum : walk;
    }
    uint32_t total = 0;
    for (int k = 0; k < POLICE_TRAILS; ++k) total += e->trail[k];
    e->previous = p->knownToPolice;
    e->knownToPolice = capped(total / 3);

    // tcPersonLearns changes these *before* questioning. SDL's max macro
    // evaluates the growth expression twice when the first draw beats 20.
    e->panic = p->panic - p->panic / (1 + draw(j, 4, 6));
    int growth = p->known / (1 + draw(j, 8, 10));
    growth = growth > 20 ? p->known / (1 + draw(j, 8, 10)) : 20;
    e->known = capped(p->known + p->known * growth / 100);
}

// AddVTime consumes two draws even if neither resident actually moves.
// Save the destinations here so the campaign can apply them around departures.
static void advance(PoliceReport *r, const PoliceJob *j, unsigned minutes)
{
    r->minutes += minutes;
    if (!r->timed) return;
    PoliceClock *t = &r->clock[r->clocks++];
    t->minutes = minutes;
    for (unsigned i = 0; i < 2; ++i) t->moves[i] = draw(j, 1, MARKET_PEOPLE);
}

// tcStartEvidence advances time *before the next draw* if a nonzero trail
// was presented. There is no final delay after the last of the seven draws.
static void review(PoliceReport *r, const PoliceJob *j)
{
    uint8_t shown[CREW_BURGLARS] = {0};
    int count = j->crew->job->burglars;
    int delay = 0;
    for (int n = 0; n < count * POLICE_TRAILS; ++n)
    {
        if (delay) advance(r, j, draw(j, 1, 11));
        int i = draw(j, 0, count);
        while (shown[i] == (1 << POLICE_TRAILS) - 1) i = (i + 1) % count;
        int k = draw(j, 0, POLICE_TRAILS);
        while (shown[i] & (1 << k)) k = (k + 1) % POLICE_TRAILS;
        shown[i] |= 1 << k;
        delay = r->people[i].trail[k] != 0;
    }
}

static void investigate(PoliceReport *r, const PoliceJob *j)
{
    const CrewJob *crew = j->crew->job;
    int least = -1;
    for (int i = 0; i < crew->burglars; ++i)
    {
        PoliceEvidence *e = &r->people[i];
        const MarketPerson *p = j->people[i];
        uint32_t id = crew->tracks[i].id;
        if (e->knownToPolice > 240)
        {
            e->hours = draw(j, 4, 7);
            for (unsigned h = 0; h < e->hours; ++h) advance(r, j, 60);
            int chance = (p->intelligence + 255 - e->panic) / 2;
            chance = adjust(chance, 255, 255 - e->knownToPolice, 15);
            chance = adjust(chance, 255, 255 - p->popularity, 25);
            if (chance > draw(j, 100, 255)) e->status = POLICE_FLED;
            else
            {
                e->status = POLICE_JAILED;
                if (i) e->confessed = (512 - p->loyalty - e->known) / 2 > draw(j, 0, 180);
                if (!i || e->confessed) r->caught = 1;
            }
        }
        // Robert Bull, Marc Smith and (Profidisk only) Phil Ciggy.
        if (!r->caught && (id == 9818 || id == MARKET_MARC || (j->profidisk && id == 9857)))
        {
            r->traitor = id;
            r->caught = 1;
        }
        if (i && (least < 0 || e->known < r->people[least].known)) least = i;
    }
    if (j->jobOffers > 50 + draw(j, 0, 20) && draw(j, 0, 255) < j->people[0]->popularity && least >= 0)
    {
        r->traitor = crew->tracks[least].id;
        r->caught = 1;
    }
}

static int recognised(const PoliceJob *j, int strike)
{
    if (strike > 220) return 1;
    int first = draw(j, 10, 220);
    return strike > first + draw(j, 20, 220);
}

static void searchCar(PoliceReport *r, const PoliceJob *j)
{
    const MarketCar *c = j->car;
    int32_t strike = c->strike + c->strike * (c->color - 5L) * 9 / 255;
    strike = adjust(strike, 255, 127 + distance(127, c->body), 30);
    uint32_t weight = (r->seconds - j->crew->alarmSecond) / 8;
    strike = adjust(strike, 255, 127 + (weight > 127 ? 127 : weight), 100);
    r->effectiveStrike = strike;
    r->protectedCar = j->carId == 10; // Jaguar needed later by the story
    if (!r->protectedCar && recognised(j, strike))
    {
        r->carHours = draw(j, 2, 5);
        for (unsigned h = 0; h < r->carHours; ++h) advance(r, j, 60);
        if (recognised(j, strike))
        {
            r->carFound = 1;
            return;
        }
        r->carStrike = draw(j, 200, 255);
    }
    // max(+15%, +40): 15% of a byte is always less than 40.
    r->carStrike = capped(r->carStrike + 40);
}

int policeEscape(PoliceReport *r, const PoliceJob *j)
{
    if (!r || !j || !j->building || !j->car || !j->crew || !j->crew->job) return POLICE_INVALID;
    const Crew *c = j->crew;
    const BuildingDef *b = j->building;
    int skipChase = b->id == 509018UL || b->id == 509019UL; // Tower, Starford
    int count = c->job->burglars;
    if (!count || count > CREW_BURGLARS || !c->job->tracks || c->job->tracks[0].id != MARKET_MATT ||
        c->alarmSecond > c->ticks / 3 || (!skipChase && (b->escapeRoute >= 4 || !b->routeLength)) ||
        j->driver < -1 || j->driver > 255) return POLICE_INVALID;
    for (int i = 0; i < count; ++i) if (!j->people[i]) return POLICE_INVALID;

    *r = (PoliceReport){.seconds = c->ticks / 3, .flags = c->flags, .carStrike = j->car->strike};
    r->oldStrike = r->carStrike;
    r->timeLeft = leaveBuilding(r, j);
    r->escape = !r->timeLeft ? POLICE_NOT_ESCAPED : skipChase ? POLICE_ESCAPED : chase(r, j);
    r->caught = r->escape != POLICE_ESCAPED;
    return r->escape;
}

int policeResolve(PoliceReport *r, const PoliceJob *j)
{
    int result = policeEscape(r, j);
    if (result == POLICE_ESCAPED) policeInvestigate(r, j);
    return result;
}

void policeInvestigate(PoliceReport *r, const PoliceJob *j)
{
    r->timed = j->moveResidents;
    for (int i = 0; i < j->crew->job->burglars; ++i) evidence(r, j, i);
    review(r, j);
    investigate(r, j);
    searchCar(r, j);
}

// Headless plPlayer -> tcStartEvidence. Offsets from CalcRandomNr's lower
// bound, excluding scene selection and incidental NPC movement draws.
typedef struct
{
    const uint8_t *draws;
    unsigned index, count;
} KioskTrace;

static uint16_t kioskDraw(void *context, uint16_t bound)
{
    KioskTrace *trace = context;
    return trace->index < trace->count ? trace->draws[trace->index++] % bound : bound / 2;
}

static int kiosk(PoliceReport *report, uint32_t ticks, uint16_t driver, const GameState *game,
                 uint32_t *rng)
{
    // Only the standalone SDL trace fixtures supply a duration without tracks.
    enum { WORK = 45 + 30 + 9, FIXED = WORK + 1 };
    if (!game && (ticks < FIXED + 72 || ticks > FIXED + 1024 - 3)) return POLICE_INVALID;
    const BuildingDef *building = buildingFind(GAME_KIOSK);
    const BuildingFloor *floor = buildingFloor(building, 0);
    const Campaign *live = game && game->opening ? game->opening->live : 0;
    uint8_t carId = live ? game->car : GAME_FIAT;
    MarketCar car;
    const MarketPerson *matt = marketPerson(MARKET_MATT), *partner = marketPerson(driver);
    if (!floor || !campaignCar(live, carId, &car) || !matt) return POLICE_INVALID;
    if (driver && (!partner || driver == MARKET_MATT || !partner->ability[0] ||
                   (!live && !(partner->talkBits & MARKET_JOB)))) return POLICE_INVALID;
    if (live && (!driver || !marketHas(&live->shop.owned, carId))) return POLICE_INVALID;

    static const uint8_t solo[] = {1, 0, 53, 0, 0, 1, 0, 5, 0, 5, 0, 6, 3,
                                   0, 4, 0, 2, 0, 0, 2, 0, 6, 5, 96, 179};
    // tests/reference/driver.json: PlayStory seed 3, movement 23, plan 1.
    // Chase, two photo/learning groups, 14 review pairs (delays 7 and 4),
    // betrayal check, then the two car recognition draws.
    static const uint8_t team[] = {1, 9, 54, 0, 1, 1, 0, 1,
                                   1, 4, 0, 5, 0, 6, 0, 0, 6,
                                   1, 0, 1, 4, 0, 3, 1, 5, 0, 4, 1, 6, 3,
                                   1, 6, 1, 4, 0, 6, 0, 6, 5, 168, 74};
    KioskTrace trace = {driver ? team : solo, 0, driver ? sizeof(team) : sizeof(solo)};
    CrewTrack tracks[CREW_BURGLARS] = {{.id = MARKET_MATT}, {.id = driver}};
    // Only the standalone SDL comparison fixtures use the recorded draws.
    CrewJob job = {.burglars = driver ? 2 : 1, .tracks = tracks,
                   .randomBelow = rng ? gameDrawBelow : kioskDraw, .context = rng ? (void *)rng : &trace};
    // This adapter is only used between missions. Avoid stacking eight actors
    // on top of the evidence review and the story handler on the cartridge.
    static Crew crew;
    crew = (Crew){0};
    crew.job = &job;
    crew.ticks = ticks;
    uint32_t year = live ? live->day / 365 : 1953;
    uint32_t age = year > car.year ? year - car.year : 1;
    PoliceJob j = {.crew = &crew, .building = building, .car = &car, .people = {matt, partner},
                   .startArea = floor->id, .driver = driver ? partner->ability[0] : -1,
                   .carId = carId, .carAge = capped(age), .buildingStrike = game ? game->strike : 5,
                   .jobOffers = live ? live->contacts.jobOffers : driver != 0, .profidisk = 1};
    static MarketPerson people[CREW_BURGLARS];
    if (game)
    {
        const GameReplay *r = &game->replay;
        if (r->count < 2 || r->count > CREW_BURGLARS || r->count > car.seats) return POLICE_INVALID;
        job.burglars = r->count;
        MarketInventory owned = {game->tools, game->cars};
        j.gloves = marketHas(&owned, 9506);
        j.mask = marketHas(&owned, 9508);
        crew.flags = r->flags;
        crew.alarmSecond = r->alarmSecond;
        crew.calls = r->calls;
        j.teamMood = r->mood;
        for (unsigned i = 0; i < r->count; ++i)
        {
            tracks[i].id = game->people[i];
            const MarketPerson *p = marketPerson(game->people[i]);
            if (!p) return POLICE_INVALID;
            people[i] = *p;
            j.people[i] = &people[i];
            const GameTrail *a = &r->people[i];
            crew.actors[i] = (CrewActor){.area = floor->id, .x = a->x, .y = a->y,
                                        .walkTicks = a->walk, .waitTicks = a->wait, .workTicks = a->work};
            people[i].known = r->known[i];
        }
        if (live) people[0].popularity = live->contacts.popularity;
    }
    else
    {
        crew.actors[0] = (CrewActor){.area = floor->id, .x = floor->startX[0], .y = floor->startY[0],
                                    .walkTicks = ticks - FIXED, .workTicks = WORK};
        crew.actors[1] = (CrewActor){.area = floor->id, .x = floor->startX[1], .y = floor->startY[1],
                                    .waitTicks = ticks - 1};
        // tcGetTeamMood for a perfect plan (no warnings or timing drift).
        int mood = driver ? (matt->mood + partner->mood) / 2 : matt->mood;
        j.teamMood = adjust(mood, 255, 255 * 20 / 35, 100);
    }
    return policeResolve(report, &j);
}

int policeKiosk(PoliceReport *report, uint16_t ticks)
{
    return kiosk(report, ticks, 0, 0, 0);
}

// plPersonLearns records two crowbar uses against Matt's locks skill. In
// tcPersonLearns every existing ability grows, including the waiting driver's.
// tcGetPersOffer excludes combat and starts both capability totals at one.
static uint16_t learnedCapability(uint16_t id)
{
    const MarketPerson *p = marketPerson(id);
    uint16_t total = 1;
    for (int i = 0; i < 6; ++i)
    {
        int skill = p->ability[i];
        if (!skill) continue;
        int growth = id == MARKET_MATT && i == 1 ? 7 + 2 * 4 : 10;
        if (skill / 10 > growth) growth = skill / 10;
        total += capped(skill + growth);
    }
    return total;
}

static uint8_t learnedShare(const PoliceReport *report, const uint16_t *ids, unsigned count)
{
    // tcStartEvidence replaces the quote via tcCalcMattsPart before
    // forgetting the crew. Evidence is ordered by track, not by role.
    MarketContacts contacts = {0};
    for (unsigned i = 0; i < count; ++i)
    {
        MarketContact *member = marketContact(&contacts, ids[i]);
        member->flags = MARKET_CREW;
        member->capability = learnedCapability(ids[i]);
        member->known = report->people[i].known;
    }
    return marketMattShare(&contacts);
}

int policeKioskTeam(PoliceReport *report, uint16_t ticks, uint16_t driver, uint8_t *share)
{
    if (!driver || !share || !*share || *share >= 100) return POLICE_INVALID;
    int result = kiosk(report, ticks, driver, 0, 0);
    if (result == POLICE_ESCAPED) *share = learnedShare(report, (uint16_t[]){MARKET_MATT, driver}, 2);
    return result;
}

int policeKioskCommit(GameState *game, uint32_t rng)
{
    if (!game || !(game->events & GAME_ESCAPED) || game->policeRng || (game->opening && !rng)) return 0;
    // A staged GameState shares its Opening with the live game. Publish
    // neither the playback nor the police draws on a rejected attempt.
    static PoliceReport report;
    uint32_t next = rng;
    if (kiosk(&report, game->ticks, game->driver, game,
              game->opening ? &next : 0) != POLICE_ESCAPED || report.caught || report.carFound) return 0;
    if (game->opening)
    {
        game->policeRng = rng;
        game->opening->rng = next;
    }
    return 1;
}

int policeKioskResult(PoliceReport *report, const GameState *game, uint8_t *share)
{
    if (!game || !(game->events & GAME_ESCAPED) || !share) return POLICE_INVALID;
    uint32_t rng = game->policeRng;
    int result = kiosk(report, game->ticks, game->driver, game, rng ? &rng : 0);
    if (result == POLICE_ESCAPED) *share = learnedShare(report, game->people, game->replay.count);
    return result;
}
