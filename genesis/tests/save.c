#include <assert.h>
#include <stdio.h>
#include "save.h"
#include "storage.h"

int main(void)
{
    GameState game, loaded;
    Plan plan, restored;
    gameNew(&game);
    planReset(&plan);
    assert(!saveStore(0, &game, &plan));
    assert(gameAccept(&game));
    for (unsigned short slot = 0; slot < STORAGE_SLOTS; ++slot)
    {
        assert(!savePresent(slot));
        assert(saveStore(slot, &game, &plan));
        assert(savePresent(slot));
        assert(planRecord(&plan, GO_RIGHT));
        assert(gameAdvance(&game, 60));
    }
    for (unsigned short slot = 0; slot < STORAGE_SLOTS; ++slot)
    {
        assert(saveRestore(slot, &loaded, &restored));
        assert(restored.count == slot && restored.end.x == 44 + 2 * slot);
        assert(loaded.minute == game.minute - (3 - slot) * 60);
        assert(gameValid(&loaded) && loaded.money == 18);
    }
    // Cut power just after committing the new plan, before invalidating the old game.
    storageHostWritesLeft = 7 + 13;
    assert(!saveStore(0, &game, &plan));
    storageHostWritesLeft = -1;
    assert(!saveRestore(0, &loaded, &restored));
    assert(restored.count == 2 && loaded.minute == game.minute - 60);
    assert(saveStore(0, &game, &plan));
    assert(gameFinish(&game, 190, 215));
    assert(saveStore(1, &game, &plan));
    assert(saveRestore(1, &loaded, &restored));
    assert(loaded.burglaries == 1 && loaded.loot == 190 && !gameFinish(&loaded, 190, 215));
    // Even a checksummed but impossible route must leave the caller untouched.
    unsigned char data[32];
    unsigned short size = storageRead(0, STORAGE_PLAN, data, sizeof(data));
    assert(size == 7);
    data[6] = OPEN_TILL;
    assert(storageWrite(0, STORAGE_PLAN, data, size));
    assert(!saveRestore(0, &loaded, &restored));
    assert(loaded.burglaries == 1 && restored.count == 3);
    // Schema 1 ended immediately after the burglary count. The shortcut
    // remains loadable after upgrading; never interpret missing inventory bytes.
    unsigned char legacy[40];
    assert(storageRead(1, STORAGE_GAME, legacy, sizeof(legacy)) == 40);
    size = storageRead(1, STORAGE_PLAN, data, sizeof(data));
    legacy[0] = data[0] = 1;
    assert(storageWrite(1, STORAGE_GAME, legacy, 29));
    assert(!saveRestore(1, &loaded, &restored));
    assert(storageWrite(1, STORAGE_PLAN, data, size));
    assert(saveRestore(1, &loaded, &restored) && loaded.loot == 190);
    gameNew(&game);
    assert(gameAdvance(&game, 77) && gamePub(&game) && gameAccept(&game));
    assert(!saveStore(0, &game, &plan));
    assert(gameOrganize(&game, 12, game.tools | (1UL << 9), game.cars, 9802, 30, 152));
    assert(saveStore(0, &game, &plan));
    assert(saveRestore(0, &loaded, &restored));
    assert(loaded.driver == 9802 && loaded.share == 30 && loaded.money == 12);
    assert(loaded.cars == game.cars && loaded.tools == game.tools && loaded.minute == 812);
    assert(gameFinish(&loaded, 190, 215) && gameSettle(&loaded, 64));
    assert(saveStore(0, &loaded, &restored));
    assert(saveRestore(0, &game, &plan) && !gameSettle(&game, 64));
    assert(!game.loot && game.money == 64 && game.burglaries == 1);
    puts("Save pairs: three slots, power cut, malformed command, spent job and v1 migration passed");
}
