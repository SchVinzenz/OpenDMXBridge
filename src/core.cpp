#include "core.hpp"
#include "watchdog.hpp"
#include <cmath>
#include <cstring>
namespace bridge {
Packet parse(Bytes p) {
    if (p.size() < 10 || memcmp(p.data(), "Art-Net", 8))
        return {};
    int op = p[8] + 256 * p[9];
    if (op == 0x2100)
        return p.size() >= 207 ? Packet{Packet::reply} : Packet{};
    if (p.size() < 12 || p[10] * 256 + p[11] < 14)
        return {};
    if (op == 0x2000 && p.size() >= 14)
        return {Packet::poll, 0, 0, p};
    if (op == 0x5200 && p.size() >= 14)
        return {Packet::sync};
    if (op != 0x5000 || p.size() < 18 || p[15] > 127)
        return {};
    unsigned n = p[16] * 256 + p[17];
    if (n < 2 || n > 512 || n % 2 || p.size() != 18 + n)
        return {};
    return {Packet::dmx, p[14] + 256 * p[15], p[12], p.subspan(18)};
}
std::array<Byte, 239> discovery(const Config &c, int i, unsigned ip, bool active) {
    std::array<Byte, 239> p{};
    memcpy(p.data(), "Art-Net", 8);
    p[9] = 0x21;
    memcpy(&p[10], &ip, 4);
    p[14] = Byte(c.port);
    p[15] = Byte(c.port >> 8);
    p[17] = 1;
    p[18] = Byte(c.address[i] >> 8);
    p[19] = Byte((c.address[i] >> 4) & 15);
    p[20] = p[21] = 255;
    auto label = c.name.substr(0, 15) + " " + std::to_string(i + 1);
    memcpy(&p[26], label.data(), label.size());
    memcpy(&p[44], c.name.data(), std::min<size_t>(63, c.name.size()));
    auto status = c.mock ? "#0001 [0000] Mock simulation" : "#0001 [0000] OpenDMXBridge";
    memcpy(&p[108], status, strlen(status));
    p[173] = 1;
    p[174] = 128;
    p[182] = active ? 128 : 0;
    p[190] = Byte(c.address[i] & 15);
    memcpy(&p[207], &ip, 4);
    p[211] = Byte(i + 1);
    p[212] = 8;
    p[213] = 128;
    p[217] = Byte(c.loss == "scene" ? 192 : c.loss == "hold" ? 0 : 64);
    p[227] = Byte(c.fps);
    p[228] = 4;
    return p;
}
void UniverseManager::route(Packet p, unsigned ip, Time now) {
    std::lock_guard lock(mutex);
    ++state.packets;
    if (p.type == Packet::invalid) {
        ++state.errors;
        return;
    }
    if (p.type == Packet::reply)
        ++state.replies;
    if (p.type == Packet::sync) {
        if (syncIP && syncIP != ip && now - syncAt < 4s)
            return;
        syncIP = ip;
        syncAt = now;
        for (auto &b : state.buffers)
            if (b.source == ip)
                b.publish();
        return;
    }
    if (p.type != Packet::dmx)
        return;
    // Observe before mapping so unpatched universes and competing controllers are visible.
    auto *entry = &state.sources.front();
    for (auto &source : state.sources) {
        if (source.count && source.ip == ip && source.address == p.address) {
            entry = &source;
            break;
        }
        if (!source.count) {
            entry = &source;
            break;
        }
        if (source.last < entry->last)
            entry = &source;
    }
    if (entry->ip != ip || entry->address != p.address) {
        if (entry->count)
            ++state.evictions;
        *entry = {};
    }
    *entry = {now, ip, p.address, p.sequence, int(p.data.size()), entry->count + 1};
    auto &c = state.config;
    for (int i = 0; i < 2; ++i) {
        if (!c.enabled[i] || c.address[i] != p.address)
            continue;
        auto &b = state.buffers[i];
        if (b.received && now - b.last < std::chrono::milliseconds(c.timeout)) {
            int diff = (p.sequence - b.sequence + 255) % 255;
            if (ip != b.source || (p.sequence && b.sequence && (!diff || diff > 127))) {
                if (ip != b.source)
                    ++b.conflicts;
                ++b.dropped;
                continue;
            }
            if (p.sequence && b.sequence)
                b.missing += diff - 1;
            double delta = std::chrono::duration<double, std::milli>(now - b.last).count();
            if (b.interval >= 0) {
                double variation = std::abs(delta - b.interval);
                b.jitter = b.jitter < 0 ? variation : b.jitter + (variation - b.jitter) / 16.;
            }
            b.interval = delta;
        } else
            b.jitter = b.interval = -1;
        b.source = ip;
        b.sequence = p.sequence;
        b.last = now;
        b.received = true;
        ++b.accepted;
        b.pending.fill(0);
        std::copy(p.data.begin(), p.data.end(), b.pending.begin());
        b.waiting = true;
        if (syncIP != ip || now - syncAt >= 4s)
            b.publish();
    }
}
void UniverseManager::map(const Config &c) {
    std::lock_guard lock(mutex);
    for (int i = 0; i < 2; ++i)
        if (c.address[i] != state.config.address[i] || c.enabled[i] != state.config.enabled[i]) {
            if (state.config.enabled[i] && state.output[i] != Frame{})
                state.clearMask |= 1 << i;
            state.buffers[i] = {};
            state.output[i] = {};
            state.manual[i] = {};
            state.testing &= ~(1 << i);
        }
    state.config.address = c.address;
    state.config.enabled = c.enabled;
}
void UniverseManager::blackout(bool active) {
    std::lock_guard lock(mutex);
    state.blackout = active;
    if (active) {
        state.manual = {};
        state.testing = 0;
    }
}
void UniverseManager::test(int i, int channel, int value, int duration) {
    std::lock_guard lock(mutex);
    if (i < 0 || i > 1 || channel < 1 || channel > 512 || value < 0 || value > 255 || duration < 1 ||
        duration > 300 || state.blackout || !state.config.enabled[i] || !state.online)
        throw std::runtime_error("Invalid test or unavailable output");
    if (Clock::now() >= state.expires || state.testing != (1 << i))
        state.manual = {};
    state.testing = 1 << i;
    state.manual[i][channel - 1] = Byte(value);
    state.expires = Clock::now() + std::chrono::seconds(duration);
}
void UniverseManager::testBoth(int seconds) {
    std::lock_guard lock(mutex);
    if (!state.online || state.blackout || !state.config.enabled[0] || !state.config.enabled[1] ||
        seconds < 1 || seconds > 300)
        throw std::runtime_error("Both outputs must be active");
    state.manual = {};
    state.testing = 3;
    state.expires = Clock::now() + std::chrono::seconds(seconds);
}
void UniverseManager::stopped() {
    std::lock_guard lock(mutex);
    state.online = false;
    state.status = "Stopped";
    state.network.clear();
    state.testing = 0;
    state.manual = {};
    state.heartbeat = {};
}
void UniverseManager::resetTest() {
    std::lock_guard lock(mutex);
    state.manual = {};
    state.testing = 0;
}
void UniverseManager::connection(bool ok, std::string status) {
    std::lock_guard lock(mutex);
    state.online = ok;
    state.status = std::move(status);
    if (!ok)
        ++state.failed;
    state.testing = 0;
    state.manual = {};
    state.output = {};
    state.clearMask = 0;
    state.verifiedTests = 0;
    state.heartbeat = Clock::now();
    syncIP = 0;
    for (auto &b : state.buffers) {
        b.ready = b.waiting = b.received = false;
        b.sequence = 0;
        b.live = {};
        b.pending = {};
        b.interval = b.jitter = b.latency = -1;
    }
}
void UniverseManager::network(std::string message) {
    std::lock_guard lock(mutex);
    state.network = std::move(message);
}
int UniverseManager::render(Pair &result, Time now) {
    std::lock_guard lock(mutex);
    auto &c = state.config;
    if (state.testing && now >= state.expires) {
        state.testing = 0;
        state.manual = {};
    }
    renderedTest = state.testing;
    int mask = state.clearMask;
    state.clearMask = 0;
    state.heartbeat = now;
    for (int i = 0; i < 2; ++i) {
        auto &b = state.buffers[i];
        auto &frame = result[i];
        frame = {};
        if (!c.enabled[i])
            continue;
        if (b.waiting && now - syncAt >= 4s)
            b.publish();
        if (state.blackout)
            mask |= 1 << i;
        else if (state.testing & (1 << i)) {
            frame = state.manual[i];
            mask |= 1 << i;
        } else if (b.ready) {
            mask |= 1 << i;
            frame = b.live;
            auto elapsed =
                std::chrono::duration_cast<std::chrono::milliseconds>(now - b.published).count() - c.timeout;
            if (elapsed >= 0) {
                if (c.loss == "blackout")
                    frame = {};
                if (c.loss == "scene")
                    frame = c.scene[i];
                if (c.loss == "fade")
                    for (auto &v : frame)
                        v = Byte(v * std::max<int64_t>(0, c.fade - elapsed) / c.fade);
            }
        } else if (state.output[i] != Frame{})
            mask |= 1 << i;
    }
    state.output = result;
    return mask;
}
void UniverseManager::sent(int mask, Time time) {
    std::lock_guard lock(mutex);
    // Only the output thread calls render and sent, in pairs. A thrown write never reaches sent.
    if (renderedTest && (mask & renderedTest) == renderedTest)
        state.verifiedTests |= renderedTest == 3 ? 7 : renderedTest;
    for (int i = 0; i < 2; ++i)
        if (mask & (1 << i)) {
            auto &b = state.buffers[i];
            ++b.updates;
            if (b.ready && !b.measured && time >= b.published && !state.blackout &&
                !(state.testing & (1 << i))) {
                b.latency = std::chrono::duration<double, std::milli>(time - b.published).count();
                b.measured = true;
            }
        }
}
void Application::start() {
    if (receiver.joinable())
        return;
    receiver = std::jthread([this](std::stop_token st) { receive(st); });
    worker = std::jthread([this](std::stop_token st) { output(st); });
}
void Application::stop() {
    receiver.request_stop();
    worker.request_stop();
    if (receiver.joinable())
        receiver.join();
    if (worker.joinable())
        worker.join();
    manager.stopped();
}
void Application::output(std::stop_token stop) {
    UsbWatchdog watchdog;
    auto cfg = manager.snapshot().config;
    auto interval = std::chrono::microseconds(1000000 / cfg.fps);
    while (!stop.stop_requested()) {
        try {
            {
                UsbWatchdog::Call guard(watchdog, std::max(15000, cfg.watchdogMs));
                manager.connection(true, backend->open(cfg.device));
            }
            Time next = Clock::now();
            while (!stop.stop_requested()) {
                Pair frames;
                auto at = Clock::now();
                int mask = manager.render(frames, at);
                {
                    UsbWatchdog::Call guard(watchdog, cfg.watchdogMs);
                    backend->send(frames, mask);
                }
                manager.sent(mask, at);
                next += interval;
                if (next < Clock::now())
                    next = Clock::now() + interval;
                std::this_thread::sleep_until(next);
            }
        } catch (const std::exception &e) {
            manager.connection(false, e.what());
        }
        {
            UsbWatchdog::Call guard(watchdog, cfg.watchdogMs);
            backend->close();
        }
        for (int i = 0; i < 20 && !stop.stop_requested(); ++i)
            std::this_thread::sleep_for(50ms);
    }
}
} // namespace bridge
