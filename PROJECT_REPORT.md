# Disaster Relief & Rescue Operation Planner

**Department of Computer Science and Engineering, World University of Bangladesh**  
**Project report based on the November 2026 academic proposal**

| Submitted by | Roll |
| --- | --- |
| Md Sazzad Hossain | 4714 |
| Mohammad Tanvir | 4719 |
| Md Rumman Ali | 4738 |

**Submitted to**  
Shihab Uddin Sikder, Lecturer  
Department of Computer Science and Engineering

## Abstract

The planner reads a disaster scenario from four text files and applies six data structures and algorithms to five relief planning tasks. It reports reachable locations, the fastest open-road route, a minimum-cost camp network, the highest-value set of supplies under a capacity, and the maximum number of compatible missions for one team. A console menu serves all five tasks and can save their results as ordinary text. The application was developed for prepared academic scenarios using C++17.

## Problem statement and aims

A closed bridge can isolate a location or force a longer route. A set of camp links, a vehicle load, and a team's mission schedule each pose different constraints. The application gives the operator a way to enter those inputs, run the appropriate calculation, and check the chosen output and its totals. The objectives are reachability, minimum route travel time, minimum connection cost, maximum assigned supply value, and maximum mission count.

## Scope

The planner works with one scenario at a time. The road and camp graphs are undirected and independent. Roads have estimated travel times and open or closed statuses. Camp links have estimated costs. The supply calculation uses whole items and integer weights. Missions use fixed same-day intervals for one team, with preparation and travel already included. Each task has its own objective. Scenario files can be revised and reloaded from the menu.

## Architecture and implementation

| Module | Responsibility |
| --- | --- |
| `include/planner.hpp` | Declares records, resource bounds, algorithm interfaces, and structured results. |
| `src/main.cpp` and `src/console.cpp` | Wire standard streams to the menu and manage the active scenario and calculation history. The same `runPlanner` function accepts scripted streams in tests. |
| `src/scenario.cpp` | Parses records and bounded integers, checks declared IDs and constraints, and identifies malformed input by file and line. |
| `src/road.cpp` | Builds a location index and open-road adjacency lists. Implements BFS, DFS, and Dijkstra. |
| `src/optimization.cpp` | Implements Kruskal and disjoint sets, two-dimensional Knapsack, and earliest-finish Activity Selection. |
| `src/report.cpp` | Formats selections and totals, displays times, and saves a completed text report. |

The four formats declare record counts with `LOCATIONS` and `ROADS`, `CAMPS` and `LINKS`, `CAPACITY` and `SUPPLIES`, or `MISSIONS`. The declared vertex lists allow isolated IDs to be represented. All four files must validate before a new scenario becomes active. This gives a failed reload no effect on the prior scenario or history. Each successful reload starts a new calculation history. Capacity and mission times use bounded integers. Costs, travel times, and assigned values use `long long` so summed results can exceed a signed 32-bit integer.

## Methodology and viva explanations

The algorithms follow the graph search, greedy, and dynamic programming methods described in the proposal [1].

- **BFS.** `bfs` marks each location when it is enqueued and visits its open-road neighbors in ID order. A queue expands all vertices one edge away before those farther away. Marking on enqueue stops duplicate visits through multiple roads. The result is useful for checking which locations are accessible from the base.
- **DFS.** `dfs` calls `visitDepthFirst` for the starting vertex and recursively for each unvisited neighbor. The visited flags stop cycles. Completing one branch before switching gives a reproducible exploration order. Both traversals use the visited flags to list every unreachable location.
- **Dijkstra.** `dijkstra` initializes the source distance to zero, pulls the current smallest distance from a min-heap, and applies checked addition when relaxing an open road. A nonnegative road can never make a previously processed shortest distance smaller. Stale entries are skipped, and the predecessor chain gives the ordered path. An unreachable destination has no travel total.
- **Kruskal.** `kruskal` considers links in cost order. `DisjointSet::find` compresses the path to a root, and `DisjointSet::join` combines smaller and larger sets only when their roots differ. Adding the cheapest link between distinct components preserves the minimum-cost solution and avoids cycles. The output gives a tree for connected camps and a minimum spanning forest when there are multiple components.
- **0/1 Knapsack.** In `knapsack`, `dp[i][w]` is the best value using the first `i` supplies within capacity `w`. The inclusion case adds the current item's value to a cell from the previous row with reduced capacity. That row prevents using the item twice. Reconstructing backwards identifies the items whose inclusion improved the optimum. Equal values prefer exclusion of the later item.
- **Activity Selection.** `activitySelection` takes the first mission to finish and repeats with remaining compatible intervals. In an optimal schedule, the first mission can be replaced with the earliest-finishing one without interfering with later missions. Applying that exchange at each step preserves maximum count. A start equal to the previous finish is compatible.

For complexity formulas and the data required to rerun each operation, see the [README](README.md).

## Sample results

| Operation | Verified result for the supplied scenario |
| --- | --- |
| BFS from `BASE` | `BASE → A → B → C → D`. `E` is unreachable. |
| DFS from `BASE` | `BASE → A → C → B → D`. `E` is unreachable. |
| Dijkstra from `BASE` to `C` and `E` | `BASE → B → C` takes 25 minutes. There is no open-road route from `BASE` to `E`. |
| Kruskal | `CampA–CampC` costs 2,000, `CampB–CampD` costs 3,000, and `CampA–CampB` costs 4,000. All four camps are connected for 9,000 cost units. |
| 0/1 Knapsack at 100 kg | `Medicine`, `Water`, and `Blankets`. Total 100 kg, assigned value 135, unused capacity 0 kg. |
| Activity Selection | `MissionA` 08:00–10:00, `MissionC` 10:00–12:00, `MissionE` 12:00–13:00, and `MissionF` 13:00–15:00. `MissionB` and `MissionD` are excluded. |

The [generated operation report](output/results.txt) records these calculations in the order they ran.

## Testing and evaluation

The C++ suite checks reference answers, invalid input, scenario replacement, and report saving. Small road graphs are cross-checked against Floyd–Warshall. Camp networks, supply loads, and mission schedules are compared with independently enumerated subsets. The tests also verify that selected records are consistent with the input and that totals and constraints agree with those records. The [test report](TEST_REPORT.md) gives the run results and maps requirements to source and tests.

## Limitations and conclusion

The estimates, costs, values, and intervals are supplied by the scenario author. The program has no live traffic, weather, location tracking, dispatch, or emergency prioritization. Assigned values model a given exercise, and fixed mission intervals model a single team's schedule. Real response decisions require verified field information and coordination [2].

The finished console workflow lets students inspect the scenario, explain each algorithm using its selected records, change a file, reload, and verify how the affected result changes.

## References

1. T. H. Cormen, C. E. Leiserson, R. L. Rivest, and C. Stein. *Introduction to Algorithms*, 4th ed. MIT Press, 2022.
2. L. Özdamar, E. Ekinci, and B. Küçükyazıcı. “Emergency logistics planning in natural disasters.” *Annals of Operations Research*, vol. 129, pp. 217–245, 2004. [DOI 10.1023/B:ANOR.0000030690.27939.39](https://doi.org/10.1023/B:ANOR.0000030690.27939.39)
