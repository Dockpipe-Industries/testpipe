#include "explorer.hpp"
#include <algorithm>
#include <set>
#include <sstream>

namespace dashboard {
namespace {
using Arguments = std::vector<std::string>;

std::string literal(const std::string& value) {
    std::string result;
    for (char c : value) {
        if (std::string(R"(\.^$|()[]{}*+?)").find(c) != std::string::npos)
            result += '\\';
        result += c;
    }
    return result;
}

void check(const Test& test) {
    if (test.argv.empty() || test.argv.size() > 128 || !fs::u8path(test.argv.front()).is_absolute() ||
        test.seconds < 1 || test.seconds > 300 || test.id.empty() || test.id.size() > 4096 ||
        test.id.find('\0') != std::string::npos)
        throw std::runtime_error("Invalid adapter command or ID");
    for (const auto& arg : test.argv)
        if (arg.find('\0') != std::string::npos)
            throw std::runtime_error("Invalid argument");
}

class Suite {
public:
    Suite(const Json& spec, const fs::path& root, std::vector<Test>& output)
        : spec(spec), root(root), output(output) {
        base.suite = spec.at("id").get<std::string>();
        base.id = base.suite;
        base.adapter = spec.at("kind").get<std::string>();
        base.argv = spec.at("argv").get<Arguments>();
        base.seconds = spec.at("seconds").get<int>();
        check(base);
    }

    void collect() {
        const auto& kind = base.adapter;
        if (kind == "pipelang" && spec.contains("cases")) {
            const auto cases = spec.at("cases").get<Arguments>();
            if (cases.empty() || cases.size() > 128)
                throw std::runtime_error("Expected 1 to 128 PipeLang.Testing IDs");
            for (const auto& id : cases)
                add(id, {id});
        } else if (kind == "ctest" || kind == "pipelang") {
            auto data = Json::parse(list({"--show-only=json-v1"}));
            for (const auto& item : data.at("tests")) {
                auto name = item.at("name").get<std::string>();
                add(name, {"--no-tests=error", "--output-on-failure", "-R", "^" + literal(name) + "$"});
            }
        } else if (kind == "go") {
            const auto package = spec.value("package", ".");
            if (package.empty() || package.front() == '-' || package.find("...") != std::string::npos)
                throw std::runtime_error("Select one Go package per suite");
            for (const auto& name : lines(list({"test", "-list", "^(Test|Example|Fuzz)", package}))) {
                if (name.find_first_of(" \t") == std::string::npos &&
                    (name.rfind("Test", 0) == 0 || name.rfind("Example", 0) == 0 || name.rfind("Fuzz", 0) == 0))
                    add(name, {"test", "-json", "-count=1", "-run", "^" + literal(name) + "$", package});
            }
        } else if (kind == "pytest") {
            for (const auto& id : lines(list({"-m", "pytest", "--collect-only", "-q", "--", spec.value("path", ".")}))) {
                if (id.find("::") != std::string::npos && id.front() != ' ')
                    add(id, {"-m", "pytest", "-q", "--", id}, id.substr(0, id.find("::")));
            }
        } else if (kind == "unittest") {
            const std::string loader = R"PY(import json, unittest
def ids(suite):
    for item in suite:
        if isinstance(item, unittest.TestSuite):
            yield from ids(item)
        else:
            yield item.id()
loader = unittest.TestLoader()
cases = list(ids(loader.discover(".")))
if loader.errors:
    raise RuntimeError(loader.errors)
print(json.dumps(cases))
)PY";
            const auto names = Json::parse(list({"-c", loader})).get<Arguments>();
            for (const auto& id : names)
                add(id, {"-m", "unittest", "-v", id});
        } else if (kind == "playwright") {
            auto report = Json::parse(list({"test", "--list", "--reporter=json"}));
            if (!report.at("errors").empty())
                throw std::runtime_error("Playwright collection failed");
            playwright(report.at("suites"), "");
        } else {
            throw std::runtime_error("Unknown adapter: " + kind);
        }
    }

private:
    const Json& spec;
    fs::path root;
    std::vector<Test>& output;
    Test base;

    static Arguments lines(const std::string& text) {
        std::istringstream stream(text);
        Arguments result;
        for (std::string line; std::getline(stream, line);) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (!line.empty())
                result.push_back(line);
        }
        return result;
    }

