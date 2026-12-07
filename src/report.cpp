#include "planner.hpp"

#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace planner {
namespace {

namespace fs = std::filesystem;

void writeIds(std::ostream& output, const std::vector<std::string>& ids, const char* separator = ", ") {
    if (ids.empty()) {
        output << "(none)";
        return;
    }
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i != 0) {
            output << separator;
        }
        output << ids[i];
    }
}

void writeMissions(std::ostream& output, const std::vector<Mission>& missions) {
    if (missions.empty()) {
        output << "  (none)\n";
    }
    for (const auto& mission : missions) {
        output << "  " << mission.id << ' ' << formatTime(mission.start) << '-'
               << formatTime(mission.finish) << '\n';
    }
}

class TemporaryReport {
public:
    explicit TemporaryReport(const fs::path& destination) {
        for (int attempt = 0; attempt < 100; ++attempt) {
            auto candidate = destination.parent_path() / (".planner-report-" + std::to_string(attempt));
            std::error_code error;
            if (fs::create_directory(candidate, error)) {
                directory_ = std::move(candidate);
                return;
            }
            if (error && error != std::errc::file_exists) {
                throw fs::filesystem_error("could not create temporary report directory", candidate, error);
            }
        }
        throw std::runtime_error(destination.generic_u8string() + ": no temporary report directory available");
    }

    ~TemporaryReport() {
        std::error_code ignored;
        fs::remove(file(), ignored);
        fs::remove(directory_, ignored);
    }

    TemporaryReport(const TemporaryReport&) = delete;
    TemporaryReport& operator=(const TemporaryReport&) = delete;

    fs::path file() const { return directory_ / "report.txt"; }

private:
    fs::path directory_;
};

}  // namespace

std::string formatTime(int minutes) {
    std::ostringstream output;
    output << std::setfill('0') << std::setw(2) << minutes / 60 << ':'
           << std::setw(2) << minutes % 60;
    return output.str();
}

std::string formatScenario(const Scenario& scenario) {
    std::ostringstream output;
    output << "Scenario directory: " << scenario.sourceDirectory.generic_u8string()
           << "\nLocations (" << scenario.locations.size() << "): ";
    writeIds(output, scenario.locations);
    output << "\nRoads (" << scenario.roads.size() << ", undirected):\n";
    for (const auto& road : scenario.roads) {
        output << "  " << road.from << " -- " << road.to << ": " << road.minutes
               << " min, " << (road.open ? "OPEN" : "CLOSED") << '\n';
    }
    output << "Camps (" << scenario.camps.size() << "): ";
    writeIds(output, scenario.camps);
    output << "\nCandidate camp links (" << scenario.campLinks.size() << ", undirected):\n";
    for (const auto& link : scenario.campLinks) {
        output << "  " << link.from << " -- " << link.to << ": " << link.cost << " cost units\n";
    }
    output << "Supplies (" << scenario.supplies.size() << ", default capacity "
           << scenario.defaultCapacity << " kg):\n";
    for (const auto& supply : scenario.supplies) {
        output << "  " << supply.id << ": " << supply.weight << " kg, value " << supply.value << '\n';
    }
    output << "Missions (" << scenario.missions.size() << "):\n";
    writeMissions(output, scenario.missions);
    return output.str();
}

std::string formatTraversal(const std::string& algorithm, const std::string& base,
                            const TraversalResult& result) {
    std::ostringstream output;
    output << algorithm << "\nBase: " << base << "\nVisit order: ";
    writeIds(output, result.order, " -> ");
    output << "\nReachable locations (including base): " << result.order.size() << "\nUnreachable: ";
    writeIds(output, result.unreachable);
    output << '\n';
    return output.str();
}

std::string formatRoute(const std::string& source, const std::string& destination,
                        const RouteResult& result) {
    std::ostringstream output;
    output << "Dijkstra (fastest route)\nSource: " << source << "\nDestination: " << destination << '\n';
    if (result.reachable) {
        output << "Path: ";
        writeIds(output, result.path, " -> ");
        const auto minutes = result.totalMinutes.value();
        output << "\nTotal travel time: " << minutes << (minutes == 1 ? " minute\n" : " minutes\n");
    } else {
        output << "No route from " << source << " to " << destination << " using open roads.\n";
    }
    return output.str();
}

std::string formatCamps(const CampResult& result) {
    std::ostringstream output;
    output << "Kruskal (camp connections)\nConnected: "
           << (result.connected ? "yes (minimum spanning tree)" : "no (minimum spanning forest)")
           << "\nSelected links (" << result.edges.size() << "):\n";
    if (result.edges.empty()) {
        output << "  (none)\n";
    }
    for (const auto& edge : result.edges) {
        output << "  " << edge.from << " -- " << edge.to << ": " << edge.cost << " cost units\n";
    }
    output << "Total cost: " << result.totalCost << " cost units\n"
           << "Components: " << result.components.size() << '\n';
    for (std::size_t i = 0; i < result.components.size(); ++i) {
        output << "  Component " << i + 1 << ": ";
        writeIds(output, result.components[i]);
        output << '\n';
    }
    return output.str();
}

std::string formatPacking(const PackingResult& result) {
    std::ostringstream output;
    output << "0/1 Knapsack (rescue supplies)\nCapacity: " << result.capacity << " kg\nSelected items: ";
    writeIds(output, result.selectedIds);
    output << "\nTotal weight: " << result.totalWeight << " kg\nTotal value: " << result.totalValue
           << "\nUnused capacity: " << result.unusedCapacity() << " kg\n";
    return output.str();
}

std::string formatSchedule(const ScheduleResult& result) {
    std::ostringstream output;
    output << "Activity Selection (one team, fixed intervals)\nSelected missions (" << result.selected.size() << "):\n";
    writeMissions(output, result.selected);
    output << "Excluded missions (" << result.excluded.size() << "):\n";
    writeMissions(output, result.excluded);
    return output.str();
}

std::string formatReport(const Scenario& scenario, const std::vector<std::string>& results) {
    std::ostringstream output;
    output << "Disaster Relief & Rescue Operation Planner - Operation Report\n"
           << "Scenario directory: " << scenario.sourceDirectory.generic_u8string() << '\n'
           << "Academic planning aid for prepared scenarios. Results depend on the supplied data.\n"
           << "Units: travel minutes, camp cost units, kilograms, assigned supply value, mission times HH:MM.\n"
           << "Calculations: " << results.size() << '\n';
    for (std::size_t i = 0; i < results.size(); ++i) {
        output << "\nCalculation " << i + 1 << '\n' << results[i];
    }
    return output.str();
}

void saveReport(const fs::path& path, const std::string& report) {
    if (path.has_parent_path()) {
        fs::create_directories(path.parent_path());
    }
    const auto status = fs::symlink_status(path);
    if (fs::exists(status) && !fs::is_regular_file(status)) {
        throw std::runtime_error(path.generic_u8string() + ": destination must be a regular file");
    }

    // Publish the completed file only after the stream has flushed and closed successfully.
    const TemporaryReport temporary(path);
    const auto stagedFile = temporary.file();
    std::ofstream output(stagedFile, std::ios::binary);
    if (!output.is_open()) {
        throw std::runtime_error(path.generic_u8string() + ": cannot open temporary report for writing");
    }
    output << report;
    output.flush();
    output.close();
    if (!output) {
        throw std::runtime_error(path.generic_u8string() + ": could not write and close the report");
    }
    fs::rename(stagedFile, path);
}

}  // namespace planner
