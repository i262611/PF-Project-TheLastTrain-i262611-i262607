#include "simulator.h"
#include "physics.h"
#include "switches.h"
#include "logger.h"
#include "viewer_iface.h"
#include "level.h"
#include "util.h"

#include <cstdio>
#include <cstring>
#include <iostream>

static const char* SAVE_FILE = "./out/savegame.txt";
static const char* SUMMARY_FILE = "./out/game_summary.txt";

static bool readLine(char* buffer, int size) {
    if (buffer == nullptr || size <= 1) {
        return false;
    }
    if (std::fgets(buffer, size, stdin) == nullptr) {
        return false;
    }
    trimWhitespace(buffer);
    return true;
}

static void copyLower(const char* source, char* dest, int destSize) {
    int i = 0;
    if (source == nullptr) {
        dest[0] = '\0';
        return;
    }
    while (source[i] != '\0' && i < destSize - 1) {
        char ch = source[i];
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
        dest[i] = ch;
        i++;
    }
    dest[i] = '\0';
}

static void splitCommand(const char* line, char* command, int commandSize, const char** rest) {
    int i = 0;
    while (line[i] == ' ' || line[i] == '\t') {
        i++;
    }
    int n = 0;
    while (line[i] != '\0' && line[i] != ' ' && line[i] != '\t' && n < commandSize - 1) {
        command[n] = line[i];
        n++;
        i++;
    }
    command[n] = '\0';
    while (line[i] == ' ' || line[i] == '\t') {
        i++;
    }
    *rest = line + i;
}

static bool parseRoomToken(const char* text, int& floor, int& room) {
    if (text == nullptr) {
        return false;
    }
    int length = 0;
    while (text[length] != '\0') {
        length++;
        if (length > 5) {
            return false;
        }
    }
    if (length != 5) {
        return false;
    }
    if ((text[0] == 'F' || text[0] == 'f') && text[2] == '-' &&
        (text[3] == 'R' || text[3] == 'r')) {
        floor = text[1] - '0';
        room = text[4] - '0';
        return floor >= 1 && floor <= NUM_FLOORS && room >= 1 && room <= ROOMS_PER_FLOOR;
    }
    return false;
}

static bool parseTwoNumbers(const char* text, int& floor, int& room) {
    if (parseRoomToken(text, floor, room)) {
        return true;
    }
    char extra = '\0';
    int read = std::sscanf(text, "%d %d %c", &floor, &room, &extra);
    if (read == 2) {
        return true;
    }
    read = std::sscanf(text, "F%d-R%d", &floor, &room);
    if (read == 2) {
        return true;
    }
    read = std::sscanf(text, "f%d-r%d", &floor, &room);
    return read == 2;
}

static char parseItemToken(const char* token) {
    if (token == nullptr || token[0] == '\0') {
        return ENT_NONE;
    }
    if (token[1] == '\0') {
        return token[0];
    }
    char word[MAX_NAME_LEN];
    copyLower(token, word, MAX_NAME_LEN);
    if (stringEquals(word, "key") || stringEquals(word, "master")) return ENT_MASTER_KEY;
    if (stringEquals(word, "pack") || stringEquals(word, "energy")) return ENT_ENERGY_PACK;
    if (stringEquals(word, "toolkit") || stringEquals(word, "tool")) return ENT_EMERGENCY_TOOLKIT;
    if (stringEquals(word, "fuse")) return ENT_FUSE;
    if (stringEquals(word, "pass") || stringEquals(word, "liftpass")) return ENT_LIFT_PASS;
    if (stringEquals(word, "kit") || stringEquals(word, "medical")) return ENT_MEDICAL_KIT;
    if (stringEquals(word, "card") || stringEquals(word, "emergency")) return ENT_EMERGENCY_CARD;
    if (stringEquals(word, "carrier")) return ENT_CAT_CARRIER;
    if (stringEquals(word, "token")) return ENT_OBSERVATION_TOKEN;
    if (stringEquals(word, "cat")) return ENT_CAT;
    if (stringEquals(word, "passenger")) return ENT_PASSENGER;
    if (stringEquals(word, "panel")) return ENT_CONTROL_PANEL;
    if (stringEquals(word, "cabinet")) return ENT_CABINET_TRAIN_KEY;
    return ENT_NONE;
}

