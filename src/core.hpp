#pragma once
#include "backend.hpp"
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <optional>
#include <span>
#include <thread>
namespace bridge {
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using Time = Clock::time_point;
using Bytes = std::span<const Byte>;
struct Config {
    std::string ip = "127.0.0.1", name = "OpenDMXBridge", loss = "hold";
    int watchdogMs = 5000;
    int port = 6454, fps = 40, timeout = 2000, fade = 1000, device = 0;
    std::array<int, 2> address{0, 1};
    std::array<bool, 2> enabled{true, true};
    Pair scene{};
    bool mock = true;
};
Config load(const std::filesystem::path &);
void save(const Config &, const std::filesystem::path &);
struct Packet {
    enum Type { invalid, dmx, poll, reply, sync } type = invalid;
    int address = 0, sequence = 0;
    Bytes data{};
};
Packet parse(Bytes);
std::array<Byte, 239> discovery(const Config &, int index, unsigned ip, bool active);
struct DMXFrameBuffer {
    Frame live{}, pending{};
    Time last{}, published{};
    bool received = false, waiting = false, ready = false;
    int sequence = 0;
    unsigned source = 0;
    uint64_t accepted = 0, dropped = 0, updates = 0;
    uint64_t missing = 0, conflicts = 0;
    double latency = -1, interval = -1, jitter = -1;
    bool measured = false;
    void publish() {
        if (waiting) {
            live = pending;
            published = last;
            waiting = false;
            ready = true;
            measured = false;
        }
    }
};
struct Source {
    Time last{};
    unsigned ip = 0;
    int address = 0, sequence = 0, slots = 0;
    uint64_t count = 0;
};
struct Snapshot {
    std::array<Source, 64> sources{};
    uint64_t evictions = 0;
    Config config;
    std::array<DMXFrameBuffer, 2> buffers{};
    Pair output{}, manual{};
    Time expires{}, heartbeat{};
    int clearMask = 0;
    int verifiedTests = 0;
    int testing = 0;
    bool blackout = false, online = false;
    std::string status = "Starting", network;
    uint64_t packets = 0, errors = 0, replies = 0, failed = 0;
};
class UniverseManager {
    mutable std::mutex mutex;
    Snapshot state;
    Time syncAt{};
    unsigned syncIP = 0;
    int renderedTest = 0;

  public:
    explicit UniverseManager(Config c) { state.config = std::move(c); }
    Snapshot snapshot() const {
        std::lock_guard lock(mutex);
        return state;
    }
    void route(Packet, unsigned, Time);
    void map(const Config &);
    void blackout(bool);
    void test(int port, int channel, int value, int duration);
    void resetTest();
    void testBoth(int seconds);
    void stopped();
    void connection(bool, std::string);
    void network(std::string);
    void sent(int mask, Time time);
    int render(Pair &, Time);
};
class Application {
    std::unique_ptr<IDMXBackend> backend;
    std::jthread receiver, worker;
    void receive(std::stop_token);
    void output(std::stop_token);

  public:
    UniverseManager manager;
    Application(Config c, std::unique_ptr<IDMXBackend> b) : backend(std::move(b)), manager(c) {}
    ~Application() { stop(); }
    void start();
    void stop();
};
void sendSample(std::string ip, int port, int base, int sequence);
Frame pattern(int index, int sequence);
std::string report(const Snapshot &);
int control(Application &);
} // namespace bridge
