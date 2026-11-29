#include "level.h"
#include "physics.h"
#include "util.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <new>

static bool startsWith(const char* text, const char* prefix) {
    if (text == nullptr || prefix == nullptr) {
        return false;
    }
    while (*prefix != '\0') {
        if (*text != *prefix) {
            return false;
        }
        text++;
        prefix++;
    }
    return true;
}

static const char* valueAfterColon(char* line) {
    char* colon = nullptr;
    for (char* p = line; *p != '\0'; p++) {
        if (*p == ':') {
            colon = p;
            break;
        }
    }
    if (colon == nullptr) {
        return line;
    }
    char* value = colon + 1;
    while (*value == ' ' || *value == '\t') {
        value++;
    }
    return value;
}

static bool isYes(const char* value) {
    return value != nullptr && (value[0] == 'Y' || value[0] == 'y');
}

static bool findFourRooms(const char* line, int floors[4], int rooms[4],
                          int tokenStart[4], int tokenEnd[4]) {
    int found = 0;
    for (int i = 0; line[i] != '\0' && found < 4; i++) {
        if (line[i] == 'F' &&
            line[i + 1] >= '1' && line[i + 1] <= '5' &&
            line[i + 2] == '-' &&
            line[i + 3] == 'R' &&
            line[i + 4] >= '1' && line[i + 4] <= '4') {
            floors[found] = line[i + 1] - '0';
            rooms[found] = line[i + 4] - '0';
            tokenStart[found] = i;
            tokenEnd[found] = i + 5;
            found++;
            i += 4;
        }
    }
    if (found != 4) {
        return false;
    }
    int floor = floors[0];
    for (int i = 0; i < 4; i++) {
        if (floors[i] != floor || rooms[i] != i + 1) {
            return false;
        }
    }
    return true;
}

static char connectionFromGap(const char* line, int from, int to) {
    char gap[16];
    int n = 0;
    for (int i = from; i < to && n < 15; i++) {
        if (line[i] != ' ' && line[i] != '\t') {
            gap[n] = line[i];
            n++;
        }
    }
    gap[n] = '\0';
    if (stringEquals(gap, "D")) {
        return CONN_DOOR;
    }
    if (stringEquals(gap, "W")) {
        return CONN_WINDOW;
    }
    if (stringEquals(gap, "L")) {
        return CONN_LOCKED_DOOR;
    }
    if (stringEquals(gap, "#")) {
        return CONN_SOLID_WALL;
    }
    return CONN_NONE;
}

static bool knownSymbol(char symbol) {
    return symbol == ENT_MASTER_KEY || symbol == ENT_ENERGY_PACK ||
           symbol == ENT_EMERGENCY_TOOLKIT || symbol == ENT_CLUE_4 ||
           symbol == ENT_FUSE || symbol == ENT_CAT || symbol == ENT_CONTROL_PANEL ||
           symbol == ENT_LIFT_PASS || symbol == ENT_PASSENGER ||
           symbol == ENT_MEDICAL_KIT || symbol == ENT_EMERGENCY_CARD ||
           symbol == ENT_CLUE_2 || symbol == ENT_CLUE_7 ||
           symbol == ENT_CABINET_TRAIN_KEY || symbol == ENT_CAT_CARRIER ||
           symbol == ENT_OBSERVATION_TOKEN;
}

static void addEntity(char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                      int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR],
                      int floor, int room, char symbol) {
    int fi = floor - 1;
    int ri = room - 1;
    if (fi < 0 || ri < 0 || fi >= NUM_FLOORS || ri >= ROOMS_PER_FLOOR) {
        return;
    }
    if (!knownSymbol(symbol)) {
        return;
    }
    int count = entityCounts[fi][ri];
    if (count >= MAX_ENTITIES_PER_ROOM) {
        return;
    }
    roomEntities[fi][ri][count] = symbol;
    entityCounts[fi][ri] = count + 1;
}