static void appendSessionAudit(const char* filename, int moves, int accepted, int rejected,
                               int energySpent, int timeSpent) {
    if (filename == nullptr) {
        return;
    }
    std::FILE* file = std::fopen(filename, "a");
    if (file == nullptr) {
        return;
    }
    std::fprintf(file, "SESSION_AUDIT:\n");
    std::fprintf(file, "MOVES: %d\n", moves);
    std::fprintf(file, "ACCEPTED_COMMANDS: %d\n", accepted);
    std::fprintf(file, "REJECTED_COMMANDS: %d\n", rejected);
    std::fprintf(file, "ENERGY_SPENT: %d\n", energySpent);
    std::fprintf(file, "TIME_SPENT: %d\n", timeSpent);
    std::fclose(file);
}

static void showResources(int energy, int time, int score) {
    std::cout << "Energy " << energy << ", Time " << time << ", Score " << score << ".\n";
}

static void showHelp() {
    printHeader("COMMANDS");
    std::cout << "move <floor> <room>     Walk, climb, or ride to a neighbouring room\n";
    std::cout << "                        Example: move 3 2    or    move F3-R2\n";
    std::cout << "inspect                 Search the room. Clue digits are recorded here\n";
    std::cout << "collect <item>          Pick up an item. Example: collect key\n";
    std::cout << "use <item>              Use kit, carrier, or fuse. Example: use fuse\n";
    std::cout << "unlock <code>           Open the cabinet in F5-R1. The code is 3 digits\n";
    std::cout << "board                   Prepare and board the train in F5-R2\n";
    std::cout << "map                     Show the building\n";
    std::cout << "objectives              Show the checklist\n";
    std::cout << "save                    Write ./out/savegame.txt\n";
    std::cout << "load                    Resume from ./out/savegame.txt\n";
    std::cout << "help                    Show this list\n";
    std::cout << "quit                    End the session and write the report\n";
    std::cout << "Item words: key, pack, toolkit, fuse, pass, kit, card, carrier, token\n";
    std::cout << "A rejected command does not spend Energy or Time.\n";
}

static bool roomHas(const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                    int entityCount, int floor, int room, char symbol) {
    if (floor < 1 || room < 1 || entityCount <= 0) {
        return false;
    }
    if (entityCount > MAX_ENTITIES_PER_ROOM) {
        entityCount = MAX_ENTITIES_PER_ROOM;
    }
    for (int i = 0; i < entityCount; i++) {
        if (roomEntities[floor - 1][room - 1][i] == symbol) {
            return true;
        }
    }
    return false;
}

static bool removeRoomEntity(char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                             int& entityCount, int floor, int room, char symbol) {
    if (floor < 1 || room < 1 || entityCount <= 0) {
        return false;
    }
    int fi = floor - 1;
    int ri = room - 1;
    for (int i = 0; i < entityCount; i++) {
        if (roomEntities[fi][ri][i] == symbol) {
            for (int j = i; j < entityCount - 1; j++) {
                roomEntities[fi][ri][j] = roomEntities[fi][ri][j + 1];
            }
            entityCount--;
            roomEntities[fi][ri][entityCount] = ENT_NONE;
            return true;
        }
    }
    return false;
}

static bool isCollectible(char symbol) {
    return symbol == ENT_MASTER_KEY || symbol == ENT_ENERGY_PACK ||
           symbol == ENT_EMERGENCY_TOOLKIT || symbol == ENT_FUSE ||
           symbol == ENT_LIFT_PASS || symbol == ENT_MEDICAL_KIT ||
           symbol == ENT_EMERGENCY_CARD || symbol == ENT_CAT_CARRIER ||
           symbol == ENT_OBSERVATION_TOKEN;
}

