#include "planner.hpp"

#include <algorithm>
#include <numeric>
#include <stdexcept>
#include <tuple>
#include <unordered_map>
#include <utility>

namespace planner {
namespace {

class DisjointSet {
public:
    explicit DisjointSet(std::size_t count) : parent_(count), size_(count, 1) {
        std::iota(parent_.begin(), parent_.end(), 0);
    }

    int find(int vertex) {
        if (parent_[vertex] != vertex) {
            parent_[vertex] = find(parent_[vertex]);
        }
        return parent_[vertex];
    }

    bool join(int a, int b) {
        a = find(a);
        b = find(b);
        if (a == b) {
            return false;
        }
        if (size_[a] < size_[b]) {
            std::swap(a, b);
        }
        parent_[b] = a;
        size_[a] += size_[b];
        return true;
    }

private:
    std::vector<int> parent_;
    std::vector<int> size_;
};

auto campLinkKey(const CampLink& link) {
    // Compare undirected endpoints in ID order while keeping input orientation for display.
    const auto [first, second] = std::minmax(link.from, link.to);
    return std::tie(link.cost, first, second, link.from);
}

}  // namespace

CampResult kruskal(const Scenario& scenario) {
    if (scenario.camps.empty() || scenario.camps.size() > maxVertices) {
        throw std::invalid_argument("Camp count must be from 1 to " + std::to_string(maxVertices));
    }
    std::unordered_map<std::string, int> index;
    for (int i = 0; i < static_cast<int>(scenario.camps.size()); ++i) {
        index.emplace(scenario.camps[i], i);
    }
    auto links = scenario.campLinks;
    std::sort(links.begin(), links.end(), [](const CampLink& a, const CampLink& b) {
        return campLinkKey(a) < campLinkKey(b);
    });

    DisjointSet sets(scenario.camps.size());
    CampResult result;
    for (const CampLink& link : links) {
        if (link.cost < 0 || link.cost > maxRecordValue) {
            throw std::invalid_argument("Camp link cost is out of range");
        }
        if (sets.join(index.at(link.from), index.at(link.to))) {
            result.edges.push_back(link);
            result.totalCost += link.cost;
        }
    }

    // Group camps in declaration order, including vertices with no selected links.
    std::vector<int> componentIndex(scenario.camps.size(), -1);
    for (int i = 0; i < static_cast<int>(scenario.camps.size()); ++i) {
        const int root = sets.find(i);
        if (componentIndex[root] == -1) {
            componentIndex[root] = static_cast<int>(result.components.size());
            result.components.emplace_back();
        }
        result.components[componentIndex[root]].push_back(scenario.camps[i]);
    }
    result.connected = result.components.size() == 1;
    return result;
}

PackingResult knapsack(const Scenario& scenario, int capacity) {
    if (capacity < 0 || capacity > maxCapacity) {
        throw std::invalid_argument("Capacity must be from 0 to " + std::to_string(maxCapacity));
    }
    const auto& supplies = scenario.supplies;
    if (supplies.size() > maxSupplies) {
        throw std::invalid_argument("Supply count exceeds " + std::to_string(maxSupplies));
    }
    for (const Supply& item : supplies) {
        if (item.weight <= 0 || item.value < 0 || item.value > maxRecordValue) {
            throw std::invalid_argument("Invalid weight or value for supply '" + item.id + "'");
        }
    }

    // dp[i][w] is the best value using the first i items and capacity w.
    std::vector<std::vector<long long>> dp(supplies.size() + 1,
                                           std::vector<long long>(capacity + 1, 0));
    for (std::size_t i = 1; i <= supplies.size(); ++i) {
        const Supply& item = supplies[i - 1];
        for (int w = 0; w <= capacity; ++w) {
            dp[i][w] = dp[i - 1][w];
            if (item.weight <= w) {
                const long long withItem = item.value + dp[i - 1][w - item.weight];
                dp[i][w] = std::max(dp[i][w], withItem);
            }
        }
    }

    PackingResult result;
    result.capacity = capacity;
    result.totalValue = dp.back()[capacity];
    int remaining = capacity;
    for (std::size_t i = supplies.size(); i > 0; --i) {
        if (dp[i][remaining] != dp[i - 1][remaining]) {
            const Supply& item = supplies[i - 1];
            result.selectedIds.push_back(item.id);
            result.totalWeight += item.weight;
            remaining -= item.weight;
        }
        // An equal value can be obtained without this item, so leave it out.
    }
    std::reverse(result.selectedIds.begin(), result.selectedIds.end());
    return result;
}

ScheduleResult activitySelection(const Scenario& scenario) {
    auto missions = scenario.missions;
    for (const Mission& mission : missions) {
        if (mission.start < 0 || mission.start >= mission.finish || mission.finish > minutesPerDay) {
            throw std::invalid_argument("Invalid mission interval for '" + mission.id + "'");
        }
    }
    std::sort(missions.begin(), missions.end(), [](const Mission& a, const Mission& b) {
        return std::tie(a.finish, a.start, a.id) < std::tie(b.finish, b.start, b.id);
    });

    ScheduleResult result;
    int lastFinish = 0;
    for (const Mission& mission : missions) {
        if (mission.start >= lastFinish) {
            result.selected.push_back(mission);
            lastFinish = mission.finish;
        } else {
            result.excluded.push_back(mission);
        }
    }
    return result;
}

}  // namespace planner
