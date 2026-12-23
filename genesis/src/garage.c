#include "garage.h"

// src/data/dataappl.h: costs are based on Value, independent of wear.
uint16_t garageRate(uint16_t id, unsigned service)
{
    const MarketCar *car = marketCar(id);
    if (!car) return 0;
    uint32_t value = car->value;
    switch (service)
    {
        case GARAGE_OVERHAUL: value /= 255; return value < 5 ? 5 : value;
        case GARAGE_BODY: value = value * 40 / 25500; break;
        case GARAGE_TYRES: value = value * 10 / 25500; return value ? value : 1;
        case GARAGE_ENGINE: value = value * 50 / 25500; break;
        case GARAGE_PAINT:
            if (id == 10) return 0; // Jaguar XK 1950
            value /= 200;
            if (value >= 10) value = value / 10 * 10; // Round(v, 1) preserves single digits
            return value ? value : 1;
        default: return 0;
    }
    return value < 2 ? 2 : value;
}

uint16_t garageQuote(uint16_t id, unsigned service)
{
    uint16_t rate = garageRate(id, service);
    return service == GARAGE_OVERHAUL ? (uint32_t)rate * 255 / 8 : rate;
}

static int owned(const Campaign *c, uint16_t id)
{
    return c && !c->ending && c->phase == CAMPAIGN_LONDON &&
           marketCar(id) && marketHas(&c->shop.owned, id);
}

int garageStart(Campaign *c, GarageRepair *r, uint16_t id, unsigned service)
{
    if (!r) return GARAGE_INVALID;
    *r = (GarageRepair){0};
    if (service >= GARAGE_PAINT || !owned(c, id)) return GARAGE_INVALID;
    r->id = id;
    r->service = service;
    r->rate = garageRate(id, service);
    // tcRepairCar pays once before entering its loop. This purchases
    // neither a point of condition nor a line in the displayed total.
    if (c->wallet.money < r->rate) return r->status = GARAGE_NO_MONEY;
    c->wallet.money -= r->rate;
    campaignAdvance(c, 3);
    return r->status = GARAGE_RUNNING;
}

static uint8_t average(const CampaignCar *car)
{
    return (car->motor + car->body + car->tyres) / 3;
}

static void improve(uint8_t *part)
{
    if (*part < 255) ++*part;
}

int garageStep(Campaign *c, GarageRepair *r, unsigned action)
{
    if (!r || r->status != GARAGE_RUNNING || r->service >= GARAGE_PAINT || !owned(c, r->id) ||
        (action & ~(GARAGE_TIMEOUT | GARAGE_STOP))) return GARAGE_INVALID;
    CampaignCar *car = &c->cars[r->id - MARKET_CAR];
    uint8_t *part = r->service == GARAGE_BODY ? &car->body :
                    r->service == GARAGE_TYRES ? &car->tyres :
                    r->service == GARAGE_ENGINE ? &car->motor : 0;
    if (action & GARAGE_TIMEOUT)
    {
        if (c->wallet.money < r->rate) r->status = GARAGE_NO_MONEY;
        else
        {
            c->wallet.money -= r->rate;
            r->spent += r->rate;
            if (part) improve(part);
            else
            {
                improve(&car->motor);
                improve(&car->body);
                improve(&car->tyres);
            }
            // Some TCMAIN State values differ from the component average.
            car->state = average(car);
        }
    }
    // SDL checks readiness even on a click or failed payment.
    if (part ? *part == 255 : average(car) > 253)
        r->status = GARAGE_READY | (r->status & GARAGE_NO_MONEY);
    else if (r->status == GARAGE_RUNNING)
    {
        if (action & GARAGE_STOP) r->status = GARAGE_STOPPED;
        else campaignAdvance(c, 3);
    }
    return r->status;
}

int garageRepair(Campaign *c, uint16_t id, unsigned service,
                 unsigned (*wait)(void *, const GarageRepair *), void *context)
{
    GarageRepair r;
    int status = garageStart(c, &r, id, service);
    while (status == GARAGE_RUNNING)
        status = garageStep(c, &r, wait ? wait(context, &r) : GARAGE_TIMEOUT);
    return status;
}

int garagePaint(Campaign *c, uint16_t id, int accept,
                int (*choose)(void *, uint8_t current), void *context)
{
    if (!owned(c, id)) return GARAGE_INVALID;
    uint16_t price = garageRate(id, GARAGE_PAINT);
    if (!price) return GARAGE_REFUSED;
    int result = GARAGE_DECLINED;
    if (accept)
    {
        if (c->wallet.money < price) result = GARAGE_NO_MONEY;
        else
        {
            c->wallet.money -= price;
            CampaignCar *car = &c->cars[id - MARKET_CAR];
            int color = choose ? choose(context, car->color) : -1;
            result = GARAGE_STOPPED;
            if (color >= 0 && color < GARAGE_COLORS)
            {
                car->color = color;
                result = GARAGE_PAINTED;
            }
        }
    }
    campaignAdvance(c, 137);
    return result;
}