bool handleMoveCommand(int targetFloor, int targetRoom,
                       int& currentFloor, int& currentRoom,
                       int& energy, int& time,
                       const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                       const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                       int& emergencyTripsLeft, bool lift2Operational) {
    if (targetFloor == currentFloor && targetRoom == currentRoom) {
        std::cout << "You are already in that room.\n";
        return false;
    }

    char conn = CONN_NONE;
    if (!isDirectlyConnected(currentFloor, currentRoom, targetFloor, targetRoom,
                             horizontalConn, conn)) {
        std::cout << "Those rooms are not connected. Type map to see the links.\n";
        return false;
    }
    if (conn == CONN_SOLID_WALL) {
        std::cout << "A solid wall blocks that way.\n";
        return false;
    }
    if (conn == '1' && !canUseLift1(currentFloor, targetFloor)) {
        std::cout << "Lift 1 only runs between floor 1 and floor 2.\n";
        return false;
    }
    if (conn == '2' && !canUseLift2(currentFloor, targetFloor, true, 0)) {
        std::cout << "Lift 2 does not stop on that floor.\n";
        return false;
    }
    if (!canTraverse(targetFloor, targetRoom, conn, inventory, inventoryCount,
                     emergencyTripsLeft, lift2Operational)) {
        if (conn == CONN_LOCKED_DOOR) {
            std::cout << "The door is locked. You need the Master Key from F1-R2.\n";
        } else if (conn == '2') {
            if (lift2Operational && !hasItem(inventory, inventoryCount, ENT_LIFT_PASS)) {
                std::cout << "Lift 2 is repaired, but you still need the Lift Pass.\n";
            } else if (!lift2Operational && !hasItem(inventory, inventoryCount, ENT_EMERGENCY_CARD)) {
                std::cout << "Lift 2 is not repaired. Collect the Emergency Access Card for an emergency trip.\n";
            } else if (!lift2Operational && emergencyTripsLeft <= 0) {
                std::cout << "No emergency trips remain, and the fuse is not installed.\n";
            } else {
                std::cout << "You cannot ride Lift 2 yet.\n";
            }
        } else {
            std::cout << "You cannot go that way.\n";
        }
        return false;
    }

    bool emergencyRide = false;
    if (conn == '2' &&
        !(lift2Operational && hasItem(inventory, inventoryCount, ENT_LIFT_PASS))) {
        emergencyRide = true;
    }

    currentFloor = targetFloor;
    currentRoom = targetRoom;
    if (emergencyRide && emergencyTripsLeft > 0) {
        emergencyTripsLeft--;
    }

    if (conn == CONN_WINDOW) {
        applyResourceDelta(energy, time, COST_MOVE_WINDOW_ENERGY, COST_MOVE_WINDOW_TIME);
        std::cout << "You climb through the window into F" << targetFloor << "-R" << targetRoom << ".\n";
    } else if (conn == '1' || conn == '2') {
        applyResourceDelta(energy, time, COST_MOVE_LIFT_ENERGY, COST_MOVE_LIFT_TIME);
        if (conn == '1') {
            std::cout << "Lift 1 takes you to F" << targetFloor << "-R" << targetRoom << ".\n";
        } else if (emergencyRide) {
            std::cout << "You use an emergency trip on Lift 2. Trips left: "
                      << emergencyTripsLeft << ".\n";
        } else {
            std::cout << "Lift 2 takes you to F" << targetFloor << "-R" << targetRoom << ".\n";
        }
    } else if (conn == 'S') {
        applyResourceDelta(energy, time, COST_MOVE_ORDINARY_ENERGY, COST_MOVE_ORDINARY_TIME);
        std::cout << "You take the stairs to F" << targetFloor << "-R" << targetRoom << ".\n";
    } else {
        applyResourceDelta(energy, time, COST_MOVE_ORDINARY_ENERGY, COST_MOVE_ORDINARY_TIME);
        std::cout << "You go through the door to F" << targetFloor << "-R" << targetRoom << ".\n";
    }
    return true;
}

bool handleInspectCommand(int currentFloor, int currentRoom,
                          int& energy, int& time,
                          const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int entityCount,
                          bool objectives[NUM_OBJECTIVES], int& score) {
    if (currentFloor < 1 || currentFloor > NUM_FLOORS ||
        currentRoom < 1 || currentRoom > ROOMS_PER_FLOOR ||
        roomEntities == nullptr || objectives == nullptr) {
        std::cout << "You cannot inspect this room.\n";
        return false;
    }
    if (entityCount < 0) {
        entityCount = 0;
    }
    if (entityCount > MAX_ENTITIES_PER_ROOM) {
        entityCount = MAX_ENTITIES_PER_ROOM;
    }

    std::cout << "You search F" << currentFloor << "-R" << currentRoom << ".\n";
    int fi = currentFloor - 1;
    int ri = currentRoom - 1;
    if (entityCount == 0) {
        std::cout << "Nothing here needs a closer look.\n";
    }
    for (int i = 0; i < entityCount; i++) {
        char symbol = roomEntities[fi][ri][i];
        if (symbol == ENT_CLUE_4 && !objectives[OBJ_CLUE_4]) {
            objectives[OBJ_CLUE_4] = true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
            std::cout << "You record clue digit 4. Score +10.\n";
        } else if (symbol == ENT_CLUE_2 && !objectives[OBJ_CLUE_2]) {
            objectives[OBJ_CLUE_2] = true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
            std::cout << "You record clue digit 2. Score +10.\n";
        } else if (symbol == ENT_CLUE_7 && !objectives[OBJ_CLUE_7]) {
            objectives[OBJ_CLUE_7] = true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
            std::cout << "You record clue digit 7. Score +10.\n";
        } else if (symbol == ENT_CLUE_4 || symbol == ENT_CLUE_2 || symbol == ENT_CLUE_7) {
            std::cout << "You already recorded this clue digit.\n";
        }
    }

    applyResourceDelta(energy, time, COST_INSPECT_ENERGY, COST_INSPECT_TIME);
    return true;
}

