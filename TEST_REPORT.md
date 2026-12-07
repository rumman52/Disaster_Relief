# Disaster Relief & Rescue Operation Planner Test Report

## Run summary

Verified on December 8, 2026, with Windows x64 PowerShell and WinLibs MinGW-w64 GCC 16.2.0. The application and C++ test suite compiled with `-Werror` and exited successfully. The release suite reported **28 passed, 0 failed**. The native console executable also ran the full sample and an edited scenario from load through save and exit. [Compiler release](https://github.com/brechtsanders/winlibs_mingw/releases/tag/16.2.0posix-23.1.3-14.0.0-ucrt-r3)

## Reproduce the release checks

Run from the project root. The commands assume MinGW-w64 `g++` is on PATH. On the verification machine the portable compiler is at `C:\Projects\.disaster-planner-toolchain\bin\g++.exe`.

```powershell
$modules = @('src/console.cpp', 'src/scenario.cpp', 'src/road.cpp', 'src/optimization.cpp', 'src/report.cpp')
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -static -Iinclude src/main.cpp @modules -o disaster_planner.exe
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -static -Iinclude tests/test_planner.cpp @modules -o planner_tests.exe
.\planner_tests.exe
@('1','','2','3','BASE','4','BASE','5','BASE','C','5','BASE','E','6','7','100','8','9','0') | .\disaster_planner.exe
Get-Content output/results.txt
```

The tests call real C++ functions and exercise the menu through C++ streams. Temporary directories hold modified scenarios and reports. `SAVE-02` uses a filesystem that supports hard links, such as the NTFS volume used here. The native demonstration is a separate run against the included sample.

## Sanitizer run

LLVM-MinGW Clang 23.1.7 compiled the entire test suite and every application module it exercises with AddressSanitizer and UndefinedBehaviorSanitizer enabled. The instrumented suite exited with status 0 and reported **28 passed, 0 failed**, with no sanitizer diagnostics. [LLVM-MinGW release](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261202)

The WinLibs compiler used for the release executables lacks the required sanitizer runtime libraries. For the instrumented run, LLVM-MinGW and its runtime DLLs were placed on PATH and these commands built and ran the suite from the project root.

```powershell
$env:Path = "C:\Projects\.disaster-planner-llvm\llvm-mingw-20261202-ucrt-x86_64\bin;$env:Path"
$modules = @('src/console.cpp', 'src/scenario.cpp', 'src/road.cpp', 'src/optimization.cpp', 'src/report.cpp')
$sanitized = Join-Path ([IO.Path]::GetTempPath()) 'planner_tests_sanitized.exe'
clang++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -g -O1 '-fsanitize=address,undefined' -fno-sanitize-recover=all -fno-omit-frame-pointer -Iinclude tests/test_planner.cpp @modules -o $sanitized
& $sanitized
```

## Executed cases

| ID | Input or operation | Expected | Observed | Status |
| --- | --- | --- | --- | --- |
| IO-01 | Load `data/sample` | Exact declarations and counts, closed roads, capacity 100 | Six locations, seven roads, four camps, six links, five supplies, six missions, and expected values | Pass |
| IO-02 | One location, one camp, no edges/items/missions, CRLF, blanks, tab, no final newline | Load minimal scenario and preserve IDs | Both vertices loaded with empty record lists and capacity zero | Pass |
| IO-03 | Remove each required file in turn | Reject load and name the missing file | All four missing-file variants rejected with filename | Pass |
| IO-04 | Unknown IDs, lowercase status, self-loops | Reject affected record and identify file and line | Road and camp endpoint checks, road status, and loop checks all rejected malformed records | Pass |
| IO-05 | Duplicate ID in each namespace | Reject the repeated declaration or record | Location, camp, supply, and mission duplicates all rejected | Pass |
| IO-06 | Malformed, negative, oversized, and overflowing tokens | Reject numeric and count violations before allocating records | Bounds enforced for counts, capacity, cost, time, weight, and assigned value | Pass |
| IO-07 | Invalid intervals, wrong header, extra fields/records, missing record, Ctrl-Z | Reject with a file and line diagnostic | All invalid records rejected, including bytes after a legacy text EOF marker | Pass |
| ROAD-01 | Traverse sample from `BASE` and isolated `E` | Sorted BFS/DFS orders, `E` unreachable from `BASE` | BFS `BASE,A,B,C,D` and DFS `BASE,A,C,B,D`, with isolated `E` visited only when chosen as base | Pass |
| ROAD-02 | Route from `BASE` to `C`, `D`, `E`, and `BASE`, plus `D` to `BASE` | 25 and 30 minutes, no route to `E`, zero to self, 30 minutes in reverse | Paths and totals match, with no path or total for `E` | Pass |
| ROAD-03 | Open `BASE–C`, then `D–E` in a copy | Prior snapshot stays stable. Reload yields one minute to `C` and later makes `E` reachable | Prior cost 25, reloaded shortcut 1, reloaded route to `E` 8 minutes | Pass |
| ROAD-04 | Zero-cost and parallel roads, closures, large totals, unknown IDs | Unique visits, shortest usable road, 64-bit total, clear ID errors | Zero-cost and parallel edges handled, closed edge ignored, 3,000,000,000-minute total verified | Pass |
| ROAD-05 | 64 small road graphs and every ordered vertex pair | Traversals and routes agree with Floyd–Warshall and reconstructed open-road paths | All 1,024 route outcomes and visited-set checks matched | Pass |
| CAMP-01 | Sample camp graph | Three known links, connected, total 9,000 | Links of costs 2,000, 3,000, and 4,000 selected in order | Pass |
| CAMP-02 | Isolated `CampE`, one camp, equal/zero and parallel links, large costs | Forest with two components, zero-link singleton tree, stable ties, wide totals | All expected components and selections matched, including a 3,000,000,000 cost total | Pass |
| CAMP-03 | Enumerate subsets of 64 small camp graphs | Minimum-cost spanning forest with no cycles in every case | Every cost, component count, selected edge, and reconstructed total matched | Pass |
| PACK-01 | Sample capacity 100 and 50 | Value 135 at 100 kg, value 85 at 50 kg | `Medicine, Water, Blankets` at 100 kg and `Medicine, Blankets` at 50 kg | Pass |
| PACK-02 | Zero capacity, no supplies, all too heavy, tie values, invalid and maximum bounds | Empty feasible cases, stable tie rule, rejection outside bounds, wide totals | Tied later item excluded. 200 items fill 10,000 kg with value 200,000,000,000 | Pass |
| PACK-03 | Greedy counterexample and all subsets of 48 eight-item instances | Optimum 220 in the counterexample and exact optimum in each other case | Returned values, distinct items, and recalculated totals matched | Pass |
| TIME-01 | Six sample missions | Choose `A,C,E,F`, exclude `B,D` | Four selected, two excluded, intervals compatible | Pass |
| TIME-02 | Empty list, touching intervals, tied finish/start, invalid interval | Empty result, compatible boundary, deterministic ordering, rejection | `A` and `Touch` selected by the stated rule. Invalid interval rejected | Pass |
| TIME-03 | Enumerate compatible subsets of 80 eight-mission instances | Maximum achievable count with every record accounted for | All greedy counts matched the oracle, with no selected overlaps | Pass |
| TIME-04 | Format minute values 0, 485, and 1440 | `00:00`, `08:05`, and `24:00` | All strings matched | Pass |
| CLI-01 | Drive the complete sample menu and save | Display scenario, run every algorithm, save seven calculations and exit | Both traversal orders, 25-minute route, no-route result, cost 9,000, value 135, and four missions appeared in console and report | Pass |
| CLI-02 | Use menu before loading, invalid choices/IDs/capacities, empty history and EOF | Reject safely, avoid saving, exit on EOF, return nonzero for an input I/O error | All messages and exit statuses matched. No output directory was created | Pass |
| CLI-03 | Fail late in a reload, then load edited files from a directory with spaces | Preserve prior results on failure. Clear them on success. Recalculate edited inputs | Original BFS and 25-minute route retained. Next report had the one-minute route, forest cost 5,001, supply value 110, and three missions | Pass |
| SAVE-01 | New directory, replace a saved report, invalid destinations | Write contents successfully, preserve files and directories on error | Initial and replacement text matched. Invalid paths produced failures without claiming a save | Pass |
| SAVE-02 | Point the report path at an input through a hard link | Refuse the save and preserve the input | Alias detected, and both file entries still contained the original road data | Pass |
| LIMIT-01 | 1,000 locations/camps, 100,000 roads/links, and 10,000 missions | Load at limits and process every record without overflow | Both traversals reached 1,000 locations. Path and tree totals were 999,000,000,000. One overlapping mission was selected and 9,999 excluded | Pass |
| DEMO-01 | Run the compiled `.exe` through the sample and inspect its output file | Save seven sample calculations and exit with status 0 | Native run saved `output/results.txt`, printed `Goodbye.`, and returned zero. A repeat run produced a byte-identical file | Pass |
| DEMO-02 | Run the `.exe` with a copied scenario. Open `BASE–C`, add isolated `CampE`, reduce the `CampA–CampB` cost to 1, increase the `Medicine` weight to 101 kg, and move `MissionF` one minute earlier | Use the updated data in all four files and save a new report | Native report shows a one-minute route, a 5,001-cost forest with isolated `CampE`, `Food` and `Equipment` at value 110, and three selected missions | Pass |

The test-first builds initially failed to link where the expected implementation functions were still missing. During integration, `CLI-03` caught a fixture that placed `CampE` first while expecting its component to be displayed second. The fixture now appends `CampE` to match the declared scenario and its expected component order.

## Recorded output

Final release test tail:

```text
PASS CLI-03 failed and successful reloads
PASS SAVE-01 create, replace and reject invalid report paths
PASS SAVE-02 protect a scenario input alias
PASS LIMIT-01 maximum graph and mission sizes
28 passed, 0 failed
```

Selected lines from the generated native [operation report](output/results.txt):

```text
Calculations: 7
Visit order: BASE -> A -> B -> C -> D
Visit order: BASE -> A -> C -> B -> D
Total travel time: 25 minutes
No route from BASE to E using open roads.
Total cost: 9000 cost units
Selected items: Medicine, Water, Blankets
Total weight: 100 kg
Total value: 135
Selected missions (4):
```

## Requirement traceability

| Functional requirement | Implementation | Test evidence |
| --- | --- | --- |
| BFS reachability | `src/road.cpp`, `RoadGraph` and `bfs` | ROAD-01, ROAD-03 through ROAD-05, CLI-01, LIMIT-01 |
| DFS reachability | `src/road.cpp`, `dfs` and `visitDepthFirst` | ROAD-01, ROAD-03 through ROAD-05, CLI-01, LIMIT-01 |
| Fastest route | `src/road.cpp`, `dijkstra` | ROAD-02 through ROAD-05, CLI-01, CLI-03, LIMIT-01 |
| Minimum camp network and disconnection | `src/optimization.cpp`, `kruskal` and `DisjointSet` | CAMP-01 through CAMP-03, CLI-01, CLI-03, LIMIT-01 |
| Whole-item supply optimization | `src/optimization.cpp`, `knapsack` | PACK-01 through PACK-03, CLI-01, CLI-03 |
| Maximum compatible mission count | `src/optimization.cpp`, `activitySelection` | TIME-01 through TIME-03, CLI-01, CLI-03, LIMIT-01 |
| File I/O and validation | `src/scenario.cpp`, `loadScenario`, `ScenarioFile`, and `parseInteger` | IO-01 through IO-07, CLI-02, CLI-03, LIMIT-01 |
| Menu, input handling, and transactional reload | `src/main.cpp`, `src/console.cpp`, `runPlanner` and `calculate` | CLI-01 through CLI-03, DEMO-01, DEMO-02 |
| Report display and save | `src/report.cpp` (`formatTime`, result formatters, `formatReport`, `saveReport`) and `src/console.cpp` (`protectScenarioInputs`) | TIME-04, CLI-01 through CLI-03, SAVE-01, SAVE-02, DEMO-01, DEMO-02 |

Linux and macOS execution remain unverified.
