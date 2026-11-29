#include "logger.h"
#include "util.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <iostream>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

static void ensureOutDirectory() {
#ifdef _WIN32
    if (_mkdir("out") != 0 && errno != EEXIST) {
#else
    if (mkdir("out", 0755) != 0 && errno != EEXIST) {
#endif
        std::cerr << "Could not create the out directory.\n";
    }
}

static const char* objectiveLabel(int index) {
    if (index == OBJ_MASTER_KEY) return "Master Key Collected";
    if (index == OBJ_CLUE_4) return "Clue Digit 4 Found";
    if (index == OBJ_CLUE_2) return "Clue Digit 2 Found";
    if (index == OBJ_CLUE_7) return "Clue Digit 7 Found";
    if (index == OBJ_CABINET_UNLOCKED) return "Cabinet Unlocked";
    if (index == OBJ_TRAIN_KEY) return "Train Key Acquired";
    if (index == OBJ_FUSE_COLLECTED) return "Fuse Collected";
    if (index == OBJ_FUSE_INSTALLED) return "Fuse Installed";
    if (index == OBJ_LIFT_PASS) return "Lift Pass Collected";
    if (index == OBJ_LIFT2_ACTIVE) return "Lift 2 Repaired";
    if (index == OBJ_PASSENGER_RESCUED) return "Passenger Rescued";
    if (index == OBJ_CAT_CARRIER) return "Cat Carrier Collected";
    if (index == OBJ_CAT_SECURED) return "Cat Secured";
    if (index == OBJ_TRAIN_PREPARED) return "Train Prepared";
    if (index == OBJ_MISSION_WON) return "Mission Won";
    if (index == OBJ_MISSION_FAILED) return "Mission Failed";
    return "Objective";
}

static int objectivePoints(int index) {
    if (index == OBJ_MASTER_KEY) return SCORE_KEY_COLLECT;
    if (index == OBJ_CLUE_4 || index == OBJ_CLUE_2 || index == OBJ_CLUE_7) return SCORE_CLUE_FOUND;
    if (index == OBJ_CABINET_UNLOCKED) return SCORE_CABINET_UNLOCK;
    if (index == OBJ_TRAIN_KEY) return SCORE_TRAIN_KEY;
    if (index == OBJ_FUSE_INSTALLED) return SCORE_INSTALL_FUSE;
    if (index == OBJ_LIFT_PASS) return SCORE_LIFT_PASS;
    if (index == OBJ_PASSENGER_RESCUED) return SCORE_RESCUE_PASSENGER;
    if (index == OBJ_CAT_SECURED) return SCORE_SECURE_CAT;
    if (index == OBJ_TRAIN_PREPARED) return SCORE_PREPARE_TRAIN;
    if (index == OBJ_MISSION_WON) return SCORE_MISSION_VICTORY;
    return 0;
}

bool saveGameStateToFile(const char* filename,
                         int playerFloor, int playerRoom,
                         int energy, int time, int score,
                         const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                         const bool objectives[NUM_OBJECTIVES], int emergencyTripsLeft,
                         const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                         const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    if (filename == nullptr || inventory == nullptr || objectives == nullptr ||
        roomEntities == nullptr || entityCounts == nullptr) {
        return false;
    }
    ensureOutDirectory();
    std::FILE* file = std::fopen(filename, "w");
    if (file == nullptr) {
        return false;
    }

    std::fprintf(file, "LAST_TRAIN_SAVE 1\n");
    std::fprintf(file, "PLAYER %d %d\n", playerFloor, playerRoom);
    std::fprintf(file, "RESOURCES %d %d %d\n", energy, time, score);
    std::fprintf(file, "EMERGENCY %d\n", emergencyTripsLeft);

    if (inventoryCount < 0) {
        inventoryCount = 0;
    }
    if (inventoryCount > MAX_INVENTORY_CAPACITY) {
        inventoryCount = MAX_INVENTORY_CAPACITY;
    }
    std::fprintf(file, "INVENTORY %d", inventoryCount);
    for (int i = 0; i < inventoryCount; i++) {
        std::fprintf(file, " %c", inventory[i]);
    }
    std::fprintf(file, "\n");

    std::fprintf(file, "OBJECTIVES");
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        std::fprintf(file, " %d", objectives[i] ? 1 : 0);
    }
    std::fprintf(file, "\n");

    std::fprintf(file, "ROOMS %d\n", TOTAL_ROOMS);
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            int count = entityCounts[f][r];
            if (count < 0) {
                count = 0;
            }
            if (count > MAX_ENTITIES_PER_ROOM) {
                count = MAX_ENTITIES_PER_ROOM;
            }
            std::fprintf(file, "%d %d %d", f + 1, r + 1, count);
            for (int e = 0; e < count; e++) {
                std::fprintf(file, " %c", roomEntities[f][r][e]);
            }
            std::fprintf(file, "\n");
        }
    }

    std::fclose(file);
    return true;
}

