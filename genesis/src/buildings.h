#ifndef CLOU_BUILDINGS_H
#define CLOU_BUILDINGS_H

#include <stdint.h>

// Original database numbers throughout; positions are unzoomed SDL pixels.
enum { BUILDING_LEFT = 1, BUILDING_RIGHT = 2, BUILDING_UP = 4, BUILDING_DOWN = 8 };
enum { BUILDING_VERTICAL = 1, BUILDING_OPEN = 2, BUILDING_UNLOCKED = 4, BUILDING_TAKE = 8,
       BUILDING_ACCESS = 16, BUILDING_BUSY = 32, BUILDING_OFF = 64 };
enum { BUILDING_CLOCK = 2, BUILDING_STAIR = 3, BUILDING_LOCK = 4, BUILDING_ALARM = 5,
       BUILDING_POWER = 6, BUILDING_LOOT = 7 };
enum { BUILDING_WALL, BUILDING_FURNITURE, BUILDING_ADDON, BUILDING_SPECIAL, BUILDING_DOOR };
enum { BUILDING_NO_FLOOR = 32, BUILDING_MICRO = 64, BUILDING_OCCUPIED = 128 };

typedef struct
{
    uint32_t id, value;
    uint16_t carX, carY, policeSeconds, guardSeconds;
    uint8_t firstFloor, floorCount, location, escapeRoute, routeLength;
    uint8_t guardRate, guardStrength, maxVolume, radioGuarding, disk;
    uint8_t firstSpot, spotCount;
} BuildingDef;

typedef struct
{
    uint32_t controller;
    uint16_t firstPoint;
    uint8_t floor, contact, size, seconds, count; // floor 255 = orphan; contact = Profi area matches
} BuildingSpot;

typedef struct { uint16_t x, y; } BuildingPoint;

typedef struct
{
    uint32_t id, base;
    uint16_t firstObject, objectCount, firstLink, linkCount, firstRoom, roomCount;
    uint8_t index, darkness, guardMask; // bit n: guard 508500+n starts here
    uint8_t sheet16, sheet32, sheet48, floorSheet;
    uint16_t startX[6], startY[6]; // plPrepareSprite: four burglars, two guard slots
} BuildingFloor;

typedef struct
{
    uint16_t offset, x; // ID = floor->base + offset
    uint8_t y, item, state, chained; // alarm = 1, power = 2
} BuildingObject;

typedef struct
{
    uint16_t id;
    uint8_t size, frame, type, layer; // sprite index = frame + (state & 3)
    uint8_t dx, dy, width, height;   // inclusive reach box, relative to sprite
} BuildingItem;

typedef struct
{
    uint32_t target, value; // stairs: destination area; clocks: own ID and seconds
    uint16_t offset, kind;  // source ID = floor->base + offset
} BuildingLink;

typedef struct
{
    uint16_t offset, left, top, width, height;
} BuildingRoom;

// Immutable ROM views. Floor 0 is the starting area. Indexed queries return
// null past the end. Object indices are local to the floor, in draw order.
unsigned buildingCount(void);
const BuildingDef *buildingAt(unsigned index);
const BuildingDef *buildingFind(uint32_t id);
const BuildingSpot *buildingSpot(const BuildingDef *building, unsigned index);
const BuildingPoint *buildingPoint(const BuildingSpot *spot, unsigned index);
const BuildingFloor *buildingFloor(const BuildingDef *building, unsigned index);
const BuildingFloor *buildingArea(uint32_t id);
const BuildingRoom *buildingRoom(const BuildingFloor *floor, unsigned index);
const BuildingLink *buildingLink(const BuildingFloor *floor, unsigned index);
const BuildingObject *buildingObject(const BuildingFloor *floor, unsigned index);
int buildingObjectIndex(const BuildingFloor *floor, uint32_t id); // -1 if absent
const BuildingItem *buildingItem(const BuildingObject *object);
int buildingInReach(const BuildingObject *object, int x, int y, unsigned direction);

// For movement pass NULL for the initial layout, or a caller-owned copy of
// objectCount state bytes, in floor order. Only BUILDING_OPEN affects collision.
uint8_t buildingCell(const BuildingFloor *floor, int x, int y);
uint8_t buildingMicroLimit(const BuildingFloor *floor, int x, int y);
int buildingSolid(const BuildingFloor *floor, const uint8_t *states, int x, int y);
// Test a two-pixel step FROM x,y; nonzero means blocked.
int buildingBlocked(const BuildingFloor *floor, const uint8_t *states, int x, int y, unsigned direction);
uint32_t buildingRomBytes(void);

#endif
