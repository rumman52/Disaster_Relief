#include "planner.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {

namespace fs = std::filesystem;
using namespace planner;
using Ids = std::vector<std::string>;

const fs::path sample = "data/sample";
const std::array<std::string, 4> inputNames = {
    "roads.txt", "camps.txt", "supplies.txt", "missions.txt"
};

void check(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void contains(const std::string& text, const std::string& expected) {
    check(text.find(expected) != std::string::npos, "Expected text: " + expected);
}

template <typename Action>
void expectError(Action action, const std::string& expected) {
    try {
        action();
    } catch (const std::exception& error) {
        contains(error.what(), expected);
        return;
    }
    throw std::runtime_error("Expected error: " + expected);
}

class Scratch {
public:
    Scratch() {
        const auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
        for (int attempt = 0; attempt < 100; ++attempt) {
            const auto name = "planner test " + std::to_string(tick) + " " + std::to_string(attempt);
            root = fs::temp_directory_path() / name;
            if (fs::create_directory(root)) {
                return;
            }
        }
        throw std::runtime_error("Could not create test directory");
    }

    ~Scratch() {
        std::error_code error;
        fs::remove_all(root, error);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    fs::path root;
};

void copySample(const fs::path& destination) {
    fs::create_directories(destination);
    for (const auto& name : inputNames) {
        fs::copy_file(sample / name, destination / name);
    }
}

std::string readText(const fs::path& path) {
    std::ifstream file(path);
    check(static_cast<bool>(file), "Cannot read fixture: " + path.string());
    return std::string(std::istreambuf_iterator<char>(file), {});
}

void writeText(const fs::path& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
    file.close();
    check(static_cast<bool>(file), "Cannot write fixture: " + path.string());
}

void replaceText(const fs::path& file, const std::string& before, const std::string& after) {
    auto text = readText(file);
    const auto position = text.find(before);
    check(position != std::string::npos, "Fixture pattern not found: " + before);
    text.replace(position, before.size(), after);
    writeText(file, text);
}

void rejectChange(const std::string& filename, const std::string& before,
                  const std::string& after, const std::string& expected) {
    const Scratch scratch;
    copySample(scratch.root);
    replaceText(scratch.root / filename, before, after);
    expectError([&] { loadScenario(scratch.root); }, filename + ":" + expected);
}

void testLoadSample() {
    const auto data = loadScenario(sample);
    check(data.locations == Ids({"BASE", "A", "B", "C", "D", "E"}), "Sample locations");
    check(data.roads.size() == 7 && !data.roads[5].open && !data.roads[6].open, "Sample roads");
    check(data.camps == Ids({"CampA", "CampB", "CampC", "CampD"}), "Sample camps");
    check(data.campLinks.size() == 6 && data.campLinks[0].cost == 4000, "Sample links");
    check(data.supplies.size() == 5 && data.defaultCapacity == 100, "Sample supplies and capacity");
    check(data.missions.size() == 6 && data.missions[0].start == 480, "Sample missions");
    check(data.sourceDirectory == sample, "Scenario source directory");
}

void testMinimalScenario() {
    const Scratch scratch;
    writeText(scratch.root / "roads.txt", "\r\n LOCATIONS\t1\r\n Base_1 \r\n\r\nROADS 0\r\n  \t\r\n");
    writeText(scratch.root / "camps.txt", "CAMPS 1\nCamp_1\nLINKS 0");
    writeText(scratch.root / "supplies.txt", "CAPACITY 0\nSUPPLIES 0\n");
    writeText(scratch.root / "missions.txt", "MISSIONS 0\n");
    const auto data = loadScenario(scratch.root);
    check(data.locations == Ids({"Base_1"}) && data.roads.empty(), "Minimal roads");
    check(data.camps == Ids({"Camp_1"}) && data.campLinks.empty(), "Minimal camps");
    check(data.defaultCapacity == 0 && data.supplies.empty() && data.missions.empty(), "Empty lists");
}

void testMissingFiles() {
    const Scratch scratch;
    copySample(scratch.root);
    for (const auto& name : inputNames) {
        fs::remove(scratch.root / name);
        expectError([&] { loadScenario(scratch.root); }, name + ": cannot open");
        fs::copy_file(sample / name, scratch.root / name);
    }
}

void testEndpointsAndStatus() {
    rejectChange("roads.txt", "BASE A 20 OPEN", "BASE a 20 OPEN", "9: unknown location 'a'");
    rejectChange("roads.txt", "BASE A 20 OPEN", "BASE BASE 20 OPEN", "9: self-loop");
    rejectChange("roads.txt", "BASE A 20 OPEN", "BASE A 20 open", "9: road status");
    rejectChange("camps.txt", "CampA CampB 4000", "CampA BASE 4000", "7: unknown camp 'BASE'");
    rejectChange("camps.txt", "CampA CampB 4000", "CampA CampA 4000", "7: self-loop");
}

void testDuplicateIds() {
    rejectChange("roads.txt", "\nA\n", "\nBASE\n", "3: duplicate location ID");
    rejectChange("camps.txt", "\nCampB\n", "\nCampA\n", "3: duplicate camp ID");
    rejectChange("supplies.txt", "Water 50 50", "Medicine 50 50", "4: duplicate supply ID");
    rejectChange("missions.txt", "MissionB 540 660", "MissionA 540 660", "3: duplicate mission ID");
}

void testNumbersAndBounds() {
    for (const std::string invalid : {"-1", "12x", "3.5", "+3", "1000000001", "99999999999999999999999"}) {
        rejectChange("roads.txt", "A 20 OPEN", "A " + invalid + " OPEN", "9: travel time");
    }
    rejectChange("roads.txt", "LOCATIONS 6", "LOCATIONS 0", "1: LOCATIONS");
    rejectChange("roads.txt", "LOCATIONS 6", "LOCATIONS 1001", "1: LOCATIONS");
    rejectChange("roads.txt", "ROADS 7", "ROADS 100001", "8: ROADS");
    rejectChange("camps.txt", "CAMPS 4", "CAMPS 0", "1: CAMPS");
    rejectChange("camps.txt", "LINKS 6", "LINKS 100001", "6: LINKS");
    rejectChange("camps.txt", "CampB 4000", "CampB -1", "7: link cost");
    rejectChange("supplies.txt", "CAPACITY 100", "CAPACITY -1", "1: CAPACITY");
    rejectChange("supplies.txt", "CAPACITY 100", "CAPACITY 10001", "1: CAPACITY");
    rejectChange("supplies.txt", "SUPPLIES 5", "SUPPLIES 201", "2: SUPPLIES");
    rejectChange("supplies.txt", "Medicine 30 60", "Medicine 0 60", "3: supply weight");
    rejectChange("supplies.txt", "Medicine 30 60", "Medicine 30 -1", "3: supply value");
    rejectChange("missions.txt", "MISSIONS 6", "MISSIONS 10001", "1: MISSIONS");
}

void testLineSyntaxAndIntervals() {
    rejectChange("missions.txt", "480 600", "600 600", "2: start must be before finish");
    rejectChange("missions.txt", "480 600", "601 600", "2: start must be before finish");
    rejectChange("missions.txt", "480 600", "-1 600", "2: mission start");
    rejectChange("missions.txt", "480 600", "480 1441", "2: mission finish");
    rejectChange("roads.txt", "LOCATIONS 6", "PLACES 6", "1: expected LOCATIONS header");
    rejectChange("roads.txt", "BASE A 20 OPEN", "BASE A 20 OPEN extra", "9: road record");
    rejectChange("roads.txt", "D E 2 CLOSED", "D E 2 CLOSED\nA E 3 OPEN", "16: unexpected trailing record");
    rejectChange("roads.txt", "D E 2 CLOSED", "D E 2 CLOSED\n\x1a", "16: unexpected control character");
    rejectChange("roads.txt", "\nD E 2 CLOSED", "", "15: missing road record");
    rejectChange("supplies.txt", "Water 50 50", "Water 50\n50", "4: supply record");
}

void testReachability() {
    const auto data = loadScenario(sample);
    const auto breadth = bfs(data, "BASE");
    const auto depth = dfs(data, "BASE");
    check(breadth.order == Ids({"BASE", "A", "B", "C", "D"}), "BFS order and visited set");
    check(depth.order == Ids({"BASE", "A", "C", "B", "D"}), "DFS order and visited set");
    check(breadth.unreachable == Ids({"E"}) && depth.unreachable == Ids({"E"}), "E is isolated");
    check(bfs(data, "E").order == Ids({"E"}) && dfs(data, "E").order == Ids({"E"}), "Isolated base");
}

void testFastestRoute() {
    const auto data = loadScenario(sample);
    const auto toC = dijkstra(data, "BASE", "C");
    const auto toD = dijkstra(data, "BASE", "D");
    const auto toE = dijkstra(data, "BASE", "E");
    const auto toSelf = dijkstra(data, "BASE", "BASE");
    check(toC.reachable && toC.path == Ids({"BASE", "B", "C"}) && toC.totalMinutes == 25, "Route to C");
    check(toD.reachable && toD.path == Ids({"BASE", "B", "C", "D"}) && toD.totalMinutes == 30, "Route to D");
    check(!toE.reachable && toE.path.empty() && !toE.totalMinutes, "No invented path or total");
    check(toSelf.reachable && toSelf.path == Ids({"BASE"}) && toSelf.totalMinutes == 0, "Route to self");
    check(dijkstra(data, "D", "BASE").totalMinutes == 30, "Undirected route");
}

void testRoadClosureReload() {
    const Scratch scratch;
    copySample(scratch.root);
    const auto original = loadScenario(scratch.root);
    const auto roads = scratch.root / "roads.txt";
    replaceText(roads, "BASE C 1 CLOSED", "BASE C 1 OPEN");
    const auto shortcut = loadScenario(scratch.root);
    check(dijkstra(original, "BASE", "C").totalMinutes == 25, "Loaded snapshot remains stable");
    check(dijkstra(shortcut, "BASE", "C").totalMinutes == 1, "Open shortcut affects routing");
    check(bfs(shortcut, "BASE").unreachable == Ids({"E"}), "Shortcut leaves E isolated");
    replaceText(roads, "D E 2 CLOSED", "D E 2 OPEN");
    const auto allOpen = loadScenario(scratch.root);
    check(bfs(allOpen, "BASE").unreachable.empty() && dfs(allOpen, "BASE").unreachable.empty(), "E reachable after reload");
    check(dijkstra(allOpen, "BASE", "E").totalMinutes == 8, "New route to E");
}

void testRoadEdgesAndInvalidIds() {
    Scenario data;
    data.locations = {"Z", "Y", "X", "W", "Iso"};
    data.roads = {{"Z", "X", 10, true}, {"Z", "X", 0, true}, {"Z", "Y", 0, true},
                  {"X", "Y", 0, true}, {"X", "W", 1000000000LL, true}, {"W", "Iso", 0, false}};
    const auto route = dijkstra(data, "Z", "W");
    check(route.path == Ids({"Z", "X", "W"}) && route.totalMinutes == 1000000000LL, "Parallel and zero-weight roads");
    check(dfs(data, "Z").unreachable == Ids({"Iso"}), "Zero-cost closed road stays closed");
    check(bfs(data, "Z").order == Ids({"Z", "X", "Y", "W"}), "Parallel roads do not duplicate visits");
    data.roads.back() = {"W", "Iso", 1000000000LL, true};
    data.roads[1].minutes = 1000000000LL;
    data.roads[0].minutes = 1000000000LL;
    data.roads[2].minutes = 1000000000LL;
    check(dijkstra(data, "Z", "Iso").totalMinutes == 3000000000LL, "Travel total exceeds signed int range");
    expectError([&] { bfs(data, "z"); }, "Unknown location 'z'");
    expectError([&] { dfs(data, ""); }, "Unknown location ''");
    expectError([&] { dijkstra(data, "Missing", "Z"); }, "Unknown location 'Missing'");
    expectError([&] { dijkstra(data, "Z", "Missing"); }, "Unknown location 'Missing'");
}

void testRoadOracle() {
    const Ids names = {"D", "B", "A", "C"};
    constexpr long long noPath = 1000000;
    for (unsigned mask = 0; mask < 64; ++mask) {
        Scenario data;
        data.locations = names;
        std::array<std::array<long long, 4>, 4> weights{};
        unsigned edge = 0;
        for (unsigned from = 0; from < names.size(); ++from) {
            weights[from][from] = 0;
            for (unsigned to = from + 1; to < names.size(); ++to, ++edge) {
                const auto minutes = static_cast<long long>((mask + edge * 3) % 8);
                const bool open = (mask & (1U << edge)) != 0;
                data.roads.push_back({names[from], names[to], minutes, open});
                weights[from][to] = weights[to][from] = open ? minutes : noPath;
            }
        }
        // Floyd-Warshall is an independent oracle for these small graphs.
        auto shortest = weights;
        for (unsigned via = 0; via < names.size(); ++via) {
            for (unsigned from = 0; from < names.size(); ++from) {
                for (unsigned to = 0; to < names.size(); ++to) {
                    shortest[from][to] = std::min(shortest[from][to], shortest[from][via] + shortest[via][to]);
                }
            }
        }
        for (unsigned from = 0; from < names.size(); ++from) {
            std::set<std::string> reached;
            for (unsigned to = 0; to < names.size(); ++to) {
                const auto route = dijkstra(data, names[from], names[to]);
                if (shortest[from][to] == noPath) {
                    check(!route.reachable && route.path.empty() && !route.totalMinutes, "Oracle unreachable pair");
                    continue;
                }
                reached.insert(names[to]);
                check(route.reachable && route.totalMinutes == shortest[from][to], "Oracle shortest time");
                check(!route.path.empty() && route.path.front() == names[from] && route.path.back() == names[to], "Route endpoints");
                const std::set<std::string> distinct(route.path.begin(), route.path.end());
                check(distinct.size() == route.path.size(), "Reconstructed route has no cycle");
                long long pathTotal = 0;
                for (std::size_t i = 1; i < route.path.size(); ++i) {
                    const auto a = std::find(names.begin(), names.end(), route.path[i - 1]);
                    const auto b = std::find(names.begin(), names.end(), route.path[i]);
                    check(a != names.end() && b != names.end(), "Path uses declared vertices");
                    const auto weight = weights[a - names.begin()][b - names.begin()];
                    check(weight != noPath, "Path uses only open roads");
                    pathTotal += weight;
                }
                check(pathTotal == shortest[from][to], "Reconstructed route cost");
            }
            for (const auto& traversal : {bfs(data, names[from]), dfs(data, names[from])}) {
                check(std::set<std::string>(traversal.order.begin(), traversal.order.end()) == reached,
                      "Oracle reachability set");
                check(traversal.order.size() == reached.size(), "No duplicate visits");
                Ids unreachable;
                for (const auto& name : names) {
                    if (reached.count(name) == 0) {
                        unreachable.push_back(name);
                    }
                }
                check(traversal.unreachable == unreachable, "Oracle unreachable complement");
            }
        }
    }
}

void testMst() {
    const auto data = loadScenario(sample);
    const auto result = kruskal(data);
    check(result.connected && result.components == std::vector<Ids>({data.camps}), "One camp component");
    check(result.edges.size() == 3 && result.totalCost == 9000, "Sample MST size and cost");
    const std::vector<CampLink> expected = {{"CampA", "CampC", 2000},
                                            {"CampB", "CampD", 3000},
                                            {"CampA", "CampB", 4000}};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const auto& edge = result.edges[i];
        const auto& wanted = expected[i];
        check(edge.from == wanted.from && edge.to == wanted.to && edge.cost == wanted.cost, "Sample MST link");
    }
}

void testDisconnectedCampsAndTies() {
    auto data = loadScenario(sample);
    data.camps.push_back("CampE");
    const auto forest = kruskal(data);
    check(!forest.connected && forest.edges.size() == 3 && forest.totalCost == 9000, "Minimum spanning forest");
    check(forest.components == std::vector<Ids>({{"CampA", "CampB", "CampC", "CampD"}, {"CampE"}}), "Isolated camp listed");
    data.camps = {"Solo"};
    data.campLinks.clear();
    const auto single = kruskal(data);
    check(single.connected && single.edges.empty() && single.totalCost == 0 &&
          single.components == std::vector<Ids>({{"Solo"}}), "Single-camp tree");
    data.camps = {"C", "B", "A"};
    data.campLinks = {{"C", "B", 0}, {"C", "A", 0}, {"B", "A", 0}, {"A", "B", 7}};
    const auto ties = kruskal(data);
    check(ties.connected && ties.edges.size() == 2 && ties.totalCost == 0, "Zero-cost tied links");
    check(ties.edges[0].from == "B" && ties.edges[0].to == "A" &&
          ties.edges[1].from == "C" && ties.edges[1].to == "A", "Deterministic endpoint tie order");
    data.camps = {"A", "B", "C", "D"};
    data.campLinks = {{"A", "B", 1000000000LL}, {"B", "C", 1000000000LL}, {"C", "D", 1000000000LL}};
    check(kruskal(data).totalCost == 3000000000LL, "Wide cost totals");
}

int componentCount(const std::vector<CampLink>& links) {
    const Ids names = {"A", "B", "C", "D"};
    std::set<std::string> seen;
    int components = 0;
    for (const auto& name : names) {
        if (!seen.insert(name).second) {
            continue;
        }
        ++components;
        Ids pending = {name};
        while (!pending.empty()) {
            const std::string current = pending.back();
            pending.pop_back();
            for (const auto& link : links) {
                if (link.from == current && seen.insert(link.to).second) {
                    pending.push_back(link.to);
                }
                if (link.to == current && seen.insert(link.from).second) {
                    pending.push_back(link.from);
                }
            }
        }
    }
    return components;
}

void testCampOracle() {
    const std::vector<CampLink> links = {{"A", "B", 9}, {"A", "C", 2}, {"A", "D", 2},
                                         {"B", "C", 0}, {"B", "D", 3}, {"C", "D", 5}};
    for (unsigned mask = 0; mask < 64; ++mask) {
        Scenario data;
        data.camps = {"A", "B", "C", "D"};
        for (unsigned i = 0; i < links.size(); ++i) {
            if (mask & (1U << i)) {
                data.campLinks.push_back(links[i]);
            }
        }
        const int components = componentCount(data.campLinks);
        const auto edgeCount = static_cast<std::size_t>(4 - components);
        long long optimum = 1000;
        for (unsigned subset = mask;; subset = (subset - 1) & mask) {
            std::vector<CampLink> candidate;
            long long cost = 0;
            for (unsigned i = 0; i < links.size(); ++i) {
                if (subset & (1U << i)) {
                    candidate.push_back(links[i]);
                    cost += links[i].cost;
                }
            }
            if (candidate.size() == edgeCount && componentCount(candidate) == components) {
                optimum = std::min(optimum, cost);
            }
            if (subset == 0) {
                break;
            }
        }
        const auto result = kruskal(data);
        check(result.connected == (components == 1) && result.totalCost == optimum, "Oracle forest optimum");
        check(result.edges.size() == edgeCount && componentCount(result.edges) == components, "Selected forest spans without cycles");
        check(result.components.size() == static_cast<std::size_t>(components), "Component count matches oracle");
        long long computedCost = 0;
        for (const auto& edge : result.edges) {
            check(std::any_of(data.campLinks.begin(), data.campLinks.end(), [&](const CampLink& input) {
                return edge.from == input.from && edge.to == input.to && edge.cost == input.cost;
            }), "Each selected link exists in the input");
            computedCost += edge.cost;
        }
        check(computedCost == result.totalCost, "Recomputed forest cost");
    }
}

void checkPacking(const Scenario& data, const PackingResult& result, int capacity, long long value) {
    std::set<std::string> ids;
    long long recomputedValue = 0;
    int recomputedWeight = 0;
    for (const auto& id : result.selectedIds) {
        const auto item = std::find_if(data.supplies.begin(), data.supplies.end(), [&](const Supply& supply) {
            return supply.id == id;
        });
        check(item != data.supplies.end() && ids.insert(id).second, "Each chosen supply is a unique input item");
        recomputedWeight += item->weight;
        recomputedValue += item->value;
    }
    check(result.capacity == capacity && result.totalWeight == recomputedWeight && recomputedWeight <= capacity &&
          result.unusedCapacity() == capacity - recomputedWeight, "Packing weight and capacity");
    check(result.totalValue == recomputedValue && recomputedValue == value, "Packing value is optimal and matches items");
}

void testPacking() {
    const auto data = loadScenario(sample);
    const auto result = knapsack(data, 100);
    check(result.selectedIds == Ids({"Medicine", "Water", "Blankets"}) && result.totalWeight == 100, "Sample items and weight");
    checkPacking(data, result, 100, 135);
    const auto smaller = knapsack(data, 50);
    check(smaller.selectedIds == Ids({"Medicine", "Blankets"}), "Capacity change recomputes the selection");
    checkPacking(data, smaller, 50, 85);
}

void testPackingBoundaries() {
    Scenario data;
    data.supplies = {{"First", 2, 5}, {"Second", 2, 5}, {"ZeroValue", 2, 0}};
    checkPacking(data, knapsack(data, 0), 0, 0);
    checkPacking(data, knapsack(data, 1), 1, 0);
    checkPacking(Scenario{}, knapsack(Scenario{}, 25), 25, 0);
    const auto tie = knapsack(data, 3);
    check(tie.selectedIds == Ids({"First"}) && tie.unusedCapacity() == 1, "Tie prefers exclusion of later item");
    expectError([&] { knapsack(data, -1); }, "Capacity");
    expectError([&] { knapsack(data, maxCapacity + 1); }, "Capacity");
    data.supplies.clear();
    for (int i = 0; i < maxSupplies; ++i) {
        data.supplies.push_back({"S" + std::to_string(i), 50, 1000000000LL});
    }
    const auto maximum = knapsack(data, maxCapacity);
    checkPacking(data, maximum, maxCapacity, 200000000000LL);
    check(maximum.selectedIds.size() == 200 && maximum.unusedCapacity() == 0, "DP size and totals at supported limits");
}

void testPackingOracle() {
    Scenario data;
    data.supplies = {{"Light", 10, 60}, {"Medium", 20, 100}, {"Heavy", 30, 120}};
    const auto counterexample = knapsack(data, 50);
    check(counterexample.selectedIds == Ids({"Medium", "Heavy"}), "Greedy ratio counterexample");
    checkPacking(data, counterexample, 50, 220);
    for (int seed = 0; seed < 48; ++seed) {
        data.supplies.clear();
        for (int i = 0; i < 8; ++i) {
            const int weight = 1 + ((seed * (i + 2) + i * i) % 11);
            const int value = (seed * seed + 17 * i + seed * i) % 29;
            data.supplies.push_back({"S" + std::to_string(i), weight, value});
        }
        const int capacity = seed % 25;
        long long optimum = 0;
        for (unsigned mask = 0; mask < 256; ++mask) {
            int weight = 0;
            long long value = 0;
            for (unsigned i = 0; i < data.supplies.size(); ++i) {
                if (mask & (1U << i)) {
                    weight += data.supplies[i].weight;
                    value += data.supplies[i].value;
                }
            }
            if (weight <= capacity) {
                optimum = std::max(optimum, value);
            }
        }
        checkPacking(data, knapsack(data, capacity), capacity, optimum);
    }
}

Ids missionIds(const std::vector<Mission>& missions) {
    Ids ids;
    for (const auto& mission : missions) {
        ids.push_back(mission.id);
    }
    return ids;
}

void checkSchedule(const Scenario& data, const ScheduleResult& result, std::size_t count) {
    check(result.selected.size() == count, "Schedule has maximum mission count");
    int previousFinish = 0;
    for (const auto& mission : result.selected) {
        check(mission.start >= previousFinish, "Selected intervals do not overlap");
        previousFinish = mission.finish;
    }
    auto actual = result.selected;
    actual.insert(actual.end(), result.excluded.begin(), result.excluded.end());
    auto remaining = data.missions;
    for (const auto& mission : actual) {
        const auto found = std::find_if(remaining.begin(), remaining.end(), [&](const Mission& item) {
            return item.id == mission.id && item.start == mission.start && item.finish == mission.finish;
        });
        check(found != remaining.end(), "Mission record must match one unique input");
        remaining.erase(found);
    }
    check(remaining.empty(), "Every input mission is accounted for");
}

void testSchedule() {
    const auto data = loadScenario(sample);
    const auto result = activitySelection(data);
    check(missionIds(result.selected) == Ids({"MissionA", "MissionC", "MissionE", "MissionF"}), "Sample chosen missions");
    check(missionIds(result.excluded) == Ids({"MissionB", "MissionD"}), "Sample excluded missions");
    checkSchedule(data, result, 4);
}

void testScheduleBoundaries() {
    Scenario data;
    checkSchedule(data, activitySelection(data), 0);
    data.missions = {{"B", 0, 60}, {"Touch", 60, 1440}, {"Later", 10, 60}, {"A", 0, 60}};
    const auto result = activitySelection(data);
    checkSchedule(data, result, 2);
    check(missionIds(result.selected) == Ids({"A", "Touch"}) &&
          missionIds(result.excluded) == Ids({"B", "Later"}), "Touching and equal finishes use documented tie rule");
    data.missions.push_back({"Invalid", 12, 12});
    expectError([&] { activitySelection(data); }, "Invalid mission interval");
}

void testScheduleOracle() {
    for (int seed = 0; seed < 80; ++seed) {
        Scenario data;
        for (int i = 0; i < 8; ++i) {
            const int start = (seed * (i + 2) + i * i) % 21;
            const int length = 1 + ((seed + i * 11) % 12);
            data.missions.push_back({"M" + std::to_string(i), start, start + length});
        }
        std::size_t optimum = 0;
        for (unsigned mask = 0; mask < 256; ++mask) {
            std::vector<Mission> candidate;
            bool compatible = true;
            for (unsigned i = 0; i < data.missions.size(); ++i) {
                if (!(mask & (1U << i))) {
                    continue;
                }
                const auto& added = data.missions[i];
                for (const auto& earlier : candidate) {
                    if (added.start < earlier.finish && earlier.start < added.finish) {
                        compatible = false;
                    }
                }
                candidate.push_back(added);
            }
            if (compatible) {
                optimum = std::max(optimum, candidate.size());
            }
        }
        checkSchedule(data, activitySelection(data), optimum);
    }
}

std::string consoleSession(const fs::path& root, const std::string& commands) {
    std::istringstream input(commands);
    std::ostringstream output;
    check(runPlanner(input, output, root) == 0, "Console should exit cleanly");
    return output.str();
}

void testConsoleDemo() {
    const Scratch scratch;
    copySample(scratch.root / sample);
    const auto console = consoleSession(scratch.root, "1\n\n2\n3\nBASE\n4\nBASE\n5\nBASE\nC\n5\nBASE\nE\n6\n7\n\n8\n9\n0\n");
    const auto report = readText(scratch.root / "output/results.txt");
    contains(console, "Locations (6): BASE, A, B, C, D, E");
    contains(console, "Camps (4): CampA, CampB, CampC, CampD");
    contains(console, "BASE -- C: 1 min, CLOSED");
    contains(console, "Report saved to ");
    contains(console, "Goodbye.");
    contains(report, "Scenario directory:");
    contains(report, "Academic planning aid");
    contains(report, "Units:");
    for (const std::string value : {"Visit order: BASE -> A -> B -> C -> D",
                                    "Visit order: BASE -> A -> C -> B -> D", "Unreachable: E",
                                    "Path: BASE -> B -> C", "Total travel time: 25 minutes",
                                    "No route from BASE to E using open roads.",
                                    "Connected: yes (minimum spanning tree)", "Total cost: 9000 cost units",
                                    "Selected items: Medicine, Water, Blankets", "Total weight: 100 kg",
                                    "Total value: 135", "Unused capacity: 0 kg", "Selected missions (4)",
                                    "MissionA 08:00-10:00", "Excluded missions (2)", "MissionD 11:00-14:00"}) {
        contains(console, value);
        contains(report, value);
    }
    check(report.find("8. Schedule rescue missions") == std::string::npos, "Menu text does not belong in the report");
    check(report.find("Total travel time: 25 minutes") < report.find("No route from BASE to E"), "Request order is preserved");
}

void testConsoleValidationAndEof() {
    const Scratch scratch;
    copySample(scratch.root / sample);
    const auto console = consoleSession(scratch.root,
        "9\n2\nnot a number\n3.0\n10\n1\nmissing\n1\n\n9\n3\nTypo\n5\nBASE\nMissing\n7\n10001\n7\n25kg\n9\n0");
    contains(console, "Load a scenario first.");
    contains(console, "Invalid menu choice.");
    contains(console, "Load failed:");
    contains(console, "No calculations to save for the current scenario.");
    contains(console, "Unknown location 'Typo'");
    contains(console, "Unknown location 'Missing'");
    contains(console, "got '10001'");
    contains(console, "got '25kg'");
    contains(console, "Goodbye.");
    check(!fs::exists(scratch.root / "output"), "Invalid requests did not create a report");
    for (const std::string commands : {"", "1\n", "1\n\n3\n", "1\n\n4\n", "1\n\n5\n",
                                      "1\n\n5\nBASE\n", "1\n\n7\n"}) {
        contains(consoleSession(scratch.root, commands), "Input ended. Exiting.");
    }
    std::istringstream brokenInput;
    brokenInput.setstate(std::ios::badbit);
    std::ostringstream output;
    check(runPlanner(brokenInput, output, scratch.root) == 1, "Input I/O error returns failure");
    contains(output.str(), "Could not read console input.");
}

void testConsoleReloads() {
    const Scratch scratch;
    copySample(scratch.root / sample);
    copySample(scratch.root / "invalid alternate");
    copySample(scratch.root / "valid alternate");
    replaceText(scratch.root / "invalid alternate/roads.txt", "BASE C 1 CLOSED", "BASE C 1 OPEN");
    replaceText(scratch.root / "invalid alternate/missions.txt", "480 600", "600 480");
    replaceText(scratch.root / "valid alternate/roads.txt", "BASE C 1 CLOSED", "BASE C 1 OPEN");
    replaceText(scratch.root / "valid alternate/camps.txt", "CAMPS 4", "CAMPS 5");
    replaceText(scratch.root / "valid alternate/camps.txt", "CampD\nLINKS 6", "CampD\nCampE\nLINKS 6");
    replaceText(scratch.root / "valid alternate/camps.txt", "CampA CampB 4000", "CampA CampB 1");
    replaceText(scratch.root / "valid alternate/supplies.txt", "Medicine 30 60", "Medicine 101 60");
    replaceText(scratch.root / "valid alternate/missions.txt", "780 900", "779 900");
    const auto reportPath = scratch.root / "output/results.txt";
    const auto first = consoleSession(scratch.root,
        "1\n\n3\nBASE\n1\ninvalid alternate\n5\nBASE\nC\n9\n1\nvalid alternate\n9\n0\n");
    contains(first, "missions.txt:2: start must be before finish");
    contains(first, "Previous scenario and calculations retained.");
    contains(first, "No calculations to save for the current scenario.");
    const auto original = readText(reportPath);
    contains(original, "BFS (Breadth-First Search)");
    contains(original, "Total travel time: 25 minutes");
    check(original.find("valid alternate") == std::string::npos, "Only an explicit successful save replaces a prior report");

    const auto second = consoleSession(scratch.root,
        "1\n\n4\nBASE\n1\nvalid alternate\n5\nBASE\nC\n6\n7\n\n8\n9\n0\n");
    contains(second, "Report saved to ");
    const auto updated = readText(reportPath);
    contains(updated, "valid alternate");
    contains(updated, "Total travel time: 1 minute");
    contains(updated, "Connected: no (minimum spanning forest)");
    contains(updated, "Component 2: CampE");
    contains(updated, "Total cost: 5001 cost units");
    contains(updated, "Selected items: Food, Equipment");
    contains(updated, "Total value: 110");
    contains(updated, "Selected missions (3)");
    check(updated.find("DFS (Depth-First Search)") == std::string::npos, "Successful reload clears prior calculations");
}

void testReportIo() {
    const Scratch scratch;
    const auto output = scratch.root / "new dir/a/results.txt";
    saveReport(output, "First report\n");
    check(readText(output) == "First report\n", "Report bytes after initial save");
    saveReport(output, "Replacement report\n");
    check(readText(output) == "Replacement report\n", "Replace an existing report");
    expectError([&] { saveReport(output / "child.txt", "Blocked\n"); }, "results.txt");
    check(readText(output) == "Replacement report\n", "Invalid path leaves prior file intact");
    const auto directory = scratch.root / "directory.txt";
    fs::create_directory(directory);
    expectError([&] { saveReport(directory, "Blocked\n"); }, "directory.txt");
    check(fs::is_directory(directory), "A directory may not be replaced as a report");
    copySample(scratch.root / sample);
    writeText(scratch.root / "output", "A regular file at the output directory path\n");
    const auto console = consoleSession(scratch.root, "1\n\n5\nBASE\nE\n9\n0\n");
    contains(console, "Save failed:");
    check(console.find("Report saved") == std::string::npos, "No false success message");
    check(readText(scratch.root / "output") == "A regular file at the output directory path\n", "Save preserves blocker file");
}

void testReportInputProtection() {
    const Scratch scratch;
    copySample(scratch.root / sample);
    const auto input = scratch.root / sample / "roads.txt";
    const auto output = scratch.root / "output/results.txt";
    fs::create_directories(output.parent_path());
    fs::create_hard_link(input, output);
    const auto original = readText(input);
    const auto console = consoleSession(scratch.root, "1\n\n3\nBASE\n9\n0\n");
    contains(console, "Save failed:");
    contains(console, "matches a scenario input file");
    check(readText(input) == original && readText(output) == original, "Active input alias is protected");
}

void testTimeFormatting() {
    check(formatTime(0) == "00:00" && formatTime(485) == "08:05" && formatTime(1440) == "24:00",
          "Midnight, padding and end of day");
}

void testMaximumScenario() {
    const Scratch scratch;
    std::ostringstream roads;
    std::ostringstream camps;
    roads << "LOCATIONS " << maxVertices << '\n';
    camps << "CAMPS " << maxVertices << '\n';
    for (int i = 0; i < maxVertices; ++i) {
        roads << 'L' << i << '\n';
        camps << 'C' << i << '\n';
    }
    roads << "ROADS " << maxConnections << '\n';
    camps << "LINKS " << maxConnections << '\n';
    for (int i = 1; i < maxVertices; ++i) {
        roads << 'L' << i - 1 << " L" << i << ' ' << maxRecordValue << " OPEN\n";
        camps << 'C' << i - 1 << " C" << i << ' ' << maxRecordValue << '\n';
    }
    for (int i = maxVertices - 1; i < maxConnections; ++i) {
        roads << "L0 L1 " << maxRecordValue << " OPEN\n";
        camps << "C0 C1 " << maxRecordValue << '\n';
    }
    std::ostringstream missions;
    missions << "MISSIONS " << maxMissions << '\n';
    for (int i = 0; i < maxMissions; ++i) {
        missions << 'M' << i << " 0 1440\n";
    }
    writeText(scratch.root / "roads.txt", roads.str());
    writeText(scratch.root / "camps.txt", camps.str());
    writeText(scratch.root / "supplies.txt", "CAPACITY 0\nSUPPLIES 0\n");
    writeText(scratch.root / "missions.txt", missions.str());

    const auto data = loadScenario(scratch.root);
    check(data.roads.size() == maxConnections && data.campLinks.size() == maxConnections,
          "Connection counts at the declared limit");
    check(bfs(data, "L0").order.size() == maxVertices && dfs(data, "L0").order.size() == maxVertices,
          "Full-length road chain is reachable with both traversals");
    const auto route = dijkstra(data, "L0", "L" + std::to_string(maxVertices - 1));
    check(route.path.size() == maxVertices && route.totalMinutes == (maxVertices - 1) * maxRecordValue,
          "Longest simple route under the supported weight and vertex limits");
    const auto tree = kruskal(data);
    check(tree.connected && tree.edges.size() == maxVertices - 1 &&
          tree.totalCost == (maxVertices - 1) * maxRecordValue, "Connected maximum-size camp graph");
    const auto schedule = activitySelection(data);
    check(missionIds(schedule.selected) == Ids({"M0"}) && schedule.excluded.size() == maxMissions - 1,
          "All maximum-size overlapping missions accounted for");
}

}  // namespace

