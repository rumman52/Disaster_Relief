#include "planner.hpp"

#include <array>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <utility>

namespace planner {
namespace {

namespace fs = std::filesystem;

constexpr char menu[] =
    "\nDisaster Relief & Rescue Operation Planner\n"
    "1. Load disaster scenario\n"
    "2. Display scenario information\n"
    "3. Check area reachability (BFS)\n"
    "4. Explore affected areas (DFS)\n"
    "5. Find fastest rescue route (Dijkstra)\n"
    "6. Connect relief camps (Kruskal)\n"
    "7. Optimize rescue supplies (0/1 Knapsack)\n"
    "8. Schedule rescue missions (Activity Selection)\n"
    "9. Save operation report\n"
    "0. Exit\n";

bool readLine(std::istream& input, std::ostream& output, const std::string& prompt,
              std::string& line) {
    output << prompt << std::flush;
    if (!std::getline(input, line)) {
        return false;
    }
    constexpr char whitespace[] = " \t\r\n\v\f";
    const auto first = line.find_first_not_of(whitespace);
    if (first == std::string::npos) {
        line.clear();
    } else {
        line = line.substr(first, line.find_last_not_of(whitespace) - first + 1);
    }
    return true;
}

void showLocationChoices(std::ostream& output, const Scenario& scenario) {
    output << "Locations:";
    for (const auto& location : scenario.locations) {
        output << ' ' << location;
    }
    output << '\n';
}

bool calculate(int choice, const Scenario& scenario, std::istream& input,
               std::ostream& output, std::string& result) {
    std::string line;
    switch (choice) {
        case 3:
        case 4:
            showLocationChoices(output, scenario);
            if (!readLine(input, output, "Base location ID: ", line)) {
                return false;
            }
            if (choice == 3) {
                result = formatTraversal("BFS (Breadth-First Search)", line, bfs(scenario, line));
            } else {
                result = formatTraversal("DFS (Depth-First Search)", line, dfs(scenario, line));
            }
            return true;
        case 5: {
            std::string destination;
            showLocationChoices(output, scenario);
            if (!readLine(input, output, "Source location ID: ", line) ||
                !readLine(input, output, "Destination location ID: ", destination)) {
                return false;
            }
            result = formatRoute(line, destination, dijkstra(scenario, line, destination));
            return true;
        }
        case 6:
            result = formatCamps(kruskal(scenario));
            return true;
        case 7: {
            const auto prompt = "Capacity in kg [" + std::to_string(scenario.defaultCapacity) + "]: ";
            if (!readLine(input, output, prompt, line)) {
                return false;
            }
            const int capacity = line.empty() ? scenario.defaultCapacity
                                              : static_cast<int>(parseInteger(line, 0, maxCapacity));
            result = formatPacking(knapsack(scenario, capacity));
            return true;
        }
        case 8:
            result = formatSchedule(activitySelection(scenario));
            return true;
        default:
            throw std::logic_error("Unknown calculation choice");
    }
}

void protectScenarioInputs(const fs::path& reportPath, const Scenario& scenario) {
    if (!fs::exists(reportPath)) {
        return;
    }
    constexpr std::array<const char*, 4> filenames = {
        "roads.txt", "camps.txt", "supplies.txt", "missions.txt"
    };
    for (const auto* filename : filenames) {
        std::error_code error;
        if (fs::equivalent(reportPath, scenario.sourceDirectory / filename, error)) {
            throw std::runtime_error("Report destination matches a scenario input file: " +
                                     std::string(filename));
        }
    }
}

}  // namespace

int runPlanner(std::istream& input, std::ostream& output, const fs::path& projectDirectory) {
    std::optional<Scenario> scenario;
    std::vector<std::string> history;
    const auto reportPath = projectDirectory / "output/results.txt";
    std::string line;
    for (;;) {
        output << menu;
        if (!readLine(input, output, "Choice: ", line)) {
            break;
        }
        int choice;
        try {
            choice = static_cast<int>(parseInteger(line, 0, 9));
        } catch (const std::invalid_argument&) {
            output << "Invalid menu choice. Enter a number from 0 to 9.\n";
            continue;
        }

        if (choice == 0) {
            output << "Goodbye.\n";
            return 0;
        }
        if (choice == 1) {
            if (!readLine(input, output, "Scenario directory [data/sample]: ", line)) {
                break;
            }
            try {
                const auto directory = projectDirectory / fs::path(line.empty() ? "data/sample" : line);
                Scenario loaded = loadScenario(directory);
                scenario = std::move(loaded);
                history.clear();
                output << "Loaded scenario from " << scenario->sourceDirectory.generic_u8string() << ".\n";
            } catch (const std::exception& error) {
                output << "Load failed: " << error.what() << '\n';
                if (scenario) {
                    output << "Previous scenario and calculations retained.\n";
                }
            }
            continue;
        }
        if (!scenario) {
            output << "Load a scenario first.\n";
            continue;
        }

        try {
            if (choice == 2) {
                output << '\n' << formatScenario(*scenario);
            } else if (choice == 9) {
                if (history.empty()) {
                    output << "No calculations to save for the current scenario.\n";
                } else {
                    protectScenarioInputs(reportPath, *scenario);
                    saveReport(reportPath, formatReport(*scenario, history));
                    output << "Report saved to " << reportPath.generic_u8string() << ".\n";
                }
            } else {
                std::string result;
                if (!calculate(choice, *scenario, input, output, result)) {
                    break;
                }
                history.push_back(std::move(result));
                output << '\n' << history.back();
            }
        } catch (const std::exception& error) {
            output << (choice == 9 ? "Save failed: " : "Error: ") << error.what() << '\n';
        }
    }

    if (input.eof() && !input.bad()) {
        output << "\nInput ended. Exiting.\n";
        return 0;
    }
    output << "\nCould not read console input.\n";
    return 1;
}

}  // namespace planner
