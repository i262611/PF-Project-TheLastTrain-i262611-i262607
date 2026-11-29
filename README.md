# The Last Train - Programming Fundamentals Project (Procedural / No Structs)

DS: Programming Fundamentals (AI & DS)

A text game on a 5-floor building. Rescue the passenger and the cat, open the cabinet with code 427, repair Lift 2, and board the train in F5-R2 before energy or time reaches 0.

The program uses functions and parallel arrays. It does not use classes or structs.

## Architecture Overview

- `include/`: header files (`config.h`, `state.h`, `level.h`, `simulator.h`, `physics.h`, `switches.h`, `logger.h`, `util.h`, `viewer_iface.h`).
- `src/core/`: the game (`main_core.cpp`, `level.cpp`, `simulator.cpp`, `physics.cpp`, `switches.cpp`, `logger.cpp`, `util.cpp`, `viewer_iface_core.cpp`).
- `data/`: `building.txt`, `initial-state.txt`, and the input tests.
- `out/`: `savegame.txt` and `game_summary.txt`.
- `docs/`: `Project_Diagram.jpg`, `Flowchart.png`, `ConsoleUI.png`, and `TheLastTrain-i262611-i262607.pptx`.

## Build

From this folder:

```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/core/*.cpp -o last_train
```

## Run

Run the program from this folder, so `./data/` and `./out/` resolve.

```bash
./last_train
```

When it asks for a start room, type a floor and a room, such as `4 1` or `F4-R1`. Type `load` to resume `./out/savegame.txt`.

Commands: `move 3 2`, `move F3-R2`, `inspect`, `collect key`, `use kit`, `unlock 427`, `board`, `map`, `objectives`, `save`, `load`, `help`, `quit`.

Item words: `key`, `pack`, `toolkit`, `fuse`, `pass`, `kit`, `card`, `carrier`, `token`. A rejected command does not change energy or time.

## Sample runs

Victory. Starts in F4-R1 and finishes with score 520, energy 6, and time 2. The report is `./out/game_summary.txt`. The save written just before boarding is `./out/savegame.txt`.

```bash
./last_train < data/sample_victory.txt
```

Defeat. Walks between F1-R1 and F1-R2 until time reaches 0.

```bash
./last_train < data/sample_defeat.txt
```

Rejected commands. Illegal moves and a pickup in the wrong room. Energy stays 100 and time stays 50.

```bash
./last_train < data/sample_reject.txt
```

## Determinism check

Run the victory file twice and compare the console logs.

```bash
./last_train < data/sample_victory.txt > run1.txt
./last_train < data/sample_victory.txt > run2.txt
diff run1.txt run2.txt
```

`diff` prints nothing when the two runs match. Both reports say VICTORY, score 520, energy 6, and time 2. The session audit is 31 moves, 47 accepted commands, 0 rejected commands, 94 energy spent, and 63 time spent.

Run the victory file last if you want `./out/game_summary.txt` and `./out/savegame.txt` to stay on that completed run.