bool handleCollectCommand(char itemSymbol, int currentFloor, int currentRoom,
                          int& energy, int& time, int& score,
                          char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int& entityCount,
                          char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                          bool objectives[NUM_OBJECTIVES]) {
    if (itemSymbol == ENT_CLUE_4 || itemSymbol == ENT_CLUE_2 || itemSymbol == ENT_CLUE_7) {
        std::cout << "Clue digits are recorded with inspect, not picked up.\n";
        return false;
    }
    if (itemSymbol == ENT_CAT) {
        std::cout << "The cat stays put until you use the Cat Carrier in F3-R3.\n";
        return false;
    }
    if (itemSymbol == ENT_PASSENGER) {
        std::cout << "Use the Medical Kit on the passenger in F4-R1.\n";
        return false;
    }
    if (itemSymbol == ENT_CONTROL_PANEL) {
        std::cout << "The control panel is fixed to the wall. Use the fuse here.\n";
        return false;
    }
    if (itemSymbol == ENT_CABINET_TRAIN_KEY) {
        std::cout << "Unlock the cabinet with its code. It is not picked up whole.\n";
        return false;
    }
    if (!isCollectible(itemSymbol)) {
        std::cout << "That is not something you can collect.\n";
        return false;
    }
    if (!roomHas(roomEntities, entityCount, currentFloor, currentRoom, itemSymbol)) {
        std::cout << "That item is not in this room.\n";
        return false;
    }
    bool usedImmediately = itemSymbol == ENT_ENERGY_PACK ||
                           itemSymbol == ENT_EMERGENCY_TOOLKIT ||
                           itemSymbol == ENT_OBSERVATION_TOKEN;
    if (!usedImmediately && inventoryCount >= MAX_INVENTORY_CAPACITY) {
        std::cout << "Your inventory is full.\n";
        return false;
    }

    removeRoomEntity(roomEntities, entityCount, currentFloor, currentRoom, itemSymbol);
    if (!usedImmediately) {
        addItem(inventory, inventoryCount, itemSymbol);
    }
    applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);

    if (itemSymbol == ENT_MASTER_KEY && !objectives[OBJ_MASTER_KEY]) {
        objectives[OBJ_MASTER_KEY] = true;
        applyScoreDelta(score, SCORE_KEY_COLLECT);
        std::cout << "You take the Master Key. Score +10.\n";
    } else if (itemSymbol == ENT_ENERGY_PACK) {
        applyResourceDelta(energy, time, BONUS_ENERGY_PACK, 0);
        std::cout << "The energy pack restores 25 energy.\n";
    } else if (itemSymbol == ENT_EMERGENCY_TOOLKIT) {
        applyResourceDelta(energy, time, BONUS_EMERGENCY_TOOLKIT, 0);
        std::cout << "The emergency toolkit restores 15 energy.\n";
    } else if (itemSymbol == ENT_OBSERVATION_TOKEN) {
        applyResourceDelta(energy, time, 0, BONUS_OBSERVATION_TOKEN);
        std::cout << "The observation token restores 15 time.\n";
    } else if (itemSymbol == ENT_FUSE) {
        objectives[OBJ_FUSE_COLLECTED] = true;
        std::cout << "You take the fuse. Install it at the control panel in F3-R4.\n";
    } else if (itemSymbol == ENT_LIFT_PASS && !objectives[OBJ_LIFT_PASS]) {
        objectives[OBJ_LIFT_PASS] = true;
        applyScoreDelta(score, SCORE_LIFT_PASS);
        std::cout << "You take the Lift Pass. Score +20.\n";
    } else if (itemSymbol == ENT_MEDICAL_KIT) {
        std::cout << "You take the Medical Kit. Use it on the passenger in F4-R1.\n";
    } else if (itemSymbol == ENT_EMERGENCY_CARD) {
        std::cout << "You take the Emergency Access Card. It allows 3 emergency Lift 2 trips before the fuse is installed.\n";
    } else if (itemSymbol == ENT_CAT_CARRIER) {
        objectives[OBJ_CAT_CARRIER] = true;
        std::cout << "You take the Cat Carrier. Use it on the cat in F3-R3.\n";
    } else {
        std::cout << "You pick up " << getEntityName(itemSymbol) << ".\n";
    }
    return true;
}

