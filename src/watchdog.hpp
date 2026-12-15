#pragma once
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <thread>

namespace bridge {
// Guard the isolated engine process. Never detach a thread that owns a USB handle.
class UsbWatchdog {
    static long long now() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }
    std::atomic<long long> deadline{0};
    std::jthread monitor{[this](std::stop_token stop) {
        while (!stop.stop_requested()) {
            auto due = deadline.load();
            if (due && now() >= due && deadline.compare_exchange_strong(due, 0))
                std::_Exit(6);
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }};

  public:
    class Call {
        UsbWatchdog &owner;

      public:
        Call(UsbWatchdog &guard, int ms) : owner(guard) { owner.deadline = now() + ms; }
        ~Call() { owner.deadline = 0; }
        Call(const Call &) = delete;
    };
};
} // namespace bridge
