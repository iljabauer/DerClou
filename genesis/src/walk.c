#include "walk.h"
#include "streets.h"
#include "agency.h"
#include "chapters.h"
#include "conversation.h"
#include "garage_ui.h"
#include "information.h"
#include "investigate.h"
#include "observation_ui.h"
#include "opening_events.h"
#include "panel.h"
#include "residents.h"
#include "travel.h"
#include "cues.h"

#ifdef __m68k__
#include <genesis.h>
#elif !defined(IS_PAL_SYSTEM)
#define IS_PAL_SYSTEM 0
#endif

// DoneTaxi enumerates the newest relation first. Campaign passwords store
// membership only; use the Profidisk story's AddTaxiLocation order in reverse.
static const uint8_t taxiOrder[] = {
    25, 81,45,41, 79,37,43, 61, 77,39,27, 70,29,31, 74,33,35, 72,14,
    75,16,22, 68,12,20,18,10, 1,2, 58,0
};
enum { PAGE = 6, OBSERVE = LONDON_COUNT, INSPECT, TRADE, SERVICE, CANCEL_TAXI, SABIEN = 62 };

// DoneInsideHouse uses the next location's building. LinkScenes excludes
// the kiosk; neither the grave nor the train has a separate interior.
static uint32_t interior(unsigned here)
{
    const LondonLocation *loc = londonLocation(here);
    if (here == LONDON_KIOSK_INSIDE || !(loc->actions & LONDON_LOOK) ||
        loc->exitCount != 1 || londonExit(here, 0) != here + 1) return 0;
    return londonBuildingId(here + 1);
}

// Keep the GO order, including closed doors. Matt can reach the train on
// foot even before it is a target, and the grave via Highgate (22).
static unsigned choices(const Campaign *c, unsigned here, uint8_t *items)
{
    unsigned n = 0;
    if (here == LONDON_TAXI)
    {
        for (unsigned i = 0; i < sizeof taxiOrder; ++i)
            if (campaignTaxi(c, taxiOrder[i])) items[n++] = taxiOrder[i];
        items[n++] = CANCEL_TAXI;
        return n;
    }
    const LondonLocation *loc = londonLocation(here);
    if (loc->actions & LONDON_GO)
        for (unsigned i = 0; i < loc->exitCount; ++i) items[n++] = londonExit(here, i);
    if (c->phase == CAMPAIGN_FLIGHT) return n;
    if (agencyCanVisit(here)) items[n++] = TRADE;
    if (here == LONDON_GARAGE) items[n++] = SERVICE;
    if (interior(here)) items[n++] = INSPECT;
    if (loc->actions & LONDON_INVESTIGATE)
    {
        uint32_t id = londonBuildingId(here);
        const CampaignBuilding *info = campaignBuilding(c, id);
        // Victoria's third exit goes straight to the Postzug, before the
        // first burglary unlocks it as a taxi destination.
        if (info && !info->completed && id != CAMPAIGN_TOWER &&
            (here == LONDON_TRAIN || campaignTaxi(c, here == 23 ? 22 : here)))
            items[n++] = OBSERVE;
    }
    return n;
}

// Facades can have names longer than the panel. Keep the street address
// for the detail row when choosing a taxi destination.
static const char *place(unsigned nr, unsigned row, unsigned color)
{
    const char *name = londonName(nr);
    char text[31];
    unsigned n = 0;
    while (name[n] && name[n] != ',' && n < sizeof text - 1)
    {
        text[n] = name[n];
        ++n;
    }
    text[n] = 0;
    label(row ? 3 : 1, row, text, color);
    return name[n] == ',' ? name + n + 2 : "";
}

static int openDoor(const Campaign *c, unsigned here, unsigned to)
{
    // Sabien's flat has no regular visit duration (-1). Its story scene
    // must take over, and only while a visit or reunion is still possible.
    if (to == SABIEN && !narrativeEligible(&c->history, 32243712UL, SABIEN) &&
        !narrativeEligible(&c->history, 38273024UL, SABIEN) &&
        !narrativeEligible(&c->history, 40632320UL, SABIEN)) return 0;
    return londonCanGo(here, to, c->minute);
}