bool handleUseCommand(char itemSymbol, int currentFloor, int currentRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES]) {
    if (!hasItem(inventory, inventoryCount, itemSymbol)) {
        std::cout << "That item is not in your inventory.\n";
        return false;
    }

    if (itemSymbol == ENT_FUSE) {
        if (currentFloor != 3 || currentRoom != 4) {
            std::cout << "Install the fuse at the control panel in F3-R4.\n";
            return false;
        }
        if (objectives[OBJ_FUSE_INSTALLED]) {
            std::cout << "The fuse is already installed.\n";
            return false;
        }
        if (!installFuseControlPanel(inventory, inventoryCount, objectives, score)) {
            std::cout << "The fuse could not be installed.\n";
            return false;
        }
        applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
        std::cout << "You install the fuse. Lift 2 is repaired. Score +20.\n";
        std::cout << "Normal rides still need the Lift Pass.\n";
        return true;
    }

    if (itemSymbol == ENT_MEDICAL_KIT) {
        if (currentFloor != 4 || currentRoom != 1 || objectives[OBJ_PASSENGER_RESCUED]) {
            std::cout << "Use the Medical Kit on the passenger in F4-R1.\n";
            return false;
        }
        if (!removeItem(inventory, inventoryCount, ENT_MEDICAL_KIT)) {
            return false;
        }
        objectives[OBJ_PASSENGER_RESCUED] = true;
        applyScoreDelta(score, SCORE_RESCUE_PASSENGER);
        applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
        std::cout << "You treat the injured passenger. Score +100.\n";
        return true;
    }

    if (itemSymbol == ENT_CAT_CARRIER) {
        if (currentFloor != 3 || currentRoom != 3 || objectives[OBJ_CAT_SECURED]) {
            std::cout << "Use the Cat Carrier on the cat in F3-R3.\n";
            return false;
        }
        if (!removeItem(inventory, inventoryCount, ENT_CAT_CARRIER)) {
            return false;
        }
        objectives[OBJ_CAT_SECURED] = true;
        applyScoreDelta(score, SCORE_SECURE_CAT);
        applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
        std::cout << "The cat is secured in the carrier. Score +100.\n";
        return true;
    }

    if (itemSymbol == ENT_MASTER_KEY) {
        std::cout << "The Master Key opens the locked door by itself when you walk through F3-R1 and F3-R2.\n";
        return false;
    }

    std::cout << "You cannot use that item here.\n";
    return false;
}

bool handleUnlockCabinetCommand(const char* code, int currentFloor, int currentRoom,
                                bool objectives[NUM_OBJECTIVES], int& score,
                                char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                                int& entityCount) {
    if (code == nullptr || objectives == nullptr || roomEntities == nullptr) {
        return false;
    }
    if (currentFloor != 5 || currentRoom != 1) {
        std::cout << "The cabinet is in F5-R1.\n";
        return false;
    }
    if (!roomHas(roomEntities, entityCount, currentFloor, currentRoom, ENT_CABINET_TRAIN_KEY)) {
        std::cout << "The cabinet is already open.\n";
        return false;
    }
    if (!objectives[OBJ_CLUE_4] || !objectives[OBJ_CLUE_2] || !objectives[OBJ_CLUE_7]) {
        std::cout << "The cabinet stays shut until you have inspected clue digits 4, 2, and 7.\n";
        return false;
    }
    if (!verifyCabinetCode(code, objectives)) {
        std::cout << "The cabinet rejects that code.\n";
        return false;
    }

    removeRoomEntity(roomEntities, entityCount, currentFloor, currentRoom, ENT_CABINET_TRAIN_KEY);
    objectives[OBJ_CABINET_UNLOCKED] = true;
    objectives[OBJ_TRAIN_KEY] = true;
    applyScoreDelta(score, SCORE_CABINET_UNLOCK);
    applyScoreDelta(score, SCORE_TRAIN_KEY);
    std::cout << "Code 427 opens the cabinet. You take the Train Key. Score +40.\n";
    return true;
}

