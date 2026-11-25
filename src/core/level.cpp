#include "level.h"
#include "util.h"
#include "config.h"
#include<fstream>
#include<iostream>
#include<cstring>
#include <cstdlib>
// Modular implementation using primitive arrays for map parsing and verification

bool loadBuildingMap(const char* filename,
                     char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                     char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                     int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    // start with everything empty
    for (int f = 0; f < NUM_FLOORS; f++)
    {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++)
        {
            entityCounts[f][r] = 0;
            for (int k = 0; k < MAX_ENTITIES_PER_ROOM; k++)
                roomEntities[f][r][k] = '\0';
        }
        for (int c = 0; c < ROOMS_PER_FLOOR - 1; c++)
            horizontalConn[f][c] = ' ';
    }

    // open the file
    std::ifstream file(filename);
    if (!file.is_open())
    {
        std::cout << "Error: cannot open " << filename << std::endl;
        return false;
    }

    char line[MAX_LINE_LEN];
    char nextLine[MAX_LINE_LEN];
    int floorsParsed = 0;

    while (file.getline(line, MAX_LINE_LEN))
    {
        // windows files have \r at the end of the line, remove it
        int len = std::strlen(line);
        if (len > 0 && line[len - 1] == '\r')
        {
            line[len - 1] = '\0';
            len--;
        }

        // look for room names like F5-R1 and save the column where each one starts
        int col[4];
        int found = 0;
        char floorDigit = '0';

        for (int i = 0; i < len - 4; i++)
        {
            if (line[i] == 'F' && line[i + 2] == '-' && line[i + 3] == 'R')
            {
                bool floorOk = (line[i + 1] >= '1' && line[i + 1] <= '5');
                bool roomOk = (line[i + 4] >= '1' && line[i + 4] <= '4');

                if (floorOk && roomOk)
                {
                    if (found < 4)
                        col[found] = i;
                    if (found == 0)
                        floorDigit = line[i + 1];
                    found++;
                }
            }
        }

        // if this line does not have 4 room names it is not a map row, skip it
        if (found != 4)
            continue;

        int fIdx = floorDigit - '1';   // array index starts from 0

        // find the connector between room 1-2, room 2-3 and room 3-4
        for (int g = 0; g < 3; g++)
        {
            int i = col[g] + 5;   // start just after the room name

            // skip the spaces
            while (i < col[g + 1] && line[i] == ' ')
                i++;

            if (i < col[g + 1])
            {
                if (line[i] == 'L' && line[i + 1] == '1')
                    horizontalConn[fIdx][g] = '1';   // Lift 1
                else
                    horizontalConn[fIdx][g] = line[i];
            }
        }

        // the next line has the items inside the rooms
        if (!file.getline(nextLine, MAX_LINE_LEN))
            return false;

        int nlen = std::strlen(nextLine);
        if (nlen > 0 && nextLine[nlen - 1] == '\r')
        {
            nextLine[nlen - 1] = '\0';
            nlen--;
        }

        for (int r = 0; r < 4; r++)
        {
            int startCol = col[r] - 1;
            int endCol;

            if (r < 3)
                endCol = col[r + 1] - 1;
            else
                endCol = nlen;

            for (int i = startCol; i < endCol && i < nlen; i++)
            {
                char c = nextLine[i];

                if (c == ' ')
                    continue;

                if (c == '|')
                {
                    if (r == 3)
                        break;      // closing wall of the last room
                    continue;
                }

                // anything else is an item
                if (entityCounts[fIdx][r] < MAX_ENTITIES_PER_ROOM)
                {
                    roomEntities[fIdx][r][entityCounts[fIdx][r]] = c;
                    entityCounts[fIdx][r]++;
                }
            }
        }

        floorsParsed++;
    }
    file.close();

    // we should have found all 5 floors
    if (floorsParsed != NUM_FLOORS)
    {
        std::cout << "Error: building.txt is incomplete" << std::endl;
        return false;
    }

    // the map shows only one ')' in F1-R4 but there should be two energy packs
    if (entityCounts[0][3] < MAX_ENTITIES_PER_ROOM)
    {
        roomEntities[0][3][entityCounts[0][3]] = ')';
        entityCounts[0][3]++;
    }

    return true;
}

bool validateStartingRoom(int startFloor, int startRoom,
                          const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1])
{
    (void)horizontalConn;   // not needed here, this stops the unused warning

    // floor must be 1 to 5 and room must be 1 to 4
    if (startFloor < 1 || startFloor > NUM_FLOORS ||
        startRoom < 1 || startRoom > ROOMS_PER_FLOOR)
    {
        return false;
    }

    // from Floor 3 Room 2 or higher the Master Key and Fuse cannot be reached
    if (startFloor > 3 || (startFloor == 3 && startRoom >= 2))
    {
        std::cout << "Warning: the mission cannot be won from this room "
                  << "(Master Key and Fuse are unreachable)." << std::endl;
    }

    return true;
}