    std::string list(const Arguments& args) const {
        Test command = base;
        command.argv.insert(command.argv.end(), args.begin(), args.end());
        check(command);
        auto result = execute(root, command);
        const auto& log = result.evidence.front().text;
        if (result.outcome != Outcome::passed || log.find("[output truncated]") != std::string::npos)
            throw std::runtime_error(base.suite + " discovery failed or exceeded 64 KiB: " + log.substr(0, 500));
        return log;
    }

    void add(const std::string& id, const Arguments& args, const std::string& source = {}) {
        if (id.empty() || id.front() == '-' || output.size() >= 4096)
            throw std::runtime_error("Invalid case ID or too many cases");
        Test test = base;
        test.id = base.suite + "/" + id;
        test.source = source;
        test.argv.insert(test.argv.end(), args.begin(), args.end());
        check(test);
        output.push_back(std::move(test));
    }

    void playwright(const Json& suites, const std::string& prefix) {
        for (const auto& suite : suites) {
            const auto title = prefix + suite.at("title").get<std::string>() + " ";
            for (const auto& item : suite.at("specs")) {
                const auto file = item.at("file").get<std::string>();
                const auto location = file + ":" + std::to_string(item.at("line").get<int>());
                const auto name = title + item.at("title").get<std::string>();
                for (const auto& test : item.at("tests")) {
                    const auto browser = test.at("projectName").get<std::string>();
                    Arguments args{"test", "--workers=1", "--no-deps", "--reporter=json",
                                   "--grep", literal(name) + "(?: @.*)?$", literal(file) + ":" +
                                   std::to_string(item.at("line").get<int>())};
                    if (!browser.empty())
                        args.push_back("--project=" + browser);
                    add(browser.empty() ? name : browser + "/" + name, args, location);
                }
            }
            if (suite.contains("suites"))
                playwright(suite.at("suites"), title);
        }
    }
};
}

std::vector<Test> discover(const Project& project) {
    auto catalog = project.tests;
    std::set<std::string> suites;
    for (const auto& spec : project.adapters) {
        if (!suites.insert(spec.at("id").get<std::string>()).second)
            throw std::runtime_error("Duplicate suite");
        Suite(spec, project.root, catalog).collect();
    }

    std::set<std::string> ids;
    for (const auto& test : catalog)
        if (!ids.insert(test.id).second)
            throw std::runtime_error("Ambiguous test: " + test.id);
    return catalog;
}

Result runCase(const fs::path& root, const Test& test) {
    auto result = execute(root, test);
    if (result.outcome == Outcome::timeout || test.adapter == "command")
        return result;
    const auto& log = result.evidence.front().text;
    if (test.adapter == "go") {
        std::istringstream lines(log);
        const auto name = test.id.substr(test.suite.size() + 1);
        bool observed = false;
        for (std::string line; std::getline(lines, line);) {
            auto event = Json::parse(line, nullptr, false);
            if (!event.is_object() || event.value("Test", "") != name)
                continue;
            const auto action = event.value("Action", "");
            if (action == "pass" || action == "fail" || action == "skip")
                observed = true;
            if (action == "skip" && result.outcome == Outcome::passed)
                result.outcome = Outcome::skipped;
        }
        if (!observed && result.outcome == Outcome::passed)
            result.outcome = Outcome::unknown;
    } else if (test.adapter == "playwright") {
        const auto report = Json::parse(log, nullptr, false);
        if (result.outcome == Outcome::passed) {
            if (!report.is_object() || !report.contains("stats"))
                result.outcome = Outcome::unknown;
            else if (report.at("stats").value("skipped", 0) > 0)
                result.outcome = Outcome::skipped;
            else if (report.at("stats").value("expected", 0) + report.at("stats").value("flaky", 0) != 1)
                result.outcome = Outcome::unknown;
        }
    } else if (result.outcome == Outcome::passed) {
        if ((test.adapter == "pytest" && log.find("1 skipped") != std::string::npos) ||
            (test.adapter == "unittest" && log.find("OK (skipped=1)") != std::string::npos) ||
            log.find("***Skipped") != std::string::npos)
            result.outcome = Outcome::skipped;
    }
    return result;
}
}