bool checkEndConditions(int energy, int time, const bool objectives[NUM_OBJECTIVES]) {
    if (energy <= 0 || time <= 0) {
        return true;
    }
    if (objectives != nullptr &&
        (objectives[OBJ_MISSION_WON] || objectives[OBJ_MISSION_FAILED])) {
        return true;
    }
    return false;
}

static bool objectiveReady(const bool objectives[NUM_OBJECTIVES], int index) {
    return objectives != nullptr && objectives[index];
}

static bool tryBoardTrain(int currentFloor, int currentRoom,
                          int& score,
                          const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                          bool objectives[NUM_OBJECTIVES]) {
    if (currentFloor != 5 || currentRoom != 2) {
        std::cout << "The train is boarded from the platform in F5-R2.\n";
        return false;
    }
    if (objectives[OBJ_TRAIN_PREPARED]) {
        std::cout << "The train is already prepared.\n";
        return false;
    }

    const int needed[] = {
        OBJ_MASTER_KEY, OBJ_CLUE_4, OBJ_CLUE_2, OBJ_CLUE_7,
        OBJ_CABINET_UNLOCKED, OBJ_TRAIN_KEY, OBJ_FUSE_INSTALLED,
        OBJ_LIFT_PASS, OBJ_PASSENGER_RESCUED, OBJ_CAT_SECURED
    };
    const char* neededName[] = {
        "Master Key", "clue digit 4", "clue digit 2", "clue digit 7",
        "opened cabinet", "Train Key", "installed fuse",
        "Lift Pass", "rescued passenger", "secured cat"
    };
    bool missing = false;
    for (int i = 0; i < 10; i++) {
        if (!objectiveReady(objectives, needed[i])) {
            if (!missing) {
                std::cout << "The train is not ready. Still needed:\n";
                missing = true;
            }
            std::cout << "  - " << neededName[i] << "\n";
        }
    }
    if (!hasItem(inventory, inventoryCount, ENT_CABINET_TRAIN_KEY)) {
        if (!missing) {
            std::cout << "The train is not ready. Still needed:\n";
            missing = true;
        }
        std::cout << "  - Train Key in your inventory\n";
    }
    if (missing) {
        return false;
    }

    objectives[OBJ_TRAIN_PREPARED] = true;
    objectives[OBJ_MISSION_WON] = true;
    applyScoreDelta(score, SCORE_PREPARE_TRAIN);
    applyScoreDelta(score, SCORE_MISSION_VICTORY);
    std::cout << "You prepare the train and board with the passenger and the cat.\n";
    std::cout << "Train prepared +100. Full mission +100.\n";
    return true;
}

static void explainFailure(int energy, int time) {
    if (energy <= 0) {
        std::cout << "Your energy has reached 0. The mission fails.\n";
    }
    if (time <= 0) {
        std::cout << "Your time has reached 0. The mission fails.\n";
    }
}

static bool chooseStartRoom(int& playerFloor, int& playerRoom,
                            int& energy, int& time, int& score,
                            char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                            bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                            char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                            char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                            int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    std::cout << "Choose a starting room, for example 1 1 or F4-R1.\n";
    std::cout << "Type load to resume ./out/savegame.txt instead.\n";
    while (true) {
        std::cout << "Start room: ";
        char line[MAX_LINE_LEN];
        if (!readLine(line, MAX_LINE_LEN)) {
            return false;
        }
        char command[MAX_NAME_LEN];
        const char* rest = line;
        splitCommand(line, command, MAX_NAME_LEN, &rest);
        char lower[MAX_NAME_LEN];
        copyLower(command, lower, MAX_NAME_LEN);
        if (stringEquals(lower, "load")) {
            if (loadGameStateFromFile(SAVE_FILE, playerFloor, playerRoom, energy, time, score,
                                      inventory, inventoryCount, objectives, emergencyTripsLeft,
                                      roomEntities, entityCounts)) {
                std::cout << "Saved game loaded.\n";
                return true;
            }
            std::cout << "No saved game could be read from ./out/savegame.txt.\n";
            continue;
        }
        int floor = 0;
        int room = 0;
        if (!parseTwoNumbers(line, floor, room) ||
            !validateStartingRoom(floor, room, horizontalConn)) {
            std::cout << "Enter a real room from F1-R1 through F5-R4.\n";
            continue;
        }
        playerFloor = floor;
        playerRoom = room;
        return true;
    }
}

