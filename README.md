# The Last Train

CS-1002 Programming Fundamentals. A text game on a 5-floor building. You rescue an injured passenger and a cat, open a cabinet with code 427, repair Lift 2, and board the train in F5-R2 before energy or time reaches 0.

The program uses functions and parallel arrays. It does not use classes or structs. That matches the skeleton that came with the project. The course brief also mentions structs. The function list in the skeleton has no place to put a struct, so the code stays with the arrays the headers already declare.

## Build

From this folder:

```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/core/*.cpp -o last_train
```

The same command is what the brief asks for. It should finish with no warnings.

## Run

Run it from this folder, so the relative paths `./data/` and `./out/` resolve.

```bash
./last_train
```

When it asks for a start room, type a floor and a room, such as `4 1` or `F4-R1`. Type `load` instead to resume `./out/savegame.txt`.

Commands:

| Command | What it does |
| --- | --- |
| `move 3 2` or `move F3-R2` | Go to a neighbouring room |
| `inspect` | Search the room. This is how clue digits are recorded |
| `collect key` | Pick up the named item |
| `use kit` | Use the medical kit, the cat carrier, or the fuse |
| `unlock 427` | Open the cabinet in F5-R1 |
| `board` | Prepare and board the train in F5-R2 |
| `map` | Show the building |
| `objectives` | Show the checklist |
| `save` | Write `./out/savegame.txt` |
| `load` | Read that save |
| `help` | Show the command list |
| `quit` | End the session and write the report |

Item words: `key`, `pack`, `toolkit`, `fuse`, `pass`, `kit`, `card`, `carrier`, `token`. A single symbol such as `<` or `*` also works.

A command that is rejected does not change energy or time.

## Check the sample runs

These three files are the input tests. Each one is a full session.

Victory. Starts in F4-R1, finishes with score 520, energy 6, and time 2. The report is `./out/game_summary.txt`. The save written just before boarding is `./out/savegame.txt` (score 320, still on the platform).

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

Run the victory file twice and compare the console logs. They match, and so does the report. That is the determinism check.

```bash
./last_train < data/sample_victory.txt > run1.txt
./last_train < data/sample_victory.txt > run2.txt
diff run1.txt run2.txt
```

`diff` prints nothing when the two runs match. Running the victory file last also refreshes `./out/game_summary.txt` and `./out/savegame.txt`.

The victory report ends with this session audit: 31 moves, 47 accepted commands, 0 rejected commands, 94 energy spent, and 63 time spent.

- `resetResourceSpent`, `resourceEnergySpent`, and `resourceTimeSpent` are declared in `include/physics.h` and defined in `physics.cpp`.
- The spent totals are static variables in `physics.cpp`. Every cost goes through `applyResourceDelta`, so one pair of counters can see every energy and time decrease. `resetResourceSpent` clears them at the start of a run.
- Accepted commands include `help` and `map`. That is why the victory audit has 47 accepted commands and only 31 moves.
- `writeGameSummaryReport` writes the score, the remaining resources, and the checklist. `appendSessionAudit` then adds the audit lines to the same file.

## Folder layout

```text
include/                 headers from the skeleton
src/core/                the game
data/building.txt        the map, never overwritten
data/initial-state.txt   starting energy, time, and flags
data/sample_victory.txt
data/sample_defeat.txt
data/sample_reject.txt
out/game_summary.txt     end of the victory sample
out/savegame.txt         save taken just before boarding in that sample
docs/Project_Diagram.jpg
docs/Flowchart.png
docs/ConsoleUI.png
docs/TheLastTrain-i262611-i262607.pptx
```

## Where the brief and the skeleton do not match

These are the only places the code does not follow one of the two documents word for word.

- The skeleton headers and its README use parallel arrays and forbid structs. The marking guide mentions structs. The code follows the headers.
- `initial-state.txt` and the skeleton say `MAX_TIME: 50`. The brief says energy and time are clamped from 0 to 100, and the observation token is capped at 100. The program caps both at 100. Time still starts at 50. Going from F4-R1 straight to the token ends at time 59. A cap of 50 would have stopped that at 50.
- The map draws one `)` in F1-R4. The brief says that room has two energy packs. After the map is read, a second pack is added.
- `initial-state.txt` says the player chooses the start room. A full clear from F1-R1 does not fit in the starting 50 time. The best checked lobby run reaches score 220 with energy 25 and time 15, and the cat is still loose. `data/sample_victory.txt` starts at F4-R1, which the prompt allows, and finishes at score 520.
- Boarding has no cost in the cost table, so `board` does not spend energy or time. It is accepted only in F5-R2, and only when every scored task is already done.
- Quitting writes a report marked `INCOMPLETE`. The brief names victory and defeat. The file is still written so the session is not silent.
