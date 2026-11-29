#include "physics.h"
#include "switches.h"
#include "util.h"

static bool inBuilding(int floor, int room) {
    return floor >= 1 && floor <= NUM_FLOORS && room >= 1 && room <= ROOMS_PER_FLOOR;
}

static bool isStairLink(int fromF, int fromR, int toF, int toR) {
    if (fromR != 1 || toR != 1) {
        return false;
    }
    if ((fromF == 1 && toF == 2) || (fromF == 2 && toF == 1)) {
        return true;
    }
    if ((fromF == 2 && toF == 3) || (fromF == 3 && toF == 2)) {
        return true;
    }
    if ((fromF == 4 && toF == 5) || (fromF == 5 && toF == 4)) {
        return true;
    }
    return false;
}

static bool isLift1Room(int room) {
    return room == 2 || room == 3;
}

static bool isLift2Floor(int floor) {
    return floor == 2 || floor == 4 || floor == 5;
}

bool isDirectlyConnected(int fromF, int fromR, int toF, int toR,
                         const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                         char& outConnType) {
    outConnType = CONN_NONE;
    if (!inBuilding(fromF, fromR) || !inBuilding(toF, toR)) {
        return false;
    }
    if (fromF == toF && fromR == toR) {
        return false;
    }

    if (fromF == toF) {
        int left = fromR;
        int right = toR;
        if (left > right) {
            int swap = left;
            left = right;
            right = swap;
        }
        if (right == left + 1) {
            char conn = horizontalConn[fromF - 1][left - 1];
            if (conn == CONN_DOOR || conn == CONN_WINDOW ||
                conn == CONN_LOCKED_DOOR || conn == CONN_SOLID_WALL) {
                outConnType = conn;
                return true;
            }
        }
    }

    if (isStairLink(fromF, fromR, toF, toR)) {
        outConnType = 'S';
        return true;
    }

    if (isLift1Room(fromR) && isLift1Room(toR) &&
        ((fromF == 1 && toF == 2) || (fromF == 2 && toF == 1))) {
        outConnType = '1';
        return true;
    }

    if (fromR == 4 && toR == 4 && fromF != toF &&
        isLift2Floor(fromF) && isLift2Floor(toF)) {
        outConnType = '2';
        return true;
    }

    return false;
}

bool canTraverse(int targetFloor, int targetRoom, char connType,
                 const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                 int emergencyTripsLeft, bool lift2Operational) {
    if (targetFloor < 1 || targetRoom < 1) {
        return false;
    }

    if (connType == CONN_DOOR || connType == CONN_WINDOW || connType == 'S') {
        return true;
    }
    if (connType == CONN_LOCKED_DOOR) {
        return unlockFloor3Door(inventory, inventoryCount);
    }
    if (connType == '1') {
        return true;
    }
    if (connType == '2') {
        if (lift2Operational && hasItem(inventory, inventoryCount, ENT_LIFT_PASS)) {
            return true;
        }
        if (!lift2Operational &&
            hasItem(inventory, inventoryCount, ENT_EMERGENCY_CARD) &&
            emergencyTripsLeft > 0) {
            return true;
        }
        return false;
    }
    return false;
}

static int energyUsed = 0;
static int timeUsed = 0;

void resetResourceSpent() {
    energyUsed = 0;
    timeUsed = 0;
}

int resourceEnergySpent() {
    return energyUsed;
}

int resourceTimeSpent() {
    return timeUsed;
}

void applyResourceDelta(int& energy, int& time, int deltaEnergy, int deltaTime) {
    if (deltaEnergy < 0) {
        energyUsed = energyUsed + (-deltaEnergy);
    }
    if (deltaTime < 0) {
        timeUsed = timeUsed + (-deltaTime);
    }
    energy = clampInt(energy + deltaEnergy, 0, MAX_ENERGY);
    time = clampInt(time + deltaTime, 0, MAX_TIME);
}

void applyScoreDelta(int& score, int deltaScore) {
    score += deltaScore;
    if (score < 0) {
        score = 0;
    }
}

bool hasItem(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount, char itemSymbol) {
    if (inventory == nullptr || inventoryCount <= 0) {
        return false;
    }
    if (inventoryCount > MAX_INVENTORY_CAPACITY) {
        inventoryCount = MAX_INVENTORY_CAPACITY;
    }
    for (int i = 0; i < inventoryCount; i++) {
        if (inventory[i] == itemSymbol) {
            return true;
        }
    }
    return false;
}

bool addItem(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount, char itemSymbol) {
    if (inventory == nullptr) {
        return false;
    }
    if (inventoryCount < 0) {
        inventoryCount = 0;
    }
    if (inventoryCount >= MAX_INVENTORY_CAPACITY) {
        return false;
    }
    inventory[inventoryCount] = itemSymbol;
    inventoryCount++;
    return true;
}

bool removeItem(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount, char itemSymbol) {
    if (inventory == nullptr || inventoryCount <= 0) {
        return false;
    }
    if (inventoryCount > MAX_INVENTORY_CAPACITY) {
        inventoryCount = MAX_INVENTORY_CAPACITY;
    }
    for (int i = 0; i < inventoryCount; i++) {
        if (inventory[i] == itemSymbol) {
            for (int j = i; j < inventoryCount - 1; j++) {
                inventory[j] = inventory[j + 1];
            }
            inventoryCount--;
            inventory[inventoryCount] = ENT_NONE;
            return true;
        }
    }
    return false;
}