static int splitByPipe(const char* line, char parts[][80], int maxParts) {
    int partCount = 0;
    int col = 0;
    if (partCount < maxParts) {
        parts[0][0] = '\0';
    }
    for (int i = 0; line[i] != '\0'; i++) {
        if (line[i] == '|') {
            if (partCount < maxParts) {
                parts[partCount][col] = '\0';
            }
            partCount++;
            col = 0;
            if (partCount < maxParts) {
                parts[partCount][0] = '\0';
            }
        } else if (partCount < maxParts && col < 79) {
            parts[partCount][col] = line[i];
            col++;
        }
    }
    if (partCount < maxParts) {
        parts[partCount][col] = '\0';
    }
    partCount++;
    if (partCount > maxParts) {
        partCount = maxParts;
    }
    return partCount;
}

bool loadBuildingMap(const char* filename,
                     char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                     char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                     int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    if (filename == nullptr || horizontalConn == nullptr ||
        roomEntities == nullptr || entityCounts == nullptr) {
        return false;
    }

    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR - 1; r++) {
            horizontalConn[f][r] = CONN_NONE;
        }
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            entityCounts[f][r] = 0;
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) {
                roomEntities[f][r][e] = ENT_NONE;
            }
        }
    }

    std::FILE* file = std::fopen(filename, "r");
    if (file == nullptr) {
        std::cerr << "Could not open the building map.\n";
        return false;
    }

    char* line = new (std::nothrow) char[MAX_LINE_LEN];
    if (line == nullptr) {
        std::fclose(file);
        std::cerr << "Could not allocate a line buffer for the map.\n";
        return false;
    }

    bool floorSeen[NUM_FLOORS] = {false, false, false, false, false};

    while (std::fgets(line, MAX_LINE_LEN, file) != nullptr) {
        trimWhitespace(line);
        int floors[4];
        int rooms[4];
        int tokenStart[4];
        int tokenEnd[4];
        if (!findFourRooms(line, floors, rooms, tokenStart, tokenEnd)) {
            continue;
        }

        int floor = floors[0];
        for (int gap = 0; gap < 3; gap++) {
            horizontalConn[floor - 1][gap] =
                connectionFromGap(line, tokenEnd[gap], tokenStart[gap + 1]);
        }

        if (std::fgets(line, MAX_LINE_LEN, file) == nullptr) {
            delete[] line;
            std::fclose(file);
            return false;
        }
        trimWhitespace(line);

        char parts[12][80];
        int partCount = splitByPipe(line, parts, 12);
        int firstRoomPart = 1;
        if (partCount > 2 && parts[1][0] != '\0') {
            bool onlySpace = true;
            for (int c = 0; parts[1][c] != '\0'; c++) {
                if (parts[1][c] != ' ' && parts[1][c] != '\t') {
                    onlySpace = false;
                    break;
                }
            }
            if (onlySpace) {
                firstRoomPart = 2;
            }
        }

        for (int room = 1; room <= ROOMS_PER_FLOOR; room++) {
            int partIndex = firstRoomPart + room - 1;
            if (partIndex < 0 || partIndex >= partCount) {
                continue;
            }
            for (int c = 0; parts[partIndex][c] != '\0'; c++) {
                addEntity(roomEntities, entityCounts, floor, room, parts[partIndex][c]);
            }
        }
        floorSeen[floor - 1] = true;
    }

    delete[] line;
    std::fclose(file);

    for (int f = 0; f < NUM_FLOORS; f++) {
        if (!floorSeen[f]) {
            std::cerr << "The building map is missing floor " << (f + 1) << ".\n";
            return false;
        }
    }

    int utilityCount = entityCounts[0][3];
    int packCount = 0;
    for (int i = 0; i < utilityCount; i++) {
        if (roomEntities[0][3][i] == ENT_ENERGY_PACK) {
            packCount++;
        }
    }
    if (packCount == 1) {
        addEntity(roomEntities, entityCounts, 1, 4, ENT_ENERGY_PACK);
    }

    return true;
}

