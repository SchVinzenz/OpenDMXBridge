#include "core.hpp"
#include "validation.hpp"
#include <charconv>
#include <fstream>
#include <iostream>
#include <json.hpp>
#ifdef _WIN32
#include <windows.h>
#endif
namespace bridge {
using J = nlohmann::json;
namespace {
int number(const J &v, int lo, int hi) {
    if (!v.is_number_integer() || v < lo || v > hi)
        throw std::runtime_error("Integer out of range " + v.dump());
    return v.get<int>();
}
J encode(const Config &c) {
    return {{"watchdogMs", c.watchdogMs},
            {"ip", c.ip},
            {"name", c.name},
            {"port", c.port},
            {"fps", c.fps},
            {"device", c.device},
            {"timeout", c.timeout},
            {"fade", c.fade},
            {"address", c.address},
            {"enabled", c.enabled},
            {"loss", c.loss},
            {"mock", c.mock},
            {"scene", c.scene}};
}
Config decode(const J &input) {
    Config c;
    auto j = encode(c);
    if (!input.is_object())
        throw std::runtime_error("Expected configuration object");
    for (auto &[key, v] : input.items()) {
        if (!j.contains(key))
            throw std::runtime_error("Unknown field " + key);
        j[key] = v;
    }
    c.ip = j["ip"].get<std::string>();
    const char *cursor = c.ip.data();
    const char *end = cursor + c.ip.size();
    for (int i = 0; i < 4; i++) {
        unsigned octet = 0;
        auto [next, err] = std::from_chars(cursor, end, octet);
        if (err != std::errc{} || octet > 255 || (next - cursor > 1 && *cursor == '0') ||
            (i < 3 ? (next == end || *next != '.') : next != end))
            throw std::runtime_error("Invalid IPv4 address");
        cursor = i == 3 ? end : next + 1;
    }
    c.watchdogMs = number(j["watchdogMs"], 1000, 60000);
    c.name = j["name"];
    c.loss = j["loss"];
    c.mock = j["mock"].get<bool>();
    if (c.name.empty() || c.name.size() > 63 || c.name.find(char(0)) != std::string::npos)
        throw std::runtime_error("Invalid name");
    if (c.loss != "hold" && c.loss != "blackout" && c.loss != "fade" && c.loss != "scene")
        throw std::runtime_error("Invalid loss policy");
    c.port = number(j["port"], 1, 65535);
    c.fps = number(j["fps"], 1, 60);
    c.timeout = number(j["timeout"], 50, 3600000);
    c.fade = number(j["fade"], 1, 3600000);
    c.device = number(j["device"], 0, 255);
    for (auto key : {"enabled", "address", "scene"})
        if (!j[key].is_array() || j[key].size() != 2)
            throw std::runtime_error("Expected two outputs");
    for (int i = 0; i < 2; ++i) {
        c.address[i] = number(j["address"][i], 0, 32767);
        c.enabled[i] = j["enabled"][i].get<bool>();
        auto &row = j["scene"][i];
        if (!row.is_array() || row.size() != 512)
            throw std::runtime_error("Expected 512 values");
        for (int k = 0; k < 512; ++k)
            c.scene[i][k] = Byte(number(row[k], 0, 255));
    }
    return c;
}
} // namespace
Config load(const std::filesystem::path &path) {
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("Cannot read configuration");
    return decode(J::parse(in));
}
void save(const Config &c, const std::filesystem::path &path) {
    auto temp = path;
    temp += ".tmp";
    std::ofstream out(temp);
    out << encode(c).dump();
    out.close();
    if (!out)
        throw std::runtime_error("Cannot save configuration");
#ifdef _WIN32
    if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Cannot replace configuration");
#else
    std::filesystem::rename(temp, path);
#endif
}
void validateConfig(const std::string &text) { decode(J::parse(text)); }
std::string report(const Snapshot &s) {
    J j = {{"network", s.network},  {"backend", s.status},         {"online", s.online},
           {"mock", s.config.mock}, {"packets", s.packets},        {"invalid", s.errors},
           {"usbErrors", s.failed}, {"pollReplies", s.replies},    {"blackout", s.blackout},
           {"testing", s.testing},  {"physicalDMX", "unconfirmed"}};
    j["sources"] = J::array();
    auto now = Clock::now();
    for (const auto &src : s.sources)
        if (src.count) {
            const auto *ip = reinterpret_cast<const unsigned char *>(&src.ip);
            std::string addr = std::to_string(ip[0]) + "." + std::to_string(ip[1]) + "." +
                               std::to_string(ip[2]) + "." + std::to_string(ip[3]);
            j["sources"].push_back(
                {{"ip", addr},
                 {"address", src.address},
                 {"sequence", src.sequence},
                 {"slots", src.slots},
                 {"count", src.count},
                 {"age", std::chrono::duration_cast<std::chrono::milliseconds>(now - src.last).count()}});
        }
    j["evictions"] = s.evictions;
    j["address"] = s.config.address;
    j["enabled"] = s.config.enabled;
    j["timeout"] = s.config.timeout;
    j["watchdogMs"] = s.config.watchdogMs;
    j["workerAge"] =
        s.heartbeat == Time{}
            ? -1
            : std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - s.heartbeat).count();
    for (auto &b : s.buffers) {
        j["outputs"].push_back(
            {{"accepted", b.accepted},
             {"dropped", b.dropped},
             {"missing", b.missing},
             {"jitter", b.jitter},
             {"conflicts", b.conflicts},
             {"updates", b.updates},
             {"latency", b.latency},
             {"age",
              b.received
                  ? std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - b.last).count()
                  : -1},
             {"last", b.waiting ? b.pending : b.live}});
    }
    j["values"] = s.output;
    j["testsAccepted"] = s.verifiedTests;
    return j.dump();
}
int control(Application &app) {
    std::string line;
    while (std::getline(std::cin, line)) {
        try {
            auto j = J::parse(line);
            auto &m = app.manager;
            if (j.contains("stop"))
                break;
            if (j.contains("address")) {
                auto c = encode(m.snapshot().config);
                c["address"] = j.at("address");
                c["enabled"] = j.at("enabled");
                m.map(decode(c));
            }
            if (j.contains("blackout"))
                m.blackout(j["blackout"].get<bool>());
            if (j.contains("reset"))
                m.resetTest();
            if (j.contains("zeroBoth"))
                m.testBoth(number(j["zeroBoth"], 1, 300));
            if (j.contains("test"))
                m.test(number(j.at("test"), 0, 1), number(j.at("channel"), 1, 512),
                       number(j.at("value"), 0, 255), number(j.at("seconds"), 1, 300));
            std::cout << report(m.snapshot()) << std::endl;
        } catch (const std::exception &e) {
            std::cout << J{{"error", e.what()}}.dump() << std::endl;
        }
    }
    return 0;
}
} // namespace bridge
