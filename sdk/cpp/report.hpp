#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace testpipe {
enum class Outcome { passed, failed, skipped, blocked, timeout, unknown };

struct Evidence {
    std::string label;
    std::string text;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Evidence, label, text)

struct Result {
    std::string target;
    std::string test;
    Outcome outcome;
    std::vector<Evidence> evidence;
};

inline nlohmann::json report(const std::string &project, const std::vector<Result> &results)
{
    static const std::vector<std::string> names{"passed", "failed", "skipped", "blocked", "timeout", "unknown"};
    auto rows = nlohmann::json::array();
    for (const auto &result : results) {
        rows.push_back({{"target", result.target}, {"test", result.test},
                        {"outcome", names.at(static_cast<size_t>(result.outcome))},
                        {"evidence", result.evidence}});
    }
    return {{"schema", 1}, {"project", project}, {"results", rows}};
}
} // namespace testpipe
