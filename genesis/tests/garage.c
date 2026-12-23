#include "garage.h"
#include "panel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Host link with campaign.c, residents.c, market.c, narrative.c and portrait.c.
void panelClear(void) { assert(0); }
void panelShow(void) { assert(0); }
unsigned short padRead(void) { assert(0); return 0; }
unsigned short nextFrame(void) { assert(0); return 0; }
void label(unsigned short x, unsigned short y, const char *text, unsigned short color)
{
    (void)x; (void)y; (void)text; (void)color;
    assert(0);
}

// TCMAIN Value and dataappl.h, in GARAGE menu order. Zero means refused.
static const uint8_t rates[MARKET_CARS][5] = {
    {14,5,1,7,10}, {14,5,1,7,10}, {16,6,1,8,20}, {16,6,1,8,20}, {27,10,2,13,30},
    {9,3,1,4,10}, {12,5,1,6,10}, {12,5,1,6,10}, {12,5,1,6,10}, {47,18,4,23,0},
    {23,9,2,11,20}, {23,9,2,11,20}, {23,9,2,11,20}, {6,2,1,3,8}, {6,2,1,3,8},
    {6,2,1,3,8}, {7,2,1,3,9}, {7,2,1,3,9}, {7,2,1,3,9}, {7,2,1,3,9},
    {10,4,1,5,10}, {13,5,1,6,10}, {5,2,1,2,1}, {24,9,2,12,30}, {29,11,2,14,30},
    {7,3,1,3,9}, {16,6,1,8,20}
};

static void setup(Campaign *c, uint16_t id, unsigned money)
{
    campaignInit(c);
    c->minute = 1438;
    c->wallet.money = money;
    marketSet(&c->shop.stock, id, 0);
    marketSet(&c->shop.owned, id, 1);
}

static void same(const Campaign *c, const Campaign *expected)
{
    assert(c->day == expected->day && c->minute == expected->minute && c->rng == expected->rng);
    assert(!memcmp(c->placements, expected->placements, sizeof c->placements));
    assert(!memcmp(&c->wallet, &expected->wallet, sizeof c->wallet));
    assert(!memcmp(&c->shop, &expected->shop, sizeof c->shop));
    assert(!memcmp(c->cars, expected->cars, sizeof c->cars));
}

static unsigned after(unsigned initial, unsigned steps)
{
    return initial + steps > 255 ? 255 : initial + steps;
}

static void allCars(void)
{
    Campaign c, expected;
    for (unsigned i = 0; i < MARKET_CARS; ++i)
    {
        uint16_t id = MARKET_CAR + i;
        const MarketCar *v = marketCar(id);
        for (unsigned service = GARAGE_OVERHAUL; service <= GARAGE_PAINT; ++service)
        {
            unsigned rate = rates[i][service];
            assert(garageRate(id, service) == rate);
            assert(garageQuote(id, service) == (service == GARAGE_OVERHAUL ? rate * 255 / 8 : rate));
            if (service == GARAGE_PAINT) continue;

            setup(&c, id, 20000);
            expected = c;
            CampaignCar *car = &expected.cars[i];
            unsigned steps = 0;
            do
            {
                campaignAdvance(&expected, 3);
                ++steps;
                car->body = after(v->body, !service || service == GARAGE_BODY ? steps : 0);
                car->motor = after(v->motor, !service || service == GARAGE_ENGINE ? steps : 0);
                car->tyres = after(v->tyres, !service || service == GARAGE_TYRES ? steps : 0);
                car->state = (car->motor + car->body + car->tyres) / 3;
            } while (service == GARAGE_OVERHAUL ? car->state < 254 :
                     service == GARAGE_BODY ? car->body < 255 :
                     service == GARAGE_ENGINE ? car->motor < 255 : car->tyres < 255);
            expected.wallet.money -= rate * (steps + 1);
            assert(garageRepair(&c, id, service, NULL, NULL) == GARAGE_READY);
            same(&c, &expected);
        }
    }
}

