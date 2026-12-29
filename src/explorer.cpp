#include "campaign_policy.hpp"
#include "explorer.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <set>

namespace dashboard {
namespace {
constexpr size_t stateLimit = 24 * 1024 * 1024;

struct Writer {
    fs::path lock;

    explicit Writer(const fs::path& directory) : lock(directory / "writer") {
        if (!fs::create_directory(directory) &&
            !fs::is_directory(fs::symlink_status(directory)))
            throw std::runtime_error("Invalid explorer state directory");
        if (!fs::create_directory(lock))
            throw std::runtime_error("Explorer writer busy. Check for an interrupted run.");
    }

    ~Writer() {
        std::error_code ignored;
        fs::remove(lock / "next.json", ignored);
        fs::remove(lock, ignored);
    }

    void save(const Json& data) const {
        const auto text = data.dump(-1, ' ', false, Json::error_handler_t::replace);
        if (text.size() > stateLimit)
            throw std::runtime_error("Archive explorer history before continuing");
        auto temporary = lock / "next.json";
        std::ofstream output(temporary, std::ios::binary);
        output << text;
        output.close();
        if (!output)
            throw std::runtime_error("Cannot save explorer state");
        fs::rename(temporary, lock.parent_path() / "history.json");
    }
};

Json readState(const fs::path& directory, const std::string& name) {
    auto file = directory / "history.json";
    if (fs::is_symlink(directory) || fs::is_symlink(file))
        throw std::runtime_error("Explorer history must be local regular files");
    if (!fs::exists(file))
        return {{"schema", 1}, {"project", name}, {"campaigns", Json::object()}, {"history", Json::array()}};
    if (!fs::is_regular_file(file) || fs::file_size(file) > stateLimit)
        throw std::runtime_error("Invalid explorer history");
    std::ifstream stream(file);
    auto data = Json::parse(stream);
    if (data.at("schema") != 1 || data.at("project") != name ||
        !data.at("campaigns").is_object() || !data.at("history").is_array())
        throw std::runtime_error("Invalid explorer history");
    return data;
}

}

Explorer::Explorer(const Project& project)
    : project(project), catalog(project.tests), storage(project.config) {
    storage += ".explorer";
}

const Test& Explorer::find(const std::string& id) const {
    for (const auto& test : catalog)
        if (test.id == id)
            return test;
    throw std::runtime_error("Unknown test. Discover the current suites first.");
}

Json Explorer::snapshot(const Json& state, const std::string& campaign) const {
    const auto& campaigns = state.at("campaigns");
    if (!campaign.empty() && !campaigns.contains(campaign))
        throw std::runtime_error("Unknown campaign");
    Json view{{"schema", 1}, {"project", project.name}, {"revision", project.revision},
              {"campaign", campaign}, {"campaigns", campaigns}, {"catalog", Json::array()},
              {"history", Json::array()}, {"results", Json::array()}};
    for (const auto& test : catalog)
        view["catalog"].push_back({{"id", test.id}, {"adapter", test.adapter}, {"suite", test.suite},
                                   {"source", test.source}, {"seconds", test.seconds}});

    std::map<std::string, Json> latest;
    for (const auto& attempt : state.at("history")) {
        if (attempt.at("campaign") != campaign)
            continue;
        view["history"].push_back(attempt);
        const auto& result = attempt.at("result");
        if (!campaign.empty() || attempt.at("revision") == project.revision)
            latest[result.at("test").get<std::string>()] = result;
    }
    for (const auto& [id, result] : latest)
        view["results"].push_back(result);
    return view;
}

Json Explorer::request(const Json& input) {
    const auto action = input.at("action").get<std::string>();
    const auto name = input.value("campaign", "");
    if (name.size() > 100 || name.find_first_of("\r\n") != std::string::npos)
        throw std::runtime_error("Invalid campaign name");
    if (action == "view" || action == "discover") {
        if (action == "discover")
            catalog = discover(project);
        return snapshot(readState(storage, project.name), name);
    }

    Writer writer(storage);
    auto state = readState(storage, project.name);
    auto& campaigns = state.at("campaigns");
    if (action == "create") {
        const auto ids = input.at("tests").get<std::vector<std::string>>();
        if (name.empty() || campaigns.contains(name) || project.revision.empty() ||
            ids.empty() || ids.size() > 4096 || std::set<std::string>(ids.begin(), ids.end()).size() != ids.size())
            throw std::runtime_error("Use a new campaign name, a project revision and distinct selected tests");
        for (const auto& id : ids)
            find(id);
        campaigns[name] = {{"tests", ids}, {"revision", project.revision}, {"status", "ready"}};
    } else {
        Json* campaign = nullptr;
        if (!name.empty()) {
            campaign = &campaigns.at(name);
            if (campaign->at("status") == "cancelled")
                throw std::runtime_error("Campaign cancelled");
        }
        if (campaign && (action == "pause" || action == "cancel")) {
            (*campaign)["status"] = action == "pause" ? "paused" : "cancelled";
        } else if (action == "run" || action == "next" || action == "retry") {
            if (state.dump().size() > stateLimit - 512 * 1024)
                throw std::runtime_error("Archive explorer history before running more tests");
            auto id = input.value("id", "");
            if (campaign) {
                if (!canRun(campaign->at("revision").get<std::string>(), project.revision,
                            campaign->at("status") == "cancelled") || load(project.config).revision != project.revision)
                    throw std::runtime_error("Revision changed. Create a new campaign.");
                const auto& ids = campaign->at("tests");
                std::map<std::string, std::string> outcomes;
                for (const auto& attempt : state.at("history")) {
                    if (attempt.at("campaign") == name) {
                        const auto& result = attempt.at("result");
                        outcomes[result.at("test").get<std::string>()] = result.at("outcome").get<std::string>();
                    }
                }
                if (action == "next") {
                    const auto requested = id;
                    id.clear();
                    for (const auto& candidate : ids) {
                        if (!outcomes.count(candidate.get<std::string>())) {
                            id = candidate.get<std::string>();
                            break;
                        }
                    }
                    if (!requested.empty() && requested != id)
                        throw std::runtime_error("Campaign advanced. Refresh before running the next case.");
                }
                if (std::find(ids.begin(), ids.end(), id) == ids.end() ||
                    (action == "retry" && !retryable(outcomes[id])))
                    throw std::runtime_error("No eligible campaign test");
                outcomes[id] = "running";
                (*campaign)["status"] = outcomes.size() == ids.size() ? "complete" : "paused";
            } else if (action != "run") {
                throw std::runtime_error("Select a campaign");
            }

            using namespace std::chrono;
            const auto started = system_clock::now();
            const auto begin = steady_clock::now();
            const auto& test = find(id);
            const auto result = runCase(project.root, test);
            state["history"].push_back({{"campaign", name}, {"revision", project.revision},
                                        {"adapter", test.adapter}, {"result", result},
                                        {"started", duration_cast<milliseconds>(started.time_since_epoch()).count()},
                                        {"durationMs", duration_cast<milliseconds>(steady_clock::now() - begin).count()}});
        } else {
            throw std::runtime_error("Invalid explorer operation");
        }
    }
    writer.save(state);
    return snapshot(state, name);
}

void explore(const Project& project) {
    Explorer explorer(project);
    std::string line;
    while (std::getline(std::cin, line)) {
        try {
            if (line.size() > 1024 * 1024)
                throw std::runtime_error("Request exceeds 1 MiB");
            auto reply = explorer.request(Json::parse(line));
            std::cout << reply.dump(-1, ' ', false, Json::error_handler_t::replace) << std::endl;
        } catch (const std::exception& error) {
            std::cout << Json{{"error", error.what()}}.dump(-1, ' ', false, Json::error_handler_t::replace) << std::endl;
        }
    }
}
}