static int canReadInfo(const Campaign *c, unsigned here, unsigned count)
{
    return here != LONDON_TAXI && count <= PAGE &&
           (campaignActions(c, londonLocation(here)->actions) & LONDON_INFO);
}

static unsigned prompt(const char *hint, unsigned mask)
{
    unsigned held = padRead();
    panelMenu(MENU_NORMAL, hint);
    for (;;)
    {
        unsigned buttons = nextFrame(), pressed = buttons & ~held & mask;
        if (pressed) return pressed;
        held = buttons;
    }
}

// tcWait advances immediately, then allows a second to stop between hours.
// On NEW_PEOPLE, wait for a fresh choice so holding C can't skip a visitor.
static unsigned waitKey(unsigned hours, unsigned notices)
{
    if (notices & RESIDENT_ARRIVAL)
    {
        char count[] = "Warten: 00/16";
        count[8] += hours / 10;
        count[9] += hours % 10;
        label(2, 3, "Es ist wieder jemand gekommen.", GOLD);
        label(2, 5, count, PAPER);
        const unsigned stop = PAD_A | PAD_B | PAD_START;
        if (!(notices & RESIDENT_LIMIT))
            return (prompt("C Weiter warten  B Anhalten", PAD_C | stop) & stop) ? 0 : PAD_C;
        prompt("A Weiter", stop);
    }
    else
    {
        const unsigned hz = IS_PAL_SYSTEM ? 50 : 60;
        char hint[] = "C loslassen: Warten abbrechen 00/16";
        hint[30] += hours / 10;
        hint[31] += hours % 10;
        panelMenu(MENU_NORMAL, hint);
        unsigned frame = 0;
        for (; frame < hz; ++frame)
        {
            unsigned buttons = nextFrame();
            if (!(buttons & PAD_C) || (buttons & (PAD_A | PAD_B | PAD_START))) break;
        }
        if (!(notices & RESIDENT_LIMIT)) return frame == hz ? PAD_C : 0;
    }

    // THECLOUD.TXT, WURZEL_SEPP.
    static const NarrativeText thought = {
        .speaker = "Matt Stuvysunt", .portrait = 7,
        .text = "Wenn ich hier noch weiter herumstehe,\nwachse ich fr" UE "her oder sp" AE "ter an."
    };
    narrativePanel(0, &(NarrativeEvent){.kind = NARRATIVE_SAY, .text = &thought});
    return 0;
}