typedef struct { Campaign *c; unsigned sheets; } Trace;

static unsigned waitForStop(void *context, const GarageRepair *r)
{
    Trace *t = context;
    unsigned n = t->sheets++;
    const CampaignCar *car = &t->c->cars[GAME_FIAT - MARKET_CAR];
    assert(r->id == GAME_FIAT && r->service == GARAGE_BODY && r->status == GARAGE_RUNNING);
    assert(r->rate == 2 && r->spent == 2*n && t->c->wallet.money == 8 - 2*n);
    assert(car->body == 70 + n && car->state == 80 + n/3 && t->c->minute == 1 + 3*n);
    return n == 3 ? GARAGE_STOP : GARAGE_TIMEOUT;
}

static void interrupt(void)
{
    Campaign c, expected;
    GarageRepair r;
    setup(&c, GAME_FIAT, 10);
    Trace t = {&c, 0};
    assert(garageRepair(&c, GAME_FIAT, GARAGE_BODY, waitForStop, &t) == GARAGE_STOPPED);
    assert(t.sheets == 4 && c.minute == 10 && c.wallet.money == 2);
    assert(c.cars[GAME_FIAT - MARKET_CAR].body == 73);
    assert(garageStart(&c, &r, GAME_FIAT, GARAGE_BODY) == GARAGE_RUNNING);
    assert(garageStep(&c, &r, GARAGE_TIMEOUT) == GARAGE_NO_MONEY);
    assert(!r.spent && !c.wallet.money && c.minute == 13);
    expected = c;
    assert(garageStep(&c, &r, GARAGE_TIMEOUT) == GARAGE_INVALID);
    assert(garageStart(&c, &r, GAME_FIAT, GARAGE_TYRES) == GARAGE_NO_MONEY);
    same(&c, &expected);

    // A different input event can wake SDL without either requested bit.
    setup(&c, GAME_FIAT, 3);
    assert(garageStart(&c, &r, GAME_FIAT, GARAGE_ENGINE) == GARAGE_RUNNING);
    assert(garageStep(&c, &r, GARAGE_RETRY) == GARAGE_RUNNING);
    assert(garageStep(&c, &r, GARAGE_STOP) == GARAGE_STOPPED);
    assert(!c.wallet.money && !r.spent && c.minute == 4 && c.cars[14].motor == 80);

    // Click at the timeout boundary: charge and improve, then stop.
    setup(&c, 10, 100);
    assert(garageStart(&c, &r, 10, GARAGE_ENGINE) == GARAGE_RUNNING);
    assert(garageStep(&c, &r, GARAGE_STOP) == GARAGE_STOPPED);
    assert(c.cars[9].state == 220 && !r.spent && c.wallet.money == 77 && c.minute == 1);
    assert(garageStart(&c, &r, 10, GARAGE_ENGINE) == GARAGE_RUNNING);
    assert(garageStep(&c, &r, GARAGE_STOP | GARAGE_TIMEOUT) == GARAGE_STOPPED);
    assert(c.cars[9].state == 210 && c.cars[9].motor == 211 && r.spent == 23);
    assert(c.wallet.money == 31 && c.minute == 4);

    // Even a perfect car enters the loop. Failed payment precedes REP_READY.
    setup(&c, 9, 12);
    assert(garageRepair(&c, 9, GARAGE_OVERHAUL, NULL, NULL) == (GARAGE_READY | GARAGE_NO_MONEY));
    assert(!c.wallet.money && c.minute == 1);
    setup(&c, 9, 1);
    assert(garageStart(&c, &r, 9, GARAGE_TYRES) == GARAGE_RUNNING);
    assert(garageStep(&c, &r, GARAGE_STOP) == GARAGE_READY);
    assert(!c.wallet.money && c.minute == 1);
}

