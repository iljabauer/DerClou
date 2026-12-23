#include "game.h"
#include "campaign.h"
#include "crew.h"
#include "market.h"

_Static_assert((unsigned char)-1 == 255 && (unsigned short)-1 == 65535 &&
               (GameU32)-1 == 0xffffffffUL, "GameState requires 8/16/32-bit unsigned types");

typedef struct
{
    GameU32 object;
    unsigned char kind, value;
} Relation;

#include "game_data.h"

// Building_Kiosk, safe 20036. The register has a separate Loot_Geld link.
enum { SAFE_CASH = 90, SAFE_CIGARS = 100 };

unsigned short gameRelation(const GameState *game, unsigned char kind, GameU32 object)
{
    if (kind == GAME_HAS && object == GAME_CIGARS) return game->cigars;
    if (game->events & GAME_ADVENTURE)
    {
        if (kind == GAME_HAS && ((object >= MARKET_TOOL && object < MARKET_TOOL + MARKET_TOOLS) ||
                                 (object >= MARKET_CAR && object < MARKET_CAR + MARKET_CARS)))
        {
            MarketInventory owned = {game->tools, game->cars};
            return marketHas(&owned, (unsigned short)object);
        }
        if (game->driver && object == game->driver)
        {
            if (kind == GAME_KNOWS || kind == GAME_HAS) return 1;
            if (kind == GAME_JOIN || kind == GAME_JOINED_BY) return !(game->events & GAME_SETTLED);
        }
    }
    for (unsigned i = 0; i < sizeof(edges) / sizeof(edges[0]); ++i)
    {
        if (edges[i].kind == kind && edges[i].object == object)
        {
            if (!(game->relations & ((GameU32)1 << i))) return 0;
            return object == GAME_CASH && kind == GAME_HAS ? game->loot : edges[i].value;
        }
    }
    return 0;
}

// AddVTime (gameplay/gp.c). Simulation ticks are separate from story minutes.
static int advance(GameState *game, unsigned short minutes)
{
    GameU32 total = (GameU32)game->minute + minutes;
    GameU32 days = total / 1440;
    if (days > ~game->day) return 0;
    game->day += days;
    game->minute = (unsigned short)(total % 1440);
    return 1;
}

void gameNew(GameState *game)
{
    // PrepareStory starts at 09:03. Resume after tcDoneArrival at Victoria.
    *game = (GameState){
        .day = START_DAY, .minute = 543 + ARRIVAL_TIME, .location = STATION,
        .events = GAME_ARRIVED, .relations = INITIAL_EDGES | ARRIVAL_EDGES,
        .money = START_MONEY, .exactlyness = KIOSK_EXACT, .strike = KIOSK_STRIKE
    };
}

unsigned short gameTripMoney(unsigned char trip)
{
    return START_MONEY + (trip & GAME_LOAN ? 10 : 0) + (trip & GAME_GIFT ? 20 : 0)
           - (trip & GAME_PAID_ROOM ? 10 : 0);
}

static int validTrip(unsigned char trip)
{
    if (trip & ~(GAME_FREE_RIDE | GAME_BADGE | GAME_LOAN | GAME_DANNER | GAME_GIFT | GAME_PAID_ROOM)) return 0;
    if (!(trip & GAME_BADGE)) return !(trip & ~GAME_FREE_RIDE);
    if (!(trip & GAME_FREE_RIDE)) return 0; // Watling is only reachable by taxi
    if ((trip & GAME_PAID_ROOM) && !(trip & (GAME_LOAN | GAME_GIFT))) return 0;
    if (!(trip & GAME_DANNER)) return !(trip & GAME_GIFT);
    if (!(trip & GAME_GIFT)) return trip & GAME_LOAN;
    // Both gifts are possible only if Matt spent Gludo's loan before meeting Jim.
    return !(trip & GAME_LOAN) || (trip & GAME_PAID_ROOM);
}

// Travel has already charged the journey and completed tcDoneHotelReception.
static int meet(GameState *game, unsigned char trip)
{
    if (!validTrip(trip)) return 0;
    game->trip = trip;
    game->money = gameTripMoney(trip);
    game->tools = marketInitial.owned.tools;
    game->cars = marketInitial.owned.cars;
    game->location = PUB;
    game->relations |= HOTEL_EDGES | MEET_EDGES;
    game->events |= GAME_ADVENTURE | GAME_MET_BRIGGS;
    return 1;
}