static unsigned menu(const Campaign *c, unsigned here, const uint8_t *items,
                     unsigned count, unsigned cursor, unsigned hours, unsigned notices,
                     unsigned actions)
{
    const LondonLocation *loc = londonLocation(here);
    // Reserve a row for the six-button actions. Keep the original exit
    // order and the full six-item taxi pages.
    unsigned first = cursor / PAGE * PAGE;
    unsigned visible = actions ? PAGE - 1 : PAGE;
    if (cursor >= first + visible) ++first;
    const char *address = "";
    panelClear();
    place(here, 0, GOLD);
    clockLabel(34, 0, c->minute, PAPER);
    if (notices & RESIDENT_ARRIVAL) return waitKey(hours, notices);
    if (count > PAGE)
    {
        char page[] = "< 1/1 >";
        page[2] += cursor / PAGE;
        page[4] += (count - 1) / PAGE;
        label(1, 1, page, PAPER);
    }
    if (actions & LONDON_LOOK) label(3, 7, "X Umsehen", GOLD);
    if (actions & LONDON_TALK) label(18, 7, "Y Reden", GOLD);
    if (actions & LONDON_PHONE) label(28, 7, "Z Telefon", GOLD);
    for (unsigned i = first; i < count && i < first + visible; ++i)
    {
        unsigned row = 2 + i - first, color = i == cursor ? GOLD : PAPER;
        if (i == cursor) label(1, row, ">", GOLD);
        if (items[i] == TRADE) label(3, row, "Handel", color);
        else if (items[i] == SERVICE) label(3, row, "Werkstatt", color);
        else if (items[i] == OBSERVE) label(3, row, "Beobachten", color);
        else if (items[i] == INSPECT) label(3, row, "Umsehen (19 Min.)", color);
        else if (items[i] == CANCEL_TAXI) label(3, row, "...doch nicht!", color);
        else
        {
            const char *street = place(items[i], row, color);
            if (i == cursor) address = street;
        }
    }
    unsigned to = items[cursor];
    if (to == OBSERVE || to == INSPECT)
    {
        uint32_t id = to == INSPECT ? interior(here) : londonBuildingId(here);
        unsigned known = campaignBuilding(c, id)->exactlyness;
        char text[] = "Kenntnis: 000 / 255";
        text[10] += known / 100;
        text[11] += known / 10 % 10;
        text[12] += known % 10;
        label(2, 8, text, PAPER);
    }
    else if (to != TRADE && to != SERVICE)
    {
        char duration[] = "00 Min.";
        duration[0] += loc->minutes / 10;
        duration[1] += loc->minutes % 10;
        label(31, 8, duration, GOLD);
        const LondonLocation *dest = londonLocation(to);
        if (here == LONDON_TAXI) label(2, 8, address, PAPER);
        else if (!openDoor(c, here, to)) label(2, 8, "Geschlossen", GOLD);
        else if (dest->openFrom || dest->openTo < 1439) label(2, 8, "Ge" OE "ffnet", PAPER);
        if (dest && (dest->openFrom || dest->openTo < 1439))
        {
            clockLabel(15, 8, dest->openFrom, PAPER);
            label(21, 8, "-", PAPER);
            clockLabel(23, 8, dest->openTo, PAPER);
        }
    }
    if (hours) return waitKey(hours, notices);
    const char *keys = loc->actions & LONDON_WAIT ? "A W" AE "hlen  C 1h/mehr" : "A W" AE "hlen";
    if (to == LONDON_TAXI && (loc->actions & LONDON_CALL_TAXI))
        keys = loc->actions & LONDON_WAIT ? "A Zum Taxi  START Taxi rufen  C 1h" :
                                           "A Zum Taxi  START Taxi rufen";
    else if (here == LONDON_ROOM) keys = c->phase == CAMPAIGN_FLIGHT ?
        "A Gehen  C 1h/mehr  B Reise sichern" : "A OK  C 1h/mehr  <> Info  B Hotel";
    else if (here == LONDON_TAXI)
        keys = count > PAGE ? "A Fahren  <> Seite  B Doch nicht" : "A Fahren  B Doch nicht";
    else if (canReadInfo(c, here, count))
        keys = loc->actions & LONDON_WAIT ? "A OK  C 1h/mehr  <> Info" : "A OK  <> Info";
    return prompt(keys, ~0u);
}