static void overhaul(void)
{
    Campaign c;
    setup(&c, GAME_FIAT, 15);
    // £6 up front, £6 for one improvement and another three minutes
    // before the next payment fails. The quote is per hour, not a cap.
    assert(garageQuote(GAME_FIAT, GARAGE_OVERHAUL) == 191);
    assert(garageRepair(&c, GAME_FIAT, GARAGE_OVERHAUL, NULL, NULL) == GARAGE_NO_MONEY);
    CampaignCar *car = &c.cars[GAME_FIAT - MARKET_CAR];
    assert(c.minute == 4 && c.wallet.money == 3 && car->state == 81);
    assert(car->motor == 81 && car->body == 71 && car->tyres == 91);
    // A second visit resumes at that condition and pays its own deposit.
    c.wallet.money = 1092;
    assert(garageRepair(&c, GAME_FIAT, GARAGE_OVERHAUL, NULL, NULL) == GARAGE_READY);
    assert(c.minute == 547 && !c.wallet.money && car->state == 254);
    assert(car->motor == 255 && car->body == 252 && car->tyres == 255);
}

typedef struct { Campaign *c; int color; unsigned calls; } Paint;

static int choose(void *context, uint8_t current)
{
    Paint *p = context;
    assert(current == 7 && p->c->minute == 1438 && !p->c->wallet.money);
    ++p->calls;
    return p->color;
}

static void painting(void)
{
    Campaign c, expected;
    Paint p = {&c, 0, 0};
    setup(&c, 10, 100);
    expected = c;
    assert(garagePaint(&c, 10, 1, choose, &p) == GARAGE_REFUSED);
    same(&c, &expected);
    setup(&c, GAME_FIAT, 7);
    expected = c;
    assert(garagePaint(&c, GAME_FIAT, 0, choose, &p) == GARAGE_DECLINED);
    assert(garagePaint(&c, GAME_FIAT, 1, choose, &p) == GARAGE_NO_MONEY);
    campaignAdvance(&expected, 137);
    campaignAdvance(&expected, 137);
    same(&c, &expected);
    assert(!p.calls);

    for (p.color = -1; p.color <= GARAGE_COLORS; ++p.color)
    {
        setup(&c, GAME_FIAT, 8);
        expected = c;
        expected.wallet.money = 0;
        int ok = p.color >= 0 && p.color < GARAGE_COLORS;
        if (ok) expected.cars[GAME_FIAT - MARKET_CAR].color = p.color;
        campaignAdvance(&expected, 137);
        assert(garagePaint(&c, GAME_FIAT, 1, choose, &p) == (ok ? GARAGE_PAINTED : GARAGE_STOPPED));
        same(&c, &expected);
    }
    assert(p.calls == GARAGE_COLORS + 2);
}

static void invalid(void)
{
    Campaign c, expected;
    setup(&c, GAME_FIAT, 1000);
    expected = c;
    assert(!garageRate(0, GARAGE_BODY) && !garageQuote(MARKET_TOOL, GARAGE_PAINT));
    assert(!garageQuote(28, GARAGE_OVERHAUL) && !garageQuote(1, GARAGE_PAINT + 1));
    assert(!garageRepair(&c, 1, GARAGE_BODY, NULL, NULL));
    assert(!garageRepair(&c, GAME_FIAT, GARAGE_PAINT, NULL, NULL));
    assert(!garagePaint(&c, MARKET_TOOL, 1, NULL, NULL));
    assert(!garagePaint(&c, 1, 0, NULL, NULL));
    c.phase = CAMPAIGN_FLIGHT;
    assert(!garageRepair(&c, GAME_FIAT, GARAGE_ENGINE, NULL, NULL));
    assert(!garagePaint(&c, GAME_FIAT, 1, NULL, NULL));
    same(&c, &expected);
}

int main(void)
{
    allCars();
    interrupt();
    overhaul();
    painting();
    invalid();
    puts("Garage: 135 quotes, 108 repairs, interruptions, payment and paint passed");
    return 0;
}
