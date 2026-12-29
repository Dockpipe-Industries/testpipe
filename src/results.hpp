#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <nlohmann/json.hpp>
#include <vector>

namespace dashboard {
using Json = nlohmann::json;
namespace fs = std::filesystem;

enum class Outcome { passed, failed, skipped, blocked, unknown, timeout };

struct Evidence {
    std::string label;
    std::string text;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Evidence, label, text)

struct Result {
    std::string target;
    std::string test;
    Outcome outcome;
    std::string detail;
    std::vector<Evidence> evidence;
};
void to_json(Json& data, const Result& result);

struct Test {
    std::string id;
    std::vector<std::string> argv;
    int seconds;
    std::string adapter = "command";
    std::string suite;
    std::string source;
};

struct Project {
    fs::path root;
    std::string name;
    std::vector<Result> results;
    std::vector<Test> tests;
    std::map<std::string, std::string> context;
    std::string defaultTest;
    fs::path config;
    std::string revision;
    Json adapters = Json::array();

    Json report() const;
    Result run(const std::string& id);
};

Project load(const fs::path& file);
Result execute(const fs::path& root, const Test& test);
std::string page(const Project& project, bool interactive);
void serve(Project& project, bool interactive, bool explorerMode = false);
}
