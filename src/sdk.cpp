#include "backend.hpp"
#include <iostream>
#ifdef _WIN32
#include <windows.h>

#include <bcrypt.h>
#ifdef VERIFY_DEVKIT_ABI
#include <devkit.h>
#endif
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;
namespace bridge {
namespace {
fs::path sdkPath() {
    std::wstring path(32768, 0);
    auto n = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    if (!n || n >= path.size())
        throw std::runtime_error("Cannot locate executable");
    path.resize(n);
    return fs::path(path).parent_path() / L"sdk" / L"DevKit.dll";
}
void verify(const fs::path &path) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error("Missing sdk/DevKit.dll next to executable");
    if (fs::file_size(path) > 32000000)
        throw std::runtime_error("Unexpected SDK size");
    std::vector<Byte> data((std::istreambuf_iterator<char>(input)), {});
    Byte hash[32];
    BCRYPT_ALG_HANDLE alg{};
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0))
        throw std::runtime_error("SHA256 unavailable");
    auto err = BCryptHash(alg, nullptr, 0, data.data(), ULONG(data.size()), hash, 32);
    BCryptCloseAlgorithmProvider(alg, 0);
    if (err)
        throw std::runtime_error("SHA256 failed");
    std::ostringstream s;
    for (auto b : hash)
        s << std::hex << std::setw(2) << std::setfill('0') << int(b);
    if (sizeof(void *) != 8 || s.str() != "7c09b1bec07395bbfd0931947e1dbbbb250ce5502a4776e3c0ca3a30b3a6efe8")
        throw std::runtime_error("Incompatible DevKit.dll (expected x64 2026.11.12)");
}
struct ChromateqBackend final : IDMXBackend {
    HMODULE module = nullptr;
    bool created = false;
    int handle = -1;
    void(__cdecl *create)() = nullptr, (__cdecl * destroy)() = nullptr, (__cdecl * closeAll)() = nullptr;
    int(__cdecl *count)() = nullptr, (__cdecl * next)(const Byte *, int) = nullptr,
                (__cdecl * connected)(int) = nullptr, (__cdecl * ports)(int) = nullptr,
                (__cdecl * caps)(int, int) = nullptr, (__cdecl * direction)(int, int) = nullptr,
                (__cdecl * firmware)(int, Byte *, Byte *, Byte *, Byte *) = nullptr,
                (__cdecl * write)(int, int, const Byte *) = nullptr;
#ifdef VERIFY_DEVKIT_ABI
    static_assert(DEVKIT_DMX_CHANNELS == 512 && DEVKIT_PORT_CAN_OUT == 1 && DEVKIT_PORT_OUT == 2);
    static_assert(std::is_same_v<decltype(create), decltype(&cqdevkitCreate)>);
    static_assert(std::is_same_v<decltype(destroy), decltype(&cqdevkitDestroy)>);
    static_assert(std::is_same_v<decltype(count), decltype(&cqdevkitGetNumberOfUsbDevices)>);
    static_assert(std::is_same_v<decltype(next), decltype(&cqdevkitOpenUsbDevice)>);
    static_assert(std::is_same_v<decltype(closeAll), decltype(&cqdevkitCloseAllDevices)>);
    static_assert(std::is_same_v<decltype(connected), decltype(&cqdevkitIsDeviceConnected)>);
    static_assert(std::is_same_v<decltype(ports), decltype(&cqdevkitGetNumberOfPorts)>);
    static_assert(std::is_same_v<decltype(caps), decltype(&cqdevkitGetPortCapabilities)>);
    static_assert(std::is_same_v<decltype(direction), decltype(&cqdevkitGetPortDirection)>);
    static_assert(std::is_same_v<decltype(firmware), decltype(&cqdevkitReadFirmwareVersion)>);
    static_assert(std::is_same_v<decltype(write), decltype(&cqdevkitWriteDmxUniverse)>);
#endif
    void load(bool report = false) {
        if (created)
            return;
        auto file = sdkPath();
        verify(file);
        if (report)
            std::cout << "1 SDK present, x64 SHA256 verified\n";
        if (!module)
            module = LoadLibraryExW(file.c_str(), nullptr,
                                    LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!module)
            throw std::runtime_error("LoadLibraryEx failed, Win32 " + std::to_string(GetLastError()) +
                                     " (copy entire lib directory)");
        if (report)
            std::cout << "2 DLL loaded\n";
        auto bind = [&](auto &fn, const char *name) {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(GetProcAddress(module, name));
            if (!fn)
                throw std::runtime_error(std::string("Missing ") + name);
        };
        bind(create, "cqdevkitCreate");
        bind(destroy, "cqdevkitDestroy");
        bind(count, "cqdevkitGetNumberOfUsbDevices");
        bind(next, "cqdevkitOpenUsbDevice");
        bind(closeAll, "cqdevkitCloseAllDevices");
        bind(connected, "cqdevkitIsDeviceConnected");
        bind(ports, "cqdevkitGetNumberOfPorts");
        bind(caps, "cqdevkitGetPortCapabilities");
        bind(direction, "cqdevkitGetPortDirection");
        bind(firmware, "cqdevkitReadFirmwareVersion");
        bind(write, "cqdevkitWriteDmxUniverse");
        if (report)
            std::cout << "3 Required exports resolved\n";
        create();
        created = true;
    }
    std::string open(int index) override {
        load();
        close();
        auto n = count();
        if (index < 0 || index >= n)
            throw std::runtime_error("Device unavailable, count=" + std::to_string(n));
        for (int i = 0; i <= index; ++i) {
            handle = next(nullptr, 0);
            if (handle < 0)
                throw std::runtime_error("cqdevkitOpenUsbDevice failed at index " + std::to_string(i));
        }
        int total = ports(handle);
        for (int i = 0; i < 2; ++i)
            if (i >= total || !(caps(handle, i) & 1) || direction(handle, i) != 2)
                throw std::runtime_error("Port " + std::to_string(i + 1) +
                                         " not output-ready, ports=" + std::to_string(total));
        Byte a, b, c, d;
        std::ostringstream result;
        result << "Chromateq SDK #" << index << " | ports=" << total << " | outputs 1+2 ready | FW ";
        if (firmware(handle, &a, &b, &c, &d))
            result << int(a) << '.' << int(b) << '.' << int(c) << '.' << int(d);
        else
            result << "unavailable";
        return result.str();
    }
    void send(const Pair &values, int mask) override {
        if (handle < 0 || connected(handle) != 1)
            throw std::runtime_error("USB disconnected");
        for (int i = 0; i < 2; ++i)
            if ((mask & (1 << i)) && write(handle, i, values[i].data()) != 1)
                throw std::runtime_error("cqdevkitWriteDmxUniverse failed on output " +
                                         std::to_string(i + 1));
    }
    void close() noexcept override {
        if (created)
            closeAll();
        handle = -1;
    }
    ~ChromateqBackend() {
        close();
        if (created)
            destroy();
        if (module)
            FreeLibrary(module);
    }
};
} // namespace
std::unique_ptr<IDMXBackend> chromateq() { return std::make_unique<ChromateqBackend>(); }
int diagnose(bool inspect, int index) {
    ChromateqBackend sdk;
    sdk.load(true);
    int n = sdk.count();
    std::cout << "4 USB count=" << n << '\n';
    for (int i = 0; i < n; ++i)
        std::cout << "SDK index " << i << '\n';
    if (n <= 0)
        return 4;
    if (inspect)
        std::cout << "5-6 " << sdk.open(index) << "\n7-9 Writes skipped. Physical DMX unconfirmed.\n";
    return 0;
}
} // namespace bridge
#else
namespace bridge {
std::unique_ptr<IDMXBackend> chromateq() { throw std::runtime_error("USB requires Windows x64"); }
int diagnose(bool, int) {
    chromateq();
    return 3;
}
} // namespace bridge
#endif