void runSimulation(int& playerFloor, int& playerRoom,
                   int& energy, int& time, int& score,
                   char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                   bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                   char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                   char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    clearScreen();
    printHeader("THE LAST TRAIN");
    std::cout << "Rescue the passenger and the cat, open the cabinet, repair Lift 2,\n";
    std::cout << "and board the train in F5-R2 before Energy or Time reaches 0.\n";
    showHelp();

    if (!validateStartingRoom(playerFloor, playerRoom, horizontalConn)) {
        if (!chooseStartRoom(playerFloor, playerRoom, energy, time, score,
                             inventory, inventoryCount, objectives, emergencyTripsLeft,
                             horizontalConn, roomEntities, entityCounts)) {
            writeGameSummaryReport(SUMMARY_FILE, score, energy, time, objectives, false);
            appendSessionAudit(SUMMARY_FILE, 0, 0, 0, 0, 0);
            std::cout << "Session report written to ./out/game_summary.txt\n";
            return;
        }
    }

    int moveCount = 0;
    int acceptedCommands = 0;
    int rejectedCommands = 0;
    resetResourceSpent();
    bool quit = false;
    while (!quit) {
        if (objectives[OBJ_MISSION_WON]) {
            break;
        }
        if (energy <= 0 || time <= 0) {
            objectives[OBJ_MISSION_FAILED] = true;
            explainFailure(energy, time);
            break;
        }

        int fi = playerFloor - 1;
        int ri = playerRoom - 1;
        renderDashboard(playerFloor, playerRoom, energy, time, score,
                        inventory, inventoryCount, emergencyTripsLeft);
        renderRoomDetails(playerFloor, playerRoom, roomEntities, entityCounts[fi][ri]);
        std::cout << "Command: ";

        char line[MAX_LINE_LEN];
        if (!readLine(line, MAX_LINE_LEN)) {
            quit = true;
            break;
        }
        if (line[0] == '\0') {
            continue;
        }

        char command[MAX_NAME_LEN];
        const char* rest = line;
        splitCommand(line, command, MAX_NAME_LEN, &rest);
        char lower[MAX_NAME_LEN];
        copyLower(command, lower, MAX_NAME_LEN);

        bool spent = false;
        bool acceptedCommand = false;
        bool lift2Operational = objectives[OBJ_FUSE_INSTALLED] || objectives[OBJ_LIFT2_ACTIVE];

        if (stringEquals(lower, "help")) {
            showHelp();
            acceptedCommand = true;
        } else if (stringEquals(lower, "map")) {
            renderAsciiBuilding(playerFloor, playerRoom);
            acceptedCommand = true;
        } else if (stringEquals(lower, "objectives") || stringEquals(lower, "goals")) {
            renderObjectivesChecklist(objectives);
            acceptedCommand = true;
        } else if (stringEquals(lower, "status")) {
            renderDashboard(playerFloor, playerRoom, energy, time, score,
                            inventory, inventoryCount, emergencyTripsLeft);
            acceptedCommand = true;
        } else if (stringEquals(lower, "quit") || stringEquals(lower, "exit")) {
            quit = true;
            acceptedCommand = true;
        } else if (stringEquals(lower, "save")) {
            if (saveGameStateToFile(SAVE_FILE, playerFloor, playerRoom, energy, time, score,
                                    inventory, inventoryCount, objectives, emergencyTripsLeft,
                                    roomEntities, entityCounts)) {
                std::cout << "Game saved to ./out/savegame.txt\n";
                acceptedCommand = true;
            } else {
                std::cout << "The game could not be saved.\n";
            }
        } else if (stringEquals(lower, "load")) {
            if (loadGameStateFromFile(SAVE_FILE, playerFloor, playerRoom, energy, time, score,
                                      inventory, inventoryCount, objectives, emergencyTripsLeft,
                                      roomEntities, entityCounts)) {
                std::cout << "Saved game loaded.\n";
                acceptedCommand = true;
            } else {
                std::cout << "No saved game could be read from ./out/savegame.txt.\n";
            }
        } else if (stringEquals(lower, "move") || stringEquals(lower, "go")) {
            int targetFloor = 0;
            int targetRoom = 0;
            if (!parseTwoNumbers(rest, targetFloor, targetRoom)) {
                std::cout << "Use move <floor> <room>, for example move 2 4.\n";
            } else if (handleMoveCommand(targetFloor, targetRoom, playerFloor, playerRoom,
                                         energy, time, horizontalConn, inventory, inventoryCount,
                                         emergencyTripsLeft, lift2Operational)) {
                spent = true;
                acceptedCommand = true;
                moveCount++;
            }
        } else if (stringEquals(lower, "inspect") || stringEquals(lower, "search")) {
            if (handleInspectCommand(playerFloor, playerRoom, energy, time, roomEntities,
                                     entityCounts[playerFloor - 1][playerRoom - 1],
                                     objectives, score)) {
                spent = true;
                acceptedCommand = true;
            }
        } else if (stringEquals(lower, "collect") || stringEquals(lower, "take") ||
                   stringEquals(lower, "get")) {
            char item = parseItemToken(rest);
            int tripsBefore = emergencyTripsLeft;
            if (handleCollectCommand(item, playerFloor, playerRoom, energy, time, score,
                                     roomEntities, entityCounts[playerFloor - 1][playerRoom - 1],
                                     inventory, inventoryCount, objectives)) {
                if (item == ENT_EMERGENCY_CARD) {
                    emergencyTripsLeft = 3;
                    if (tripsBefore > 3) {
                        emergencyTripsLeft = tripsBefore;
                    }
                }
                spent = true;
                acceptedCommand = true;
            }
        } else if (stringEquals(lower, "use")) {
            char item = parseItemToken(rest);
            if (handleUseCommand(item, playerFloor, playerRoom, energy, time, score,
                                 inventory, inventoryCount, objectives)) {
                if (item == ENT_MEDICAL_KIT) {
                    removeRoomEntity(roomEntities, entityCounts[playerFloor - 1][playerRoom - 1],
                                     playerFloor, playerRoom, ENT_PASSENGER);
                } else if (item == ENT_CAT_CARRIER) {
                    removeRoomEntity(roomEntities, entityCounts[playerFloor - 1][playerRoom - 1],
                                     playerFloor, playerRoom, ENT_CAT);
                }
                spent = true;
                acceptedCommand = true;
            }
        } else if (stringEquals(lower, "unlock")) {
            char code[MAX_NAME_LEN];
            copyLower(rest, code, MAX_NAME_LEN);
            if (rest[0] >= '0' && rest[0] <= '9') {
                int n = 0;
                while (rest[n] != '\0' && rest[n] != ' ' && n < MAX_NAME_LEN - 1) {
                    code[n] = rest[n];
                    n++;
                }
                code[n] = '\0';
            }
            if (playerFloor == 5 && playerRoom == 1 && inventoryCount >= MAX_INVENTORY_CAPACITY) {
                std::cout << "Your inventory is full, so you cannot take the Train Key.\n";
            } else if (handleUnlockCabinetCommand(code, playerFloor, playerRoom, objectives, score,
                                                  roomEntities, entityCounts[playerFloor - 1][playerRoom - 1])) {
                addItem(inventory, inventoryCount, ENT_CABINET_TRAIN_KEY);
                applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
                spent = true;
                acceptedCommand = true;
            }
        } else if (stringEquals(lower, "board")) {
            if (tryBoardTrain(playerFloor, playerRoom, score, inventory, inventoryCount, objectives)) {
                showResources(energy, time, score);
                acceptedCommand = true;
            }
        } else {
            std::cout << "Unknown command. Type help.\n";
        }

        if (acceptedCommand) {
            acceptedCommands++;
        } else {
            rejectedCommands++;
        }

        if (spent) {
            showResources(energy, time, score);
        }
    }

    bool victory = objectives[OBJ_MISSION_WON];
    if (!victory && (energy <= 0 || time <= 0)) {
        objectives[OBJ_MISSION_FAILED] = true;
    }
    renderObjectivesChecklist(objectives);
    writeGameSummaryReport(SUMMARY_FILE, score, energy, time, objectives, victory);
    appendSessionAudit(SUMMARY_FILE, moveCount, acceptedCommands, rejectedCommands,
                       resourceEnergySpent(), resourceTimeSpent());
    std::cout << "Session report written to ./out/game_summary.txt\n";
}
