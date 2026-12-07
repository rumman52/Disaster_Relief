# Disaster Relief & Rescue Operation Planner

A C++17 console application for prepared disaster scenarios. It checks road access, finds fastest routes, connects relief camps at minimum cost, packs whole supply items, and schedules one rescue team. Every calculation uses the current scenario and can be saved for verification. The planner is an academic exercise. Its results depend on the supplied data, and the program has no live dispatch or monitoring capability.

## Build and run

Run the commands from the project root. The project uses the C++17 standard library and requires no application dependencies.

**Windows PowerShell with MinGW-w64 `g++` on PATH**

```powershell
$modules = @('src/console.cpp', 'src/scenario.cpp', 'src/road.cpp', 'src/optimization.cpp', 'src/report.cpp')
g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 -static -Iinclude src/main.cpp @modules -o disaster_planner.exe
g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 -static -Iinclude tests/test_planner.cpp @modules -o planner_tests.exe
.\planner_tests.exe
.\disaster_planner.exe
```

The included Windows x64 executables can also be run directly with the last two commands. The Windows build links the MinGW runtime statically.

**Linux or macOS with C++17-capable `g++`**

```sh
g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 -Iinclude src/main.cpp src/console.cpp src/scenario.cpp src/road.cpp src/optimization.cpp src/report.cpp -o disaster_planner
g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 -Iinclude tests/test_planner.cpp src/console.cpp src/scenario.cpp src/road.cpp src/optimization.cpp src/report.cpp -o planner_tests
./planner_tests
./disaster_planner
```

The test executable returns zero when every case passes and a nonzero status when any case fails.

## Project tree

```text
Disaster_Relief/
├── include/planner.hpp
├── src/
│   ├── main.cpp
│   ├── console.cpp
│   ├── scenario.cpp
│   ├── road.cpp
│   ├── optimization.cpp
│   └── report.cpp
├── data/sample/
│   ├── roads.txt
│   ├── camps.txt
│   ├── supplies.txt
│   └── missions.txt
├── tests/test_planner.cpp
├── output/results.txt
├── disaster_planner.exe
├── planner_tests.exe
├── README.md
├── PROJECT_REPORT.md
└── TEST_REPORT.md
```

`main.cpp` connects the real console streams to `runPlanner` in `console.cpp`. This allows the C++ tests to drive the same interactive menu with scripted input. The program generates `output/results.txt` when you choose Save.

## Menu and sample demonstration

| Choice | Action | Sample input and result |
| --- | --- | --- |
| 1 | Load disaster scenario | Press Enter at the directory prompt to load `data/sample`. |
| 2 | Display scenario information | Review the six locations, four camps, road statuses, links, supplies, and mission times. |
| 3 | Check area reachability (BFS) | Enter `BASE`. Order is `BASE, A, B, C, D`. `E` is unreachable. |
| 4 | Explore affected areas (DFS) | Enter `BASE`. Order is `BASE, A, C, B, D`. `E` is unreachable. |
| 5 | Find fastest rescue route (Dijkstra) | Enter `BASE` and `C`. The path is `BASE → B → C` in 25 minutes. Repeat with `E` as the destination to see the no-route result. |
| 6 | Connect relief camps (Kruskal) | The tree selects `CampA–CampC`, `CampB–CampD`, and `CampA–CampB` for a total of 9,000 cost units. |
| 7 | Optimize rescue supplies (0/1 Knapsack) | Enter `100` or accept the default. The planner selects `Medicine`, `Water`, and `Blankets` at 100 kg and value 135. |
| 8 | Schedule rescue missions (Activity Selection) | The planner selects `MissionA`, `MissionC`, `MissionE`, and `MissionF`. It excludes `MissionB` and `MissionD`. |
| 9 | Save operation report | Write the calculations since the most recent successful load to `output/results.txt`. |
| 0 | Exit | Close the planner. |

Use one input per line. Directory names may contain spaces. Relative directories are resolved from the working directory. A successful load clears the in-memory calculation history. A failed load retains the previous scenario and its calculations. Saving requires at least one calculation, and a later successful save replaces the previous report. No-route and disconnected-network results can be saved.

## Scenario file syntax

A scenario directory contains all four files below. Each header or record goes on its own line. Enter exactly the number of records declared by each header. Use case-sensitive, whitespace-delimited IDs such as `Base_1`. IDs must be unique within the location, camp, supply, or mission list where they are declared. Use unsigned decimal tokens for numbers and the exact road statuses `OPEN` and `CLOSED`. Blank lines are permitted. Extra tokens, comments, and trailing records cause errors. Save the files as plain text without a byte-order mark.

