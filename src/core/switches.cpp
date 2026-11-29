#include "switches.h"
#include "physics.h"
#include "util.h"

static bool isLift2Floor(int floor) {
    return floor == 2 || floor == 4 || floor == 5;
}

bool canUseLift1(int fromFloor, int toFloor) {
    return (fromFloor == 1 && toFloor == 2) || (fromFloor == 2 && toFloor == 1);
}

bool canUseLift2(int fromFloor, int toFloor, bool lift2Operational, int emergencyTripsLeft) {
    if (fromFloor == toFloor) {
        return false;
    }
    if (!isLift2Floor(fromFloor) || !isLift2Floor(toFloor)) {
        return false;
    }
    if (lift2Operational) {
        return true;
    }
    return emergencyTripsLeft > 0;
}

bool unlockFloor3Door(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount) {
    return hasItem(inventory, inventoryCount, ENT_MASTER_KEY);
}

bool installFuseControlPanel(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                             bool objectives[NUM_OBJECTIVES], int& score) {
    if (objectives == nullptr) {
        return false;
    }
    if (objectives[OBJ_FUSE_INSTALLED]) {
        return false;
    }
    if (!removeItem(inventory, inventoryCount, ENT_FUSE)) {
        return false;
    }
    objectives[OBJ_FUSE_COLLECTED] = true;
    objectives[OBJ_FUSE_INSTALLED] = true;
    objectives[OBJ_LIFT2_ACTIVE] = true;
    applyScoreDelta(score, SCORE_INSTALL_FUSE);
    return true;
}

bool verifyCabinetCode(const char* enteredCode, const bool objectives[NUM_OBJECTIVES]) {
    if (enteredCode == nullptr || objectives == nullptr) {
        return false;
    }
    if (!stringEquals(enteredCode, "427")) {
        return false;
    }
    if (!objectives[OBJ_CLUE_4] || !objectives[OBJ_CLUE_2] || !objectives[OBJ_CLUE_7]) {
        return false;
    }
    return true;
}