void walkLondon(Campaign *c, unsigned short here)
{
    unsigned pickup = LONDON_NONE, taxiCursor = 0;
    // One active street menu. Keep the destinations off the stack while
    // a story interrupts the journey and draws a portrait.
    static uint8_t items[sizeof taxiOrder + 1];
    while (c && here < LONDON_COUNT && !c->ending && c->phase <= CAMPAIGN_FLIGHT && !campaignPending(c))
    {
        const LondonLocation *loc = londonLocation(here);
        unsigned count = choices(c, here, items);
        if (!count || loc->minutes < 0) return;
        unsigned cursor = here == LONDON_TAXI && taxiCursor < count - 1 ? taxiCursor : 0;
        ResidentWait wait = {0};
        unsigned notices = 0;
        // StdDone enables Talk when someone is present and keeps it until
        // scene exit. The special shop, taxi and interior menus override it.
        int standard = here != LONDON_TAXI && here != LONDON_GARAGE &&
                       !agencyCanVisit(here) && !interior(here);
        unsigned actions = here == LONDON_TAXI || interior(here) ? 0 : loc->actions & LONDON_LOOK;
        if (standard) actions |= loc->actions & (LONDON_TALK | LONDON_PHONE);
        actions = campaignActions(c, actions);
        residentsShop(c, here, 1);
        for (;;)
        {
            // StdDone refreshes the hosts only outside tcWait.
            if (!wait.hours && residentsMenu(c, here) && standard) actions |= campaignActions(c, LONDON_TALK);
            uint32_t building = interior(here);
            const CampaignBuilding *info = building ? campaignBuilding(c, building) : 0;
            if (info) streetInterior(here, info->exactlyness);
            else travelScene(here);
            unsigned key = menu(c, here, items, count, cursor, wait.hours, notices, actions);
            if (key & PAD_B)
            {
                if (here == LONDON_ROOM) return;
                if (here != LONDON_TAXI) continue;
                // DoneTaxi: B and "...doch nicht!" take the same timed exit.
                cursor = count - 1;
                key = PAD_A;
            }
            if (key & PAD_UP) cursor = cursor ? cursor - 1 : count - 1;
            else if (key & PAD_DOWN) cursor = (cursor + 1) % count;
            else if ((key & (PAD_LEFT | PAD_RIGHT)) && canReadInfo(c, here, count))
            {
                campaignAdvance(c, 1);
                information(c);
            }
            else if (key & PAD_LEFT) cursor = cursor >= PAGE ? cursor - PAGE : 0;
            else if (key & PAD_RIGHT) cursor = cursor + PAGE < count ? cursor + PAGE : count - 1;
            else if ((key & PAD_X) && (actions & LONDON_LOOK)) conversationLook(c, here);
            else if ((key & PAD_Y) && (actions & LONDON_TALK)) conversationTalk(c, here);
            else if ((key & PAD_Z) && (actions & LONDON_PHONE)) conversationPhone(c);
            else if ((key & PAD_C) && (loc->actions & LONDON_WAIT))
            {
                notices = residentsWait(c, here, &wait);
                continue;
            }
            else if (key & (PAD_A | PAD_START))
            {
                unsigned to = items[cursor];
                if (to == SERVICE)
                {
                    if (garageVisit(c)) continue;
                    to = londonExit(here, 0);
                }
                if (to == TRADE) agencyVisit(c, here);
                else if (to == OBSERVE) observationVisit(c, londonBuildingId(here));
                else if (to == INSPECT)
                {
                    uint32_t id = interior(here);
                    investigateInterior(id, campaignBuilding(c, id)->exactlyness);
                    campaignAdvance(c, 19);
                }
                else
                {
                    if (here == LONDON_TAXI)
                    {
                        if (to == CANCEL_TAXI)
                        {
                            narrativeRead("LOVELY_TAXI");
                            to = pickup;
                        }
                        else taxiCursor = cursor;
                    }
                    else if (!openDoor(c, here, to)) continue;
                    if (to == LONDON_TAXI && (key & PAD_START) && (loc->actions & LONDON_CALL_TAXI))
                        cueTaxi();
                    residentsShop(c, here, 0);
                    narrativeRecord(&c->history, londonSceneId(here));
                    campaignAdvance(c, loc->minutes);
                    unsigned next = c->burglaries ? chaptersArrive(c, to) : openingArrive(c, to);
                    // A cancelled arrival can't bypass a locked scene or
                    // open the hotel menu. The journey is already paid for.
                    if (next == LONDON_NONE) next = here == LONDON_TAXI ? pickup : here;
                    if (next == LONDON_TAXI) pickup = here;
                    here = next;
                    break;
                }
            }
            wait = (ResidentWait){0};
            notices = 0;
        }
    }
}
