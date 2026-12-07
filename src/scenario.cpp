#include "planner.hpp"

#include <charconv>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace planner {

long long parseInteger(const std::string& token, long long minimum, long long maximum) {
    long long value = 0;
    const char* end = token.data() + token.size();
    const auto parsed = std::from_chars(token.data(), end, value);
    if (token.empty() || token.front() == '-' || parsed.ec != std::errc{} ||
        parsed.ptr != end || value < minimum || value > maximum) {
        throw std::invalid_argument("expected a whole number from " + std::to_string(minimum) +
                                    " to " + std::to_string(maximum) + ", got '" + token + "'");
    }
    return value;
}

namespace {

class ScenarioFile {
public:
    explicit ScenarioFile(const std::filesystem::path& path) : path_(path) {
        std::error_code error;
        if (std::filesystem::is_regular_file(path, error)) {
            input_.open(path, std::ios::binary);
        }
        if (!input_.is_open()) {
            throw std::runtime_error(path_.string() + ": cannot open input file");
        }
    }

    std::vector<std::string> record(const std::string& description, std::size_t fields) {
        auto tokens = next();
        if (tokens.empty()) {
            ++lineNumber_;
            fail("missing " + description);
        }
        if (tokens.size() != fields) {
            fail(description + " must have " + std::to_string(fields) + " fields");
        }
        return tokens;
    }

    int header(const std::string& name, int minimum, int maximum) {
        const auto tokens = record(name + " header", 2);
        if (tokens[0] != name) {
            fail("expected " + name + " header, got '" + tokens[0] + "'");
        }
        return static_cast<int>(number(tokens[1], name, minimum, maximum));
    }

    long long number(const std::string& token, const std::string& field,
                     long long minimum, long long maximum) const {
        try {
            return parseInteger(token, minimum, maximum);
        } catch (const std::invalid_argument& error) {
            fail(field + ": " + error.what());
        }
    }

    void finish() {
        if (!next().empty()) {
            fail("unexpected trailing record");
        }
    }

    [[noreturn]] void fail(const std::string& message) const {
        throw std::runtime_error(path_.string() + ":" + std::to_string(lineNumber_) + ": " + message);
    }

private:
    std::vector<std::string> next() {
        std::string line;
        while (std::getline(input_, line)) {
            ++lineNumber_;
            std::istringstream parser(line);
            std::vector<std::string> tokens;
            std::string token;
            while (parser >> token) {
                for (unsigned char character : token) {
                    if (character < 32 || character == 127) {
                        fail("unexpected control character");
                    }
                }
                tokens.push_back(token);
            }
            if (!tokens.empty()) {
                return tokens;
            }
        }
        if (input_.bad() || !input_.eof()) {
            fail("could not read input file");
        }
        return {};
    }

    std::filesystem::path path_;
    std::ifstream input_;
    std::size_t lineNumber_ = 0;
};

using IdSet = std::unordered_set<std::string>;

void addId(ScenarioFile& file, IdSet& ids, const std::string& id, const std::string& kind) {
    if (!ids.insert(id).second) {
        file.fail("duplicate " + kind + " ID '" + id + "'");
    }
}

IdSet readVertices(ScenarioFile& file, std::vector<std::string>& vertices,
                   const std::string& header, const std::string& kind) {
    const int count = file.header(header, 1, maxVertices);
    vertices.reserve(count);
    IdSet ids;
    for (int i = 0; i < count; ++i) {
        auto id = file.record(kind + " ID", 1).front();
        addId(file, ids, id, kind);
        vertices.push_back(std::move(id));
    }
    return ids;
}

void checkEndpoints(ScenarioFile& file, const IdSet& ids, const std::string& kind,
                    const std::string& from, const std::string& to) {
    if (ids.count(from) == 0) {
        file.fail("unknown " + kind + " '" + from + "'");
    }
    if (ids.count(to) == 0) {
        file.fail("unknown " + kind + " '" + to + "'");
    }
    if (from == to) {
        file.fail("self-loop at '" + from + "'");
    }
}

void readRoads(Scenario& scenario) {
    ScenarioFile file(scenario.sourceDirectory / "roads.txt");
    const auto ids = readVertices(file, scenario.locations, "LOCATIONS", "location");
    const int count = file.header("ROADS", 0, maxConnections);
    scenario.roads.reserve(count);
    for (int i = 0; i < count; ++i) {
        const auto record = file.record("road record", 4);
        checkEndpoints(file, ids, "location", record[0], record[1]);
        const long long minutes = file.number(record[2], "travel time", 0, maxRecordValue);
        if (record[3] != "OPEN" && record[3] != "CLOSED") {
            file.fail("road status must be OPEN or CLOSED");
        }
        scenario.roads.push_back({record[0], record[1], minutes, record[3] == "OPEN"});
    }
    file.finish();
}

void readCamps(Scenario& scenario) {
    ScenarioFile file(scenario.sourceDirectory / "camps.txt");
    const auto ids = readVertices(file, scenario.camps, "CAMPS", "camp");
    const int count = file.header("LINKS", 0, maxConnections);
    scenario.campLinks.reserve(count);
    for (int i = 0; i < count; ++i) {
        const auto record = file.record("camp link record", 3);
        checkEndpoints(file, ids, "camp", record[0], record[1]);
        const long long cost = file.number(record[2], "link cost", 0, maxRecordValue);
        scenario.campLinks.push_back({record[0], record[1], cost});
    }
    file.finish();
}

void readSupplies(Scenario& scenario) {
    ScenarioFile file(scenario.sourceDirectory / "supplies.txt");
    scenario.defaultCapacity = file.header("CAPACITY", 0, maxCapacity);
    const int count = file.header("SUPPLIES", 0, maxSupplies);
    scenario.supplies.reserve(count);
    IdSet ids;
    for (int i = 0; i < count; ++i) {
        const auto record = file.record("supply record", 3);
        addId(file, ids, record[0], "supply");
        const int weight = static_cast<int>(file.number(record[1], "supply weight", 1,
                                                         std::numeric_limits<int>::max()));
        const long long value = file.number(record[2], "supply value", 0, maxRecordValue);
        scenario.supplies.push_back({record[0], weight, value});
    }
    file.finish();
}

void readMissions(Scenario& scenario) {
    ScenarioFile file(scenario.sourceDirectory / "missions.txt");
    const int count = file.header("MISSIONS", 0, maxMissions);
    scenario.missions.reserve(count);
    IdSet ids;
    for (int i = 0; i < count; ++i) {
        const auto record = file.record("mission record", 3);
        addId(file, ids, record[0], "mission");
        const int start = static_cast<int>(file.number(record[1], "mission start", 0, minutesPerDay));
        const int finish = static_cast<int>(file.number(record[2], "mission finish", 0, minutesPerDay));
        if (start >= finish) {
            file.fail("start must be before finish");
        }
        scenario.missions.push_back({record[0], start, finish});
    }
    file.finish();
}

}  // namespace

Scenario loadScenario(const std::filesystem::path& directory) {
    Scenario scenario;
    scenario.sourceDirectory = directory;
    readRoads(scenario);
    readCamps(scenario);
    readSupplies(scenario);
    readMissions(scenario);
    return scenario;
}

}  // namespace planner