bool loadGameStateFromFile(const char* filename,
                           int& playerFloor, int& playerRoom,
                           int& energy, int& time, int& score,
                           char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                           bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                           char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                           int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    if (filename == nullptr || inventory == nullptr || objectives == nullptr ||
        roomEntities == nullptr || entityCounts == nullptr) {
        return false;
    }

    std::FILE* file = std::fopen(filename, "r");
    if (file == nullptr) {
        return false;
    }

    char tag[MAX_NAME_LEN];
    int version = 0;
    if (std::fscanf(file, "%31s %d", tag, &version) != 2 ||
        !stringEquals(tag, "LAST_TRAIN_SAVE") || version != 1) {
        std::fclose(file);
        return false;
    }

    int floor = 0;
    int room = 0;
    int loadedEnergy = 0;
    int loadedTime = 0;
    int loadedScore = 0;
    int trips = 0;
    int invCount = 0;
    char inv[MAX_INVENTORY_CAPACITY];
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) {
        inv[i] = ENT_NONE;
    }

    if (std::fscanf(file, "%31s %d %d", tag, &floor, &room) != 3 ||
        !stringEquals(tag, "PLAYER")) {
        std::fclose(file);
        return false;
    }
    if (std::fscanf(file, "%31s %d %d %d", tag, &loadedEnergy, &loadedTime, &loadedScore) != 4 ||
        !stringEquals(tag, "RESOURCES")) {
        std::fclose(file);
        return false;
    }
    if (std::fscanf(file, "%31s %d", tag, &trips) != 2 || !stringEquals(tag, "EMERGENCY")) {
        std::fclose(file);
        return false;
    }
    if (std::fscanf(file, "%31s %d", tag, &invCount) != 2 || !stringEquals(tag, "INVENTORY")) {
        std::fclose(file);
        return false;
    }
    if (invCount < 0 || invCount > MAX_INVENTORY_CAPACITY) {
        std::fclose(file);
        return false;
    }
    for (int i = 0; i < invCount; i++) {
        char item = ENT_NONE;
        if (std::fscanf(file, " %c", &item) != 1) {
            std::fclose(file);
            return false;
        }
        inv[i] = item;
    }

    bool flags[NUM_OBJECTIVES];
    if (std::fscanf(file, "%31s", tag) != 1 || !stringEquals(tag, "OBJECTIVES")) {
        std::fclose(file);
        return false;
    }
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        int bit = 0;
        if (std::fscanf(file, "%d", &bit) != 1) {
            std::fclose(file);
            return false;
        }
        flags[i] = (bit != 0);
    }

    int roomLines = 0;
    if (std::fscanf(file, "%31s %d", tag, &roomLines) != 2 ||
        !stringEquals(tag, "ROOMS") || roomLines != TOTAL_ROOMS) {
        std::fclose(file);
        return false;
    }

    char entities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM];
    int counts[NUM_FLOORS][ROOMS_PER_FLOOR];
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            counts[f][r] = 0;
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) {
                entities[f][r][e] = ENT_NONE;
            }
        }
    }

    for (int n = 0; n < TOTAL_ROOMS; n++) {
        int f = 0;
        int r = 0;
        int count = 0;
        if (std::fscanf(file, "%d %d %d", &f, &r, &count) != 3) {
            std::fclose(file);
            return false;
        }
        if (f < 1 || f > NUM_FLOORS || r < 1 || r > ROOMS_PER_FLOOR ||
            count < 0 || count > MAX_ENTITIES_PER_ROOM) {
            std::fclose(file);
            return false;
        }
        counts[f - 1][r - 1] = count;
        for (int e = 0; e < count; e++) {
            char item = ENT_NONE;
            if (std::fscanf(file, " %c", &item) != 1) {
                std::fclose(file);
                return false;
            }
            entities[f - 1][r - 1][e] = item;
        }
    }

    std::fclose(file);

    if (floor < 1 || floor > NUM_FLOORS || room < 1 || room > ROOMS_PER_FLOOR) {
        return false;
    }

    playerFloor = floor;
    playerRoom = room;
    energy = clampInt(loadedEnergy, 0, MAX_ENERGY);
    time = clampInt(loadedTime, 0, MAX_TIME);
    score = loadedScore;
    if (score < 0) {
        score = 0;
    }
    emergencyTripsLeft = trips;
    if (emergencyTripsLeft < 0) {
        emergencyTripsLeft = 0;
    }
    inventoryCount = invCount;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) {
        inventory[i] = (i < invCount) ? inv[i] : ENT_NONE;
    }
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        objectives[i] = flags[i];
    }
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            entityCounts[f][r] = counts[f][r];
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) {
                roomEntities[f][r][e] = entities[f][r][e];
            }
        }
    }
    return true;
}

