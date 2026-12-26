#include "garage_ui.h"
#include "garage.h"
#include "conversation.h"
#include "panel.h"
#include "garage_text.h"
#include "streets.h"

#ifdef __m68k__
#include <genesis.h>
#elif !defined(IS_PAL_SYSTEM)
#define IS_PAL_SYSTEM 0
#endif

// tcChooseCar bypasses the list for one car. Caller removes the artwork
// before switching from the vehicle palette to Marc's portrait.
static unsigned chooseCar(const Campaign *c)
{
    const char *names[MARKET_CARS+1];
    uint8_t ids[MARKET_CARS];
    unsigned count = 0;
    for (unsigned id = MARKET_CAR; id < MARKET_CAR + MARKET_CARS; ++id)
        if (marketHas(&c->shop.owned, id))
        {
            ids[count] = id;
            names[count++] = marketCar(id)->name;
        }
    if (count < 2) return count ? ids[0] : 0;
    conversationSay(MARKET_MATT, ES_GEHT_UM);
    names[count] = paints[10];
    int picked = conversationChoose("Mein Wagen", names, count+1, 0, 1);
    return picked >= 0 && (unsigned)picked < count ? ids[picked] : 0;
}

static char *digits(char *end, uint32_t value)
{
    *end = 0;
    do { *--end = '0' + value % 10; value /= 10; } while (value);
    return end;
}

static int approve(const char *format, uint16_t cost, const char *const *answers)
{
    _Static_assert(sizeof LACKIEREN <= sizeof GENERAL_OVERHOUL, "garage quote size");
    char number[6], text[sizeof GENERAL_OVERHOUL + 5], *to = text;
    const char *price = digits(number + 5, cost);
    while (*format)
    {
        if (*format != '@') *to++ = *format;
        else while (*price) *to++ = *price++;
        ++format;
    }
    *to = 0;
    conversationSay(MARKET_MARC, text);
    return conversationChoose("Auftrag", answers, 2, 0, 1) == 0;
}

static void field(unsigned row, const char *name, uint32_t value)
{
    char text[11];
    char *start = digits(text + 10, value);
    label(3, row, name, PAPER);
    label(28 + (start - text), row, start, GOLD);
}

// A click and a timeout can arrive on the same input tick. In that case
// the current repair increment is paid before the player leaves.
static unsigned waitFor(unsigned frames, const char *hint, unsigned pose)
{
    unsigned mask = PAD_A | PAD_B | PAD_START;
    unsigned held = padRead();
#ifdef __m68k__
    uint32_t start = vtimer;
#endif
    unsigned buffered = panelMenu(MENU_NORMAL, hint);
#ifdef __m68k__
    if (pose)
    {
        // Flush the car map before the 2720-byte work inset. Include this
        // frame in the existing interval and preserve a click during upload.
        unsigned now = nextFrame();
        buffered |= now & ~held;
        held = now;
        streetService(pose);
    }
    // Include the menu DMA in a half-second repair interval. A disconnected
    // controller can stall a transfer; never charge that entire pause.
    uint32_t elapsed = vtimer - start;
    if (elapsed < frames) frames -= elapsed;
#else
    (void)pose;
#endif
    do
    {
        unsigned now = nextFrame();
        unsigned click = ((now & ~held) | buffered) & mask;
        held = now;
        if (!--frames || click) return (click ? GARAGE_STOP : 0) | (frames ? 0 : GARAGE_TIMEOUT);
        buffered = 0;
    } while (1);
}

static unsigned progress(void *context, const GarageRepair *r)
{
    static const char *const *const sheets[] = {TotalRepair, BodyRepair, TyreRepair, MotorRepair};
    const Campaign *c = context;
    const CampaignCar *car = &c->cars[r->id - MARKET_CAR];
    unsigned choice = r->service;
    const char *const *lines = sheets[choice];
    panelClear();
    label(1, 0, *lines++, GOLD);
    clockLabel(34, 0, c->minute, PAPER);
    if (choice) field(2, *lines++, choice == 1 ? car->body : choice == 2 ? car->tyres : car->motor);
    field(3, *lines++, car->state);
    field(5, *lines++, r->spent);
    field(6, *lines, c->wallet.money);
    return waitFor(IS_PAL_SYSTEM ? 25 : 30, "A Anhalten  B Anhalten", !r->spent);
}

static int selectPaint(void *context, uint8_t current)
{
    unsigned id = *(const unsigned *)context;
    panelCar(id, current);
    int color = conversationChoose("Farbe", paints, GARAGE_COLORS + 1, current, 1);
    panelCar(0, 0);
    if (color >= 0 && color < GARAGE_COLORS)
    {
        panelCar(id, color);
        panelClear();
        label(1, 0, marketCar(id)->name, GOLD);
        label(3, 4, paints[color], PAPER);
        waitFor(IS_PAL_SYSTEM ? 150 : 180, "A Weiter", 2);
#ifdef __m68k__
        streetService(0);
#endif
        panelCar(0, 0);
    }
    return color;
}

static void repaint(Campaign *c, unsigned id)
{
    uint16_t cost = garageQuote(id, GARAGE_PAINT);
    int accept = cost && approve(LACKIEREN, cost, LACKIEREN_ANT);
    int status = garagePaint(c, id, accept, selectPaint, &id);
    if (status == GARAGE_REFUSED) conversationSay(MARKET_MARC, JAGUAR_COLOR);
    if (status == GARAGE_NO_MONEY) conversationSay(MARKET_MATT, NO_MONEY);
}

static void repair(Campaign *c, unsigned id, unsigned choice)
{
    if (choice == GARAGE_OVERHAUL &&
        !approve(GENERAL_OVERHOUL, garageQuote(id, choice), GENERAL_OVERHOUL_QUEST)) return;
    panelCar(id, c->cars[id - MARKET_CAR].color);
    int status = garageRepair(c, id, choice, progress, c);
#ifdef __m68k__
    if (status & (GARAGE_READY | GARAGE_STOPPED | GARAGE_NO_MONEY)) streetService(0);
#endif
    panelCar(0, 0);
    if (status & GARAGE_NO_MONEY) conversationSay(MARKET_MATT, NO_MONEY);
    if (status & GARAGE_READY) conversationSay(MARKET_MARC, REP_READY);
}

int garageVisit(Campaign *c)
{
    unsigned id = chooseCar(c);
    if (!id)
    {
        conversationSay(MARKET_MARC, REPAIR_HERE);
        return 0;
    }
    int choice = 0;
    for (;;)
    {
        panelCar(id, c->cars[id - MARKET_CAR].color);
        choice = conversationChoose(marketCar(id)->name, GARAGE, 6, choice, 1);
        panelCar(0, 0);
        if (choice < 0 || choice == 5) break;
        if (choice == GARAGE_PAINT) repaint(c, id);
        else repair(c, id, choice);
    }
    campaignAdvance(c, GARAGE_EXIT_MINUTES);
    return 1;
}