| File | Sections in order | Record format and limits |
| --- | --- | --- |
| `roads.txt` | `LOCATIONS n`, then `ROADS m` | `locationID` on each declaration line, then `from to minutes status` for each road. Use 1–1,000 locations, 0–100,000 roads, and 0–1,000,000,000 minutes per road. |
| `camps.txt` | `CAMPS n`, then `LINKS m` | `campID` on each declaration line, then `from to cost` for each link. Use 1–1,000 camps, 0–100,000 links, and 0–1,000,000,000 cost units per link. |
| `supplies.txt` | `CAPACITY w`, then `SUPPLIES n` | `id weight value` per item. Capacity is 0–10,000 kg. There may be 0–200 items, each with a positive `int` weight (up to 2,147,483,647 on the supplied build) and an assigned value of 0–1,000,000,000. |
| `missions.txt` | `MISSIONS n` | `id start finish` per mission, with 0–10,000 missions and `0 <= start < finish <= 1440`. Times are minutes since midnight. The report displays `HH:MM`, including `24:00` at day end. |

Roads are modeled as undirected. Camp links are undirected and use a separate graph. Declare every vertex, including isolated locations and camps. A road or link must join two different declared endpoints in its own graph. Parallel records are supported. Closed roads remain visible in the scenario display and are excluded from all road calculations.

To try changes, copy `data/sample` to another directory such as `data/bridge open`. Change `BASE C 1 CLOSED` to `BASE C 1 OPEN` in its `roads.txt`, load that directory, and rerun Dijkstra. The new route from `BASE` to `C` takes one minute. Each file can be edited the same way, with its count adjusted if records are added or removed. Always reload to pick up disk edits, then rerun the affected calculations.

## Algorithms and viva notes

| Algorithm | How it works and why it fits | Complexity |
| --- | --- | --- |
| BFS | A queue visits open-road neighbors in layers. Mark each location when enqueued so parallel roads and cycles cannot duplicate visits. | `O(V + E)` time and `O(V)` extra search space. |
| DFS | A recursive call explores each unvisited open-road neighbor before returning. The visited flags end cycles and the final scan lists missed locations. | `O(V + E)` time and `O(V)` extra search space, including recursion. |
| Dijkstra | Pop the smallest tentative travel time, discard stale heap entries, and relax adjacent open roads. Nonnegative weights make the smallest current distance final. Follow predecessors backwards and reverse to recover the route. | Lazy heap, `O(V + E log(2 + E))` time and `O(V + E)` extra search space. |
| Kruskal | Sort links by cost. A disjoint-set union with path compression and union by size detects when a link would close a cycle. If the links cannot connect all camps, the same procedure finds a minimum spanning forest and lists its components. | `O(V + E log(2 + E) + (V + E) α(V))` time and `O(V + E)` space. `α` is the inverse Ackermann function. |
| 0/1 Knapsack | Each cell of the two-dimensional table compares leaving an item out to taking it from the previous row. Trace rows backwards to recover the chosen whole items. Equal values prefer exclusion of the later item. | `O((n + 1)(W + 1))` time and space for `n` items and capacity `W`. |
| Activity Selection | Sort by finish time, then start, then ID. Accept each mission whose start is at or after the last selected finish. Finishing earliest preserves as much time as possible for later missions. | `O(n log(2 + n))` time and `O(n)` space. |

For road algorithms, `V` is the number of locations, `E` counts open roads, and `R` counts all road records. Before each calculation, `RoadGraph` indexes the locations and scans the `R` records, using `O(V + E)` space. With expected constant-time map lookups, construction takes `O(V + R)` plus `O(Σ d(v) log(2 + d(v)))` for sorting neighbor lists. BFS and DFS follow neighbor IDs lexicographically. Dijkstra keeps the first predecessor on equal distance and uses location declaration order to break heap ties. For Kruskal, `V` and `E` refer to camps and candidate links. It breaks equal-cost link ties by endpoint IDs.

`loadScenario` reads and validates each file before a new scenario can become active. `runPlanner` handles user input and keeps the calculation history. The algorithms accept a scenario and return structured results without performing console or file I/O. The formatters present the same results in the console and the saved report. `saveReport` creates the output directory if needed, completes the write in a temporary file, and then renames it into place.

See the [project report](PROJECT_REPORT.md), [verification and requirement matrix](TEST_REPORT.md), and [generated sample report](output/results.txt).
