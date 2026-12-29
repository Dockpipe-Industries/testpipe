#include "explorer.hpp"
#include "results.hpp"
#include <iostream>

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    using namespace dashboard;
    try {
        if (argc < 3 || argc > 4)
            throw std::runtime_error("Usage: testpipe inspect|export|explore|serve|serve-local|serve-explorer|run-default CONFIG or testpipe run ID CONFIG");
        const auto command = fs::path(argv[1]).u8string();
        auto project = load(argv[argc - 1]);
        bool success = true;
        if (command == "explore" && argc == 3) {
            explore(project);
            return 0;
        }
        if (command == "run" && argc == 4) {
            success = project.run(fs::path(argv[2]).u8string()).outcome == Outcome::passed;
        } else if (command == "run-default" && argc == 3) {
            if (project.defaultTest.empty())
                throw std::runtime_error("Set defaultTest to a configured test ID");
            success = project.run(project.defaultTest).outcome == Outcome::passed;
        } else if (argc != 3) {
            throw std::runtime_error("Unexpected arguments");
        } else if (command == "serve" || command == "serve-local" || command == "serve-explorer") {
            serve(project, command == "serve-local", command == "serve-explorer");
            return 0;
        } else if (command == "export") {
            std::cout << page(project, false);
            return 0;
        } else if (command != "inspect") {
            throw std::runtime_error("Unknown command");
        }
        std::cout << project.report().dump(2, ' ', false, Json::error_handler_t::replace) << '\n';
        return success ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 2;
    }
}
