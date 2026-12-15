#include "core.hpp"
#include "validation.hpp"
#include <cstring>
#include <fstream>
#include <iostream>
using namespace bridge;
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        if (!(x))                                                                                            \
            throw std::runtime_error(std::string(#x) + " line " + std::to_string(__LINE__));                 \
    } while (false)
void parser() {
    std::array<Byte, 530> p{};
    memcpy(p.data(), "Art-Net", 8);
    p[9] = 80;
    p[11] = 14;
    p[12] = 255;
    p[14] = 0x23;
    p[15] = 0x45;
    p[16] = 2;
    auto d = parse(p);
    CHECK(d.type == Packet::dmx && d.address == 0x4523 && d.sequence == 255 && d.data.size() == 512);
    for (size_t n = 0; n < 530; ++n)
        CHECK(parse(Bytes(p.data(), n)).type == Packet::invalid);
    p[16] = 0;
    p[17] = 2;
    CHECK(parse(Bytes(p.data(), 20)).data.size() == 2);
    p[17] = 3;
    CHECK(parse(Bytes(p.data(), 21)).type == Packet::invalid);
    p[17] = 0;
    CHECK(parse(Bytes(p.data(), 18)).type == Packet::invalid);
    p[16] = 2;
    p[15] = 128;
    CHECK(parse(p).type == Packet::invalid);
    p[15] = 0;
    p[11] = 13;
    CHECK(parse(p).type == Packet::invalid);
    p[11] = 14;
    p[9] = 32;
    CHECK(parse(Bytes(p.data(), 14)).type == Packet::poll);
    p[9] = 82;
    CHECK(parse(Bytes(p.data(), 14)).type == Packet::sync);
    Config c;
    c.address[1] = 0x4567;
    auto r = discovery(c, 1, 1, true);
    CHECK(parse(r).type == Packet::reply && r[18] == 0x45 && r[19] == 6 && r[190] == 7 && r[211] == 2 &&
          r[173] == 1);
    CHECK(parse(Bytes(r.data(), 206)).type == Packet::invalid);
}
void routing() {
    Config c;
    UniverseManager m(c);
    Pair f{};
    auto t = Clock::now();
    auto input = [&](int seq, int value, int address = 0) {
        Byte p[]{Byte(value), 1};
        m.route({Packet::dmx, address, seq, p}, 1, t);
    };
    input(254, 1);
    input(255, 2);
    input(1, 3);
    input(1, 4);
    input(255, 5);
    CHECK(m.render(f, t) == 1 && f[0][0] == 3 && m.snapshot().buffers[0].dropped == 2);
    input(4, 6);
    m.render(f, t);
    CHECK(f[0][0] == 6);
    input(0, 7);
    input(0, 8);
    input(1, 9, 1);
    CHECK(m.render(f, t) == 3 && f[0][0] == 8 && f[1][0] == 9 && f[0][511] == 0);
    m.route({Packet::sync}, 1, t);
    input(3, 10);
    input(3, 11, 1);
    m.render(f, t);
    CHECK(f[0][0] == 8 && f[1][0] == 9);
    m.route({Packet::sync}, 1, t);
    m.render(f, t);
    CHECK(f[0][0] == 10 && f[1][0] == 11);
    input(4, 12);
    m.render(f, t + 4s);
    CHECK(f[0][0] == 12);
    c.address = {1, 2};
    c.enabled[1] = false;
    m.map(c);
    t += 5s;
    input(1, 22, 1);
    input(1, 23, 2);
    m.render(f, t);
    CHECK(f[0][0] == 22 && f[1][0] == 0);
    m.blackout(true);
    m.render(f, t);
    CHECK(f == Pair{});
}
void failsafe() {
    for (std::string mode : {"hold", "blackout", "fade", "scene"}) {
        Config c;
        c.loss = mode;
        c.scene[0][511] = 45;
        UniverseManager m(c);
        auto t = Clock::now();
        Pair f{};
        Frame d{};
        d[511] = 200;
        m.route({Packet::dmx, 0, 1, d}, 1, t);
        m.route({Packet::dmx, 1, 2, d}, 1, t + 1900ms);
        m.render(f, t + 2500ms);
        CHECK(f[1][511] == 200);
        CHECK(f[0][511] == (mode == "hold" ? 200 : mode == "fade" ? 100 : mode == "scene" ? 45 : 0));
        m.connection(false, "error");
        m.connection(true, "mock");
        CHECK(!m.render(f, t + 3s) && f == Pair{});
        m.test(0, 512, 123, 1);
        m.render(f, Clock::now());
        CHECK(f[0][511] == 123);
        m.render(f, Clock::now() + 2s);
        CHECK(f == Pair{});
        m.testBoth(1);
        CHECK(m.render(f, Clock::now()) == 3 && f == Pair{});
    }
}
void config() {
    Config c;
    c.address[0] = 32767;
    c.scene[1][511] = 255;
    c.name = "Stage";
    save(c, "roundtrip.json");
    auto r = load("roundtrip.json");
    CHECK(r.scene == c.scene && r.address == c.address && r.name == c.name);
    std::ofstream("roundtrip.json") << R"({"fps":0})";
    bool failed = false;
    try {
        load("roundtrip.json");
    } catch (...) {
        failed = true;
    }
    CHECK(failed);
    std::filesystem::remove("roundtrip.json");
}
template <typename F> void until(F test) {
    for (int n = 0; n < 400; ++n) {
        if (test())
            return;
        std::this_thread::sleep_for(10ms);
    }
    CHECK(false);
}
void integration() {
    Config c;
    c.port = 36454;
    auto mock = std::make_unique<MockBackend>();
    auto *b = mock.get();
    Application app(c, std::move(mock));
    for (int run = 0; run < 2; ++run) {
        app.start();
        until([&] {
            auto s = app.manager.snapshot();
            return s.online && s.network.starts_with("UDP ");
        });
        auto match = [&](int n) {
            std::lock_guard lock(b->mutex);
            return b->frames[0] == pattern(0, n) && b->frames[1] == pattern(1, n);
        };
        for (int n = 1; n < 11; ++n) {
            sendSample(c.ip, c.port, 0, n);
            until([&] { return match(n); });
        }
        b->unplugged = true;
        until([&] { return !app.manager.snapshot().online; });
        sendSample(c.ip, c.port, 0, 11);
        b->unplugged = false;
        until([&] { return app.manager.snapshot().online; });
        std::this_thread::sleep_for(80ms);
        CHECK(match(10));
        sendSample(c.ip, c.port, 0, 12);
        until([&] { return match(12); });
        app.stop();
        CHECK(!app.manager.snapshot().online);
    }
}
void endurance() {
    UniverseManager m({});
    Pair f;
    auto t = Clock::now();
    for (int n = 0; n < 3456000; ++n) {
        for (int i = 0; i < 2; ++i) {
            auto frame = pattern(i, n);
            m.route({Packet::dmx, i, 1 + n % 255, frame}, 1, t);
        }
        CHECK(m.render(f, t) == 3);
        CHECK(f[0] == pattern(0, n) && f[1] == pattern(1, n));
        t += 25ms;
    }
    CHECK(m.snapshot().buffers[1].accepted == 3456000);
}
struct Stalled final : IDMXBackend {
    std::string open(int) override { return "test"; }
    void close() noexcept override {}
    void send(const Pair &, int) override { std::this_thread::sleep_for(20s); }
};
void observe() {
    UniverseManager m({});
    auto t = Clock::now();
    Frame d{};
    auto packet = [&](int a, unsigned ip, int n, int delay) {
        m.route({Packet::dmx, a, n, d}, ip, t + std::chrono::milliseconds(delay));
    };
    packet(123, 1, 1, 0);
    packet(0, 1, 254, 1);
    packet(0, 1, 1, 26);
    packet(0, 1, 2, 56);
    packet(0, 1, 2, 59);
    packet(0, 2, 3, 65);
    auto s = m.snapshot();
    auto b = s.buffers[0];
    CHECK(b.missing == 1 && b.dropped == 2 && b.conflicts == 1 && b.jitter == 5);
    CHECK(report(s).find("\"address\":123") != std::string::npos);
    for (int i = 1; i <= 70; i++)
        packet(500 + i, 1, 1, i + 100);
    CHECK(m.snapshot().evictions == 9);
    for (auto invalid : {R"({"watchdogMs":999})", R"({"ip":"999.1.1.1"})", R"({"address":[0,32768]})",
                         R"({"enabled":[1,true]})"}) {
        bool failed = false;
        try {
            validateConfig(invalid);
        } catch (...) {
            failed = true;
        }
        CHECK(failed);
    }
}
int main(int argc, char **argv) {
    try {
        CHECK(argc == 2);
        std::string key = argv[1];
        if (key == "stall") {
            Config cfg;
            cfg.port = 36459;
            cfg.watchdogMs = 1000;
            Application app(cfg, std::make_unique<Stalled>());
            app.start();
            std::this_thread::sleep_for(5s);
            return 1;
        } else if (key == "observe")
            observe();
        else if (key == "parser")
            parser();
        else if (key == "routing")
            routing();
        else if (key == "config")
            config();
        else if (key == "integration")
            integration();
        else if (key == "failsafe")
            failsafe();
        else if (key == "endurance")
            endurance();
        else
            return 2;
    } catch (std::exception &e) {
        std::cerr << e.what();
        return 1;
    }
}
