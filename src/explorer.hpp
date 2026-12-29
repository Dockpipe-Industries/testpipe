#pragma once

#include "results.hpp"

namespace dashboard {
std::vector<Test> discover(const Project& project);
Result runCase(const fs::path& root, const Test& test);

class Explorer {
public:
    explicit Explorer(const Project& project);
    Json request(const Json& input);

private:
    const Test& find(const std::string& id) const;
    Json snapshot(const Json& state, const std::string& campaign) const;
    const Project& project;
    std::vector<Test> catalog;
    fs::path storage;
};

void explore(const Project& project);
}