static int acceptOffer(GameState *game)
{
    if (!advance(game, BRIGGS_TIME)) return 0;
    // tcDoneMeetBriggs gives the Fiat but no tools.
    game->relations |= KIOSK_EDGES | OFFER_EDGES;
    game->cars |= (GameU32)1 << (GAME_FIAT - MARKET_CAR);
    game->money += 15;
    game->exactlyness = 255;
    game->strike = KIOSK_STRIKE > 250 ? 255 : KIOSK_STRIKE + 5;
    game->car = GAME_FIAT;
    game->carState = FIAT_STATE;
    game->events |= GAME_ACCEPTED;
    return 1;
}

// Only the two-person kiosk editor still uses GameState. Keep the actual
// London history and trades in the Campaign, including detours before Briggs.
static int fromLondon(GameState *game, const Campaign *c, unsigned short car)
{
    if (!marketCar(car) || !marketHas(&c->shop.owned, car) || marketCar(car)->seats < 2) return 0;
    gameNew(game);
    meet(game, 0);
    acceptOffer(game);
    game->day = c->day;
    game->minute = c->minute;
    game->money = c->wallet.money;
    game->tools = c->shop.owned.tools;
    game->cars = c->shop.owned.cars;
    game->car = car;
    game->carState = c->cars[car - MARKET_CAR].state;
    game->exactlyness = c->buildings[0].exactlyness;
    game->strike = c->buildings[0].strike;
    return 1;
}

int gameFromLondon(GameState *game, Opening *opening, const Campaign *c,
                   unsigned short car, unsigned short driver)
{
    if (!game || !opening || !c || !c->rng || c->choices.briggs != 1 || c->ending ||
        c->phase != CAMPAIGN_LONDON || c->burglaries || c->milestone ||
        !c->buildings[0].has || c->buildings[0].completed || c->buildings[0].exactlyness <= 127 ||
        !fromLondon(game, c, car)) return 0;
    *opening = (Opening){.live = c, .rng = c->rng};
    game->opening = opening;
    return gameOrganize(game, game->money, game->tools, game->cars, driver, marketMattShare(&c->contacts), 0);
}

int gameKioskTools(GameU32 tools)
{
    MarketInventory items = {tools, 0};
    return marketHas(&items, GAME_CROWBAR) || (marketHas(&items, 9504) && marketHas(&items, 9503));
}

static unsigned short escapedCash(const GameState *game)
{
    return game->replay.count ? game->replay.cash : REGISTER_CASH;
}

static int validOrganization(const GameState *game)
{
    const MarketPerson *driver = marketPerson(game->driver);
    if (!driver || game->driver == MARKET_MATT || !driver->ability[0]) return 0;
    // The agency computes the actual percentage from the recruited contact's
    // current Known value. A two-person crew cannot leave Matt the full take.
    if (!game->share || game->share >= 100) return 0;

    MarketInventory owned = {game->tools, game->cars};
    // tcCheckOrganisation permits going without equipment. The editor
    // checks the actual tools for each lock, and the quick plan needs a bar.
    if (!marketHas(&owned, game->car)) return 0;
    if (game->opening && game->opening->live)
    {
        const Campaign *c = game->opening->live;
        if (game->tools != c->shop.owned.tools || game->cars != c->shop.owned.cars ||
            (!(game->events & GAME_SETTLED) && game->money != c->wallet.money) ||
            (!(game->events & GAME_CLEARED) && game->share != marketMattShare(&c->contacts))) return 0;
        for (unsigned i = 0; i < MARKET_PEOPLE; ++i)
        {
            unsigned flags = c->contacts.people[i].flags;
            int member = !i || MARKET_MATT + i == game->driver;
            if (!!(flags & MARKET_CREW) != member || (member && !(flags & MARKET_JOIN))) return 0;
        }
        return 1;
    }
    // Standalone legacy fixtures have no London contacts or car selection.
    if (!(driver->talkBits & MARKET_JOB)) return 0;
    if ((game->tools & marketInitial.owned.tools) != marketInitial.owned.tools) return 0;
    if (game->tools & ~(marketInitial.owned.tools | marketInitial.stock.tools)) return 0;
    if (game->cars & ~(marketInitial.stock.cars | ((GameU32)1 << (GAME_FIAT - MARKET_CAR)))) return 0;

    // Trades can lose money. Bound the balance by the cost of retained tools
    // and, once sold, the largest possible dealer payout for Matt's share.
    GameU32 budget = gameTripMoney(game->trip) + 15;
    for (unsigned short id = MARKET_TOOL; id < MARKET_TOOL + MARKET_TOOLS; ++id)
    {
        if (marketHas(&owned, id) && marketHas(&marketInitial.stock, id))
        {
            unsigned short price = marketTool(id)->value;
            if (price > budget) return 0;
            budget -= price;
        }
    }
    if (game->events & GAME_SETTLED)
    {
        unsigned short cash = escapedCash(game);
        if (!cash || !game->money) return 0;
        budget += marketPayout(cash, game->share);
    }
    return game->money <= budget;
}

