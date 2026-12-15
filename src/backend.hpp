#pragma once
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
namespace bridge {
using Byte = unsigned char;
using Frame = std::array<Byte, 512>;
using Pair = std::array<Frame, 2>;
struct IDMXBackend {
    virtual ~IDMXBackend() = default;
    virtual std::string open(int index) = 0;
    virtual void close() noexcept = 0;
    virtual void send(const Pair &, int mask) = 0;
};
struct MockBackend final : IDMXBackend {
    std::mutex mutex;
    Pair frames{};
    std::atomic_bool unplugged{};
    bool connected = false;
    std::string open(int) override {
        if (unplugged)
            throw std::runtime_error("Mock disconnected");
        connected = true;
        return "Mock • simulated 2 x 512";
    }
    void close() noexcept override { connected = false; }
    void send(const Pair &values, int mask) override {
        if (!connected || unplugged)
            throw std::runtime_error("Mock USB error");
        std::lock_guard lock(mutex);
        for (int i = 0; i < 2; ++i)
            if (mask & (1 << i))
                frames[i] = values[i];
    }
};
std::unique_ptr<IDMXBackend> chromateq();
int diagnose(bool inspect, int index);
} // namespace bridge
