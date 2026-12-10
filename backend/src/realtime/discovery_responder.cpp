#include "realtime/discovery_responder.hpp"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <cstring>
#include <iostream>

namespace xclone::realtime {

namespace {

constexpr const char* kDiscoverProbe = "XCLONE_DISCOVER_V1";

void close_socket_fd(intptr_t fd) {
    if (fd < 0) return;
#ifdef _WIN32
    closesocket(static_cast<SOCKET>(fd));
#else
    close(static_cast<int>(fd));
#endif
}

}  // namespace

DiscoveryResponder::DiscoveryResponder(uint16_t discovery_port,
                                       uint16_t http_port,
                                       std::string exhibition_host)
    : discovery_port_(discovery_port),
      http_port_(http_port),
      exhibition_host_(std::move(exhibition_host)) {}

DiscoveryResponder::~DiscoveryResponder() {
    stop();
}

bool DiscoveryResponder::start() {
    if (running_.load()) return true;

#ifdef _WIN32
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        return false;
    }
#endif

    auto fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#ifdef _WIN32
    if (fd == INVALID_SOCKET) {
        WSACleanup();
        return false;
    }
    sock_fd_ = static_cast<intptr_t>(fd);
#else
    if (fd < 0) return false;
    sock_fd_ = static_cast<intptr_t>(fd);
#endif

    int reuse = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(discovery_port_);

    if (bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        close_socket_fd(sock_fd_);
        sock_fd_ = -1;
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }

    running_.store(true);
    worker_ = std::thread(&DiscoveryResponder::run_loop, this);
    return true;
}

void DiscoveryResponder::stop() {
    if (!running_.exchange(false)) return;
    if (sock_fd_ >= 0) {
        close_socket_fd(sock_fd_);
        sock_fd_ = -1;
    }
    if (worker_.joinable()) {
        worker_.join();
    }
#ifdef _WIN32
    WSACleanup();
#endif
}

void DiscoveryResponder::run_loop() {
    char buf[256];
    while (running_.load()) {
        sockaddr_in sender{};
#ifdef _WIN32
        int sender_len = sizeof(sender);
        const int n = recvfrom(static_cast<SOCKET>(sock_fd_),
                               buf,
                               sizeof(buf) - 1,
                               0,
                               reinterpret_cast<sockaddr*>(&sender),
                               &sender_len);
#else
        socklen_t sender_len = sizeof(sender);
        const ssize_t n = recvfrom(static_cast<int>(sock_fd_),
                                   buf,
                                   sizeof(buf) - 1,
                                   0,
                                   reinterpret_cast<sockaddr*>(&sender),
                                   &sender_len);
#endif
        if (n <= 0) {
            if (!running_.load()) break;
            continue;
        }
        buf[n] = '\0';
        if (std::strncmp(buf, kDiscoverProbe, std::strlen(kDiscoverProbe)) != 0) {
            continue;
        }

        std::string payload =
            "{\"service\":\"xclone-zeal-exhibition\",\"version\":1,\"port\":" +
            std::to_string(http_port_) + ",\"health\":\"/health\",\"name\":\"Zeal College X-Clone Exhibition\"";
        if (!exhibition_host_.empty()) {
            payload += ",\"host\":\"" + exhibition_host_ + "\"";
        }
        payload += "}";

#ifdef _WIN32
        sendto(static_cast<SOCKET>(sock_fd_),
               payload.c_str(),
               static_cast<int>(payload.size()),
               0,
               reinterpret_cast<sockaddr*>(&sender),
               sender_len);
#else
        sendto(static_cast<int>(sock_fd_),
               payload.c_str(),
               payload.size(),
               0,
               reinterpret_cast<sockaddr*>(&sender),
               sender_len);
#endif
    }
}

}  // namespace xclone::realtime
