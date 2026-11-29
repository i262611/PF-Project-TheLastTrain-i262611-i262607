#include "viewer_iface.h"
#include "level.h"
#include "util.h"

#include <cstdio>
#include <iostream>

static const char* roomName(int floor, int room) {
    static const char* names[NUM_FLOORS][ROOMS_PER_FLOOR] = {
        {"Entrance Lobby", "Reception", "Waiting Area", "Utility Room"},
        {"Lounge", "Archive", "Lab", "Meeting Room"},
        {"Stairwell Annex", "Security Vestibule", "Animal Room", "Control Room"},
        {"First Aid Station", "Medical Room", "Maintenance Corridor", "Office"},
        {"Security Room", "Train Boarding Platform", "Storage Room", "Observation Deck"}
    };
    if (floor < 1 || floor > NUM_FLOORS || room < 1 || room > ROOMS_PER_FLOOR) {
        return "Unknown Room";
    }
    return names[floor - 1][room - 1];
}

static const char* objectiveLabel(int index) {
    if (index == OBJ_MASTER_KEY) return "Master Key collected";
    if (index == OBJ_CLUE_4) return "Clue digit 4 found";
    if (index == OBJ_CLUE_2) return "Clue digit 2 found";
    if (index == OBJ_CLUE_7) return "Clue digit 7 found";
    if (index == OBJ_CABINET_UNLOCKED) return "Cabinet unlocked";
    if (index == OBJ_TRAIN_KEY) return "Train Key acquired";
    if (index == OBJ_FUSE_COLLECTED) return "Fuse collected";
    if (index == OBJ_FUSE_INSTALLED) return "Fuse installed";
    if (index == OBJ_LIFT_PASS) return "Lift Pass collected";
    if (index == OBJ_LIFT2_ACTIVE) return "Lift 2 repaired";
    if (index == OBJ_PASSENGER_RESCUED) return "Passenger rescued";
    if (index == OBJ_CAT_CARRIER) return "Cat Carrier collected";
    if (index == OBJ_CAT_SECURED) return "Cat secured";
    if (index == OBJ_TRAIN_PREPARED) return "Train prepared";
    if (index == OBJ_MISSION_WON) return "Mission won";
    if (index == OBJ_MISSION_FAILED) return "Mission failed";
    return "Objective";
}

void renderDashboard(int playerFloor, int playerRoom, int energy, int time, int score,
                     const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                     int emergencyTripsLeft) {
    char title[96];
    std::snprintf(title, sizeof(title), "F%d-R%d  %s",
                  playerFloor, playerRoom, roomName(playerFloor, playerRoom));
    printHeader(title);
    std::cout << "Energy: " << energy << "/" << MAX_ENERGY
              << "    Time: " << time << "/" << MAX_TIME
              << "    Score: " << score << "\n";
    std::cout << "Emergency Lift 2 trips left: " << emergencyTripsLeft << "\n";
    std::cout << "Inventory: ";
    if (inventory == nullptr || inventoryCount <= 0) {
        std::cout << "(empty)\n";
    } else {
        int shown = inventoryCount;
        if (shown > MAX_INVENTORY_CAPACITY) {
            shown = MAX_INVENTORY_CAPACITY;
        }
        for (int i = 0; i < shown; i++) {
            if (i > 0) {
                std::cout << ", ";
            }
            std::cout << inventory[i] << " " << getEntityName(inventory[i]);
        }
        std::cout << "\n";
    }
}

void renderRoomDetails(int floor, int room,
                       const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                       int entityCount) {
    std::cout << "In the room:\n";
    if (roomEntities == nullptr || floor < 1 || floor > NUM_FLOORS ||
        room < 1 || room > ROOMS_PER_FLOOR || entityCount <= 0) {
        std::cout << "  Nothing that you can interact with.\n";
        return;
    }
    if (entityCount > MAX_ENTITIES_PER_ROOM) {
        entityCount = MAX_ENTITIES_PER_ROOM;
    }
    for (int i = 0; i < entityCount; i++) {
        char symbol = roomEntities[floor - 1][room - 1][i];
        std::cout << "  " << symbol << "  " << getEntityName(symbol) << "\n";
    }
}

void renderAsciiBuilding(int playerFloor, int playerRoom) {
    printHeader("BUILDING MAP");
    const char* links[NUM_FLOORS][3] = {
        {"W", "L1", "D"},
        {"D", "L1", "D"},
        {"L", "W", "D"},
        {"W", "#", "D"},
        {"D", "D", "W"}
    };
    for (int floor = NUM_FLOORS; floor >= 1; floor--) {
        std::cout << "F" << floor << " ";
        for (int room = 1; room <= ROOMS_PER_FLOOR; room++) {
            if (floor == playerFloor && room == playerRoom) {
                std::cout << "[YOU]";
            } else {
                std::cout << "[R" << room << "]";
            }
            if (room < ROOMS_PER_FLOOR) {
                std::cout << "--" << links[floor - 1][room - 1] << "--";
            }
        }
        if (floor == 2 || floor == 4 || floor == 5) {
            std::cout << "   L2";
        }
        std::cout << "\n";
    }
    std::cout << "Stairs: F1-R1 <-> F2-R1 <-> F3-R1, and F4-R1 <-> F5-R1\n";
    std::cout << "L1 joins F1-R2/R3 with F2-R2/R3. L2 joins R4 on floors 2, 4 and 5.\n";
    std::cout << "D door, W window, L locked door, # wall. [YOU] is your room.\n";
}

void renderObjectivesChecklist(const bool objectives[NUM_OBJECTIVES]) {
    printHeader("OBJECTIVES");
    if (objectives == nullptr) {
        std::cout << "No objective list is available.\n";
        return;
    }
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        std::cout << (objectives[i] ? "[x] " : "[ ] ");
        std::cout << objectiveLabel(i) << "\n";
    }
}
