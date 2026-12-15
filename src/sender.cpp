#include "core.hpp"
#include <iostream>
int main(int argc, char **argv) {
    if (argc != 4 || std::string(argv[1]) != "--confirm-mock") {
        std::cerr << "Only for isolated simulation. ArtSender --confirm-mock PORT BASE\n";
        return 2;
    }
    try {
        int port = std::stoi(argv[2]), base = std::stoi(argv[3]);
        if (port < 1 || port > 65535 || base < 0 || base > 32766)
            return 2;
        for (int n = 1; n <= 200; ++n) {
            bridge::sendSample("127.0.0.1", port, base, n);
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
    } catch (const std::exception &e) {
        std::cerr << e.what();
        return 1;
    }
}