void writeGameSummaryReport(const char* filename,
                            int score, int remainingEnergy, int remainingTime,
                            const bool objectives[NUM_OBJECTIVES], bool victory) {
    if (filename == nullptr || objectives == nullptr) {
        return;
    }
    ensureOutDirectory();
    std::FILE* file = std::fopen(filename, "w");
    if (file == nullptr) {
        std::cerr << "Could not write the session report.\n";
        return;
    }

    const char* result = "INCOMPLETE";
    if (victory || objectives[OBJ_MISSION_WON]) {
        result = "VICTORY";
    } else if (remainingEnergy <= 0 || remainingTime <= 0 || objectives[OBJ_MISSION_FAILED]) {
        result = "DEFEAT";
    }

    std::fprintf(file, "THE LAST TRAIN\n");
    std::fprintf(file, "SESSION REPORT\n");
    std::fprintf(file, "RESULT: %s\n", result);
    std::fprintf(file, "SCORE: %d\n", score);
    std::fprintf(file, "REMAINING_ENERGY: %d\n", remainingEnergy);
    std::fprintf(file, "REMAINING_TIME: %d\n", remainingTime);
    std::fprintf(file, "OBJECTIVES:\n");

    int completed = 0;
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        const char* state = objectives[i] ? "YES" : "NO";
        int points = objectivePoints(i);
        if (points > 0) {
            std::fprintf(file, "- %s: %s (+%d)\n", objectiveLabel(i), state, points);
        } else {
            std::fprintf(file, "- %s: %s\n", objectiveLabel(i), state);
        }
        if (objectives[i]) {
            completed++;
        }
    }

    std::fprintf(file, "COMPLETED_COUNT: %d\n", completed);
    std::fprintf(file, "MAX_SCORE: 520\n");
    std::fprintf(file, "NOTES:\n");
    std::fprintf(file, "Rejected actions do not change Energy or Time.\n");
    std::fprintf(file, "The same starting state and the same commands produce this report again.\n");
    std::fclose(file);
}
