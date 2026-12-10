#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>

namespace xclone::realtime {

/**
 * @brief Local-network UDP discovery responder for wireless exhibition clients.
 *
 * Listens on a narrow project-specific UDP port (default 45808) and responds
 * only to the exact `"XCLONE_DISCOVER_V1"` probe with public server metadata
 * (service name, HTTP port, health path). Never exposes keys, tokens, or user data.
 */
class DiscoveryResponder {
public:
    DiscoveryResponder(uint16_t discovery_port, uint16_t http_port, std::string exhibition_host = "");
    ~DiscoveryResponder();

    DiscoveryResponder(const DiscoveryResponder&) = delete;
    DiscoveryResponder& operator=(const DiscoveryResponder&) = delete;

    bool start();
    void stop();

private:
    uint16_t discovery_port_;
    uint16_t http_port_;
    std::string exhibition_host_;
    std::atomic<bool> running_{false};
    std::thread worker_;
    intptr_t sock_fd_ = -1;

    void run_loop();
};

}  // namespace xclone::realtime
