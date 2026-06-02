#include <iostream>
#include <memory>
#include <csignal>
#include "database.h"
#include "service.h"
#include "api.h"

using namespace streamflix;

static RestAPI* g_api = nullptr;

void handleSignal(int) {
    if (g_api) g_api->stop();
}

static void seedIfEmpty(StreamService& svc) {
    if (!svc.search("*").empty()) return;

    std::cout << "[streamflix] Seeding database with sample data...\n";

    svc.addUser("alice",  4);
    svc.addUser("bob",    3);
    svc.addUser("carol",  4);
    svc.addUser("dave",   2);
    svc.addUser("eve",    4);

    svc.addMovie("Dune: Part Two",           3);
    svc.addMovie("Oppenheimer",              3);
    svc.addMovie("The Holdovers",            2);
    svc.addMovie("Killers of the Flower Moon", 3);
    svc.addSeries("Severance",       3, 9);
    svc.addSeries("The Bear",        3, 10);
    svc.addSeries("Slow Horses",     3, 6);
    svc.addSeries("Succession",      4, 10);
    svc.addSeries("Abbott Elementary", 1, 22);

    auto watchAs = [&](const std::string& user, std::initializer_list<int> ids) {
        svc.login(user);
        for (int id : ids) {
            try { svc.watch(user, id); } catch (...) {}
        }
        svc.logout(user);
    };

    watchAs("alice", {0, 1, 4, 5, 7});
    watchAs("bob",   {1, 2, 5, 6, 8});
    watchAs("carol", {0, 3, 4, 6, 7});
    watchAs("dave",  {2, 8});
    watchAs("eve",   {0, 1, 3, 4, 5, 6, 7});
}

int main(int argc, char* argv[]) {
    int port = 8080;
    std::string dbPath = "streamflix.db";

    for (int i = 1; i < argc; i++) {
        std::string arg(argv[i]);
        if (arg == "--port" && i + 1 < argc)  port   = std::stoi(argv[++i]);
        if (arg == "--db"   && i + 1 < argc)  dbPath = argv[++i];
    }

    try {
        auto db  = std::make_unique<Database>(dbPath);
        auto svc = std::make_shared<StreamService>(std::move(db));

        seedIfEmpty(*svc);

        RestAPI api(svc, port);
        g_api = &api;

        std::signal(SIGINT,  handleSignal);
        std::signal(SIGTERM, handleSignal);

        api.run();
    } catch (const std::exception& e) {
        std::cerr << "[streamflix] Fatal: " << e.what() << "\n";
        return 1;
    }
    return 0;
}