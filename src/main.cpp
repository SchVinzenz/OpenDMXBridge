#include "core.hpp"
#include "watchdog.hpp"
#include <csignal>
#include <iostream>
using namespace bridge;
namespace {
volatile std::sig_atomic_t done = 0;
void quit(int) { done = 1; }
} // namespace
int main(int argc, char **argv) {
    try {
        Config c;
        bool mock = false, usb = false, list = false, inspect = false, pipe = false, debug = false;
        std::string exportPath;
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            auto value = [&]() -> std::string {
                if (++i >= argc)
                    throw std::runtime_error("Missing value for " + arg);
                return argv[i];
            };
            if (arg == "--help") {
                std::cout << "OpenDMXBridge [--headless] [--mock | --usb] [--config FILE] [--log-level "
                             "debug|info]\n--list-devices | --diagnose (opens device, no writes) | "
                             "--save-config FILE\nDefault simulation. --usb enables live writes. Exit 2 "
                             "config, 3 SDK, 4 absent, 5 bind, 6 USB watchdog timeout.\n";
                return 0;
            } else if (arg == "--config")
                c = load(value());
            else if (arg == "--save-config")
                exportPath = value();
            else if (arg == "--log-level") {
                auto l = value();
                if (l != "info" && l != "debug")
                    throw std::runtime_error("Bad log level");
                debug = l == "debug";
            } else if (arg == "--list-devices")
                list = true;
            else if (arg == "--diagnose")
                inspect = true;
            else if (arg == "--mock")
                mock = true;
            else if (arg == "--usb")
                usb = true;
            else if (arg == "--control")
                pipe = true;
            else if (arg != "--headless")
                throw std::runtime_error("Unknown option " + arg);
        }
        if (mock && usb)
            throw std::runtime_error("Choose one backend");
        if (usb || mock)
            c.mock = mock;
        if (!exportPath.empty()) {
            save(c, exportPath);
            return 0;
        }
        try {
            if (list || inspect) {
                UsbWatchdog watchdog;
                UsbWatchdog::Call guard(watchdog, std::max(20000, c.watchdogMs));
                return diagnose(inspect, c.device);
            }
            std::unique_ptr<IDMXBackend> b;
            if (c.mock)
                b = std::make_unique<MockBackend>();
            else
                b = chromateq();
            Application app(c, std::move(b));
            std::signal(SIGINT, quit);
            std::signal(SIGTERM, quit);
            app.start();
            if (pipe)
                return control(app);
            std::string prev;
            for (int n = 0; !done; ++n) {
                auto s = app.manager.snapshot();
                auto status = s.network + " | " + s.status;
                if (prev != status || debug && n % 10 == 0)
                    std::cerr << status << " packets=" << s.packets << " invalid=" << s.errors
                              << " updates=" << s.buffers[0].updates << "/" << s.buffers[1].updates
                              << std::endl;
                prev = status;
                if (!s.network.empty() && !s.network.starts_with("UDP "))
                    return 5;
                if (!s.online && s.failed && s.status.find("Device unavailable") == std::string::npos &&
                    s.status.find("USB disconnected") == std::string::npos && n < 10)
                    return 3;
                std::this_thread::sleep_for(100ms);
            }
        } catch (const std::exception &e) {
            std::cerr << e.what() << std::endl;
            return 3;
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
        return 2;
    }
}
