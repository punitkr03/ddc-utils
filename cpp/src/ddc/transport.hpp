#pragma once

#include "ddc/protocol.hpp"

#include <chrono>
#include <cstdint>
#include <string>

namespace ddc {

struct TransportOptions {
    bool force = false;
    int retries = 3;
    std::chrono::milliseconds write_delay{50};
    std::chrono::milliseconds read_delay{40};
    std::chrono::milliseconds save_delay{200};
};

std::uint16_t clamp_value(int value, int low, int high);

VcpValue get_vcp(const std::string& bus_path, std::uint8_t vcp_code, const TransportOptions& opts = {});
void set_vcp(const std::string& bus_path, std::uint8_t vcp_code, std::uint16_t value, const TransportOptions& opts = {});
VcpValue step_vcp(const std::string& bus_path, std::uint8_t vcp_code, int delta, const TransportOptions& opts = {});
void save_settings(const std::string& bus_path, const TransportOptions& opts = {});
std::string read_capabilities_raw(const std::string& bus_path, const TransportOptions& opts = {});

}
