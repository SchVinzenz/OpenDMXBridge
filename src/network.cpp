#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#ifdef _MSC_VER
using socklen_t = int;
#endif
#else
#include <arpa/inet.h>
#include <sys/select.h>
#include <unistd.h>
using SOCKET = int;
constexpr int INVALID_SOCKET = -1;
#endif
#include "core.hpp"
#include <cstring>
#include <random>
namespace bridge {
namespace {
int socketError() {
#ifdef _WIN32
    return WSAGetLastError();
#else
    return errno;
#endif
}
struct Socket {
    SOCKET fd = INVALID_SOCKET;
    Socket() {
#ifdef _WIN32
        static struct Init {
            WSADATA data;
            Init() {
                if (WSAStartup(MAKEWORD(2, 2), &data))
                    throw std::runtime_error("Winsock startup failed");
            }
            ~Init() { WSACleanup(); }
        } init;
#endif
        fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (fd == INVALID_SOCKET)
            throw std::runtime_error("UDP socket unavailable");
    }
    ~Socket() {
#ifdef _WIN32
        closesocket(fd);
#else
        ::close(fd);
#endif
    }
    Socket(const Socket &) = delete;
    sockaddr_in address(std::string ip, int port) {
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons(static_cast<unsigned short>(port));
        if (inet_pton(AF_INET, ip.c_str(), &a.sin_addr) != 1)
            throw std::runtime_error("Invalid IPv4 address");
        return a;
    }
    void send(Bytes bytes, sockaddr_in dest) {
        if (sendto(fd, reinterpret_cast<const char *>(bytes.data()), int(bytes.size()), 0,
                   reinterpret_cast<sockaddr *>(&dest), sizeof(dest)) < 0)
            throw std::runtime_error("UDP send failed " + std::to_string(socketError()));
    }
};
unsigned localIP(sockaddr_in peer) {
    Socket probe;
    if (connect(probe.fd, reinterpret_cast<sockaddr *>(&peer), sizeof(peer)))
        return 0;
    sockaddr_in own{};
    socklen_t n = sizeof(own);
    return getsockname(probe.fd, reinterpret_cast<sockaddr *>(&own), &n) ? 0 : own.sin_addr.s_addr;
}
struct PollRequest {
    Time due{};
    sockaddr_in peer{};
    int low = 0, high = 32767;
};
} // namespace
void Application::receive(std::stop_token stop) {
    auto cfg = manager.snapshot().config;
    std::minstd_rand rng(unsigned(Clock::now().time_since_epoch().count()));
    while (!stop.stop_requested()) {
        try {
            Socket s;
#ifdef _WIN32
            int yes = 1;
            if (setsockopt(s.fd, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<char *>(&yes),
                           sizeof(yes)))
                throw std::runtime_error("Cannot set exclusive UDP bind");
#else
            if (s.fd >= FD_SETSIZE)
                throw std::runtime_error("UDP descriptor limit");
#endif
            auto addr = s.address(cfg.ip, cfg.port);
            if (bind(s.fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)))
                throw std::runtime_error("Bind " + cfg.ip + ":" + std::to_string(cfg.port) + " failed " +
                                         std::to_string(socketError()));
            manager.network("UDP " + cfg.ip + ":" + std::to_string(cfg.port));
            std::array<Byte, 65536> bytes;
            std::array<PollRequest, 16> polls{};
            while (!stop.stop_requested()) {
                fd_set readSet;
                FD_ZERO(&readSet);
                FD_SET(s.fd, &readSet);
                timeval tv{0, 20000};
                int available = select(int(s.fd + 1), &readSet, nullptr, nullptr, &tv);
                if (available < 0)
                    throw std::runtime_error("UDP select failed");
                if (available) {
                    sockaddr_in peer{};
                    socklen_t size = sizeof(peer);
                    int n = int(recvfrom(s.fd, reinterpret_cast<char *>(bytes.data()), int(bytes.size()), 0,
                                         reinterpret_cast<sockaddr *>(&peer), &size));
                    if (n < 0)
                        throw std::runtime_error("UDP receive failed " + std::to_string(socketError()));
                    auto p = parse(Bytes(bytes.data(), n));
                    auto now = Clock::now();
                    manager.route(p, peer.sin_addr.s_addr, now);
                    if (p.type == Packet::poll) {
                        for (auto &request : polls)
                            if (!request.peer.sin_family) {
                                request = {now + std::chrono::milliseconds(rng() % 950), peer};
                                if (bytes[12] & 32) {
                                    request.high = n >= 16 ? bytes[14] * 256 + bytes[15] : 0;
                                    request.low = n >= 18 ? bytes[16] * 256 + bytes[17] : 0;
                                }
                                break;
                            }
                    }
                }
                auto now = Clock::now();
                for (auto &request : polls)
                    if (request.peer.sin_family && now >= request.due) {
                        auto st = manager.snapshot();
                        auto &c = st.config;
                        unsigned ip = addr.sin_addr.s_addr ? addr.sin_addr.s_addr : localIP(request.peer);
                        for (int i = 0; i < 2; ++i)
                            if (ip && c.enabled[i] && c.address[i] >= request.low &&
                                c.address[i] <= request.high) {
                                auto &b = st.buffers[i];
                                s.send(
                                    discovery(c, i, ip,
                                              st.online && b.ready &&
                                                  now - b.published < std::chrono::milliseconds(c.timeout)),
                                    request.peer);
                            }
                        request = {};
                    }
            }
        } catch (const std::exception &e) {
            manager.network(e.what());
        }
        for (int i = 0; i < 20 && !stop.stop_requested(); ++i)
            std::this_thread::sleep_for(50ms);
    }
}
Frame pattern(int index, int sequence) {
    Frame f;
    for (int j = 0; j < 512; ++j)
        f[j] = Byte((j * 13 + j / 256 + sequence + index * 127) % 256);
    return f;
}
void sendSample(std::string ip, int port, int base, int sequence) {
    Socket s;
    auto dest = s.address(ip, port);
    for (int i = 0; i < 2; ++i) {
        std::array<Byte, 530> p{};
        memcpy(p.data(), "Art-Net", 8);
        p[9] = 80;
        p[11] = 14;
        p[12] = Byte(sequence);
        p[14] = Byte(base + i);
        p[15] = Byte((base + i) >> 8);
        p[16] = 2;
        auto f = pattern(i, sequence);
        std::copy(f.begin(), f.end(), p.begin() + 18);
        s.send(p, dest);
    }
}
} // namespace bridge