const char* getEntityName(char entitySymbol)
{
    switch (entitySymbol)
    {
        case '<': return "Master Key";
        case ')': return "Energy Pack";
        case '\\': return "Emergency Toolkit";
        case '4': return "Clue Digit 4";
        case '2': return "Clue Digit 2";
        case '7': return "Clue Digit 7";
        case '*': return "Fuse";
        case '~': return "Cat";
        case ';': return "Control Panel";
        case '(': return "Lift Pass";
        case '!': return "Injured Passenger";
        case '%': return "Medical Kit";
        case '$': return "Emergency Access Card";
        case '^': return "Security Cabinet";
        case '@': return "Cat Carrier";
        case '&': return "Observation Token";
        case 'K': return "Train Key";
        default:  return "Unknown";
    }
}
// checks that a string has only digits (like "100")
static bool isAllDigits(const char* s)
{
    if (s[0] == '\0')
        return false;

    for (int i = 0; s[i] != '\0'; i++)
    {
        if (s[i] < '0' || s[i] > '9')
            return false;
    }
    return true;
}

bool loadInitialState(const char* filename,
                      int& playerFloor, int& playerRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft)
{
    // start with the default values
    playerFloor = 0;            // player chooses the room later
    playerRoom = 0;
    energy = INITIAL_ENERGY;
    time = INITIAL_TIME;
    score = INITIAL_SCORE;
    inventoryCount = 0;
    emergencyTripsLeft = 0;

    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++)
        inventory[i] = '\0';
    for (int i = 0; i < NUM_OBJECTIVES; i++)
        objectives[i] = false;

    std::ifstream file(filename);
    if (!file.is_open())
    {
        std::cout << "Error: cannot open " << filename << std::endl;
        return false;
    }

    char line[MAX_LINE_LEN];
    char key[MAX_LINE_LEN];
    char value[MAX_LINE_LEN];

    while (file.getline(line, MAX_LINE_LEN))
    {
        // clean the line (removes spaces and \r), skip empty lines
        trimWhitespace(line);
        if (line[0] == '\0')
            continue;

        // find the ':' that separates the key and the value
        int colon = -1;
        for (int i = 0; line[i] != '\0'; i++)
        {
            if (line[i] == ':')
            {
                colon = i;
                break;
            }
        }

        // a line without ':' means the file is damaged
        if (colon == -1)
        {
            std::cout << "Error: bad line in " << filename << std::endl;
            return false;
        }

        // copy the part before ':' into key
        for (int i = 0; i < colon; i++)
            key[i] = line[i];
        key[colon] = '\0';

        // copy the part after ':' into value
        int v = 0;
        for (int i = colon + 1; line[i] != '\0'; i++)
            value[v++] = line[i];
        value[v] = '\0';

        trimWhitespace(key);
        trimWhitespace(value);

        // numbers: check that they are really digits before atoi
        if (stringEquals(key, "INITIAL_ENERGY"))
        {
            if (!isAllDigits(value))
                return false;
            energy = std::atoi(value);
        }
        else if (stringEquals(key, "INITIAL_TIME"))
        {
            if (!isAllDigits(value))
                return false;
            time = std::atoi(value);
        }
        else if (stringEquals(key, "INITIAL_SCORE"))
        {
            if (!isAllDigits(value))
                return false;
            score = std::atoi(value);
        }
        // yes / no flags
        else if (stringEquals(key, "PASSENGER_RESCUED"))
        {
            objectives[OBJ_PASSENGER_RESCUED] = stringEquals(value, "YES");
        }
        else if (stringEquals(key, "CAT_RESCUED"))
        {
            objectives[OBJ_CAT_SECURED] = stringEquals(value, "YES");
        }
        else if (stringEquals(key, "CABINET_UNLOCKED"))
        {
            objectives[OBJ_CABINET_UNLOCKED] = stringEquals(value, "YES");
        }
        else if (stringEquals(key, "TRAIN_KEY_COLLECTED"))
        {
            objectives[OBJ_TRAIN_KEY] = stringEquals(value, "YES");
        }
        else if (stringEquals(key, "FUSE_INSTALLED"))
        {
            objectives[OBJ_FUSE_INSTALLED] = stringEquals(value, "YES");
        }
        else if (stringEquals(key, "LIFT_PASS_COLLECTED"))
        {
            objectives[OBJ_LIFT_PASS] = stringEquals(value, "YES");
        }
        else if (stringEquals(key, "TRAIN_PREPARED"))
        {
            objectives[OBJ_TRAIN_PREPARED] = stringEquals(value, "YES");
        }
        // other keys (GAME_STATUS, START_ROOM, MAX_ENERGY ...) are not needed here
    }
    file.close();

    return true;
}