bool loadInitialState(const char* filename,
                      int& playerFloor, int& playerRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft) {
    if (filename == nullptr || inventory == nullptr || objectives == nullptr) {
        return false;
    }

    std::FILE* file = std::fopen(filename, "r");
    if (file == nullptr) {
        std::cerr << "Could not open the initial state file.\n";
        return false;
    }

    energy = INITIAL_ENERGY;
    time = INITIAL_TIME;
    score = INITIAL_SCORE;
    inventoryCount = 0;
    emergencyTripsLeft = 0;
    playerFloor = 0;
    playerRoom = 0;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) {
        inventory[i] = ENT_NONE;
    }
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        objectives[i] = false;
    }

    char* line = new (std::nothrow) char[MAX_LINE_LEN];
    if (line == nullptr) {
        std::fclose(file);
        return false;
    }

    while (std::fgets(line, MAX_LINE_LEN, file) != nullptr) {
        trimWhitespace(line);
        if (line[0] == '\0') {
            continue;
        }
        const char* value = valueAfterColon(line);

        if (startsWith(line, "INITIAL_ENERGY")) {
            energy = clampInt(std::atoi(value), 0, MAX_ENERGY);
        } else if (startsWith(line, "INITIAL_TIME")) {
            time = clampInt(std::atoi(value), 0, MAX_TIME);
        } else if (startsWith(line, "INITIAL_SCORE")) {
            score = std::atoi(value);
            if (score < 0) {
                score = 0;
            }
        } else if (startsWith(line, "START_ROOM")) {
            if (stringEquals(value, "PLAYER_SELECTS")) {
                playerFloor = 0;
                playerRoom = 0;
            } else {
                int floor = 0;
                int room = 0;
                int length = 0;
                while (value[length] != '\0') {
                    length++;
                    if (length > 5) {
                        break;
                    }
                }
                if (length == 5 && value[0] == 'F' && value[2] == '-' && value[3] == 'R') {
                    floor = value[1] - '0';
                    room = value[4] - '0';
                }
                playerFloor = floor;
                playerRoom = room;
            }
        } else if (startsWith(line, "PASSENGER_RESCUED")) {
            objectives[OBJ_PASSENGER_RESCUED] = isYes(value);
        } else if (startsWith(line, "CAT_RESCUED") || startsWith(line, "CAT_SECURED")) {
            objectives[OBJ_CAT_SECURED] = isYes(value);
        } else if (startsWith(line, "CLUES_COLLECTED")) {
            for (int i = 0; value[i] != '\0'; i++) {
                if (value[i] == '4') {
                    objectives[OBJ_CLUE_4] = true;
                } else if (value[i] == '2') {
                    objectives[OBJ_CLUE_2] = true;
                } else if (value[i] == '7') {
                    objectives[OBJ_CLUE_7] = true;
                }
            }
        } else if (startsWith(line, "CABINET_UNLOCKED")) {
            objectives[OBJ_CABINET_UNLOCKED] = isYes(value);
        } else if (startsWith(line, "TRAIN_KEY_COLLECTED")) {
            objectives[OBJ_TRAIN_KEY] = isYes(value);
        } else if (startsWith(line, "FUSE_INSTALLED")) {
            objectives[OBJ_FUSE_INSTALLED] = isYes(value);
            if (objectives[OBJ_FUSE_INSTALLED]) {
                objectives[OBJ_LIFT2_ACTIVE] = true;
            }
        } else if (startsWith(line, "LIFT_PASS_COLLECTED")) {
            objectives[OBJ_LIFT_PASS] = isYes(value);
        } else if (startsWith(line, "TRAIN_PREPARED")) {
            objectives[OBJ_TRAIN_PREPARED] = isYes(value);
        } else if (startsWith(line, "INITIAL_INVENTORY")) {
            inventoryCount = 0;
            if (!stringEquals(value, "NONE")) {
                for (int i = 0; value[i] != '\0'; i++) {
                    if (value[i] == ' ' || value[i] == ',') {
                        continue;
                    }
                    if (inventoryCount < MAX_INVENTORY_CAPACITY && knownSymbol(value[i])) {
                        inventory[inventoryCount] = value[i];
                        inventoryCount++;
                    }
                }
            }
        } else if (startsWith(line, "EMERGENCY_TRIPS")) {
            emergencyTripsLeft = std::atoi(value);
            if (emergencyTripsLeft < 0) {
                emergencyTripsLeft = 0;
            }
            if (emergencyTripsLeft > 3) {
                emergencyTripsLeft = 3;
            }
        }
    }

    delete[] line;
    std::fclose(file);

    for (int i = 0; i < inventoryCount; i++) {
        if (inventory[i] == ENT_EMERGENCY_CARD && emergencyTripsLeft == 0) {
            emergencyTripsLeft = 3;
        }
    }
    return true;
}

