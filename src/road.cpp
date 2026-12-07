#include "planner.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <stdexcept>
#include <tuple>
#include <unordered_map>
#include <utility>

namespace planner {
namespace {

struct Neighbor {
    int vertex;
    long long minutes;
};

struct RoadGraph {
    explicit RoadGraph(const Scenario& scenario) : adjacency(scenario.locations.size()) {
        for (int i = 0; i < static_cast<int>(scenario.locations.size()); ++i) {
            index.emplace(scenario.locations[i], i);
        }
        for (const Road& road : scenario.roads) {
            if (!road.open) {
                continue;
            }
            const int from = vertex(road.from);
            const int to = vertex(road.to);
            if (road.minutes < 0) {
                throw std::invalid_argument("Travel time must be nonnegative");
            }
            adjacency[from].push_back({to, road.minutes});
            adjacency[to].push_back({from, road.minutes});
        }
        for (auto& neighbors : adjacency) {
            std::sort(neighbors.begin(), neighbors.end(), [&](const Neighbor& a, const Neighbor& b) {
                return std::tie(scenario.locations[a.vertex], a.minutes) <
                       std::tie(scenario.locations[b.vertex], b.minutes);
            });
        }
    }

    int vertex(const std::string& id) const {
        const auto found = index.find(id);
        if (found == index.end()) {
            throw std::invalid_argument("Unknown location '" + id + "'");
        }
        return found->second;
    }

    std::vector<std::vector<Neighbor>> adjacency;
    std::unordered_map<std::string, int> index;
};

std::vector<std::string> unreachableLocations(const Scenario& scenario, const std::vector<bool>& visited) {
    std::vector<std::string> unreachable;
    for (std::size_t i = 0; i < visited.size(); ++i) {
        if (!visited[i]) {
            unreachable.push_back(scenario.locations[i]);
        }
    }
    return unreachable;
}

void visitDepthFirst(const Scenario& scenario, const RoadGraph& graph, int current,
                     std::vector<bool>& visited, std::vector<std::string>& order) {
    visited[current] = true;
    order.push_back(scenario.locations[current]);
    for (const Neighbor& neighbor : graph.adjacency[current]) {
        if (!visited[neighbor.vertex]) {
            visitDepthFirst(scenario, graph, neighbor.vertex, visited, order);
        }
    }
}

}  // namespace

TraversalResult bfs(const Scenario& scenario, const std::string& base) {
    const RoadGraph graph(scenario);
    const int source = graph.vertex(base);
    TraversalResult result;
    std::vector<bool> visited(scenario.locations.size(), false);
    std::queue<int> pending;

    visited[source] = true;
    pending.push(source);
    while (!pending.empty()) {
        const int current = pending.front();
        pending.pop();
        result.order.push_back(scenario.locations[current]);
        for (const Neighbor& neighbor : graph.adjacency[current]) {
            if (!visited[neighbor.vertex]) {
                visited[neighbor.vertex] = true;
                pending.push(neighbor.vertex);
            }
        }
    }
    result.unreachable = unreachableLocations(scenario, visited);
    return result;
}

TraversalResult dfs(const Scenario& scenario, const std::string& base) {
    const RoadGraph graph(scenario);
    const int source = graph.vertex(base);
    TraversalResult result;
    std::vector<bool> visited(scenario.locations.size(), false);
    visitDepthFirst(scenario, graph, source, visited, result.order);
    result.unreachable = unreachableLocations(scenario, visited);
    return result;
}

RouteResult dijkstra(const Scenario& scenario, const std::string& sourceId,
                     const std::string& destinationId) {
    const RoadGraph graph(scenario);
    const int source = graph.vertex(sourceId);
    const int destination = graph.vertex(destinationId);
    const auto infinity = std::numeric_limits<long long>::max();
    std::vector<long long> distance(scenario.locations.size(), infinity);
    std::vector<int> predecessor(scenario.locations.size(), -1);
    using Entry = std::pair<long long, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> pending;

    distance[source] = 0;
    pending.emplace(0, source);
    while (!pending.empty()) {
        const auto [arrival, current] = pending.top();
        pending.pop();
        if (arrival != distance[current]) {
            continue;  // An improved distance was queued later.
        }
        if (current == destination) {
            break;
        }
        for (const Neighbor& neighbor : graph.adjacency[current]) {
            if (arrival > infinity - neighbor.minutes) {
                throw std::overflow_error("Travel time exceeds long long range");
            }
            const long long candidate = arrival + neighbor.minutes;
            if (candidate < distance[neighbor.vertex]) {
                distance[neighbor.vertex] = candidate;
                predecessor[neighbor.vertex] = current;
                pending.emplace(candidate, neighbor.vertex);
            }
        }
    }

    if (distance[destination] == infinity) {
        return {};
    }
    RouteResult result;
    result.reachable = true;
    result.totalMinutes = distance[destination];
    for (int current = destination; current != -1; current = predecessor[current]) {
        result.path.push_back(scenario.locations[current]);
    }
    std::reverse(result.path.begin(), result.path.end());
    return result;
}

}  // namespace planner
