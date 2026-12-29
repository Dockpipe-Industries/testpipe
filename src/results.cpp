#include "results.hpp"
#include <fstream>
#include <set>

namespace dashboard {
static const std::map<Outcome, std::string> names{
    {Outcome::passed, "passed"}, {Outcome::failed, "failed"},
    {Outcome::skipped, "skipped"}, {Outcome::blocked, "blocked"},
    {Outcome::unknown, "unknown"}, {Outcome::timeout, "timeout"}
};

void to_json(Json& data, const Result& result) {
    data = {{"target", result.target}, {"test", result.test},
            {"outcome", names.at(result.outcome)}, {"detail", result.detail},
            {"evidence", result.evidence}};
}

static Json readDocument(const fs::path& file) {
    if (!fs::is_regular_file(file) || fs::file_size(file) > 32 * 1024 * 1024)
        throw std::runtime_error("Expected regular JSON file up to 32 MiB: " + file.u8string());
    std::ifstream stream(file);
    auto data = Json::parse(stream);
    if (data.at("schema") != 1)
        throw std::runtime_error("Unsupported schema");
    return data;
}

static std::string required(const Json& data, const char* key) {
    auto value = data.at(key).get<std::string>();
    if (value.empty() || value.find('\0') != std::string::npos)
        throw std::runtime_error(std::string("Invalid ") + key);
    return value;
}

static Outcome parseOutcome(const std::string& value) {
    for (const auto& [outcome, name] : names)
        if (value == name)
            return outcome;
    throw std::runtime_error("Unknown outcome: " + value);
}

Project load(const fs::path& file) {
    auto data = readDocument(file);
    Project project{fs::absolute(file).parent_path(), required(data, "project"), {}, {}, {}, data.value("defaultTest", "")};
    project.config = fs::absolute(file);
    project.revision = data.value("revision", "");
    project.adapters = data.value("adapters", Json::array());
    if (!project.adapters.is_array() || project.adapters.size() > 32)
        throw std::runtime_error("Expected up to 32 adapters");
    if (data.contains("report")) {
        auto report = readDocument(project.root / fs::u8path(required(data, "report")));
        if (report.at("project") != project.name || !report.at("results").is_array())
            throw std::runtime_error("Invalid results or project mismatch");
        if (report.contains("context"))
            project.context = report.at("context").get<decltype(project.context)>();
        std::set<std::pair<std::string, std::string>> seen;
        for (const auto& row : report.at("results")) {
            Result result{required(row, "target"), required(row, "test"),
                          parseOutcome(required(row, "outcome")), row.value("detail", ""),
                          row.at("evidence").get<std::vector<Evidence>>()};
            if (!seen.emplace(result.target, result.test).second)
                throw std::runtime_error("Duplicate target and test");
            project.results.push_back(std::move(result));
        }
    }
    std::set<std::string> ids;
    if (data.contains("tests") && !data.at("tests").is_array())
        throw std::runtime_error("Expected tests array");
    for (const auto& item : data.value("tests", Json::array())) {
        auto id = required(item, "id");
        auto argv = item.at("argv").get<std::vector<std::string>>();
        const auto& limit = item.at("seconds");
        if (id.size() > 4096 || !ids.insert(id).second || argv.empty() || argv.size() > 128 ||
            !fs::u8path(argv.front()).is_absolute() || !limit.is_number_integer() ||
            limit < 1 || limit > 300)
            throw std::runtime_error("Invalid test: " + id);
        for (const auto& arg : argv)
            if (arg.find('\0') != std::string::npos)
                throw std::runtime_error("Invalid argument");
        project.tests.push_back({id, std::move(argv), limit.get<int>()});
    }
    return project;
}

Json Project::report() const {
    return {{"schema", 1}, {"project", name}, {"context", context}, {"results", results}};
}

Result Project::run(const std::string& id) {
    for (const auto& test : tests) {
        if (test.id != id)
            continue;
        auto result = execute(root, test);
        for (auto& prior : results) {
            if (prior.target == result.target && prior.test == id) {
                prior = result;
                return result;
            }
        }
        results.push_back(result);
        return result;
    }
    throw std::runtime_error("No configured test with that ID");
}
}