bool validateStartingRoom(int startFloor, int startRoom,
                          const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    if (horizontalConn == nullptr) {
        return false;
    }
    if (startFloor < 1 || startFloor > NUM_FLOORS ||
        startRoom < 1 || startRoom > ROOMS_PER_FLOOR) {
        return false;
    }

    bool visited[NUM_FLOORS][ROOMS_PER_FLOOR] = {};
    visited[startFloor - 1][startRoom - 1] = true;

    bool foundNewRoom = true;
    while (foundNewRoom) {
        foundNewRoom = false;
        for (int fromFloor = 1; fromFloor <= NUM_FLOORS; fromFloor++) {
            for (int fromRoom = 1; fromRoom <= ROOMS_PER_FLOOR; fromRoom++) {
                if (!visited[fromFloor - 1][fromRoom - 1]) {
                    continue;
                }
                for (int toFloor = 1; toFloor <= NUM_FLOORS; toFloor++) {
                    for (int toRoom = 1; toRoom <= ROOMS_PER_FLOOR; toRoom++) {
                        char conn = CONN_NONE;
                        if (visited[toFloor - 1][toRoom - 1]) {
                            continue;
                        }
                        if (!isDirectlyConnected(fromFloor, fromRoom, toFloor, toRoom,
                                                 horizontalConn, conn)) {
                            continue;
                        }
                        if (conn == CONN_SOLID_WALL) {
                            continue;
                        }
                        visited[toFloor - 1][toRoom - 1] = true;
                        foundNewRoom = true;
                    }
                }
            }
        }
    }

    if (visited[5 - 1][2 - 1]) {
        return true;
    }
    return false;
}

const char* getEntityName(char entitySymbol) {
    if (entitySymbol == ENT_MASTER_KEY) return "Master Key";
    if (entitySymbol == ENT_ENERGY_PACK) return "Energy Pack";
    if (entitySymbol == ENT_EMERGENCY_TOOLKIT) return "Emergency Toolkit";
    if (entitySymbol == ENT_CLUE_4) return "Clue Digit 4";
    if (entitySymbol == ENT_FUSE) return "Fuse";
    if (entitySymbol == ENT_CAT) return "Cat";
    if (entitySymbol == ENT_CONTROL_PANEL) return "Control Panel";
    if (entitySymbol == ENT_LIFT_PASS) return "Lift Pass";
    if (entitySymbol == ENT_PASSENGER) return "Injured Passenger";
    if (entitySymbol == ENT_MEDICAL_KIT) return "Medical Kit";
    if (entitySymbol == ENT_EMERGENCY_CARD) return "Emergency Access Card";
    if (entitySymbol == ENT_CLUE_2) return "Clue Digit 2";
    if (entitySymbol == ENT_CLUE_7) return "Clue Digit 7";
    if (entitySymbol == ENT_CABINET_TRAIN_KEY) return "Cabinet / Train Key";
    if (entitySymbol == ENT_CAT_CARRIER) return "Cat Carrier";
    if (entitySymbol == ENT_OBSERVATION_TOKEN) return "Observation Token";
    return "Unknown";
}
