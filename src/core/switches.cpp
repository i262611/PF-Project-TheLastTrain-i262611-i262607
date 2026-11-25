#include "switches.h"
#include "util.h"
#include "physics.h"
#include "config.h"
#include "state.h"

// Door lock mechanics, lifts, and cabinet verification without structures
bool canUseLift1(int fromFloor, int toFloor)
{
if((fromFloor==1||fromFloor==2) && (toFloor==1||toFloor==2))
	{
	return true;
	}
	return false;
}
bool canUseLift2(int fromFloor, int toFloor, bool lift2Operational, int emergencyTripsLeft)
{
	bool fromOk = (fromFloor == 2 || fromFloor == 4 || fromFloor == 5);
	bool toOk = (toFloor == 2 || toFloor == 4 || toFloor == 5);
if(fromOk  && toOk  && (lift2Operational||emergencyTripsLeft>0))
	{
	return true;
	}
	return false;
}
bool unlockFloor3Door(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount)
{
return hasItem(inventory,inventoryCount,'<');
}
bool installFuseControlPanel(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                             bool objectives[NUM_OBJECTIVES], int& score)
{
if(!hasItem(inventory,inventoryCount,'*'))
{
	return false;
}
removeItem(inventory,inventoryCount,'*');
objectives[OBJ_FUSE_INSTALLED]=true;
objectives[OBJ_LIFT2_ACTIVE]=true;
score+=SCORE_INSTALL_FUSE;
return true;
}
bool verifyCabinetCode(const char* enteredCode, const bool objectives[NUM_OBJECTIVES])
{
if((stringEquals(enteredCode,"427")) && objectives[OBJ_CLUE_4] && objectives[OBJ_CLUE_2] && objectives[OBJ_CLUE_7])
	{
	return true;
	}
return false;
}