static void organize(GameState *game, GameU32 money, GameU32 tools, GameU32 cars,
                     unsigned short driver, unsigned char share)
{
    game->money = money;
    game->tools = tools;
    game->cars = cars;
    game->driver = driver;
    game->share = share;
    game->location = ROOM;
    if (gameRelation(game, GAME_HAS, GAME_CROWBAR)) game->relations |= CROWBAR_EDGE;
    game->events |= GAME_ORGANIZED;
}

static int escape(GameState *game, GameU32 ticks, unsigned short cash, unsigned short cigars)
{
    // StdHandle(PLAN) charges 27153 minutes on committing the organization.
    // Defer it to success here so editing/replaying is free. tcBurglary drops
    // building and taxi access; plPlayer transfers loot, dealer.c pays later.
    // PlayStory also charges the departing hotel room scene.
    if (!advance(game, 27153 + ROOM_TIME)) return 0;
    game->relations &= ~(GameU32)KIOSK_EDGES;
    if (cash) game->relations |= LOOT_EDGE;
    game->loot = cash;
    game->cigars = cigars;
    game->ticks = ticks;
    game->events |= GAME_ESCAPED;
    game->location = OFFICE; // tcInitFahndung
    ++game->burglaries;
    return 1;
}

static void settle(GameState *game, GameU32 money)
{
    game->money = money;
    game->loot = 0;
    game->relations &= ~(GameU32)LOOT_EDGE;
    game->events |= GAME_SETTLED;
}

static int validTicks(GameU32 ticks)
{
    // plan.c: three mandatory actions, up to 1021 moves and one terminal tick.
    // At 2 px/step, reaching till 20039 requires x >= 96, y <= 120 from
    // (44,174), then at least 19 steps to reach either car band. This is a
    // lower bound only; the caller checks the actual route with atCar().
    enum { FIXED = 45 + 30 + 9 + 1, MIN_MOVES = 26 + 27 + 19 };
    return ticks >= FIXED + MIN_MOVES && ticks <= FIXED + 1024 - 3;
}

static int validReplay(const GameReplay *r, GameU32 ticks, GameU32 cash)
{
    if (!r->count)
    {
        if (r->flags || r->calls || r->alarmSecond || r->mood || cash || r->cigars) return 0;
    }
    else if (!ticks || r->count != 2 || r->alarmSecond > ticks / 3 ||
             (cash && cash != SAFE_CASH && cash != REGISTER_CASH && cash != SAFE_CASH + REGISTER_CASH) ||
             (r->cigars && r->cigars != SAFE_CIGARS) ||
             (r->alarmSecond && !(r->flags & (CREW_ALARM | CREW_QUIET))) ||
             (r->flags & ~(CREW_ALARM | CREW_QUIET | CREW_EMERGENCY | CREW_LOUD |
                           CREW_PATROL | CREW_TOUCH | CREW_MICRO | CREW_RADIO))) return 0;

    // A normal replay has a terminal tick. Manual flight can commit on
    // the same tick as the pickup, with an action still in progress.
    if (r->count && !(r->flags & CREW_EMERGENCY)) --ticks;
    int pickup = 0;
    for (unsigned i = 0; i < 2; ++i)
    {
        const GameTrail *a = &r->people[i];
        if (i >= r->count)
        {
            if (a->walk || a->wait || a->work || a->x || a->y || r->known[i]) return 0;
            continue;
        }
        // Tracks may end early, stall, signal, or be cut short by flight.
        // Each tick can contribute to at most one trail for this person.
        if (a->walk > ticks || a->wait > ticks - a->walk || a->work > ticks - a->walk - a->wait ||
            a->x >= 640 || a->y >= 256) return 0;
        // The safe is farther than the register. Either pickup requires
        // at least this walk from (44,174) or (64,174), even before flight.
        if (a->walk >= (i ? 16U : 26U) + 27U && a->work >= 9) pickup = 1;
    }
    return pickup || (!cash && !r->cigars);
}

