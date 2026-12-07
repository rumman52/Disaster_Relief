#pragma once

#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace planner {

inline constexpr int maxVertices = 1000;
inline constexpr int maxConnections = 100000;
inline constexpr int maxSupplies = 200;
inline constexpr int maxCapacity = 10000;
inline constexpr int maxMissions = 10000;
inline constexpr int minutesPerDay = 1440;
inline constexpr long long maxRecordValue = 1000000000LL;

struct Road {
    std::string from;
    std::string to;
    long long minutes;
    bool open;
};

struct CampLink {
    std::string from;
    std::string to;
    long long cost;
};

struct Supply {
    std::string id;
    int weight;
    long long value;
};

struct Mission {
    std::string id;
    int start;
    int finish;
};

struct Scenario {
    std::vector<std::string> locations;
    std::vector<Road> roads;
    std::vector<std::string> camps;
    std::vector<CampLink> campLinks;
    std::vector<Supply> supplies;
    std::vector<Mission> missions;
    int defaultCapacity = 0;
    std::filesystem::path sourceDirectory;
};

struct TraversalResult {
    std::vector<std::string> order;
    std::vector<std::string> unreachable;
};

struct RouteResult {
    bool reachable = false;
    std::vector<std::string> path;
    std::optional<long long> totalMinutes;
};

struct CampResult {
    bool connected = false;
    std::vector<CampLink> edges;
    long long totalCost = 0;
    std::vector<std::vector<std::string>> components;
};

struct PackingResult {
    std::vector<std::string> selectedIds;
    int totalWeight = 0;
    long long totalValue = 0;
    int capacity = 0;

    int unusedCapacity() const { return capacity - totalWeight; }
};

struct ScheduleResult {
    std::vector<Mission> selected;
    std::vector<Mission> excluded;
};

Scenario loadScenario(const std::filesystem::path& directory);
long long parseInteger(const std::string& token, long long minimum, long long maximum);
TraversalResult bfs(const Scenario& scenario, const std::string& base);
TraversalResult dfs(const Scenario& scenario, const std::string& base);
RouteResult dijkstra(const Scenario& scenario, const std::string& source,
                     const std::string& destination);
CampResult kruskal(const Scenario& scenario);
PackingResult knapsack(const Scenario& scenario, int capacity);
ScheduleResult activitySelection(const Scenario& scenario);

std::string formatTime(int minutes);
std::string formatScenario(const Scenario& scenario);
std::string formatTraversal(const std::string& algorithm, const std::string& base,
                            const TraversalResult& result);
std::string formatRoute(const std::string& source, const std::string& destination,
                        const RouteResult& result);
std::string formatCamps(const CampResult& result);
std::string formatPacking(const PackingResult& result);
std::string formatSchedule(const ScheduleResult& result);
std::string formatReport(const Scenario& scenario, const std::vector<std::string>& results);
void saveReport(const std::filesystem::path& path, const std::string& report);

int runPlanner(std::istream& input, std::ostream& output,
               const std::filesystem::path& projectDirectory = {});

}  // namespace planner
