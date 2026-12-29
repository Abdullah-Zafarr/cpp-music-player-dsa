#include "core/SoundSpaceEngine.h"
#include "server/HttpServer.h"
#include <cstdlib>
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    int port = 8080;
    if (argc >= 2) {
        int parsed = std::atoi(argv[1]);
        if (parsed > 0 && parsed <= 65535) {
            port = parsed;
        }
    }

    core::SoundSpaceEngine engine("data");
    engine.loadFromDisk();

    server::HttpServer httpServer(engine, "frontend/public", port);
    if (!httpServer.start()) {
        std::cerr << "Failed to start SoundSpace server on port " << port << ".\n";
        return 1;
    }
    return 0;
}
