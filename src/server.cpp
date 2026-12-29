#include "results.hpp"
#include "view.hpp"
#include "explorer.hpp"
#include "explorer_view.hpp"
#include <httplib.h>
#include <iostream>

namespace dashboard {
std::string page(const Project& project, bool interactive) {
    Json data = project.report();
    data["tests"] = Json::array();
    if (interactive)
        for (const auto& test : project.tests)
            data["tests"].push_back(test.id);

    // Keep embedded JSON inert even when evidence contains an HTML closing tag.
    auto payload = data.dump(-1, ' ', true, Json::error_handler_t::replace);
    std::string escaped;
    for (char value : payload) {
        if (value == '<')
            escaped += "\\u003c";
        else
            escaped += value;
    }
    std::string html(view);
    html.replace(html.find("@REPORT@"), 8, escaped);
    return html;
}

void serve(Project& project, bool interactive, bool explorerMode) {
    Explorer explorer(project);
    httplib::Server server;
    // A single worker owns the mutable report and serializes all local tests.
    server.new_task_queue = [] { return new httplib::ThreadPool(1, 16); };
    server.set_payload_max_length(explorerMode ? 1024 * 1024 : 4096);
    server.set_default_headers({
        {"Cache-Control", "no-store"},
        {"Content-Security-Policy", "default-src 'none'; script-src 'unsafe-inline'; "
         "style-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'"}
    });
    int port = server.bind_to_any_port("127.0.0.1");
    if (port <= 0)
        throw std::runtime_error("Cannot listen on loopback");
    const auto host = "127.0.0.1:" + std::to_string(port);
    server.Get("/", [&](const httplib::Request& request, httplib::Response& response) {
        if (request.get_header_value("Host") != host) {
            response.status = 403;
            return;
        }
        response.set_content(explorerMode ? explorerView : page(project, interactive), "text/html; charset=utf-8");
    });
    server.Post("/explore", [&](const httplib::Request& request, httplib::Response& response) {
        if (!explorerMode || request.get_header_value("Host") != host ||
            request.get_header_value("Origin") != "http://" + host ||
            request.get_header_value("X-Dashboard") != "explore") {
            response.status = 403;
            return;
        }
        try {
            auto reply = explorer.request(Json::parse(request.body));
            response.set_content(reply.dump(-1, ' ', false, Json::error_handler_t::replace), "application/json");
        } catch (const std::exception& error) {
            response.status = 400;
            Json failure{{"error", error.what()}};
            response.set_content(failure.dump(-1, ' ', false, Json::error_handler_t::replace), "application/json");
        }
    });
    server.Post("/run", [&](const httplib::Request& request, httplib::Response& response) {
        if (!interactive || request.get_header_value("Host") != host ||
            request.get_header_value("Origin") != "http://" + host ||
            request.get_header_value("X-Dashboard") != "run" || request.body.empty()) {
            response.status = 403;
            return;
        }
        try {
            project.run(request.body);
            auto report = project.report().dump(-1, ' ', false, Json::error_handler_t::replace);
            response.set_content(report, "application/json");
        } catch (const std::exception& error) {
            std::cerr << error.what() << '\n';
            response.status = 400;
        }
    });
    std::cout << "http://" << host << "/" << std::endl;
    if (!server.listen_after_bind())
        throw std::runtime_error("Loopback server stopped unexpectedly");
}
}
