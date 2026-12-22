// Host regression against SDL InitStory(STORY_DAT) + InitData (Profi edition).
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "london.h"

static void checkGraph(void)
{
    unsigned scenes = 0, objects = 0, buildings = 0, pictures = 0, exits = 0;
    for (unsigned short nr = 0; nr < LONDON_COUNT; ++nr)
    {
        const LondonLocation *loc = londonLocation(nr);
        const unsigned char *label = (const unsigned char *)londonName(nr);
        assert(loc && *label);
        for (; *label; ++label) assert(*label >= 32 && *label <= 129);
        if (loc->objectId)
        {
            ++objects;
            assert(londonFromObject(loc->objectId) == nr);
        }
        if (loc->picture) ++pictures;
        if (londonSceneId(nr)) ++scenes;
        if (londonBuildingId(nr)) ++buildings;
        for (unsigned short i = 0; i < loc->exitCount; ++i)
        {
            unsigned short to = londonExit(nr, i);
            assert(londonSceneId(to) && to != nr);
            if (loc->actions & LONDON_GO) assert(londonCanGo(nr, to, londonLocation(to)->openFrom));
            ++exits;
        }
        assert(londonExit(nr, loc->exitCount) == LONDON_NONE);
        if (loc->actions & LONDON_CALL_TAXI) assert(londonCanGo(nr, LONDON_TAXI, 1439));
    }
    assert(LONDON_COUNT == 82 && scenes == 78 && objects == 78 && buildings == 28);
    assert(pictures == 51 && exits == 123);
    assert(!londonLocation(LONDON_COUNT) && !*londonName(LONDON_NONE));
    assert(!londonSceneId(65535) && !londonBuildingId(65535));
    assert(londonFromObject(0) == LONDON_NONE && londonFromObject(65535) == LONDON_NONE);
    assert(londonExit(LONDON_NONE, 0) == LONDON_NONE);
    assert(!londonCanGo(LONDON_NONE, LONDON_HOLLAND, 543));
    assert(!londonCanGo(LONDON_HOLLAND, LONDON_NONE, 543));
    assert(!londonOpen(60, 543) && !londonOpen(LONDON_HOLLAND, 1440));
}

static void checkTravel(void)
{
    const LondonLocation *station = londonLocation(LONDON_STATION);
    assert(station->objectId == 152 && londonSceneId(LONDON_STATION) == 21495808UL);
    assert(station->picture == 150 && station->animation == 132);
    assert(station->actions == (LONDON_GO | LONDON_WAIT | LONDON_LOOK | LONDON_CALL_TAXI | LONDON_INFO));
    assert(station->exitCount == 3 && londonExit(LONDON_STATION, 0) == LONDON_HOLLAND);
    assert(londonExit(LONDON_STATION, 1) == LONDON_TAXI);
    assert(londonExit(LONDON_STATION, 2) == LONDON_TRAIN);
    assert(londonExit(LONDON_TRAIN, 0) == LONDON_STATION && londonSceneId(LONDON_TRAIN) == 50855936UL);

    // Standard scene time only; story interruptions are charged separately.
    unsigned short minute = 543;
    assert(!londonCanGo(LONDON_STATION, LONDON_PUB, minute));
    assert(londonCanGo(LONDON_STATION, LONDON_HOLLAND, minute));
    minute += station->minutes;
    assert(minute == 563 && londonExit(LONDON_HOLLAND, 4) == LONDON_PUB);
    assert(londonCanGo(LONDON_HOLLAND, LONDON_PUB, minute));
    minute += londonLocation(LONDON_HOLLAND)->minutes;
    assert(minute == 571 && !strcmp(londonName(LONDON_PUB), "Fat Man's Pub"));
    assert(londonLocation(LONDON_PUB)->minutes == 15);
    assert(londonCanGo(LONDON_HOTEL, LONDON_ROOM, minute));
    assert(londonSceneId(LONDON_ROOM) == 2097152UL && (londonLocation(LONDON_ROOM)->actions & LONDON_PLAN));

    // DoneTaxi lists relation targets, not a second set of fixed GO exits.
    assert(!londonLocation(LONDON_TAXI)->exitCount && londonLocation(LONDON_TAXI)->minutes == 20);
    assert(londonFromObject(104) == LONDON_KIOSK && londonBuildingId(LONDON_KIOSK) == 509000UL);
    assert(!strcmp(londonName(LONDON_KIOSK), "Kiosk, Fulham"));
    assert(londonLocation(LONDON_KIOSK)->actions & LONDON_INVESTIGATE);
    assert(londonCanGo(LONDON_KIOSK, LONDON_KIOSK_INSIDE, 0)); // SDL hours 0..0 inclusive
    assert(!londonCanGo(LONDON_KIOSK, LONDON_KIOSK_INSIDE, 1));
    assert(!strcmp(londonName(LONDON_TOOLS), "Werkzeugh\177ndler"));
    assert(!strcmp(londonName(LONDON_OFFICE), "Cars & Vans B\201ro"));
    assert(!londonCanGo(LONDON_WATLING, LONDON_TOOLS, 479));
    assert(londonCanGo(LONDON_WATLING, LONDON_TOOLS, 480));
    assert(londonCanGo(LONDON_WATLING, LONDON_TOOLS, 1140)); // arrival after closing is OK
    assert(!londonCanGo(LONDON_WATLING, LONDON_TOOLS, 1141));

    assert(londonExit(65, 0) == 66 && londonExit(66, 0) == 65);
    assert(londonLocation(65)->minutes == 57 && londonLocation(66)->minutes == 17);
    assert(londonBuildingId(66) == 509019UL && londonBuildingId(81) == 509108UL);
    assert(londonLocation(62)->minutes == -1);
}

int main(void)
{
    checkGraph();
    checkTravel();
    puts("London: location, route, time and opening-hour checks passed");
    return 0;
}