int gameValid(const GameState *game)
{
    // Reconstruct the reachable inventory and earliest time for this story
    // prefix. Reject inconsistent states before they can reopen a spent job.
    if (!validReplay(&game->replay, game->ticks, game->replay.cash) ||
        (game->replay.count && !(game->events & GAME_ESCAPED))) return 0;
    GameState expected;
    // travel() accepts uninitialized output storage before meeting Briggs.
    if ((game->events & GAME_ACCEPTED) && game->opening && game->opening->live)
    {
        if (!fromLondon(&expected, game->opening->live, game->car)) return 0;
    }
    else
    {
        gameNew(&expected);
        if ((game->events & GAME_MET_BRIGGS) && !meet(&expected, game->trip)) return 0;
        if (game->events & GAME_ACCEPTED)
        {
            if (!(expected.events & GAME_MET_BRIGGS)) return 0;
            acceptOffer(&expected);
        }
    }
    if (game->trip != expected.trip) return 0;
    if (game->events & GAME_ORGANIZED)
    {
        if (!(expected.events & GAME_ACCEPTED) || !validOrganization(game)) return 0;
        organize(&expected, game->money, game->tools, game->cars, game->driver, game->share);
    }
    if (game->events & GAME_ESCAPED)
    {
        if (!(expected.events & GAME_ORGANIZED) || (!game->replay.count &&
            (!(expected.relations & CROWBAR_EDGE) || !validTicks(game->ticks)))) return 0;
        escape(&expected, game->ticks, escapedCash(game), game->replay.cigars);
        if (game->events & GAME_CLEARED)
        {
            expected.events |= GAME_CLEARED;
            expected.location = ROOM;
        }
        if (game->events & GAME_SETTLED) settle(&expected, game->money);
    }
    return game->events == expected.events && game->location == expected.location &&
           game->minute < 1440 && (game->day > expected.day ||
           (game->day == expected.day && game->minute >= expected.minute)) &&
           game->relations == expected.relations && game->money == expected.money &&
           game->tools == expected.tools && game->cars == expected.cars &&
           game->driver == expected.driver && game->share == expected.share &&
           game->loot == expected.loot && game->cigars == expected.cigars && game->ticks == expected.ticks &&
           game->exactlyness == expected.exactlyness && game->strike == expected.strike &&
           game->car == expected.car && game->carState == expected.carState &&
           game->burglaries == expected.burglaries;
}

int gameAdvance(GameState *game, unsigned short minutes)
{
    return gameValid(game) && advance(game, minutes);
}

int gamePub(GameState *game, unsigned char trip)
{
    return !(game->events & GAME_MET_BRIGGS) && gameValid(game) && meet(game, trip);
}

int gameAccept(GameState *game)
{
    return (game->events & GAME_MET_BRIGGS) && !(game->events & GAME_ACCEPTED) &&
           gameValid(game) && acceptOffer(game);
}

int gameOrganize(GameState *game, GameU32 money, GameU32 tools, GameU32 cars,
                 unsigned short driver, unsigned char share, unsigned short minutes)
{
    if (!(game->events & GAME_ADVENTURE) || !(game->events & GAME_ACCEPTED) ||
        (game->events & GAME_ORGANIZED) || !gameValid(game)) return 0;
    GameState next = *game;
    organize(&next, money, tools, cars, driver, share);
    if (!validOrganization(&next) || !advance(&next, minutes)) return 0;
    *game = next;
    return 1;
}

static int finish(GameState *game, GameU32 ticks, unsigned short cash, unsigned short cigars)
{
    if (!(game->events & GAME_ORGANIZED) || (game->events & GAME_ESCAPED)) return 0;
    return gameValid(game) && escape(game, ticks, cash, cigars);
}

int gameFinish(GameState *game, unsigned short loot, unsigned short ticks)
{
    return (game->relations & CROWBAR_EDGE) && loot == REGISTER_CASH &&
           validTicks(ticks) && finish(game, ticks, loot, 0);
}

int gameStageReplay(GameState *game, GameU32 loot, GameU32 ticks, const GameReplay *replay)
{
    if (!replay->count || (replay->cash && replay->cash != loot) ||
        !validReplay(replay, ticks, loot) || !finish(game, ticks, loot, replay->cigars)) return 0;
    game->replay = *replay;
    game->replay.cash = loot;
    return 1;
}

int gameClear(GameState *game, unsigned char share, unsigned short minutes)
{
    if (!(game->events & GAME_ORGANIZED) || !(game->events & GAME_ESCAPED) ||
        (game->events & (GAME_CLEARED | GAME_SETTLED)) || !share || share >= 100 ||
        !gameValid(game) || !advance(game, minutes)) return 0;
    game->share = share;
    game->events |= GAME_CLEARED;
    game->location = ROOM;
    return 1;
}

int gameSettle(GameState *game, GameU32 money)
{
    if (!(game->events & GAME_ORGANIZED) || !(game->events & GAME_ESCAPED) ||
        (game->events & GAME_SETTLED) || !game->loot || !gameValid(game)) return 0;
    if (money <= game->money || money - game->money > marketPayout(game->loot, game->share)) return 0;
    settle(game, money);
    return 1;
}
