#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ddc {

struct Capabilities {
    std::string raw;
    std::string model;
    std::string mccs_version;
    std::vector<std::uint8_t> commands;
    std::map<std::uint8_t, std::vector<std::uint16_t>> vcp_features;

    bool supports_vcp(std::uint8_t code) const;
    bool supports_command(std::uint8_t opcode) const;
};

Capabilities parse_capabilities(std::string_view raw);

const char* vcp_feature_name(std::uint8_t code);
const char* input_source_name(std::uint16_t value);
const char* color_preset_name(std::uint16_t value);
const char* mute_state_name(std::uint16_t value);

}
