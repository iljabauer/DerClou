#include "london.h"
#include "london_data.h"

_Static_assert(sizeof(locations) / sizeof(locations[0]) == LONDON_COUNT, "Location count changed");
_Static_assert(sizeof(LondonLocation) == 16, "Unexpected ROM record layout");

const LondonLocation *londonLocation(unsigned short nr)
{
    return nr < LONDON_COUNT ? &locations[nr] : 0;
}

const char *londonName(unsigned short nr)
{
    const LondonLocation *loc = londonLocation(nr);
    return loc ? names + loc->nameOffset : "";
}

unsigned long londonSceneId(unsigned short nr)
{
    const LondonLocation *loc = londonLocation(nr);
    return loc ? (unsigned long)loc->sceneCode << 18 : 0;
}

unsigned long londonBuildingId(unsigned short nr)
{
    const LondonLocation *loc = londonLocation(nr);
    return loc && loc->buildingCode ? 509000UL + loc->buildingCode - 1 : 0;
}

unsigned short londonFromObject(unsigned short objectId)
{
    if (objectId)
        for (unsigned short nr = 0; nr < LONDON_COUNT; ++nr)
            if (locations[nr].objectId == objectId) return nr;
    return LONDON_NONE;
}

unsigned short londonExit(unsigned short nr, unsigned short index)
{
    const LondonLocation *loc = londonLocation(nr);
    return loc && index < loc->exitCount ? exits[loc->firstExit + index] : LONDON_NONE;
}

int londonOpen(unsigned short nr, unsigned short minute)
{
    const LondonLocation *loc = londonLocation(nr);
    // StdHandle(GO) skips the hours check for scenes without an object (e.g. Taxi).
    return loc && loc->sceneCode && minute < 1440 && minute >= loc->openFrom && minute <= loc->openTo;
}

int londonCanGo(unsigned short from, unsigned short to, unsigned short minute)
{
    const LondonLocation *loc = londonLocation(from);
    if (!loc || !(loc->actions & LONDON_GO) || !londonOpen(to, minute)) return 0;
    for (unsigned short i = 0; i < loc->exitCount; ++i)
        if (exits[loc->firstExit + i] == to) return 1;
    return 0;
}
