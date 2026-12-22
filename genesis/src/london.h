#ifndef CLOU_LONDON_H
#define CLOU_LONDON_H

// LocationNr (LOCATION.LST index), distinct from TCMAIN object and scene IDs.
enum
{
    LONDON_HOLLAND = 0, LONDON_CARS = 1, LONDON_WATLING = 2, LONDON_ROOM = 3,
    LONDON_PUB = 4, LONDON_OFFICE = 5, LONDON_TOOLS = 6, LONDON_POLICE = 7,
    LONDON_TAXI = 8, LONDON_KIOSK_INSIDE = 9, LONDON_KIOSK = 10,
    LONDON_HOTEL = 48, LONDON_WALRUS = 49, LONDON_GARAGE = 50, LONDON_PARKING = 51,
    LONDON_PARKER = 52, LONDON_MALOYA = 53, LONDON_POOLY = 54, LONDON_STATION = 58,
    LONDON_POLICE_OFFICE = 59, LONDON_TRAIN = 75, LONDON_COUNT = 82, LONDON_NONE = 255
};

// Base scene menu bits before story restrictions or people present (gp.h).
enum
{
    LONDON_GO = 1, LONDON_WAIT = 2, LONDON_TALK = 4, LONDON_LOOK = 8,
    LONDON_INVESTIGATE = 16, LONDON_PLAN = 32, LONDON_CALL_TAXI = 64,
    LONDON_PHONE = 128, LONDON_INFO = 256, LONDON_SLEEP = 512
};

typedef struct
{
    unsigned short actions, openFrom, openTo, nameOffset;
    unsigned char objectId, picture, animation; // 0 if absent
    signed char minutes; // charged on leaving; -1 preserves SDL's 0xffffffff sentinel
    unsigned char exitCount, firstExit, sceneCode, buildingCode;
} LondonLocation;

// Immutable ROM. Invalid numbers return null, "", or ID 0. Some names have
// no scene (e.g. the monastery). The building ID is keyed by its exterior.
const LondonLocation *londonLocation(unsigned short nr);
const char *londonName(unsigned short nr); // MENU.FNT HUD: ASCII + 127/128/129 = ä/ö/ü
unsigned long londonSceneId(unsigned short nr);
unsigned long londonBuildingId(unsigned short nr);
unsigned short londonFromObject(unsigned short objectId); // LONDON_NONE if missing

// GO lists exits in SDL order, even closed ones. Check the destination at
// departure, before adding the source's minutes. Taxi is its own scene:
// list unlocked destination object IDs from the caller's taxi relations.
unsigned short londonExit(unsigned short nr, unsigned short index); // or LONDON_NONE
int londonOpen(unsigned short nr, unsigned short minute);
int londonCanGo(unsigned short from, unsigned short to, unsigned short minute);

#endif