int main() {
    const std::pair<const char*, void (*)()> tests[] = {
        {"IO-01 sample load", testLoadSample},
        {"IO-02 minimal scenario and whitespace", testMinimalScenario},
        {"IO-03 missing files", testMissingFiles},
        {"IO-04 endpoints, loops and status", testEndpointsAndStatus},
        {"IO-05 duplicate IDs", testDuplicateIds},
        {"IO-06 integers and resource bounds", testNumbersAndBounds},
        {"IO-07 syntax, counts and intervals", testLineSyntaxAndIntervals},
        {"ROAD-01 deterministic BFS and DFS", testReachability},
        {"ROAD-02 sample fastest routes", testFastestRoute},
        {"ROAD-03 road closure reload", testRoadClosureReload},
        {"ROAD-04 zero and parallel roads, wide totals and invalid IDs", testRoadEdgesAndInvalidIds},
        {"ROAD-05 graph and path oracle", testRoadOracle},
        {"CAMP-01 sample minimum spanning tree", testMst},
        {"CAMP-02 forest, one camp, tied links and wide costs", testDisconnectedCampsAndTies},
        {"CAMP-03 exhaustive minimum forest oracle", testCampOracle},
        {"PACK-01 sample and changed capacity", testPacking},
        {"PACK-02 empty, zero, tie and maximum bounds", testPackingBoundaries},
        {"PACK-03 greedy counterexample and exhaustive subsets", testPackingOracle},
        {"TIME-01 sample schedule and excluded missions", testSchedule},
        {"TIME-02 empty, touching, tied and invalid intervals", testScheduleBoundaries},
        {"TIME-03 exhaustive compatible subsets", testScheduleOracle},
        {"TIME-04 report time format", testTimeFormatting},
        {"CLI-01 sample menu and report", testConsoleDemo},
        {"CLI-02 invalid input, empty results and EOF", testConsoleValidationAndEof},
        {"CLI-03 failed and successful reloads", testConsoleReloads},
        {"SAVE-01 create, replace and reject invalid report paths", testReportIo},
        {"SAVE-02 protect a scenario input alias", testReportInputProtection},
        {"LIMIT-01 maximum graph and mission sizes", testMaximumScenario},
    };
    int passed = 0;
    int failed = 0;
    for (const auto& [name, test] : tests) {
        try {
            test();
            ++passed;
            std::cout << "PASS " << name << '\n';
        } catch (const std::exception& error) {
            ++failed;
            std::cerr << "FAIL " << name << " - " << error.what() << '\n';
        }
    }
    std::cout << passed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
